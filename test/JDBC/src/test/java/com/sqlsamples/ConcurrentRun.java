package com.sqlsamples;

import org.apache.logging.log4j.Logger;

import java.io.BufferedReader;
import java.io.File;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.PrintWriter;
import java.lang.management.ManagementFactory;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;
import java.util.*;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Consumer;
import java.util.regex.Pattern;
import java.util.stream.Collectors;

import static com.sqlsamples.Config.*;
import static java.nio.file.StandardOpenOption.APPEND;
import static java.nio.file.StandardOpenOption.CREATE;

/*
 * Concurrent run on one engine (runConcurrently = true): this JVM plans and
 * supervises, child runner JVMs run the tests.
 *
 * Phases, in order, each skipped when empty (see ConcurrentPlan):
 *  - first: one child, a static schedule;
 *  - queue: concurrentWorkers children claim units from one ConcurrentQueue file,
 *    with DdlLock on when concurrentDdlLock is set;
 *  - serial and last: one child each, a static schedule.
 * Every phase runs in a child JVM, the static ones too: the runner keeps its run
 * state in static fields and an 08S01 error calls System.exit, so a child keeps
 * that away from the merged results here, for about one JVM start per phase.
 *
 * A child is this JVM again: same java binary, class path, config file and every
 * resolved config value (as environment variables), so isParallelQueryMode and
 * the other runner settings reach it. It runs in this working directory, so
 * output/ and the ignore files resolve as in a serial run. Its console lines are
 * copied to this console with a "[<phase>-wNN] " prefix, except its result blocks
 * (ChildConsole). Its run directory is <Info dir>/concurrent/<phase>-wNN/
 * (CONCURRENT_RUN_DIR, with CONCURRENT_RUN_PARENT = this pid); it writes each file's
 * result and its diff there. They are merged here, in plan order, into this JVM's
 * summary and diff. A planned file with no result counts as failed.
 *
 * Health: the engine is checked over JDBC (select 1) before the first phase, after
 * each phase and every 5 s while queue children run (not in the one-JVM phases: a
 * serial test that reads server-wide state such as pg_stat_statements would see the
 * check's statement). After 3 connection failures in a row the children are killed,
 * later phases are skipped and the run is marked invalid. pg_postmaster_start_time()
 * is read before the first phase and after each one: a restart marks the run invalid.
 * A phase that runs longer than concurrentPhaseTimeout minutes is stopped (thread
 * dumps of its JVMs in their directories) and marks the run invalid.
 * Children are killed when this JVM ends (shutdown hook) and end themselves when
 * it is killed (their stdin closes).
 */
final class ConcurrentRun {

    /* one file's merged result */
    static final class Result {
        final String file;
        final boolean pass;
        final long execMs, slaMs;

        Result(String file, boolean pass, long execMs, long slaMs) {
            this.file = file;
            this.pass = pass;
            this.execMs = execMs;
            this.slaMs = slaMs;
        }
    }

    /* one child runner JVM */
    static final class Child {
        final String name;
        final File dir;
        Process process;
        Thread copier;
        int rc = -1;

        Child(String name, File dir) {
            this.name = name;
            this.dir = dir;
        }
    }

    // files in a child's run directory: its summary, diff, console result blocks, and
    // a line "file, pass, exec ms, SLA ms" per file it ran
    static final String CHILD_SUMMARY = "runner_summary", CHILD_DIFF = "runner.diff",
            CHILD_CONSOLE_SUMMARY = "console_summary.log", CHILD_RESULTS = "runner_results.tsv";

    /*
     * Keeps a child's result blocks off this console, so its only SUMMARY/TOTAL block is the
     * merged one: the runner's SUMMARY block (TestQueryFile.logSummary, from its header to
     * the line after TESTS FAILED) and ConsoleLauncher's failure list and counts. They go to
     * <child dir>/console_summary.log; runner_summary.log and reports/ have them too.
     */
    static final class ChildConsole {
        static final String HASHES = "#".repeat(75);
        static final Pattern JUNIT_START = Pattern.compile("^(Failures \\(\\d+\\):|Test run finished after \\d+ ms)$");
        static final Pattern JUNIT_END = Pattern.compile("^\\[\\s*\\d+ tests failed\\s*\\]$");
        final Consumer<String> out, dropped;
        String held;      // a line of hashes that may open the SUMMARY block
        int block;        // 0 none, 1 runner SUMMARY, 2 runner SUMMARY after TESTS FAILED, 3 ConsoleLauncher

        ChildConsole(Consumer<String> out, Consumer<String> dropped) {
            this.out = out;
            this.dropped = dropped;
        }

        void feed(String l) {
            if (block != 0) {
                dropped.accept(l);
                if (block == 1 && l.startsWith("TESTS FAILED:")) block = 2;
                else if (block == 2 && l.equals(HASHES)) block = 0;
                else if (block == 3 && JUNIT_END.matcher(l).matches()) block = 0;
                return;
            }
            if (held != null) {
                if (l.contains("  SUMMARY  ")) {
                    dropped.accept(held);
                    dropped.accept(l);
                    held = null;
                    block = 1;
                    return;
                }
                end();
            }
            if (l.equals(HASHES)) held = l;
            else if (JUNIT_START.matcher(l).matches()) {
                dropped.accept(l);
                block = 3;
            } else out.accept(l);
        }

        /* A held line of hashes did not open a SUMMARY block: it is console output. */
        void end() {
            if (held != null) out.accept(held);
            held = null;
        }
    }

    final List<Result> results = new ArrayList<>();
    final List<String> missing = new ArrayList<>();
    final List<Child> children = new ArrayList<>();
    String invalid = null;
    ConcurrentPlan plan;
    final File dir;
    final Logger log;
    final List<Child> live = Collections.synchronizedList(new ArrayList<>());
    volatile boolean down = false;
    final AtomicInteger failsInRow = new AtomicInteger();
    volatile String lastError = null;
    volatile String phase = null;

    ConcurrentRun(String runDir, Logger log) {
        this.dir = new File(runDir, "concurrent").getAbsoluteFile();
        this.log = log;
    }

    /* This JVM runs inside a concurrent run: CONCURRENT_RUN_DIR set by the parent, whose pid is CONCURRENT_RUN_PARENT. */
    static boolean isChild() {
        String v = System.getenv("CONCURRENT_RUN_DIR"), p = System.getenv("CONCURRENT_RUN_PARENT");
        if (v == null || v.isEmpty() || p == null) return false;
        return ProcessHandle.current().parent().map(h -> Long.toString(h.pid()).equals(p.trim())).orElse(false);
    }

    /* In a child: end this JVM when the parent is gone (its stdin pipe, never written, then closes). */
    static void exitWithParent() {
        Thread t = new Thread(() -> {
            try {
                while (System.in.read() >= 0) { }
            } catch (IOException e) {
                // closed too
            }
            System.out.println("Concurrent run: the parent JVM is gone, stopping this runner");
            Runtime.getRuntime().halt(3);
        }, "concurrent-parent-watch");
        t.setDaemon(true);
        t.start();
    }

    /* In a child: one result line (see CHILD_RESULTS). */
    static synchronized void writeResult(String runDir, String file, boolean pass, long execMs, long slaMs) {
        try {
            Files.writeString(Paths.get(runDir, CHILD_RESULTS), file + "\t" + pass + "\t" + execMs + "\t" + slaMs + "\n", CREATE, APPEND);
        } catch (IOException e) {
            System.out.println("Concurrent run: cannot write " + CHILD_RESULTS + ": " + e);
        }
    }

    /* runConcurrently is on and this JVM could be the parent of a concurrent run (not a child, not a queue runner). */
    static boolean requested() {
        return runConcurrently && !ConcurrentQueue.enabled() && !isChild();
    }

    /* Why a requested concurrent run runs serially instead; null if it does not. */
    static String serialReason() {
        if (!Arrays.asList(concurrentInputs.split("\\s*,\\s*")).contains(inputFilesDirectoryPath))
            return "inputFilesPath '" + inputFilesDirectoryPath + "' is not in concurrentInputs (" + concurrentInputs + ")";
        if (performanceTest) return "performanceTest: times under concurrent load are not comparable";
        return null;
    }

    static boolean active() {
        return requested() && serialReason() == null;
    }

    void run(List<String> liveFiles, Map<String, String> paths) throws Exception {
        if (concurrentWorkers < 1)
            throw new IllegalArgumentException("concurrentWorkers must be an integer >= 1: '" + properties.getProperty("concurrentWorkers") + "'");
        if (concurrentPhaseTimeout < 0)
            throw new IllegalArgumentException("concurrentPhaseTimeout must be an integer >= 0: '" + properties.getProperty("concurrentPhaseTimeout") + "'");
        dir.mkdirs();
        // a relative schedule file is taken in testFileRoot; a relative groups file in the schedule file's directory
        File schedule = new File(concurrentScheduleFile);
        if (!schedule.isAbsolute()) schedule = new File(testFileRoot, concurrentScheduleFile);
        File groups = null;
        if (concurrentGroupsFile.isEmpty() || concurrentGroupsFile.equalsIgnoreCase("default")) {
            File g = new File(schedule.getParentFile(), "concurrent_groups");
            if (g.isFile()) groups = g;
        } else {
            groups = new File(concurrentGroupsFile);
            if (!groups.isAbsolute()) groups = new File(schedule.getParentFile(), concurrentGroupsFile);
            if (!groups.isFile()) throw new IllegalArgumentException("concurrentGroupsFile not found: " + groups);
        }
        plan = new ConcurrentPlan(liveFiles, paths, schedule, groups);
        plan.write(dir);
        log.info("Concurrent run: " + concurrentWorkers + " queue JVMs, schedule file " + schedule.getAbsolutePath()
                + (isParallelQueryMode ? ", parallel query mode (isParallelQueryMode)" : "") + "; plan in " + dir);
        for (String l : plan.summary()) log.info("Concurrent run: " + l);

        File procs = null;
        if (concurrentDdlLock && !plan.phases.get("queue").isEmpty()) {
            Set<String> names = DdlLock.scanProcedures(new File(inputFilesDirectoryPath));
            procs = new File(dir, "ddl_procs.txt");
            Files.write(procs.toPath(), names);
            log.info("Concurrent run: DDL lock on in the queue phase, " + names.size() + " DDL procedures (" + procs + ")");
        }

        // no child outlives this JVM: on System.exit, SIGTERM or SIGINT, and on any exception here
        Thread hook = new Thread(this::killAll, "concurrent-kill");
        Runtime.getRuntime().addShutdownHook(hook);
        try {
            phases(procs);
        } finally {
            killAll();
            try {
                Runtime.getRuntime().removeShutdownHook(hook);
            } catch (IllegalStateException e) {
                // shutting down
            }
            // merge what finished even when a phase threw; do not hide that exception
            try {
                collect();
            } catch (RuntimeException e) {
                log.error("Concurrent run: collecting results failed: " + e, e);
                if (invalid == null) invalid = "collecting results failed: " + e;
            }
        }
        if (invalid != null) log.error("Concurrent run INVALID: " + invalid);
    }

    void phases(File procs) throws Exception {
        if (!pingWithRetry()) {
            invalid = "engine not reachable before the first phase: " + lastError;
            return;
        }
        if (isParallelQueryMode) parallelQueryWarning();
        String started = startTime();
        if (started == null) log.warn("Concurrent run: cannot read pg_postmaster_start_time(); an engine restart is not detected");
        Thread health = new Thread(this::healthLoop, "concurrent-health");
        health.setDaemon(true);
        health.start();
        try {
            for (String ph : ConcurrentPlan.PHASES) {
                if (plan.phases.get(ph).isEmpty()) continue;
                log.info("Concurrent run: phase " + ph + ": " + plan.phases.get(ph).size() + " units, " + plan.phaseFiles(ph) + " files");
                long t0 = System.currentTimeMillis();
                phase = ph;
                List<Child> cs = runPhase(ph, procs);
                phase = null;
                log.info(String.format("Concurrent run: phase %s done in %.1fs", ph, (System.currentTimeMillis() - t0) / 1000.0));
                if (invalid == null) invalid = afterPhase(ph, cs, started);   // else it timed out
                if (invalid != null) return;
            }
        } finally {
            health.interrupt();
        }
    }

    /* Why the run is invalid after a phase, or null. */
    String afterPhase(String ph, List<Child> cs, String started) throws InterruptedException {
        // the engine must still be up after the phase: its results are only valid then
        if (down || !pingWithRetry()) {
            down = true;
            return "engine down in phase " + ph + ": " + lastError;
        }
        String now = started == null ? null : startTime();
        if (now != null && !now.equals(started))
            return "engine restarted in phase " + ph + " (pg_postmaster_start_time " + started + " -> " + now + ")";
        for (Child c : cs) {
            if (c.rc != 0 && c.rc != 1) return "runner JVM " + c.name + " died (exit code " + c.rc + ")";
        }
        if (ph.equals("queue")) {
            File stop = new File(dir, "Q.stop");
            // as a serial run stops at a server crash
            if (stop.isFile()) return "queue stopped after a lost server connection: " + String.join(" | ", lines(stop));
            String bad = claimCheck();
            if (bad != null) return "queue claim check failed: " + bad;
        }
        return null;
    }

    void killAll() {
        synchronized (live) {
            for (Child c : live) {
                c.process.descendants().forEach(ProcessHandle::destroyForcibly);
                c.process.destroyForcibly();
            }
        }
    }

    List<Child> runPhase(String ph, File procs) throws Exception {
        boolean queue = ph.equals("queue");
        int n = queue ? Math.min(concurrentWorkers, plan.phases.get("queue").size()) : 1;
        List<Child> cs = new ArrayList<>();
        for (int w = 0; w < n; w++) {
            String name = String.format("%s-w%02d", ph, w);
            cs.add(new Child(name, new File(dir, name)));
        }
        for (Child c : cs) {
            start(c, new File(dir, "phase_" + ph), queue, procs);
            children.add(c);
            live.add(c);
        }
        long deadline = concurrentPhaseTimeout > 0 ? System.currentTimeMillis() + concurrentPhaseTimeout * 60_000L : Long.MAX_VALUE;
        for (Child c : cs) {
            long left = deadline - System.currentTimeMillis();
            if (!c.process.waitFor(Math.max(left, 0), TimeUnit.MILLISECONDS) && invalid == null) timedOut(ph);
            c.process.waitFor();   // a killed process still has to be reaped
            c.rc = c.process.exitValue();
            c.copier.join(30_000);
            live.remove(c);
            if (c.rc != 0) log.info("Concurrent run: " + c.name + " exit code " + c.rc + ", console result blocks in " + new File(c.dir, CHILD_CONSOLE_SUMMARY));
        }
        return cs;
    }

    /* A phase ran past concurrentPhaseTimeout: thread dumps of its running JVMs, then stop them. */
    void timedOut(String ph) throws InterruptedException {
        List<Child> running = new ArrayList<>();
        synchronized (live) {
            for (Child c : live) if (c.process.isAlive()) running.add(c);
        }
        String holder = concurrentDdlLock && ph.equals("queue")
                ? "; DDL lock held by " + DdlLock.holderOf(new File(dir, "ddl.lock").getPath()) : "";
        invalid = "phase " + ph + " timed out after " + concurrentPhaseTimeout + " min; still running: "
                + running.stream().map(c -> c.name).collect(Collectors.joining(" ")) + holder;
        log.error("Concurrent run: " + invalid + "; thread dumps in <child dir>/threads.txt");
        String jcmd = Paths.get(System.getProperty("java.home"), "bin", "jcmd").toString();
        List<Process> dumps = new ArrayList<>();
        for (Child c : running) {
            try {
                dumps.add(new ProcessBuilder(jcmd, Long.toString(c.process.pid()), "Thread.print")
                        .redirectErrorStream(true).redirectOutput(new File(c.dir, "threads.txt")).start());
            } catch (IOException e) {
                log.warn("Concurrent run: no thread dump of " + c.name + ": " + e);
            }
        }
        for (Process d : dumps) {
            if (!d.waitFor(30, TimeUnit.SECONDS)) d.destroyForcibly();
        }
        killAll();
    }

    void start(Child c, File sched, boolean queue, File procs) throws IOException {
        c.dir.mkdirs();
        List<String> cmd = new ArrayList<>();
        cmd.add(Paths.get(System.getProperty("java.home"), "bin", "java").toString());
        // this JVM's options (heap, timezone, encoding, TLS, agents), but not a debugger port
        // nor a CONCURRENT_* setting (the settings for the child are given as environment variables)
        for (String a : ManagementFactory.getRuntimeMXBean().getInputArguments()) {
            if (a.startsWith("-agentlib:jdwp") || a.startsWith("-Xrunjdwp") || a.equals("-Xdebug")
                    || a.startsWith("-DCONCURRENT_") || a.startsWith("-Djava.class.path="))
                continue;
            cmd.add(a);
        }
        // the last -D of a name wins
        cmd.add("-Dbabel-config-file=" + configFilePath);
        cmd.add("-Dlog4j2.statusLogger.level=OFF");
        if (System.getProperty("java.io.tmpdir") != null) cmd.add("-Djava.io.tmpdir=" + System.getProperty("java.io.tmpdir"));
        // surefire sets java.class.path to the test class path
        cmd.add("-cp");
        cmd.add(System.getProperty("java.class.path"));
        cmd.addAll(Arrays.asList("org.junit.platform.console.ConsoleLauncher", "--details=none", "--disable-banner",
                "--disable-ansi-colors", "--reports-dir=" + new File(c.dir, "reports"), "--select-class", "com.sqlsamples.TestQueryFile"));
        ProcessBuilder pb = new ProcessBuilder(cmd);
        Map<String, String> env = pb.environment();
        for (String k : properties.stringPropertyNames()) env.put(k, properties.getProperty(k));
        env.put("runConcurrently", "false");
        env.put("CONCURRENT_RUN_DIR", c.dir.getAbsolutePath() + "/");
        env.put("CONCURRENT_RUN_PARENT", Long.toString(ProcessHandle.current().pid()));
        for (String k : new String[] {"CONCURRENT_QUEUE", "CONCURRENT_DDL_LOCK", "CONCURRENT_DDL_LOCK_PROCS"}) env.remove(k);
        if (queue) {
            // a queue runner takes its units from Q, not from a schedule
            env.put("CONCURRENT_QUEUE", new File(dir, "Q").getAbsolutePath());
            if (concurrentDdlLock) {
                env.put("CONCURRENT_DDL_LOCK", new File(dir, "ddl.lock").getAbsolutePath());
                if (procs != null) env.put("CONCURRENT_DDL_LOCK_PROCS", procs.getAbsolutePath());
            }
        } else {
            env.put("scheduleFile", sched.getAbsolutePath());
        }
        pb.redirectErrorStream(true);
        // opened before the child starts: a failure here fails the launch
        PrintWriter summary = new PrintWriter(Files.newBufferedWriter(new File(c.dir, CHILD_CONSOLE_SUMMARY).toPath(), StandardCharsets.UTF_8));
        c.process = pb.start();
        // the child's console lines, unchanged, with its id in front; its result blocks go to its own file
        c.copier = new Thread(() -> {
            String prefix = "[" + c.name + "] ";
            ChildConsole cc = new ChildConsole(l -> System.out.println(prefix + l), summary::println);
            try (BufferedReader r = new BufferedReader(new InputStreamReader(c.process.getInputStream(), StandardCharsets.UTF_8));
                 PrintWriter w = summary) {
                String l;
                while ((l = r.readLine()) != null) cc.feed(l);
                cc.end();
                if (w.checkError()) System.out.println(prefix + "Concurrent run: " + CHILD_CONSOLE_SUMMARY + " write failed, its lines are lost");
            } catch (IOException e) {
                System.out.println(prefix + "Concurrent run: console copy stopped: " + e);
            }
        }, "concurrent-out-" + c.name);
        c.copier.setDaemon(true);
        c.copier.start();
    }

    // ---- engine health -----------------------------------------------------

    static Connection open(String url) throws SQLException {
        DriverManager.setLoginTimeout(10);
        return DriverManager.getConnection(url);
    }

    /* false = engine down: a connection-class failure or no answer in 30 s; other errors are logged only */
    boolean ping() {
        Throwable[] err = {null};
        Thread t = new Thread(() -> {
            try (Connection c = open(connectionString); Statement s = c.createStatement()) {
                s.setQueryTimeout(10);
                s.execute("select 1");
            } catch (Throwable x) {
                err[0] = x;
            }
        }, "concurrent-ping");
        t.setDaemon(true);
        t.start();
        try {
            t.join(30_000);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        if (t.isAlive()) {
            lastError = "no answer to select 1 in 30 s";
        } else if (err[0] == null) {
            failsInRow.set(0);
            return true;
        } else if (!connectionFailure(err[0])) {
            // e.g. too many connections or a changed login: the engine answers
            log.warn("Concurrent run: engine check error, not counted as down: " + err[0]);
            failsInRow.set(0);
            return true;
        } else {
            lastError = err[0].toString();
        }
        failsInRow.incrementAndGet();
        return false;
    }

    static boolean connectionFailure(Throwable t) {
        for (Throwable x = t; x != null; x = x.getCause()) {
            if (x instanceof SQLException) {
                String st = ((SQLException) x).getSQLState();
                if (st != null && (st.startsWith("08") || st.startsWith("57P0"))) return true;
            }
            if (x instanceof java.net.SocketException || x instanceof java.net.SocketTimeoutException
                    || x instanceof java.net.UnknownHostException) return true;
        }
        return false;
    }

    static String pgUrl() {
        return createPostgreSQLConnectionString(properties.getProperty("URL"),
                properties.getProperty("psql_port"), properties.getProperty("physicalDatabaseName"),
                properties.getProperty("user"), properties.getProperty("password"));
    }

    /* The first column of the first row of a query over the psql port. */
    static String pgScalar(String sql) throws SQLException {
        try (Connection c = open(pgUrl()); Statement s = c.createStatement()) {
            s.setQueryTimeout(10);
            try (ResultSet r = s.executeQuery(sql)) {
                return r.next() ? r.getString(1) : null;
            }
        }
    }

    /* pg_postmaster_start_time(), or null if it cannot be read */
    String startTime() {
        try {
            return pgScalar("select pg_postmaster_start_time()");
        } catch (SQLException e) {
            log.warn("Concurrent run: cannot read pg_postmaster_start_time(): " + e);
            return null;
        }
    }

    boolean pingWithRetry() throws InterruptedException {
        for (int i = 0; i < 3; i++) {
            if (ping()) return true;
            Thread.sleep(2000);
        }
        return false;
    }

    void healthLoop() {
        while (!down) {
            try {
                Thread.sleep(5000);
            } catch (InterruptedException e) {
                return;
            }
            if (live.isEmpty() || !"queue".equals(phase)) continue;
            if (!ping() && failsInRow.get() >= 3) {
                down = true;
                log.error("Concurrent run: engine down (3 failed checks: " + lastError + "), stopping the runner JVMs");
                killAll();
            }
        }
    }

    /* Parallel query mode: N runners share the engine's parallel workers, so plans may launch fewer workers than expected. */
    void parallelQueryWarning() {
        int n = Math.min(concurrentWorkers, plan.phases.get("queue").size());
        if (n == 0) return;
        try {
            int per = Integer.parseInt(pgScalar("show max_parallel_workers_per_gather").trim());
            int max = Integer.parseInt(pgScalar("show max_parallel_workers").trim());
            String msg = "Concurrent run: parallel query mode: " + n + " queue JVMs x max_parallel_workers_per_gather " + per + " = " + n * per;
            if (max < n * per)
                log.warn(msg + " > max_parallel_workers " + max + ": concurrent plans can launch fewer workers than the "
                        + "expected output assumes; tests whose output depends on it belong under non_concurrent in concurrent_schedule");
            else
                log.info(msg + " <= max_parallel_workers " + max);
        } catch (SQLException | NumberFormatException e) {
            log.warn("Concurrent run: parallel query mode: could not read the parallel worker settings: " + e);
        }
    }

    // ---- results -----------------------------------------------------------

    static List<String> lines(File f) {
        try {
            return f.isFile() ? Files.readAllLines(f.toPath()) : Collections.emptyList();
        } catch (IOException e) {
            return Collections.emptyList();
        }
    }

    /* Merge the children's results in plan order; a planned file without one fails. */
    void collect() {
        Map<String, Deque<Result>> got = new HashMap<>();
        for (Child c : children) {
            for (String l : lines(new File(c.dir, CHILD_RESULTS))) {
                String[] f = l.split("\t", -1);
                if (f.length != 4) continue;   // a line cut by a killed JVM
                try {
                    got.computeIfAbsent(f[0], k -> new ArrayDeque<>()).add(new Result(f[0], Boolean.parseBoolean(f[1]),
                            Long.parseLong(f[2]), Long.parseLong(f[3])));
                } catch (NumberFormatException e) {
                    // the same
                }
            }
        }
        for (String ph : ConcurrentPlan.PHASES) {
            for (List<String> u : plan.phases.get(ph)) {
                for (String f : u) {
                    Deque<Result> d = got.remove(f);
                    if (d == null) {
                        missing.add(f);
                        results.add(new Result(f, false, 0, defaultSLA));
                    } else {
                        results.addAll(d);
                    }
                }
            }
        }
        for (Deque<Result> d : new TreeMap<>(got).values()) results.addAll(d);   // names not in the plan
        if (!missing.isEmpty())
            log.error("Concurrent run: " + missing.size() + " planned file(s) have no result (runner JVM ended or phase skipped), "
                    + "counted as failed; see console_summary.log in the child directories of " + dir + ": "
                    + String.join(" ", missing.subList(0, Math.min(missing.size(), 50)))
                    + (missing.size() > 50 ? " ..." : ""));
    }

    /* Every queue line claimed and logged exactly once. null = OK. */
    String claimCheck() {
        List<List<String>> q = plan.phases.get("queue");
        Map<String, Integer> logged = new HashMap<>();
        File[] logs = dir.listFiles((d, n) -> n.startsWith("Q.log."));
        if (logs != null)
            for (File f : logs)
                for (String l : lines(f)) if (!l.isEmpty()) logged.merge(l.split("\t", -1)[0], 1, Integer::sum);
        List<String> bad = new ArrayList<>();
        for (List<String> u : q) {
            int k = logged.getOrDefault(u.get(0), 0);
            if (k != 1) bad.add(u.get(0) + " x" + k);
            logged.remove(u.get(0));
        }
        for (String u : logged.keySet()) bad.add(u + " (not in Q)");
        List<String> next = lines(new File(dir, "Q.next"));
        String nx = next.isEmpty() ? "" : next.get(0).trim();
        if (!nx.equals(Integer.toString(q.size()))) bad.add("Q.next '" + nx + "' != " + q.size());
        return bad.isEmpty() ? null : String.join(", ", bad.subList(0, Math.min(bad.size(), 20))) + (bad.size() > 20 ? " ..." : "");
    }

    /* The children's diff files, in phase order, for the merged diff. */
    List<File> diffs() {
        List<File> out = new ArrayList<>();
        for (Child c : children) {
            File d = new File(c.dir, CHILD_DIFF);
            if (d.isFile() && d.length() > 0) out.add(d);
        }
        return out;
    }

    /* What fails the run besides the per-file results: INVALID and files without a result.
     * A child JVM that exited with 1 (a test failed) is already one failed file; one that died is INVALID. */
    List<String> problems() {
        List<String> out = new ArrayList<>();
        if (invalid != null) out.add("INVALID: " + invalid);
        if (!missing.isEmpty()) out.add(missing.size() + " planned file(s) have no result");
        return out;
    }
}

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
import java.util.function.Consumer;
import java.util.regex.Matcher;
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
 * With concurrentPoison (default) poison() creates objects with the prefix concurrent_poison_
 * before the queue phase and unpoison() drops them after it, before the serial phase.
 * Every phase runs in a child JVM, the static ones too: the runner keeps its run
 * state in static fields, so a child keeps that away from the merged results here,
 * for about one JVM start per phase.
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
 * check's statement). When the engine has not answered for crashRecoveryTimeout
 * seconds the children are killed, later phases are skipped and the run is marked
 * invalid. A shorter outage is a server crash: each child fails the file it was
 * running and goes on once the server is back (HandleException), and the run fails.
 * pg_postmaster_start_time() is read before the first phase and after each one: a
 * restart of the postmaster (not a crash reset) marks the run invalid.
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

    // files in a child's run directory: its summary, diff, console result blocks,
    // a line "file, pass, exec ms, SLA ms" per file it ran, and a line "epoch, file, time, reason"
    // per server crash it met (see HandleException)
    static final String CHILD_SUMMARY = "runner_summary", CHILD_DIFF = "runner.diff",
            CHILD_CONSOLE_SUMMARY = "console_summary.log", CHILD_RESULTS = "runner_results.tsv",
            CHILD_CRASHES = "runner_crashes.tsv";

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
    final List<HandleException.CrashEvent> lateCrashes = new ArrayList<>();   // crashes that no runner met
    final List<HandleException.CrashEvent> crashes = new ArrayList<>();   // the server crashes the children met, see HandleException
    String epoch;   // the server's epoch (HandleException) at the start and after each phase, null when it cannot be read
    final List<Child> children = new ArrayList<>();
    String invalid = null;
    volatile List<String> poisonLeftover = Collections.emptyList();   // what unpoison() could not remove
    volatile int poisonFailed = 0;   // how many statements of poison() failed
    ConcurrentPlan plan;
    final File dir;
    final Logger log;
    final List<Child> live = Collections.synchronizedList(new ArrayList<>());
    volatile boolean down = false;
    volatile long failingSince = 0L;   // epoch ms of the first failed check of the current run of failures, 0 = none
    volatile String lastError = null;
    volatile String phase = null;
    boolean poisoned = false;
    Connection poisonSession;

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
        HandleException.crashCheckConfig();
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
        Thread hook = new Thread(() -> {
            killAll();
            unpoison(HOOK_UNPOISON_MS);
        }, "concurrent-kill");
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
        epoch = epoch();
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
                boolean q = ph.equals("queue");
                if (q && concurrentPoison) poison();
                List<Child> cs = runPhase(ph, procs);
                phase = null;
                if (invalid == null) invalid = afterPhase(ph, cs, started);   // else it timed out
                if (q) unpoison();   // after afterPhase: it sets `down`, which skips the drop; before the next phase
                log.info(String.format("Concurrent run: phase %s done in %.1fs", ph, (System.currentTimeMillis() - t0) / 1000.0));
                if (invalid != null) return;
            }
        } finally {
            health.interrupt();
            unpoison();   // after an abort in the queue phase; does nothing when not poisoned
        }
    }

    /* Why the run is invalid after a phase, or null. */
    String afterPhase(String ph, List<Child> cs, String started) throws InterruptedException {
        // the runners gave up on the server (they waited as long as the parent would): no second wait
        File stop = new File(dir, "Q.stop");
        if (ph.equals("queue") && stop.isFile())
            return "queue stopped after a lost server connection: " + String.join(" | ", lines(stop));
        // the engine must still be up after the phase: its results are only valid then
        if (down || !waitForEngine()) {
            down = true;
            return "engine down in phase " + ph + ": " + lastError;
        }
        String now = started == null ? null : startTime();
        if (now != null && !now.equals(started))
            return "engine restarted in phase " + ph + " (pg_postmaster_start_time " + started + " -> " + now + ")";
        // a crash no runner met, for example between two phases, still fails the run
        String e = epoch();
        Set<String> met = crashEpochs();
        if (e != null && epoch != null && !e.equals(epoch) && !met.contains(e) && !met.contains("")) {
            lateCrashes.add(new HandleException.CrashEvent(e, null, System.currentTimeMillis(), "server crash in phase " + ph + " that no runner met (the server's epoch changed)"));
            log.error("Concurrent run: the server crashed in phase " + ph + " and no runner met it");
        }
        if (e != null) epoch = e;
        for (Child c : cs) {
            if (c.rc != 0 && c.rc != 1) return "runner JVM " + c.name + " died (exit code " + c.rc + ")";
        }
        if (ph.equals("queue")) {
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
            failingSince = 0L;
            return true;
        } else if (!connectionFailure(err[0])) {
            // e.g. too many connections or a changed login: the engine answers
            log.warn("Concurrent run: engine check error, not counted as down: " + err[0]);
            failingSince = 0L;
            return true;
        } else {
            lastError = err[0].toString();
        }
        if (failingSince == 0L) failingSince = System.currentTimeMillis();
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

    /* The server's epoch (see HandleException), or null if it cannot be read. */
    String epoch() {
        try {
            return pgScalar("select backend_start::text from pg_stat_activity where backend_type = 'checkpointer'");
        } catch (SQLException ex) {
            return null;
        }
    }

    /* The epochs of the crashes the children met so far. */
    Set<String> crashEpochs() {
        Set<String> out = new HashSet<>();
        for (Child c : children)
            for (String l : lines(new File(c.dir, CHILD_CRASHES))) {
                HandleException.CrashEvent ev = HandleException.crashParse(l);
                if (ev != null) out.add(ev.epoch);
            }
        return out;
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

    /*
     * The engine answers, or comes back within the time the runners wait (HandleException.crashWaitForServer, counted
     * from the first failed check), so that the parent does not start a second wait.
     */
    boolean waitForEngine() throws InterruptedException {
        if (ping()) return true;
        HandleException.CrashRecovery r = HandleException.crashWaitForServer(failingSince);
        if (r.interrupted) throw new InterruptedException();
        if (!r.up) {
            lastError = r.why + "; last error: " + r.lastError;
            return false;
        }
        failingSince = 0L;
        return true;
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
            // a crash is no reason to stop: the runners wait for the server to recover (HandleException)
            if (!ping() && System.currentTimeMillis() - failingSince >= crashRecoveryTimeout * 1000L) {
                down = true;
                log.error("Concurrent run: engine down (no answer for " + crashRecoveryTimeout + " s: " + lastError + "), stopping the runner JVMs");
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

    // ---- poison ------------------------------------------------------------
    //
    // Before the queue phase poison() creates objects that a test sees only when it lists server-wide or
    // database-wide state without filtering to its own names (logins, databases, users, roles, schemas, objects,
    // sessions): such a test fails on every concurrent run instead of flaking. unpoison() drops them after the
    // queue phase, so the serial and last phases see a clean server. Both run between phases, when no runner JVM
    // is running, so the principal and database DDL needs no DdlLock. Every name has the prefix concurrent_poison_,
    // which no test uses. Not poisoned: server-wide settings (sp_configure, GUCs), which change the output of
    // correct tests, and what Babelfish lacks (ALTER DATABASE SET options, CREATE SYNONYM, a non-default database
    // collation). The only settings that differ are those of the poison logins (disabled, default database).
    // In isSingleDbMode there is no poison database (it would take the one user database that tests may create) and
    // no DEFAULT_DATABASE option; the objects are made in master only. shortcut: that mode was not run concurrently;
    // a failed statement is logged as a warning and the poison is then incomplete.

    // T-SQL, run in master
    static final String[] POISON_SERVER = {
        "CREATE LOGIN concurrent_poison_login1 WITH PASSWORD = 'Cp0ison_pw_1'",
        "CREATE DATABASE concurrent_poison_db",
        "CREATE LOGIN concurrent_poison_login2 WITH PASSWORD = 'Cp0ison_pw_2', DEFAULT_DATABASE = concurrent_poison_db",
        "ALTER LOGIN concurrent_poison_login2 DISABLE",
        "ALTER SERVER ROLE dbcreator ADD MEMBER concurrent_poison_login1",
        "ALTER SERVER ROLE securityadmin ADD MEMBER concurrent_poison_login2",
    };
    // T-SQL, run in master and in concurrent_poison_db
    static final String[] POISON_DB = {
        "CREATE USER concurrent_poison_user1 FOR LOGIN concurrent_poison_login1",
        "CREATE USER concurrent_poison_user2 FOR LOGIN concurrent_poison_login2",
        "CREATE ROLE concurrent_poison_role",
        "ALTER ROLE concurrent_poison_role ADD MEMBER concurrent_poison_user1",
        "CREATE SCHEMA concurrent_poison_schema",
    };
    // T-SQL, run in master and in concurrent_poison_db, once for dbo and once for concurrent_poison_schema ({S})
    static final String[] POISON_OBJECTS = {
        "CREATE TABLE {S}.concurrent_poison_t (concurrent_poison_c1 int PRIMARY KEY, concurrent_poison_c2 varchar(20), "
            + "concurrent_poison_c3 datetime2 DEFAULT getdate(), concurrent_poison_c4 decimal(10,2) CHECK (concurrent_poison_c4 > 0))",
        "CREATE VIEW {S}.concurrent_poison_v AS SELECT concurrent_poison_c1, concurrent_poison_c2 FROM {S}.concurrent_poison_t",
        "CREATE PROCEDURE {S}.concurrent_poison_p @a int AS SELECT @a",
        "CREATE FUNCTION {S}.concurrent_poison_f (@a int) RETURNS int AS BEGIN RETURN @a END",
        "CREATE TYPE {S}.concurrent_poison_ty FROM varchar(10)",
        "CREATE TYPE {S}.concurrent_poison_tt AS TABLE (concurrent_poison_c1 int)",
        "CREATE SEQUENCE {S}.concurrent_poison_s START WITH 1",
        "CREATE TRIGGER {S}.concurrent_poison_trg ON {S}.concurrent_poison_t AFTER INSERT AS SET NOCOUNT ON",
        "EXEC sp_addextendedproperty @name = N'concurrent_poison_prop', @value = N'x', @level0type = N'Schema', "
            + "@level0name = N'{S}', @level1type = N'Table', @level1name = N'concurrent_poison_t'",
    };
    // PostgreSQL side, over the psql port
    static final String[] POISON_PG = {
        "CREATE ROLE concurrent_poison_pg_role",
        "CREATE SCHEMA concurrent_poison_pg_schema",
    };

    // the counterparts, in the order they run; a statement for something that is not there fails and is ignored
    static final String[] CLEAN_OBJECTS = {
        "DROP TRIGGER IF EXISTS {S}.concurrent_poison_trg",
        "DROP VIEW IF EXISTS {S}.concurrent_poison_v",
        "DROP PROCEDURE IF EXISTS {S}.concurrent_poison_p",
        "DROP FUNCTION IF EXISTS {S}.concurrent_poison_f",
        "DROP TABLE IF EXISTS {S}.concurrent_poison_t",
        "DROP TYPE IF EXISTS {S}.concurrent_poison_ty",
        "DROP TYPE IF EXISTS {S}.concurrent_poison_tt",
        "DROP SEQUENCE IF EXISTS {S}.concurrent_poison_s",
    };
    static final String[] CLEAN_DB = {
        "ALTER ROLE concurrent_poison_role DROP MEMBER concurrent_poison_user1",
        "DROP ROLE IF EXISTS concurrent_poison_role",
        "DROP SCHEMA IF EXISTS concurrent_poison_schema",
        "DROP USER IF EXISTS concurrent_poison_user1",
        "DROP USER IF EXISTS concurrent_poison_user2",
    };
    // in master, after the objects of master: the database goes with everything in it
    static final String[] CLEAN_SERVER = {
        "DROP DATABASE IF EXISTS concurrent_poison_db",
        "ALTER SERVER ROLE dbcreator DROP MEMBER concurrent_poison_login1",
        "ALTER SERVER ROLE securityadmin DROP MEMBER concurrent_poison_login2",
        "DROP LOGIN concurrent_poison_login1",
        "DROP LOGIN concurrent_poison_login2",
    };
    static final String[] CLEAN_PG = {
        "DROP SCHEMA IF EXISTS concurrent_poison_pg_schema",
        "DROP ROLE IF EXISTS concurrent_poison_pg_role",
    };

    // what unpoison() checks, as {catalog, column} pairs; none may have a name with the prefix
    static final String[][] LEFT_TSQL = {{"sys.databases", "name"}, {"sys.server_principals", "name"},
        {"sys.dm_exec_sessions", "login_name"}, {"sys.database_principals", "name"}, {"sys.schemas", "name"},
        {"sys.all_objects", "name"}, {"sys.extended_properties", "name"}};
    static final String[][] LEFT_PG = {{"pg_roles", "rolname"}, {"pg_namespace", "nspname"}, {"pg_class", "relname"},
        {"pg_proc", "proname"}, {"pg_type", "typname"}, {"pg_stat_activity", "usename"}};

    static final String POISON_PREFIX = "concurrent_poison_";
    static final String POISON_DATABASE = POISON_PREFIX + "db";
    static final String POISON_CHECK = "concurrent poison objects";   // the failed entry when unpoison() leaves objects
    static final String POISON_INCOMPLETE = "concurrent poison incomplete";   // the failed entry when poison() has failed statements
    static final long POISON_LOGIN_WAIT_MS = 10_000;   // how long poisonDrop() waits for a closed session's backend, and retries DROP LOGIN
    static final long POISON_POLL_MS = 250;
    static final String LOGIN_IN_USE = "currently logged in";   // the error of DROP LOGIN while a backend of the login is left
    static final long HOOK_UNPOISON_MS = 60_000;   // the time bound of unpoison() in the shutdown hook

    /*
     * The failure message for a test file in the queue phase whose output shows poison objects (a name with
     * POISON_PREFIX, any case), or null when it shows none. The runner fails the file even when its diff is empty.
     */
    static String poisonFailure(String file, File outputFile) throws IOException {
        return poisonFailure(file, new String(Files.readAllBytes(outputFile.toPath()), StandardCharsets.ISO_8859_1));   // reads every byte
    }

    static String poisonFailure(String file, String output) {
        Matcher m = Pattern.compile(Pattern.quote(POISON_PREFIX) + "\\w*", Pattern.CASE_INSENSITIVE).matcher(output);
        Set<String> names = new LinkedHashSet<>();
        while (m.find()) names.add(m.group().toLowerCase());
        if (names.isEmpty()) return null;
        List<String> shown = new ArrayList<>(names).subList(0, Math.min(names.size(), 5));
        return file + ": output shows poison objects (" + String.join(", ", shown) + (names.size() > 5 ? ", ..." : "")
                + "): the test reads server-wide or database-wide state; filter to its own names or list it as non_concurrent in concurrent_schedule";
    }

    static String tsqlUrl(String db, String user, String password) {
        return createSQLServerConnectionString(properties.getProperty("URL"), properties.getProperty("tsql_port"), db, user, password);
    }

    static String tsqlUrl(String db) {
        return tsqlUrl(db, properties.getProperty("user"), properties.getProperty("password"));
    }

    /* POISON_SERVER; without the poison database and the login option that names it in isSingleDbMode. */
    static List<String> serverCreate(boolean singleDb) {
        List<String> out = new ArrayList<>();
        for (String st : POISON_SERVER) {
            if (singleDb) {
                if (st.equals("CREATE DATABASE " + POISON_DATABASE)) continue;
                st = st.replace(", DEFAULT_DATABASE = " + POISON_DATABASE, "");
            }
            out.add(st);
        }
        return out;
    }

    /* The databases the poison objects go in. */
    static String[] poisonDatabases() {
        return isSingleDbMode ? new String[] {"master"} : new String[] {"master", POISON_DATABASE};
    }

    /* The statements once for dbo and once for concurrent_poison_schema. */
    static List<String> perSchema(String[] templates) {
        List<String> out = new ArrayList<>();
        for (String s : new String[] {"dbo", "concurrent_poison_schema"})
            for (String t : templates) out.add(t.replace("{S}", s));
        return out;
    }

    static List<String> dbCreate() {
        List<String> out = new ArrayList<>(Arrays.asList(POISON_DB));
        out.addAll(perSchema(POISON_OBJECTS));
        return out;
    }

    static List<String> dbClean() {
        List<String> out = perSchema(CLEAN_OBJECTS);
        out.addAll(Arrays.asList(CLEAN_DB));
        return out;
    }

    /* Runs the statements one after the other on one connection; returns "statement: error" for each that failed, throws nothing. */
    static List<String> exec(String url, List<String> statements) {
        return exec(url, statements, Long.MAX_VALUE);
    }

    /* As above; no statement starts after deadline (epoch ms), and one that is running gets at most the time left. */
    static List<String> exec(String url, List<String> statements, long deadline) {
        List<String> failed = new ArrayList<>();
        if (System.currentTimeMillis() >= deadline) {
            failed.add("time bound reached: " + statements.size() + " statement(s) not run");
            return failed;
        }
        try (Connection c = open(url); Statement s = c.createStatement()) {
            for (int i = 0; i < statements.size(); i++) {
                long left = deadline - System.currentTimeMillis();
                if (left <= 0) {
                    failed.add("time bound reached: " + (statements.size() - i) + " statement(s) not run");
                    break;
                }
                try {
                    s.setQueryTimeout((int) Math.max(1, Math.min(60, left / 1000)));
                    s.execute(statements.get(i));
                } catch (SQLException e) {
                    failed.add(statements.get(i) + ": " + e.getMessage());
                }
            }
        } catch (SQLException e) {
            failed.add("connect: " + e.getMessage());
        }
        return failed;
    }

    /* What is left of the poison: "<n> x <catalog>" per catalog with a name that has the prefix, or why a catalog cannot be read. */
    static List<String> poisonLeft() {
        List<String> out = new ArrayList<>();
        for (int pg = 0; pg < 2; pg++) {
            String[][] cats = pg == 0 ? LEFT_TSQL : LEFT_PG;
            try (Connection c = open(pg == 0 ? tsqlUrl("master") : pgUrl()); Statement s = c.createStatement()) {
                s.setQueryTimeout(30);
                for (String[] cat : cats) {
                    String like = pg == 0 ? "like 'concurrent[_]poison[_]%'" : "like '%concurrent!_poison!_%' escape '!'";
                    try (ResultSet r = s.executeQuery("select count(*) from " + cat[0] + " where " + cat[1] + " " + like)) {
                        if (r.next() && r.getInt(1) > 0) out.add(r.getInt(1) + " x " + cat[0]);
                    } catch (SQLException e) {
                        out.add("cannot read " + cat[0] + ": " + e.getMessage());
                    }
                }
            } catch (SQLException e) {
                out.add("cannot connect: " + e.getMessage());
            }
        }
        return out;
    }

    /* Drops what poison() makes, ignoring what is not there; the errors are returned. */
    List<String> poisonDrop(long deadline) {
        try {
            if (poisonSession != null) poisonSession.close();   // before its login goes
        } catch (SQLException e) {
            // closed anyway
        }
        poisonSession = null;
        long until = Math.min(deadline, System.currentTimeMillis() + POISON_LOGIN_WAIT_MS);
        waitForLoginBackends(until);
        List<String> failed = exec(tsqlUrl("master"), dbClean(), deadline);
        List<String> server = exec(tsqlUrl("master"), Arrays.asList(CLEAN_SERVER), deadline);
        // a backend that is still ending makes DROP LOGIN fail; repeat only those drops, within the same bound
        for (int i = 0; i < POISON_LOGIN_WAIT_MS / POISON_POLL_MS && System.currentTimeMillis() < until; i++) {
            List<String> again = new ArrayList<>();
            for (String f : server)
                if (f.startsWith("DROP LOGIN ") && f.contains(LOGIN_IN_USE)) again.add(f.substring(0, f.indexOf(':')));
            if (again.isEmpty()) break;
            server.removeIf(f -> again.stream().anyMatch(a -> f.startsWith(a + ":")));
            if (!sleep(POISON_POLL_MS)) {
                server.addAll(again);   // interrupted: not retried
                break;
            }
            log.info("Concurrent run: unpoison: retrying " + again);
            server.addAll(exec(tsqlUrl("master"), again, deadline));
        }
        failed.addAll(server);
        failed.addAll(exec(pgUrl(), Arrays.asList(CLEAN_PG), deadline));
        return failed;
    }

    /* Sleeps; false when interrupted (the flag stays set). */
    static boolean sleep(long ms) {
        try {
            Thread.sleep(ms);
            return true;
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return false;
        }
    }

    /*
     * Waits until no backend of a poison login is left, or until the time `until` (epoch ms): DROP LOGIN fails while the
     * backend of a closed session is still ending. Does not throw; when the backends cannot be counted, it returns at once
     * and the drop is retried instead.
     */
    void waitForLoginBackends(long until) {
        long t0 = System.currentTimeMillis();
        int n = -1;
        try (Connection c = open(pgUrl()); Statement s = c.createStatement()) {
            s.setQueryTimeout(30);
            do {
                try (ResultSet r = s.executeQuery("select count(*) from pg_stat_activity where usename like '"
                        + POISON_PREFIX.replace("_", "!_") + "login%' escape '!'")) {
                    n = r.next() ? r.getInt(1) : -1;
                }
            } while (n > 0 && System.currentTimeMillis() < until && sleep(POISON_POLL_MS));
        } catch (SQLException e) {
            log.warn("Concurrent run: unpoison: cannot count the backends of the poison logins: " + e.getMessage());
            return;
        }
        log.info("Concurrent run: unpoison: waited " + (System.currentTimeMillis() - t0) + " ms for the backends of the poison logins; "
                + (n == 0 ? "none left" : n + " left"));
    }

    /* Creates the poison objects (listed above) and opens a session of a poison login that holds a temp table. */
    void poison() {
        long t0 = System.currentTimeMillis();
        List<String> old = poisonLeft();
        if (!old.isEmpty()) {
            log.warn("Concurrent run: poison: objects of an earlier run are left, dropping them: " + old);
            poisonDrop(Long.MAX_VALUE);
        }
        poisoned = true;
        List<String> failed = exec(tsqlUrl("master"), serverCreate(isSingleDbMode));
        for (String db : poisonDatabases()) failed.addAll(exec(tsqlUrl(db), dbCreate()));
        failed.addAll(exec(pgUrl(), Arrays.asList(POISON_PG)));
        try {
            poisonSession = open(tsqlUrl("master", "concurrent_poison_login1", "Cp0ison_pw_1"));
            try (Statement s = poisonSession.createStatement()) {
                s.execute("CREATE TABLE #concurrent_poison_t (concurrent_poison_c1 int)");
            }
        } catch (SQLException e) {
            failed.add("session of concurrent_poison_login1: " + e.getMessage());
        }
        int n = serverCreate(isSingleDbMode).size() + poisonDatabases().length * dbCreate().size() + POISON_PG.length + 2;
        log.info("Concurrent run: poison: " + (n - failed.size()) + " of " + n + " statements done in "
                + (System.currentTimeMillis() - t0) + " ms (2 logins, " + poisonDatabases().length + " database(s) with objects, "
                + "a PostgreSQL role and schema, 1 open session)");
        if (!failed.isEmpty()) {
            poisonFailed = failed.size();
            log.warn("Concurrent run: poison: " + failed.size() + " statement(s) failed, so the poison is incomplete and counted as "
                    + "a failed test (" + POISON_INCOMPLETE + "): " + failed);
        }
    }

    /*
     * Drops the poison and checks that none is left: a leftover would change the serial phase, so it counts as
     * a failed test (POISON_CHECK, see collect()) and does not replace any other reason the run fails.
     * Safe after a poison() that stopped halfway, and does nothing when there is no poison.
     * synchronized: the shutdown hook calls it too (best effort when the run is stopped).
     */
    void unpoison() {
        unpoison(Long.MAX_VALUE);
    }

    /* As above; no statement starts more than budgetMs after the call, so the shutdown hook cannot hang on a slow engine. */
    synchronized void unpoison(long budgetMs) {
        if (!poisoned) return;
        poisoned = false;
        if (down) {
            log.warn("Concurrent run: unpoison: the engine is down, the poison objects are not dropped");
            return;
        }
        long t0 = System.currentTimeMillis();
        long deadline = budgetMs == Long.MAX_VALUE ? Long.MAX_VALUE : t0 + budgetMs;
        List<String> failed = poisonDrop(deadline);
        if (System.currentTimeMillis() >= deadline) {
            log.warn("Concurrent run: unpoison: the time bound of " + budgetMs + " ms is reached, what is left is not checked: " + failed);
            return;
        }
        List<String> left = poisonLeft();
        // a closed session's backend ends a moment later
        for (int i = 0; i < 10 && System.currentTimeMillis() < deadline && !left.isEmpty()
                && left.stream().noneMatch(x -> x.startsWith("cannot")); i++) {
            try {
                Thread.sleep(500);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                break;
            }
            left = poisonLeft();
        }
        // the engine cannot be reached: afterPhase reports that, not a leftover
        boolean unreachable = left.removeIf(x -> x.startsWith("cannot connect"));
        if (unreachable) log.warn("Concurrent run: unpoison: the engine cannot be reached, so what is left is not known");
        log.info("Concurrent run: unpoison: " + (left.isEmpty() ? "nothing left" : "LEFT: " + left) + " after " + (System.currentTimeMillis() - t0)
                + " ms; " + failed.size() + " statement(s) failed (ignored)");
        if (!left.isEmpty()) {
            log.warn("Concurrent run: unpoison: failed statements: " + failed);
            poisonLeftover = left;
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
        crashes.addAll(lateCrashes);
        Map<String, Deque<Result>> got = new HashMap<>();
        for (Child c : children) {
            for (String l : lines(new File(c.dir, CHILD_CRASHES))) {
                HandleException.CrashEvent ev = HandleException.crashParse(l);
                if (ev != null) crashes.add(ev);
            }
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
        if (!poisonLeftover.isEmpty()) {
            log.error("Concurrent run: poison objects left after the queue phase, counted as a failed test (" + POISON_CHECK + "): "
                    + poisonLeftover);
            results.add(new Result(POISON_CHECK, false, 0, defaultSLA));
        }
        if (poisonFailed > 0) {
            String name = POISON_INCOMPLETE + " (" + poisonFailed + " statement(s) failed)";
            log.error("Concurrent run: " + name + ", counted as a failed test: the poison is not complete, see the warning of poison()");
            results.add(new Result(name, false, 0, defaultSLA));
        }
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
        // the files that ran into the crash fail by themselves; this also covers a crash with no file running
        if (!crashes.isEmpty()) out.add(HandleException.crashGroups(crashes).size() + " server crash(es), see SERVER CRASHES in the summary");
        return out;
    }
}

package com.sqlsamples;

import org.apache.logging.log4j.Logger;
import org.postgresql.core.BaseConnection;
import org.postgresql.core.TransactionState;

import java.io.File;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.nio.file.StandardOpenOption;
import java.sql.Connection;
import java.sql.SQLException;
import java.time.Instant;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.stream.Collectors;
import java.util.stream.Stream;

/*
 * Serialises principal/database DDL across runner JVMs that share one engine.
 * Concurrent CREATE/ALTER/DROP DATABASE, LOGIN, USER or ROLE from different
 * sessions fail with "tuple concurrently updated" even with distinct names,
 * because Babelfish updates shared catalog rows for each. Every such batch
 * runs under an exclusive lock on a sentinel file; the holder writes its pid
 * and test file into it, for the "still waiting" warnings.
 *
 * Off unless CONCURRENT_DDL_LOCK (environment variable or system property) gives
 * the lock file path. When it is on and the lock cannot be opened or taken,
 * every batch fails: a DDL batch never runs unlocked.
 * Optional: CONCURRENT_DDL_LOCK_PROCS, a file of procedure names (one per line,
 * see scanProcedures) whose body does such DDL: a batch naming one also locks.
 *
 * If the DDL runs inside an explicit transaction, the lock is kept until that
 * connection's transaction ends, the connection is closed, or the test file
 * ends. For a PostgreSQL connection the driver's transaction state decides.
 * Known limit: for a T-SQL connection the transaction depth is read from the
 * batch text (BEGIN TRAN, COMMIT, ROLLBACK), not from the server. A ROLLBACK
 * TRAN <name> (it may be a savepoint) and a connection left with autocommit
 * off (a JDBC rollback does not turn it back on) keep the lock until the end
 * of the file. Over-holding is safe, only slower.
 * Known limit: prepst#!# and storedproc#!# lines do not take the lock; no test
 * sends principal or database DDL through them. Add before()/after() there
 * if one does.
 */
final class DdlLock {
    private static final Pattern DDL = Pattern.compile(
            "\\b(create|alter|drop)\\s+(database|login|user|role|server\\s+role)\\b"
            + "|\\bsp_(add|drop)(role|rolemember|srvrolemember|login|user)\\b|\\bsp_renamedb\\b"
            + "|\\balter\\s+authorization\\b"
            // GRANT/REVOKE of a role or a database/server permission (no ON clause), for
            // example GRANT r1, r2 TO u or GRANT CREATE VIEW TO u: updates principal rows
            + "|\\b(grant|revoke)\\s++(?:(?!on\\b)[\\w\",]++\\s++)*?(to|from)\\b"
            // internal procedures that rewrite the Babelfish user catalog
            + "|\\b(babelfish_update_user_catalog_for_guest|babel_add_existing_users_to_catalog)\\b",
            Pattern.CASE_INSENSITIVE);
    // any word: a DDL procedure or function may be run by EXEC, CALL, SELECT f() or PERFORM
    private static final Pattern WORD = Pattern.compile("[\\w$#@]+");
    // single-character quantifiers only: java.util.regex runs these as loops, not recursion
    private static final Pattern COMMENTS = Pattern.compile("/\\*.*?\\*/|--[^\\n]*", Pattern.DOTALL);
    // '...' with '' escapes; possessive, so a long literal does not recurse
    private static final Pattern STRINGS = Pattern.compile("'[^']*+(?:''[^']*+)*+'");
    // T-SQL transaction statements, in text order
    private static final Pattern TSQL_TXN = Pattern.compile(
            "\\b(?:(begin\\s+(?:distributed\\s+)?tran(?:saction)?)\\b"
            + "|(commit)(?:\\s+(?:transaction|tran|work)\\b)?\\b"
            + "|(rollback)(?:\\s+(?:transaction|tran|work)\\b)?(?:\\s+(?!(?:end|else|go|if|select|insert|update|delete|print|return|commit|begin|exec|execute|set|drop|create|alter|declare|raiserror|throw)\\b)([@\\w]+))?)",
            Pattern.CASE_INSENSITIVE);
    // the name of a procedure, function or trigger being created or altered
    private static final Pattern CREATE_BODY = Pattern.compile(
            "\\b(?:create\\s+(?:or\\s+(?:alter|replace)\\s+)?|alter\\s+)(proc|procedure|function|trigger)\\s+"
            + "(?:[\\[\"]?[\\w$#@]+[\\]\"]?\\s*\\.\\s*)*[\\[\"]?([\\w$#@]+)[\\]\"]?",
            Pattern.CASE_INSENSITIVE);
    private static final Pattern GO = Pattern.compile("^[ \\t]*go[ \\t]*$", Pattern.CASE_INSENSITIVE | Pattern.MULTILINE);

    private static boolean initDone = false;
    private static RuntimeException initError = null;   // rethrown by every before()
    private static String path = null;
    private static Set<String> procs = Collections.emptySet();
    private static FileChannel channel = null;
    private static FileLock lock = null;
    private static long acquiredAt = 0L;

    private static final Map<Connection, Integer> depth = new IdentityHashMap<>();   // T-SQL connections
    private static final Set<Connection> pinned = Collections.newSetFromMap(new IdentityHashMap<>());

    private DdlLock() {}

    /* Whether the lock is on; when it is on but could not be set up, initError is set. */
    private static synchronized boolean enabled(Logger logger) {
        if (!initDone) {
            initDone = true;
            String lockPath = Config.setting("CONCURRENT_DDL_LOCK");
            if (lockPath == null) return false;
            // the lock is required for correctness when runner JVMs run concurrently:
            // a setup failure fails every batch, not only the first one
            try {
                channel = FileChannel.open(Paths.get(lockPath), StandardOpenOption.CREATE,
                        StandardOpenOption.READ, StandardOpenOption.WRITE);
            } catch (IOException e) {
                initError = new RuntimeException("DdlLock: cannot open lock file " + lockPath, e);
                return false;
            }
            String p = Config.setting("CONCURRENT_DDL_LOCK_PROCS");
            if (p != null) {
                try {
                    Set<String> s = new HashSet<>();
                    for (String l : Files.readAllLines(Paths.get(p))) {
                        if (!l.trim().isEmpty()) s.add(l.trim().toLowerCase());
                    }
                    procs = s;
                } catch (IOException e) {
                    initError = new RuntimeException("DdlLock: cannot read procedure list " + p, e);
                    return false;
                }
            }
            path = lockPath;
            logger.info("DdlLock: on, lock file " + path + ", " + procs.size() + " DDL procedures");
        }
        return path != null;
    }

    static boolean isDdl(String sql) {
        // the raw text too: comment stripping is not string-aware ('--' in a literal)
        if (DDL.matcher(COMMENTS.matcher(sql).replaceAll(" ")).find() || DDL.matcher(sql).find()) return true;
        if (procs.isEmpty()) return false;
        Matcher m = WORD.matcher(sql);
        while (m.find()) {
            if (procs.contains(m.group().toLowerCase())) return true;
        }
        return false;
    }

    /* Call before sending a batch; returns whether the batch is DDL.
     * Throws when the lock is on and a DDL batch cannot take it. */
    static synchronized boolean before(String sql, String testFile, Logger logger) {
        if (!enabled(logger)) {
            if (initError != null) throw initError;
            return false;
        }
        if (sql == null) return false;
        boolean ddl = isDdl(sql);
        if (ddl && lock == null) acquire(testFile, logger);
        return ddl;
    }

    /* Call after the batch (also when it failed): tracks transactions, releases when nothing holds it. */
    static synchronized void after(Connection con, String sql, boolean ddl, Logger logger) {
        if (!enabled(logger)) return;
        try {
            boolean inTxn = trackTxn(con, sql == null ? "" : sql);
            if (ddl && inTxn) {
                if (pinned.add(con)) logger.info("DdlLock: DDL inside a transaction, holding the lock until it ends");
            } else if (!inTxn) {
                pinned.remove(con);
            }
            pinned.removeIf(DdlLock::closed);
        } finally {
            if (pinned.isEmpty()) release(logger);
        }
    }

    /* Re-check con (or, with null, every connection) after something other than a batch
     * changed it: a JDBC commit or rollback, a closed connection. */
    static void recheck(Connection con, Logger logger) {
        after(con, "", false, logger);
    }

    /* End of a test file: forget connections, release the lock. */
    static synchronized void endOfFile(Logger logger) {
        if (!enabled(logger)) return;
        pinned.clear();
        depth.clear();
        release(logger);
    }

    private static boolean closed(Connection c) {
        try {
            return c.isClosed();
        } catch (SQLException e) {
            return true;
        }
    }

    /* Whether con is inside a transaction after the batch sql. */
    private static boolean trackTxn(Connection con, String sql) {
        if (con == null) return false;
        try {
            if (con.isClosed()) return false;
            if (con.isWrapperFor(BaseConnection.class)) {
                return con.unwrap(BaseConnection.class).getTransactionState() != TransactionState.IDLE;
            }
            String s = STRINGS.matcher(COMMENTS.matcher(sql).replaceAll(" ")).replaceAll("''");
            int d = depth.getOrDefault(con, 0);
            Matcher m = TSQL_TXN.matcher(s);
            while (m.find()) {
                if (m.group(1) != null) d++;
                else if (m.group(2) != null) d = Math.max(0, d - 1);
                else if (m.group(3) != null && m.group(4) == null) d = 0;
                // ROLLBACK TRAN <name>: savepoint or outer name; keep depth (over-holds only)
            }
            depth.put(con, d);
            return d > 0 || !con.getAutoCommit();
        } catch (SQLException e) {
            return true;   // state unknown: keep the lock
        }
    }

    private static void acquire(String testFile, Logger logger) {
        long t0 = System.nanoTime();
        try {
            FileLock l = channel.tryLock();
            long sleepMs = 1, lastWarn = t0;
            while (l == null) {
                Thread.sleep(sleepMs);
                sleepMs = Math.min(20, sleepMs * 2);
                if (System.nanoTime() - lastWarn > 60_000_000_000L) {
                    lastWarn = System.nanoTime();
                    logger.warn("DdlLock: still waiting for " + path + " after "
                            + (lastWarn - t0) / 1_000_000 + " ms, held by " + holderOf(path));
                }
                l = channel.tryLock();
            }
            lock = l;
            // who holds it, for the other JVMs' warnings (pid, test file, since)
            String who = ProcessHandle.current().pid() + "\t" + (testFile == null ? "" : new File(testFile).getName())
                    + "\t" + Instant.now() + "\n";
            try {
                channel.truncate(0);
                channel.write(ByteBuffer.wrap(who.getBytes(StandardCharsets.UTF_8)), 0);
            } catch (IOException e) {
                logger.warn("DdlLock: cannot write the holder line: " + e.getMessage());
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new RuntimeException("DdlLock: interrupted waiting for " + path, e);
        } catch (IOException e) {
            throw new RuntimeException("DdlLock: cannot lock " + path, e);
        }
        acquiredAt = System.nanoTime();
        logger.info("DdlLock: acquired after " + (acquiredAt - t0) / 1_000_000 + " ms");
    }

    /* The holder line the current lock owner wrote (pid, test file, since); "unknown" if none.
     * Call only from a JVM that does not hold the lock: it opens the file on its own
     * descriptor, and closing any descriptor of the file drops the process's locks on it. */
    static String holderOf(String lockFile) {
        try {
            String s = Files.readString(Paths.get(lockFile)).trim();
            return s.isEmpty() ? "unknown" : s.replace('\t', ' ');
        } catch (IOException e) {
            return "unknown (" + e.getMessage() + ")";
        }
    }

    private static void release(Logger logger) {
        if (lock == null) return;
        long held = System.nanoTime() - acquiredAt;
        try {
            channel.truncate(0);
        } catch (IOException e) {
            // the next holder overwrites it
        }
        try {
            lock.release();
        } catch (IOException e) {
            logger.warn("DdlLock: release failed: " + e);
        } finally {
            lock = null;
        }
        logger.info("DdlLock: released after " + held / 1_000_000 + " ms");
    }

    /*
     * The procedure list for CONCURRENT_DDL_LOCK_PROCS: lower-case names of every
     * procedure, function or trigger created under dir (.sql/.mix batches split
     * on GO, .txt one statement per line; CREATE or ALTER) whose body matches
     * DDL, plus, transitively, those whose body names one of them (EXEC, CALL,
     * SELECT f(), PERFORM), in any file. A name reused by other tests only
     * over-locks (safe).
     */
    static Set<String> scanProcedures(File dir) throws IOException {
        Set<String> names = new TreeSet<>();                  // bodies that do DDL
        Map<String, Set<String>> calls = new HashMap<>();     // name -> every word in its bodies
        List<Path> files;
        try (Stream<Path> s = Files.walk(dir.toPath())) {
            files = s.filter(Files::isRegularFile).collect(Collectors.toList());
        }
        for (Path p : files) {
            String fn = p.getFileName().toString();
            boolean goSplit = fn.endsWith(".sql") || fn.endsWith(".mix");
            if (!goSplit && !fn.endsWith("txt")) continue;   // .txt and .cdtxt
            // not Files.readString: a test file need not be valid UTF-8
            String text = new String(Files.readAllBytes(p), StandardCharsets.UTF_8);
            for (String batch : goSplit ? GO.split(text) : text.split("\r?\n|\r")) {
                String s = COMMENTS.matcher(batch).replaceAll(" ");
                Matcher m = CREATE_BODY.matcher(s);
                boolean more = m.find();
                while (more) {
                    String name = m.group(2).toLowerCase();
                    int from = m.end();
                    more = m.find();
                    String body = s.substring(from, more ? m.start() : s.length());
                    Set<String> words = calls.computeIfAbsent(name, k -> new HashSet<>());
                    Matcher w = WORD.matcher(body);
                    while (w.find()) words.add(w.group().toLowerCase());
                    if (DDL.matcher(body).find()) names.add(name);
                }
            }
        }
        boolean changed = true;
        while (changed) {
            changed = false;
            for (Map.Entry<String, Set<String>> e : calls.entrySet()) {
                if (!names.contains(e.getKey()) && !Collections.disjoint(e.getValue(), names)) {
                    names.add(e.getKey());
                    changed = true;
                }
            }
        }
        return names;
    }
}

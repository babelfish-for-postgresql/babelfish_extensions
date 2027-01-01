package com.sqlsamples;

import org.apache.logging.log4j.*;

import java.io.BufferedWriter;
import java.io.IOException;
import java.net.ConnectException;
import java.net.SocketException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.function.Supplier;
import java.util.regex.Pattern;

import org.postgresql.util.PSQLException;

import com.microsoft.sqlserver.jdbc.SQLServerException;

import static com.sqlsamples.Config.outputErrorCode;
import static java.nio.file.StandardOpenOption.APPEND;
import static java.nio.file.StandardOpenOption.CREATE;

public class HandleException {

    // function to handle SQL exception
    // writes error message to a file
    // A lost connection that turns out to be a server crash ends the test file: see confirmCrash
    static void handleSQLExceptionWithFile(SQLException e, BufferedWriter bw, Logger logger) {
        handleSQLExceptionWithFile(e, bw, logger, false);
    }

    // connecting: the error came from opening a connection, where a server in recovery answers with a login error
    // that has no SQLState of its own, so any failure is looked at
    static void handleSQLExceptionWithFile(SQLException e, BufferedWriter bw, Logger logger, boolean connecting) {
        CrashAbort crash = crashDecide(e, true, connecting);
        if (crash != null) {
            try {
                bw.write(crash.getMessage());
                bw.newLine();
                bw.flush();   // not closed: the caller may still write
            } catch (IOException ioe) {
                logger.error("IO Exception: " + ioe.getMessage(), ioe);
            }
            throw crash;
        }
        try {
            if (outputErrorCode) {
                bw.write("~~ERROR (Code: " + e.getErrorCode() + ")~~");
                bw.newLine();
                bw.newLine();

                // Ensure SQLState is printed as part of pg error message
                if (e instanceof PSQLException) {
                    String errorMsg = e.getMessage();

                    // Do not print error location as part of error message
                    int index = errorMsg.indexOf("Location:");

                    if (index != -1) {
                        errorMsg = errorMsg.substring(0, index);
                    } else {
                        errorMsg += "\n  ";
                    }
                    bw.write("~~ERROR (Message: "+ errorMsg + "  Server SQLState: " + e.getSQLState() + ")~~");
                }
                else if(e instanceof SQLServerException) {
                    String errorMsg = e.getMessage();
                    //Do not print ClientConnectionId as part of error message
                    int index = errorMsg.indexOf("ClientConnectionId");
                    if (index != -1) {
                        errorMsg = errorMsg.substring(0, index);
                    }
                    bw.write("~~ERROR (Message: "+ errorMsg + ")~~");
                } else {
                    bw.write("~~ERROR (Message: " + e.getMessage() + ")~~");
                }
            } else {
                bw.write("~~ERROR~~");
            }
            bw.newLine();
            bw.newLine();
        } catch (IOException ioe) {
            logger.error("IO Exception: " + ioe.getMessage(), ioe);
        }
    }

    /*
     * A server crash under a running test: the postmaster ends every backend and, with
     * restart_after_crash on, starts the server again, so every connection of the run is
     * lost at once.
     *
     * The runner does not stop. When a lost connection is reported (handleSQLExceptionWithFile,
     * or a connection attempt), crashDecide() waits until a fresh connection is accepted (see
     * crashWaitForServer), decides whether the server crashed, and if so records the event against
     * the file that is running, at once, and throws a CrashAbort. TestQueryBatch marks that file as
     * a server crash and does not run it again, since it may have created objects; the next file gets
     * a new connection. The crash is also kept as pending, so that a file whose CrashAbort was
     * swallowed on its way up is still found to have crashed. A run with a crash fails even if every
     * other file passed. In a concurrent run every runner JVM sees the crash in the file it was running,
     * and the parent merges the events (ConcurrentRun.CHILD_CRASHES).
     *
     * Once the server accepts connections again, the decision is made on the server's epoch, the
     * start time of the checkpointer in pg_stat_activity, which the postmaster restarts after a crash and
     * a test cannot reset. The error text is not used. The epoch is compared with the last one known:
     *  - epoch readable: the connection loss is a crash if the epoch changed, and only then. A session that a
     *    test ended itself, or a refused first connection, is an ordinary error when the epoch is the same;
     *  - epoch not readable (the login may not see pg_stat_activity, or the checkpointer row is not there
     *    yet; it is read a few times): it is a crash if the first new connection was refused. The event says
     *    that the restart time is unknown, and the last known epoch is kept but not trusted until a later read.
     * A lost connection that is not a crash is an ordinary error and stays a diff, but the connection is not
     * used again (connectionLost).
     *
     * What the probe sees decides how long to wait: the PostgreSQL port answers with SQLState 57P03 while the
     * server starts up or recovers, and the wait goes on for crashRecoveryTimeout seconds; when nothing listens
     * on it (connection refused at the socket), it ends after 15 s, as the postmaster is gone.
     *
     * A serial file that loses its connection on its first statement, on the connection the previous file
     * used, met a crash that came between the files: the previous file fails, and the file is run again on a
     * new connection (CrashAbort.rerun).
     *
     * A crash that came while no connection of the run was open is found by crashLateCheck at the end
     * of the run (a concurrent run's parent also compares the epoch after each phase), and fails
     * the run, but no file is marked for it.
     * shortcut: the epoch is compared only when a connection is lost and at those points, so it
     * is not read per file, which would add a session to every test.
     */

    /*
     * The server crashed and the file that was running must fail; thrown from the error handler or a connect.
     * An Error, so that a catch (Exception) in a test helper does not swallow it.
     */
    static final class CrashAbort extends Error {
        final String epoch;         // the server's epoch after the crash, "" if unknown
        final boolean recovered;    // false: no connection was accepted in time
        final boolean rerun;        // the file met it on its first statement and is run again, the previous file fails
        final String file;          // the file the crash is recorded against, "" for none

        CrashAbort(String msg, String epoch, boolean recovered, boolean rerun, String file) {
            super(msg);
            this.epoch = epoch == null ? "" : epoch;
            this.recovered = recovered;
            this.rerun = rerun;
            this.file = file == null ? "" : file;
        }
    }

    /* The failure of a file that ended by a crash (its result is recorded). */
    static final class CrashFailed extends Exception {
        CrashFailed(String msg) {
            super(msg);
            setStackTrace(new StackTraceElement[0]);
        }
    }

    /* One crash met by one file, or (file empty) a crash during which no file was running. */
    static final class CrashEvent {
        final String epoch, file, reason;
        final long timeMs;

        CrashEvent(String epoch, String file, long timeMs, String reason) {
            this.epoch = epoch == null ? "" : epoch;
            this.file = file == null ? "" : file;
            this.timeMs = timeMs;
            this.reason = reason.replaceAll("\\s+", " ");
        }
    }

    /* What one fresh connection attempt found. */
    enum ProbeState { UP, REFUSED, STARTING, OTHER }   // REFUSED: nothing listens; STARTING: SQLState 57P03

    static final class Probe {
        ProbeState state = ProbeState.OTHER;
        String epoch, error;    // epoch: null when it cannot be read
    }

    /* What crashWaitForServer found. */
    static final class CrashRecovery {
        boolean up, firstFailed, interrupted;   // firstFailed: the first connection attempt failed
        String epoch, lastError, why;
        long waitedMs;
    }

    private static final String INVALID = "RUN INVALID";
    private static final Pattern CLOSED_TEXT = Pattern.compile("connection (is|has been) closed", Pattern.CASE_INSENSITIVE);
    private static final String EPOCH_SQL = "select backend_start::text from pg_stat_activity where backend_type = 'checkpointer'";

    private static final List<CrashEvent> crashEvents = new ArrayList<>();
    static String crashEventsFile = null;        // a concurrent run's runner appends its events here
    private static String crashBaseline = null;  // the server's last known epoch, never reset
    private static boolean crashBaselineStale = false;   // a crash since then left the epoch unread
    private static String crashUnrecoverable = null;
    private static int crashNotRun = 0;
    private static CrashAbort crashPending = null;       // decided for the running file, taken when it ends
    private static boolean crashConnectionLost = false;  // a connection was lost while the file ran
    private static String crashFile = null, crashPrevious = null;
    private static boolean crashReused = false;          // the file started on the connection of the file before

    // test seams: how long to wait between probes, when to give up on a port nobody listens on, who probes
    static long crashPollMs = 1000, crashRefusedGiveUpMs = 15_000, crashEpochRetryMs = 500;
    static Supplier<Probe> crashProber = HandleException::crashProbeServer;

    /* A malformed or negative crashRecoveryTimeout fails the run at its start. */
    static void crashCheckConfig() {
        if (Config.crashRecoveryTimeout < 0)
            throw new IllegalArgumentException("crashRecoveryTimeout must be an integer >= 0: '" + Config.properties.getProperty("crashRecoveryTimeout") + "'");
    }

    /* Reads the epoch the run starts in. Call once, with the server up. */
    static synchronized void crashInit() {
        crashCheckConfig();
        Probe p = crashProber.get();
        if (p.state == ProbeState.UP && p.epoch != null) {
            crashBaseline = p.epoch;
            crashBaselineStale = false;
        }
    }

    /* The file is about to run: what a crash found in it is recorded against. */
    static synchronized void crashFileStart(String file, String previous, boolean reusedConnection) {
        crashFile = file;
        crashPrevious = previous;
        crashReused = reusedConnection;
        crashPending = null;
        crashConnectionLost = false;
    }

    /* The file ended: the crash decided while it ran, if any (also when its CrashAbort was swallowed). */
    static synchronized CrashAbort crashFileEnd() {
        CrashAbort a = crashPending;
        crashPending = null;
        crashFile = null;
        crashPrevious = null;
        crashReused = false;
        return a;
    }

    /* A connection was lost since the file started, a crash or not: the connection of the run must not be used again. */
    static synchronized boolean connectionLost() {
        return crashConnectionLost;
    }

    /* Throws the crash decided for the running file, if any: a catch that swallowed it does not end the file's run. */
    static synchronized void crashRethrow() {
        if (crashPending != null) throw crashPending;
    }

    // ---- classification ----------------------------------------------------

    /*
     * The error chain shows a lost connection, by SQLState (class 08, 57P01, 57P02, 57P03) or a socket error. The text
     * counts only for a driver error without a SQLState of its own: the T-SQL driver says "The connection is closed."
     * for a connection that an earlier error closed. The text of an error that has a SQLState, such as a test's
     * RAISERROR, is not looked at.
     */
    static boolean isConnectionLoss(Throwable t) {
        for (Throwable x = t; x != null; x = x.getCause()) {
            if (x instanceof SQLException) {
                String st = ((SQLException) x).getSQLState();
                if (st == null) {
                    String m = x.getMessage();
                    if (m != null && CLOSED_TEXT.matcher(m).find()) return true;
                } else if (st.startsWith("08") || st.equals("57P01") || st.equals("57P02") || st.equals("57P03")) {
                    return true;
                }
            }
            if (x instanceof SocketException || x instanceof java.io.EOFException) return true;
        }
        return false;
    }

    /* What a failed connection attempt says: starting up (SQLState 57P03), nothing listening (refused at the socket), or other. */
    static ProbeState crashClassify(Throwable t) {
        for (Throwable x = t; x != null; x = x.getCause()) {
            if (x instanceof SQLException && "57P03".equals(((SQLException) x).getSQLState())) return ProbeState.STARTING;
            if (x instanceof ConnectException) return ProbeState.REFUSED;
        }
        return ProbeState.OTHER;
    }

    // ---- recovery ----------------------------------------------------------

    private static String crashTsqlUrl() {
        return Config.createSQLServerConnectionString(Config.properties.getProperty("URL"), Config.properties.getProperty("tsql_port"),
                Config.properties.getProperty("databaseName"), Config.properties.getProperty("user"), Config.properties.getProperty("password"))
                + ";loginTimeout=5;queryTimeout=10";
    }

    private static String crashPgUrl() {
        return Config.createPostgreSQLConnectionString(Config.properties.getProperty("URL"), Config.properties.getProperty("psql_port"),
                Config.properties.getProperty("physicalDatabaseName"), Config.properties.getProperty("user"), Config.properties.getProperty("password"))
                + "&loginTimeout=5&connectTimeout=5&socketTimeout=10";
    }

    /*
     * One fresh connection over the PostgreSQL port, which answers while the server starts up or recovers
     * (SQLState 57P03) and gives the epoch, then one over the T-SQL port, whose listener comes back last.
     * Each is closed at once. The server is up when both accept a connection (the T-SQL one only when the run has
     * a T-SQL port).
     */
    private static Probe crashProbeServer() {
        Probe p = new Probe();
        Connection c;
        try {
            c = DriverManager.getConnection(crashPgUrl());
        } catch (SQLException e) {
            p.state = crashClassify(e);
            p.error = crashShorten(e.getMessage());
            return p;
        }
        try (Connection pg = c; Statement s = pg.createStatement(); ResultSet r = s.executeQuery(EPOCH_SQL)) {
            p.epoch = r.next() ? r.getString(1) : null;
        } catch (SQLException e) {
            if (isConnectionLoss(e)) {
                p.state = crashClassify(e);
                p.error = crashShorten(e.getMessage());
                return p;
            }
            // the server is up, the epoch cannot be read
        }
        if (Config.properties.getProperty("tsql_port") != null) {
            try (Connection t = DriverManager.getConnection(crashTsqlUrl()); Statement s = t.createStatement()) {
                s.execute("select 1");
            } catch (SQLException e) {
                p.state = ProbeState.OTHER;   // the server is there, its T-SQL listener is not yet
                p.error = crashShorten(e.getMessage());
                return p;
            }
        }
        p.state = ProbeState.UP;
        return p;
    }

    /*
     * Polls with fresh connections until the server accepts one. Gives up when nothing has listened on the
     * PostgreSQL port for 15 s (the postmaster is gone), or after crashRecoveryTimeout seconds from since, whichever
     * comes first; while the port answers that the server is starting up, only the second applies. Once the server is
     * up, an epoch that cannot be read is read again a few times.
     */
    static CrashRecovery crashWaitForServer(long since) {
        CrashRecovery r = new CrashRecovery();
        long t0 = System.currentTimeMillis();
        long until = since + Config.crashRecoveryTimeout * 1000L;
        long refusedSince = 0L;
        boolean first = true;
        try {
            while (true) {
                Probe p = crashProber.get();
                if (p.state == ProbeState.UP) {
                    for (int i = 0; p.epoch == null && i < 4; i++) {
                        Thread.sleep(crashEpochRetryMs);
                        Probe q = crashProber.get();
                        if (q.state == ProbeState.UP) p = q;
                    }
                    r.up = true;
                    r.epoch = p.epoch;
                    break;
                }
                if (first) r.firstFailed = true;
                r.lastError = p.error;
                long now = System.currentTimeMillis();
                if (p.state != ProbeState.REFUSED) {
                    refusedSince = 0L;
                } else if (refusedSince == 0L) {
                    refusedSince = now;
                } else if (now - refusedSince >= crashRefusedGiveUpMs) {
                    r.why = "nothing listened on the server's port for " + crashRefusedGiveUpMs / 1000 + " s";
                    break;
                }
                if (now >= until) {
                    r.why = "no connection was accepted within " + Config.crashRecoveryTimeout + " s";
                    break;
                }
                first = false;
                Thread.sleep(crashPollMs);
            }
        } catch (InterruptedException ie) {
            Thread.currentThread().interrupt();
            r.interrupted = true;
            r.why = "the wait was interrupted";
        }
        r.waitedMs = System.currentTimeMillis() - t0;
        return r;
    }

    /*
     * At the end of a run: a crash that no connection of this JVM met (it came between two files, or while the
     * run was in another JVM) is listed, so that it fails the run. Without a known epoch nothing is known.
     */
    static void crashLateCheck() {
        synchronized (HandleException.class) {
            if (crashBaseline == null || crashUnrecoverable != null) return;
        }
        CrashRecovery r = crashWaitForServer(System.currentTimeMillis());
        synchronized (HandleException.class) {
            if (!r.up) {
                crashUnrecoverable = INVALID + ": the server did not accept a connection at the end of the run (" + r.why
                        + "); last error: " + r.lastError;
                return;
            }
            if (r.epoch == null) return;
            if (!crashBaselineStale && !r.epoch.equals(crashBaseline))
                crashAdd(new CrashEvent(r.epoch, null, System.currentTimeMillis(), "found at the end of the run: the server's epoch changed without any connection of this runner being lost"));
            crashBaseline = r.epoch;
            crashBaselineStale = false;
        }
    }

    /*
     * A lost connection was reported by the running file. Returns null if the server did not crash (an ordinary
     * error), else a CrashAbort, recorded against the file and pending; recovered is false if the server did not
     * accept connections in time (then every later call returns at once, and a concurrent run's queue stops).
     */
    static CrashAbort confirmCrash(Throwable t) {
        return crashDecide(t, true, false);
    }

    static CrashAbort crashDecide(Throwable t, boolean inFile, boolean connecting) {
        if (!connecting && !isConnectionLoss(t)) return null;
        synchronized (HandleException.class) {
            crashConnectionLost = true;
            if (inFile && crashPending != null) return crashPending;   // the file has crashed already
        }
        String cause = crashShorten(t.getMessage());
        String unrecoverable;
        synchronized (HandleException.class) {
            unrecoverable = crashUnrecoverable;
        }
        CrashRecovery r = null;
        if (unrecoverable == null) {
            r = crashWaitForServer(System.currentTimeMillis());   // not under the lock: it takes seconds
            if (!r.up) {
                unrecoverable = INVALID + ": the server did not accept a connection after a lost connection (" + cause
                        + "): " + r.why + "; last error: " + r.lastError;
            }
        }
        CrashAbort abort;
        synchronized (HandleException.class) {
            if (unrecoverable != null) {
                if (crashUnrecoverable == null) crashUnrecoverable = unrecoverable;
                abort = new CrashAbort(crashUnrecoverable, "", false, false, crashFile);
            } else {
                boolean known = r.epoch != null && crashBaseline != null && !crashBaselineStale;
                boolean crash = known ? !r.epoch.equals(crashBaseline) : r.firstFailed;
                if (r.epoch != null) {
                    crashBaseline = r.epoch;
                    crashBaselineStale = false;
                } else if (crash) {
                    crashBaselineStale = true;
                }
                if (!crash) return null;
                String what = "connection lost (" + cause + "), server " + (r.epoch != null
                        ? "accepting connections again after " + r.waitedMs + " ms"
                        : "recovered after " + r.waitedMs + " ms, restart time unknown");
                boolean rerun = inFile && crashReused && crashPrevious != null && Statistics.curr_exec_time == 0L;
                abort = new CrashAbort(rerun ? "server crash after the last statement of " + crashPrevious + ", found by the first statement of " + crashFile + ": " + what
                        : "server crash: " + what, r.epoch, true, rerun, rerun ? crashPrevious : inFile ? crashFile : "");
            }
            // recorded at once, so that a catch that swallows the abort does not lose the crash
            if (inFile || !abort.recovered) crashPending = abort;
            crashAdd(new CrashEvent(abort.epoch, abort.file, System.currentTimeMillis(), abort.getMessage()));
        }
        // an interrupt ends this runner only
        if (!abort.recovered && ConcurrentQueue.enabled() && !(r != null && r.interrupted)) ConcurrentQueue.stop(abort.getMessage());
        return abort;
    }

    /* A connection attempt; when it meets a crash, waits for the server and tries once more. */
    static Connection crashConnect(String url) throws SQLException {
        try {
            return DriverManager.getConnection(url);
        } catch (SQLException e) {
            CrashAbort a = crashDecide(e, false, true);
            if (a == null) throw e;
            // no file was running yet, so no file fails; the crash is listed and fails the run
            if (!a.recovered) throw a;
            return DriverManager.getConnection(url);
        }
    }

    private static String crashShorten(String s) {
        if (s == null) return "no message";
        s = s.replaceAll("\\s+", " ").trim();
        int i = s.indexOf("ClientConnectionId");
        if (i > 0) s = s.substring(0, i).trim();
        return s.length() > 200 ? s.substring(0, 200) + "..." : s;
    }

    // ---- results -----------------------------------------------------------

    static synchronized void crashAdd(CrashEvent e) {
        crashEvents.add(e);
        if (crashEventsFile != null) {
            try {
                Files.write(Paths.get(crashEventsFile), (e.epoch + "\t" + e.file + "\t" + e.timeMs + "\t" + e.reason + "\n").getBytes(StandardCharsets.UTF_8), CREATE, APPEND);
            } catch (IOException ioe) {
                System.out.println("HandleException: cannot write " + crashEventsFile + ": " + ioe.getMessage());
            }
        }
    }

    /* Events of the runners of a concurrent run, for the summary of its parent. */
    static synchronized void crashAddAll(List<CrashEvent> more) {
        crashEvents.addAll(more);
    }

    static CrashEvent crashParse(String line) {
        String[] f = line.split("\t", 4);
        if (f.length != 4) return null;   // a line cut by a killed JVM
        try {
            return new CrashEvent(f[0], f[1], Long.parseLong(f[2]), f[3]);
        } catch (NumberFormatException e) {
            return null;
        }
    }

    /* A file of the unit that was not run because the server did not come back. */
    static synchronized void crashSkipped() {
        crashNotRun++;
    }

    static synchronized boolean isCrashInvalid() {
        return crashUnrecoverable != null;
    }

    static synchronized String crashInvalidReason() {
        return crashUnrecoverable;
    }

    static synchronized boolean fileCrashed(String file) {
        for (CrashEvent e : crashEvents) if (e.file.equals(file)) return true;
        return false;
    }

    static synchronized boolean anyCrash() {
        return !crashEvents.isEmpty() || crashUnrecoverable != null;
    }

    /*
     * The crashes, as they go into the summary: one group per server epoch, one for all events of a server that did
     * not come back, and one per event whose epoch is unknown.
     */
    static List<List<CrashEvent>> crashGroups(List<CrashEvent> events) {
        List<List<CrashEvent>> groups = new ArrayList<>();
        Map<String, List<CrashEvent>> byKey = new HashMap<>();
        for (CrashEvent e : events) {
            String key = !e.epoch.isEmpty() ? e.epoch : e.reason.startsWith(INVALID) ? INVALID : null;
            List<CrashEvent> g = key == null ? null : byKey.get(key);
            if (g == null) {
                g = new ArrayList<>();
                groups.add(g);
                if (key != null) byKey.put(key, g);
            }
            g.add(e);
        }
        return groups;
    }

    /* The lines of the summary; empty when there was no crash. */
    static synchronized List<String> crashSummary() {
        return crashSummary(crashEvents, crashUnrecoverable, crashNotRun);
    }

    static List<String> crashSummary(List<CrashEvent> events, String invalid, int notRun) {
        List<List<CrashEvent>> groups = crashGroups(events);
        List<String> out = new ArrayList<>();
        if (!groups.isEmpty()) {
            out.add("SERVER CRASHES:\t" + groups.size() + " (the file that met the error failed and was not run again)");
            int n = 0;
            for (List<CrashEvent> g : groups) {
                Set<String> files = new LinkedHashSet<>();
                for (CrashEvent e : g) if (!e.file.isEmpty()) files.add(e.file);
                String what = g.get(0).reason.startsWith(INVALID) ? "the server did not come back, see " + INVALID + " below"
                        : g.get(0).epoch.isEmpty() ? g.get(0).reason
                        : g.get(0).reason + "; the server's processes restarted at " + g.get(0).epoch;
                out.add("  crash " + ++n + ": " + (files.isEmpty() ? "no file was running" : files.size() + " file(s) failed: " + String.join(", ", files))
                        + "; " + what);
            }
        }
        if (invalid != null) out.add(invalid + "; " + notRun + " file(s) not run");
        return out;
    }

    /* What fails the run because of a crash, or null. */
    static synchronized String crashProblem() {
        if (!anyCrash()) return null;
        String s = String.join(" | ", crashSummary());
        return s.isEmpty() ? "server crash" : s;
    }

    /* For tests: the state of a run that has not begun. */
    static synchronized void crashReset() {
        crashEvents.clear();
        crashEventsFile = null;
        crashBaseline = null;
        crashBaselineStale = false;
        crashUnrecoverable = null;
        crashNotRun = 0;
        crashPending = null;
        crashConnectionLost = false;
        crashFile = null;
        crashPrevious = null;
        crashReused = false;
    }
}

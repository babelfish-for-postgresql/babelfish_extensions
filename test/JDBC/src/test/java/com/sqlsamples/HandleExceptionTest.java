package com.sqlsamples;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import java.io.EOFException;
import java.net.ConnectException;
import java.sql.SQLException;
import java.util.Arrays;
import java.util.List;
import java.util.function.Supplier;

import static org.junit.jupiter.api.Assertions.*;

/*
 * The classification of lost connections, the crash decision and the crash summary of HandleException.
 * None of it needs a server: the probe is replaced by a script (HandleException.crashProber).
 */
class HandleExceptionTest {

    private int savedTimeout;
    private Supplier<HandleException.Probe> savedProber;

    @BeforeEach
    void setUp() {
        savedTimeout = Config.crashRecoveryTimeout;
        savedProber = HandleException.crashProber;
        Config.crashRecoveryTimeout = 5;
        HandleException.crashPollMs = 1;
        HandleException.crashEpochRetryMs = 1;
        HandleException.crashRefusedGiveUpMs = 50;
        HandleException.crashReset();
        Statistics.curr_exec_time = 0L;
    }

    @AfterEach
    void tearDown() {
        Config.crashRecoveryTimeout = savedTimeout;
        HandleException.crashPollMs = 1000;
        HandleException.crashEpochRetryMs = 500;
        HandleException.crashRefusedGiveUpMs = 15_000;
        HandleException.crashProber = savedProber;
        HandleException.crashReset();
        Thread.interrupted();
    }

    // ---- scripted probes ---------------------------------------------------

    private static HandleException.Probe probe(HandleException.ProbeState state, String epoch) {
        HandleException.Probe p = new HandleException.Probe();
        p.state = state;
        p.epoch = epoch;
        p.error = state == HandleException.ProbeState.UP ? null : state.toString();
        return p;
    }

    private static HandleException.Probe up(String epoch) {
        return probe(HandleException.ProbeState.UP, epoch);
    }

    private static HandleException.Probe refused() {
        return probe(HandleException.ProbeState.REFUSED, null);
    }

    private static HandleException.Probe starting() {
        return probe(HandleException.ProbeState.STARTING, null);
    }

    /* The probes in turn; the last one repeats. */
    private static void script(HandleException.Probe... ps) {
        int[] i = {0};
        HandleException.crashProber = () -> ps[Math.min(i[0]++, ps.length - 1)];
    }

    private static void baseline(String epoch) {
        script(up(epoch));
        HandleException.crashInit();
    }

    private static SQLException lost() {
        return new SQLException("SQL Server returned an incomplete response. The connection has been closed.", "08S01");
    }

    // ---- classification ----------------------------------------------------

    @Test
    void connectionLossIsRecognisedBySqlState() {
        assertTrue(HandleException.isConnectionLoss(new SQLException("x", "08S01")));
        assertTrue(HandleException.isConnectionLoss(new SQLException("x", "08003")));
        assertTrue(HandleException.isConnectionLoss(new SQLException("x", "57P01")));
        assertTrue(HandleException.isConnectionLoss(new SQLException("x", "57P02")));
        assertTrue(HandleException.isConnectionLoss(new SQLException("x", "57P03")));
        assertTrue(HandleException.isConnectionLoss(new SQLException("wrapped", new EOFException())));
        assertTrue(HandleException.isConnectionLoss(new SQLException("wrapped", new java.net.SocketException("Connection reset"))));
        assertFalse(HandleException.isConnectionLoss(new SQLException("syntax error at or near", "42601")));
        assertFalse(HandleException.isConnectionLoss(new SQLException("This statement has been closed.", "55000")));
    }

    @Test
    void errorTextIsNotASignal() {
        // a test's own RAISERROR or THROW can say anything
        assertFalse(HandleException.isConnectionLoss(new SQLException("Msg 50000: batch is starting up now", "S0001")));
        assertFalse(HandleException.isConnectionLoss(new SQLException("terminating connection because of crash of another server process", "S0001")));
        assertFalse(HandleException.isConnectionLoss(new SQLException("cannot run in recovery mode of the test table", "42000")));
        assertFalse(HandleException.isConnectionLoss(new SQLException("The connection is closed.", "S0001")));
        assertFalse(HandleException.isConnectionLoss(new SQLException("Connection reset")));
    }

    @Test
    void aDriverErrorWithoutSqlStateSaysThatTheConnectionIsClosed() {
        // what the T-SQL driver throws for a connection that an earlier error closed
        assertTrue(HandleException.isConnectionLoss(new SQLException("The connection is closed.")));
        assertTrue(HandleException.isConnectionLoss(new SQLException("outer", new SQLException("This connection has been closed."))));
    }

    @Test
    void probeFailureIsSplitBySqlStateAndSocket() {
        assertEquals(HandleException.ProbeState.STARTING, HandleException.crashClassify(new SQLException("x", "57P03")));
        assertEquals(HandleException.ProbeState.REFUSED, HandleException.crashClassify(new SQLException("x", "08001", new ConnectException("Connection refused"))));
        assertEquals(HandleException.ProbeState.OTHER, HandleException.crashClassify(new SQLException("Connection refused by the test's own text", "08001")));
        assertEquals(HandleException.ProbeState.OTHER, HandleException.crashClassify(new SQLException("too many clients", "53300")));
    }

    // ---- the decision ------------------------------------------------------

    @Test
    void sameEpochIsNotACrashEvenWhenTheFirstProbeWasRefused() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(refused(), starting(), up("e1"));
        assertNull(HandleException.confirmCrash(lost()));
        assertTrue(HandleException.connectionLost());   // the connection is not used again
        assertNull(HandleException.crashFileEnd());
        assertFalse(HandleException.anyCrash());
    }

    @Test
    void changedEpochIsACrashRecordedAgainstTheRunningFile() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(up("e2"));
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertNotNull(a);
        assertTrue(a.recovered);
        assertFalse(a.rerun);
        assertEquals("e2", a.epoch);
        assertEquals("f", a.file);
        assertTrue(HandleException.fileCrashed("f"));
        assertTrue(HandleException.connectionLost());
        // the same file's later errors are the same crash, with no new wait
        script(refused());
        assertSame(a, HandleException.confirmCrash(lost()));
        assertEquals(2, HandleException.crashSummary().size());   // the header and one crash
        // the next crash is compared with the new epoch
        assertSame(a, HandleException.crashFileEnd());
        HandleException.crashFileStart("g", "f", false);
        script(up("e2"));
        assertNull(HandleException.confirmCrash(lost()));
    }

    @Test
    void aFailedConnectionAttemptIsLookedAtWhateverItSays() {
        // a server in recovery answers a T-SQL login with an error that has no SQLState of its own
        SQLException login = new SQLException("the database system is not yet accepting connections", "S0001");
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(up("e2"));
        assertNull(HandleException.crashDecide(login, true, false));   // not a connect: an ordinary error
        assertNotNull(HandleException.crashDecide(login, true, true));
        HandleException.crashFileEnd();
        // a login that is refused for its own reasons, the epoch is the same: ordinary
        HandleException.crashFileStart("g", "f", false);
        script(up("e2"));
        assertNull(HandleException.crashDecide(new SQLException("Login failed for user 'x'", "S0001"), true, true));
    }

    @Test
    void crashAbortIsNotAnException() {
        assertFalse(Exception.class.isAssignableFrom(HandleException.CrashAbort.class));
        assertTrue(Error.class.isAssignableFrom(HandleException.CrashAbort.class));
    }

    @Test
    void aCrashThatACatchSwallowedStillFailsTheFile() {
        baseline("e1");
        HandleException.crashFileStart("temp_table_jdbc", "p", false);
        script(up("e2"));
        try {
            throw HandleException.confirmCrash(lost());
        } catch (Throwable swallowed) {
            // what a catch (Throwable) in a test helper does
        }
        assertThrows(HandleException.CrashAbort.class, HandleException::crashRethrow);
        HandleException.CrashAbort pending = HandleException.crashFileEnd();
        assertNotNull(pending);
        assertTrue(HandleException.fileCrashed("temp_table_jdbc"));
        assertNotNull(HandleException.crashProblem());
        // taken once
        assertNull(HandleException.crashFileEnd());
    }

    @Test
    void unreadableEpochIsACrashOnlyWhenTheNewConnectionWasRefused() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(refused(), up(null));   // the epoch is read again a few times, and stays unreadable
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertNotNull(a);
        assertTrue(a.recovered);
        assertEquals("", a.epoch);
        assertTrue(a.getMessage().contains("restart time unknown"), a.getMessage());
        assertFalse(a.getMessage().contains("did not come back"));
        HandleException.crashFileEnd();

        HandleException.crashFileStart("g", "f", false);
        script(up(null));   // accepted at once, epoch unreadable: an ordinary error
        assertNull(HandleException.confirmCrash(lost()));
    }

    @Test
    void unreadableEpochIsReadAgain() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(refused(), up(null), up(null), up("e2"));
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertEquals("e2", a.epoch);
    }

    @Test
    void twoCrashesWithUnknownEpochAreTwoCrashes() {
        baseline("e1");
        for (String f : new String[] {"f1", "f2"}) {
            HandleException.crashFileStart(f, null, false);
            script(refused(), up(null));
            assertNotNull(HandleException.confirmCrash(lost()));
            HandleException.crashFileEnd();
        }
        List<String> s = HandleException.crashSummary();
        assertTrue(s.get(0).startsWith("SERVER CRASHES:\t2"), s.get(0));
        assertTrue(s.get(1).contains("f1") && s.get(1).contains("restart time unknown"), s.get(1));
        assertTrue(s.get(2).contains("f2"), s.get(2));
        assertFalse(s.toString().contains("did not come back"));
        assertEquals(2, HandleException.crashGroups(Arrays.asList(
                new HandleException.CrashEvent("", "f1", 1L, "r"), new HandleException.CrashEvent("", "f2", 2L, "r"))).size());
    }

    @Test
    void firstStatementOnTheConnectionOfTheFileBeforeBlamesThatFile() {
        baseline("e1");
        HandleException.crashFileStart("b", "a", true);
        script(up("e2"));
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertTrue(a.rerun);
        assertEquals("a", a.file);
        assertTrue(HandleException.fileCrashed("a"));
        assertFalse(HandleException.fileCrashed("b"));
        assertTrue(a.getMessage().contains("after the last statement of a"), a.getMessage());
    }

    @Test
    void aFileThatRanStatementsOrOpenedItsOwnConnectionFailsItself() {
        baseline("e1");
        Statistics.curr_exec_time = 5L;   // a statement has finished
        HandleException.crashFileStart("b", "a", true);
        script(up("e2"));
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertFalse(a.rerun);
        assertEquals("b", a.file);
        HandleException.crashFileEnd();

        Statistics.curr_exec_time = 0L;
        baseline("e2");
        HandleException.crashFileStart("c", "b", false);   // a new connection
        script(up("e3"));
        a = HandleException.confirmCrash(lost());
        assertFalse(a.rerun);
        assertEquals("c", a.file);
    }

    @Test
    void crashBetweenFilesIsFoundAtTheEndOfTheRun() {
        baseline("e1");
        script(up("e2"));
        HandleException.crashLateCheck();
        assertTrue(HandleException.anyCrash());
        assertNotNull(HandleException.crashProblem());
        assertTrue(HandleException.crashSummary().get(1).contains("no file was running"));
        // the same epoch is not reported twice
        HandleException.crashLateCheck();
        assertEquals(2, HandleException.crashSummary().size());
    }

    @Test
    void noCrashNoProblemAtTheEnd() {
        baseline("e1");
        script(up("e1"));
        HandleException.crashLateCheck();
        assertFalse(HandleException.anyCrash());
        assertNull(HandleException.crashProblem());
    }

    @Test
    void theEndOfRunCheckStaysOnAfterACrashWithUnknownEpoch() {
        baseline("e1");
        HandleException.crashFileStart("f", null, false);
        script(refused(), up(null));
        assertNotNull(HandleException.confirmCrash(lost()));
        HandleException.crashFileEnd();
        // the epoch is readable again: the crash is known already, the baseline is taken over
        script(up("e2"));
        HandleException.crashLateCheck();
        assertEquals(2, HandleException.crashSummary().size());   // header and the one crash
        // and a later crash is still found
        script(up("e3"));
        HandleException.crashLateCheck();
        assertTrue(HandleException.crashSummary().get(0).startsWith("SERVER CRASHES:\t2"));
    }

    // ---- waiting -----------------------------------------------------------

    @Test
    void nothingListeningGivesUpAfterTheShortLimit() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(refused());
        long t0 = System.currentTimeMillis();
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertFalse(a.recovered);
        assertTrue(System.currentTimeMillis() - t0 < 3000, "gave up long before crashRecoveryTimeout (5 s)");
        assertTrue(a.getMessage().startsWith("RUN INVALID"), a.getMessage());
        assertTrue(a.getMessage().contains("nothing listened"), a.getMessage());
        assertTrue(HandleException.isCrashInvalid());
        assertTrue(HandleException.fileCrashed("f"));
    }

    @Test
    void startingUpKeepsWaitingBeyondTheShortLimit() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        long until = System.currentTimeMillis() + 300;   // six times the refused limit
        HandleException.crashProber = () -> System.currentTimeMillis() < until ? starting() : up("e2");
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertTrue(a.recovered);
        assertTrue(a.getMessage().contains("accepting connections again"), a.getMessage());
    }

    @Test
    void refusedTimeRestartsWhenThePortAnswers() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        long t0 = System.currentTimeMillis();
        // refused 30 ms, starting 60 ms, refused 30 ms, up: no stretch of refusals reaches 50 ms
        HandleException.crashProber = () -> {
            long d = System.currentTimeMillis() - t0;
            return d < 30 ? refused() : d < 90 ? starting() : d < 120 ? refused() : up("e2");
        };
        assertTrue(HandleException.confirmCrash(lost()).recovered);
    }

    @Test
    void startingUpEndsAtCrashRecoveryTimeout() {
        Config.crashRecoveryTimeout = 1;
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(starting());
        long t0 = System.currentTimeMillis();
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        long took = System.currentTimeMillis() - t0;
        assertFalse(a.recovered);
        assertTrue(took >= 1000 && took < 4000, "took " + took);
        assertTrue(a.getMessage().contains("within 1 s"), a.getMessage());
        assertEquals(a.getMessage(), HandleException.crashInvalidReason());
        // later losses answer at once
        assertFalse(HandleException.confirmCrash(lost()).recovered);
    }

    @Test
    void theWaitCountsFromTheGivenStart() {
        script(starting());
        HandleException.CrashRecovery r = HandleException.crashWaitForServer(System.currentTimeMillis() - 10_000);   // 5 s limit passed
        assertFalse(r.up);
        assertTrue(r.why.contains("within 5 s"), r.why);
        assertTrue(r.waitedMs < 1000);
    }

    @Test
    void anInterruptEndsTheWaitOfThisRunnerOnly() {
        baseline("e1");
        HandleException.crashFileStart("f", "p", false);
        script(starting());
        Thread.currentThread().interrupt();
        HandleException.CrashAbort a = HandleException.confirmCrash(lost());
        assertFalse(a.recovered);
        assertTrue(a.getMessage().contains("interrupted"), a.getMessage());
        assertTrue(Thread.interrupted());   // the flag is kept for the caller
    }

    @Test
    void malformedOrNegativeTimeoutFailsTheRun() {
        Config.crashRecoveryTimeout = -1;
        assertThrows(IllegalArgumentException.class, HandleException::crashCheckConfig);
        assertEquals(-1, Config.intOrMinus1("30s"));
        Config.crashRecoveryTimeout = 0;
        HandleException.crashCheckConfig();
    }

    // ---- summary and event lines -------------------------------------------

    @Test
    void summaryGroupsFilesByCrash() {
        List<HandleException.CrashEvent> ev = Arrays.asList(
                new HandleException.CrashEvent("e1", "t1", 1L, "server crash: lost"),
                new HandleException.CrashEvent("e1", "t2", 2L, "server crash: lost"),
                new HandleException.CrashEvent("e2", null, 3L, "server crash while no file of this runner was running"));
        List<String> s = HandleException.crashSummary(ev, null, 0);
        assertEquals(3, s.size());
        assertTrue(s.get(0).startsWith("SERVER CRASHES:\t2"));
        assertTrue(s.get(1).contains("2 file(s) failed: t1, t2"));
        assertTrue(s.get(2).contains("no file was running"));
        assertTrue(HandleException.crashSummary(Arrays.asList(), null, 0).isEmpty());
        assertEquals("INVALID; 4 file(s) not run", HandleException.crashSummary(Arrays.asList(), "INVALID", 4).get(0));
    }

    @Test
    void runnersThatMetTheSameDeadServerAreOneCrash() {
        List<HandleException.CrashEvent> ev = Arrays.asList(
                new HandleException.CrashEvent("", "m1", 1L, "RUN INVALID: the server did not accept a connection"),
                new HandleException.CrashEvent("", "m2", 2L, "RUN INVALID: the server did not accept a connection"),
                new HandleException.CrashEvent("", "m3", 3L, "server crash: lost, server recovered, restart time unknown"));
        assertEquals(2, HandleException.crashGroups(ev).size());
        List<String> s = HandleException.crashSummary(ev, "RUN INVALID: x", 0);
        assertTrue(s.get(1).contains("2 file(s) failed: m1, m2"), s.get(1));
        assertTrue(s.get(1).contains("did not come back"), s.get(1));
        assertFalse(s.get(2).contains("did not come back"), s.get(2));
    }

    @Test
    void eventLineRoundTrips() {
        HandleException.CrashEvent e = HandleException.crashParse("e1\tt1\t42\tserver crash:\tlost");
        assertEquals("e1", e.epoch);
        assertEquals("t1", e.file);
        assertEquals(42L, e.timeMs);
        assertEquals("server crash: lost", e.reason);
        assertNull(HandleException.crashParse("cut"));
    }
}

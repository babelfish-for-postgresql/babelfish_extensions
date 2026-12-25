package com.sqlsamples;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

// ConcurrentPlan on a small input tree; needs no engine
public class ConcurrentPlanTest {
    @TempDir
    File tmp;
    File input, schedule;
    String savedInputPath;

    @BeforeEach
    void setUp() {
        input = new File(tmp, "input");
        schedule = new File(tmp, "concurrent_schedule");
        input.mkdirs();
        savedInputPath = Config.inputFilesDirectoryPath;
        Config.inputFilesDirectoryPath = input.getPath();
    }

    @AfterEach
    void tearDown() {
        Config.inputFilesDirectoryPath = savedInputPath;
    }

    // plans the files <name>.sql, creating each one that does not exist yet
    ConcurrentPlan plan(File groups, String... names) throws IOException {
        Map<String, String> paths = new HashMap<>();
        for (String n : names) {
            File f = new File(input, n + ".sql");
            if (!f.exists()) Files.write(f.toPath(), Arrays.asList("select 1"));
            paths.put(n, f.getAbsolutePath());
        }
        return new ConcurrentPlan(Arrays.asList(names), paths, schedule, groups);
    }

    void schedule(String... lines) throws IOException {
        Files.write(schedule.toPath(), Arrays.asList(lines));
    }

    String planError(String... names) {
        return assertThrows(IllegalStateException.class, () -> plan(null, names)).getMessage();
    }

    @Test
    void prefixAndFamilyFilesShareAUnitAndTheQueueStartsWithTheLargest() throws IOException {
        ConcurrentPlan p = plan(null, "b", "a-vu-prepare", "a-vu-verify", "c", "c-dep-x", "c-dep-y");
        assertEquals(Arrays.asList(Arrays.asList("c", "c-dep-x", "c-dep-y"), Arrays.asList("a-vu-prepare", "a-vu-verify"),
                Arrays.asList("b")), p.phases.get("queue"));
        assertTrue(p.notes.toString().contains("no concurrent_schedule at " + schedule), p.notes.toString());
    }

    @Test
    void includeJoinsUnitsUnlessOneRunsAlone() throws IOException {
        Files.write(new File(input, "p.sql").toPath(), Arrays.asList("include#!#" + new File(input, "q.sql").getAbsolutePath()));
        assertEquals(1, plan(null, "p", "q").phases.get("queue").size());

        schedule("non_concurrent#!#p");
        ConcurrentPlan p = plan(null, "p", "q");
        assertEquals(Arrays.asList(Arrays.asList("p")), p.phases.get("serial"));
        assertEquals(Arrays.asList(Arrays.asList("q")), p.phases.get("queue"));
    }

    @Test
    void scheduleAndNamesPickThePhase() throws IOException {
        schedule("# comment", "", "  first #!# f1  ", "LAST#!#l1", "  # indented comment", "last\t#!#\tl2");
        ConcurrentPlan p = plan(null, "f1", "l1", "l2", "0_init", "z_end", "x");
        assertEquals(Arrays.asList(Arrays.asList("0_init"), Arrays.asList("f1")), p.phases.get("first"));
        assertEquals(Arrays.asList(Arrays.asList("l1"), Arrays.asList("l2"), Arrays.asList("z_end")), p.phases.get("last"));
        assertEquals(Arrays.asList(Arrays.asList("x")), p.phases.get("queue"));
    }

    @Test
    void commentedExamplesGiveNoEntries() throws IOException {
        schedule("# first#!#f1", "#   last#!#l1");
        ConcurrentPlan p = plan(null, "f1", "l1");
        assertEquals(2, p.phases.get("queue").size());
    }

    @Test
    void groupsFileChainsUnitsOnOneRunner() throws IOException {
        File groups = new File(tmp, "concurrent_groups");
        Files.write(groups.toPath(), Arrays.asList("b\tc", "# comment"));
        ConcurrentPlan p = plan(groups, "a", "b", "c");
        assertEquals(Arrays.asList(Arrays.asList("b", "c"), Arrays.asList("a")), p.phases.get("queue"));
    }

    @Test
    void aUnitUnderTwoTagsIsAnError() throws IOException {
        schedule("first#!#a-vu-prepare", "non_concurrent#!#a-vu-verify");
        String m = planError("a-vu-prepare", "a-vu-verify");
        assertTrue(m.contains("line 2") && m.contains("under both first and non_concurrent"), m);
    }

    @Test
    void anEntryThatNamesNoFileIsAnError() throws IOException {
        schedule("first#!#nosuchfile");
        String m = planError("a");
        assertTrue(m.contains("line 1") && m.contains("nosuchfile"), m);
    }

    @Test
    void anUnknownTagIsAnError() throws IOException {
        schedule("# comment", "frist#!#a");
        String m = planError("a");
        assertTrue(m.contains("line 2") && m.contains("unknown tag 'frist'"), m);
    }

    @Test
    void aTagWithoutANameIsAnError() throws IOException {
        schedule("last#!#");
        String m = planError("a");
        assertTrue(m.contains("line 1") && m.contains("no test name"), m);
    }

    @Test
    void aLineWithoutTheSeparatorIsAnError() throws IOException {
        schedule("first a");
        String m = planError("a");
        assertTrue(m.contains("line 1") && m.contains("<tag>#!#<test name>"), m);
    }

    @Test
    void twoNamesOnOneLineAreAnError() throws IOException {
        schedule("first#!#a b", "last#!#a#!#b");
        String m = planError("a", "b");
        assertTrue(m.contains("line 1") && m.contains("line 2") && m.contains("one test name per line"), m);
    }

    @Test
    void aHashAfterTheTagIsNotAComment() throws IOException {
        schedule("first#!#a # not a comment");
        String m = planError("a");
        assertTrue(m.contains("line 1") && m.contains("one test name per line"), m);
    }

    // the poison statements of ConcurrentRun: each object they create has a statement that drops it, and no
    // drop statement names an object without the prefix concurrent_poison_
    @Test
    void everyPoisonObjectIsDroppedAndOnlyPoisonObjectsAre() {
        List<String> create = new ArrayList<>(Arrays.asList(ConcurrentRun.POISON_SERVER));
        create.addAll(ConcurrentRun.dbCreate());
        create.addAll(Arrays.asList(ConcurrentRun.POISON_PG));
        List<String> drop = new ArrayList<>(ConcurrentRun.dbClean());
        drop.addAll(Arrays.asList(ConcurrentRun.CLEAN_SERVER));
        drop.addAll(Arrays.asList(ConcurrentRun.CLEAN_PG));
        Pattern made = Pattern.compile("^CREATE (\\w+) (?:(\\w+)\\.)?(\\w+)");
        for (String c : create) {
            Matcher m = made.matcher(c);
            if (!m.find()) continue;   // ALTER ... ADD MEMBER, EXEC sp_addextendedproperty
            assertTrue(m.group(3).startsWith("concurrent_poison_"), c);
            // CREATE <kind> [x.]n needs DROP <kind> [IF EXISTS] [x.]n of the same kind, and of the same schema when it has one
            Pattern dropper = Pattern.compile("^DROP " + m.group(1) + " (?:IF EXISTS )?"
                    + (m.group(2) == null ? "" : m.group(2) + "\\.") + m.group(3) + "$");
            assertTrue(drop.stream().anyMatch(d -> dropper.matcher(d).find()), "nothing drops " + c);
        }
        Pattern gone = Pattern.compile("^DROP \\w+ (?:IF EXISTS )?(?:\\w+\\.)?(\\w+)");
        for (String d : drop) {
            Matcher m = gone.matcher(d);
            if (m.find()) assertTrue(m.group(1).startsWith("concurrent_poison_"), d);
            else assertTrue(d.contains("concurrent_poison_"), d);   // ALTER ... DROP MEMBER
        }
    }

    // the time bound of unpoison() in the shutdown hook: a deadline in the past runs no statement and opens no connection
    @Test
    void execStopsAtItsDeadline() {
        List<String> r = ConcurrentRun.exec("jdbc:none", Arrays.asList("a", "b"), System.currentTimeMillis() - 1);
        assertEquals(Collections.singletonList("time bound reached: 2 statement(s) not run"), r);
    }

    // in single-db mode the poison has no database (it would take the one user database) and no login option that names it
    @Test
    void singleDbModeHasNoPoisonDatabase() {
        String multi = String.join("\n", ConcurrentRun.serverCreate(false));
        assertTrue(multi.contains("CREATE DATABASE concurrent_poison_db") && multi.contains("DEFAULT_DATABASE = concurrent_poison_db"), multi);
        String single = String.join("\n", ConcurrentRun.serverCreate(true));
        assertTrue(single.contains("CREATE LOGIN concurrent_poison_login2") && !single.contains("DATABASE"), single);
    }

    // the scan of a queue-phase test's output for poison objects
    @Test
    void poisonInTheOutputIsFoundByNameInAnyCase() throws IOException {
        assertNull(ConcurrentRun.poisonFailure("t", "name\n--\nmaster\ntempdb\n"));
        String m = ConcurrentRun.poisonFailure("t", "a\nCONCURRENT_POISON_DB\nconcurrent_poison_db\nx#concurrent_poison_t#!#y\n");
        assertEquals("t: output shows poison objects (concurrent_poison_db, concurrent_poison_t): the test reads server-wide or "
                + "database-wide state; filter to its own names or list it as non_concurrent in concurrent_schedule", m);
        File out = new File(tmp, "out.out");
        Files.write(out.toPath(), "a\n\u00e9\n#concurrent_poison_t#\n".getBytes(StandardCharsets.ISO_8859_1));
        assertEquals(ConcurrentRun.poisonFailure("t", "#concurrent_poison_t#"), ConcurrentRun.poisonFailure("t", out));
        StringBuilder many = new StringBuilder();
        for (int i = 0; i < 7; i++) many.append(ConcurrentRun.POISON_PREFIX).append(i).append('\n');
        String n = ConcurrentRun.poisonFailure("t", many.toString());
        assertTrue(n.contains("concurrent_poison_4, ...)") && !n.contains("concurrent_poison_5"), n);
    }
}

package com.sqlsamples;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;

import static org.junit.jupiter.api.Assertions.assertEquals;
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
}

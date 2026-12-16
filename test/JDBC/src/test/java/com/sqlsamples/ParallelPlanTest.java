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

// ParallelPlan on a small input tree; needs no engine
public class ParallelPlanTest {
    @TempDir
    File tmp;
    File input, lists;
    String savedInputPath;

    @BeforeEach
    void setUp() {
        input = new File(tmp, "input");
        lists = new File(tmp, "lists");
        input.mkdirs();
        lists.mkdirs();
        savedInputPath = Config.inputFilesDirectoryPath;
        Config.inputFilesDirectoryPath = input.getPath();
    }

    @AfterEach
    void tearDown() {
        Config.inputFilesDirectoryPath = savedInputPath;
    }

    // plans the files <name>.sql, creating each one that does not exist yet
    ParallelPlan plan(File groups, String... names) throws IOException {
        Map<String, String> paths = new HashMap<>();
        for (String n : names) {
            File f = new File(input, n + ".sql");
            if (!f.exists()) Files.write(f.toPath(), Arrays.asList("select 1"));
            paths.put(n, f.getAbsolutePath());
        }
        return new ParallelPlan(Arrays.asList(names), paths, lists, groups);
    }

    void write(String name, String... lines) throws IOException {
        Files.write(new File(lists, name).toPath(), Arrays.asList(lines));
    }

    @Test
    void prefixAndFamilyFilesShareAUnitAndTheQueueStartsWithTheLargest() throws IOException {
        ParallelPlan p = plan(null, "b", "a-vu-prepare", "a-vu-verify", "c", "c-dep-x", "c-dep-y");
        assertEquals(Arrays.asList(Arrays.asList("c", "c-dep-x", "c-dep-y"), Arrays.asList("a-vu-prepare", "a-vu-verify"),
                Arrays.asList("b")), p.phases.get("queue"));
    }

    @Test
    void includeJoinsUnitsUnlessOneRunsAlone() throws IOException {
        Files.write(new File(input, "p.sql").toPath(), Arrays.asList("include#!#" + new File(input, "q.sql").getAbsolutePath()));
        assertEquals(1, plan(null, "p", "q").phases.get("queue").size());

        write("non_concurrent_tests", "p");
        ParallelPlan p = plan(null, "p", "q");
        assertEquals(Arrays.asList(Arrays.asList("p")), p.phases.get("serial"));
        assertEquals(Arrays.asList(Arrays.asList("q")), p.phases.get("queue"));
    }

    @Test
    void listsAndNamesPickThePhase() throws IOException {
        write("parallel_first", "f1");
        write("parallel_last", "l1");
        ParallelPlan p = plan(null, "f1", "l1", "0_init", "z_end", "x");
        assertEquals(Arrays.asList(Arrays.asList("0_init"), Arrays.asList("f1")), p.phases.get("first"));
        assertEquals(Arrays.asList(Arrays.asList("l1"), Arrays.asList("z_end")), p.phases.get("last"));
        assertEquals(Arrays.asList(Arrays.asList("x")), p.phases.get("queue"));
    }

    @Test
    void groupsFileChainsUnitsOnOneRunner() throws IOException {
        File groups = new File(lists, "parallel_groups");
        Files.write(groups.toPath(), Arrays.asList("b\tc", "# comment"));
        ParallelPlan p = plan(groups, "a", "b", "c");
        assertEquals(Arrays.asList(Arrays.asList("b", "c"), Arrays.asList("a")), p.phases.get("queue"));
    }

    @Test
    void conflictsAndTyposAreErrors() throws IOException {
        write("parallel_first", "a-vu-prepare");
        write("non_concurrent_tests", "a-vu-verify");
        assertThrows(IllegalStateException.class, () -> plan(null, "a-vu-prepare", "a-vu-verify"));
        write("parallel_first", "nosuchfile");
        write("non_concurrent_tests");
        assertThrows(IllegalStateException.class, () -> plan(null, "a"));
    }
}

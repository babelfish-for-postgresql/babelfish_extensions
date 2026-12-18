package com.sqlsamples;

import java.io.IOException;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;

import static java.nio.file.StandardOpenOption.APPEND;
import static java.nio.file.StandardOpenOption.CREATE;
import static java.nio.file.StandardOpenOption.WRITE;

/*
 * Shared work queue for N runner JVMs on one engine (queue mode).
 *
 * Off unless CONCURRENT_QUEUE (environment variable or system property) names the
 * queue file Q. Q is UTF-8, one unit per line; a line is the unit's jdbc_schedule
 * entries in run order, separated by TAB. Q is read once per JVM, so whoever
 * writes it must write it in full before the runners start. Q.next, Q.stop and
 * Q.log.* must not be left over from an earlier run (the counter would go on).
 *
 * A JVM claims the next unit under an exclusive FileChannel.lock() on Q.lock: it
 * reads Q.next (ASCII integer, missing or empty = 0) and writes back value + 1.
 * An index >= the line count means the queue is empty. A claimed unit is not
 * queued again if its runner dies; the caller checks Q.log.* for that. After each
 * unit a line "unit<TAB>start_ms<TAB>end_ms<TAB>pass|fail" goes to Q.log.<pid>,
 * where unit is the line's first entry.
 *
 * After a server crash (08S01) a runner writes Q.stop and no JVM claims another
 * unit, as a serial run stops the whole run (System.exit).
 */
final class ConcurrentQueue {

    /* Thrown instead of System.exit in queue mode: fails one unit, the JVM goes on. */
    static final class UnitAbort extends RuntimeException {
        UnitAbort(String msg) {
            super(msg);
        }
    }

    private static final String path = Config.setting("CONCURRENT_QUEUE");
    private static List<String> lines = null;

    private ConcurrentQueue() {}

    static boolean enabled() {
        return path != null;
    }

    static synchronized List<String> lines() throws IOException {
        if (lines == null) lines = Files.readAllLines(Paths.get(path));
        return lines;
    }

    /* The schedule entries of one queue line, filtered like schedule lines. */
    static List<String> entries(String line) {
        List<String> e = new ArrayList<>();
        for (String s : line.split("\t")) {
            if (!s.startsWith("#") && s.trim().length() > 0) e.add(s);
        }
        return e;
    }

    static String unitName(String line) {
        List<String> e = entries(line);
        return e.isEmpty() ? "" : e.get(0);
    }

    /* Claim the next unit: its line index, or -1 when the queue is empty or stopped. */
    static synchronized int claim() throws IOException {
        int count = lines().size();
        try (FileChannel lc = FileChannel.open(Paths.get(path + ".lock"), CREATE, WRITE);
             FileLock fl = lc.lock()) {
            Path next = Paths.get(path + ".next");
            String s = Files.exists(next) ? new String(Files.readAllBytes(next), StandardCharsets.US_ASCII).trim() : "";
            int idx;
            try {
                idx = s.isEmpty() ? 0 : Integer.parseInt(s);
            } catch (NumberFormatException e) {
                throw new IOException("ConcurrentQueue: bad " + next + ": '" + s + "'");
            }
            if (idx >= count || Files.exists(Paths.get(path + ".stop"))) return -1;
            // the value only grows, so a write at offset 0 needs no truncate, and a kill
            // cannot leave the file empty
            Files.write(next, Integer.toString(idx + 1).getBytes(StandardCharsets.US_ASCII), CREATE, WRITE);
            return idx;
        }
    }

    /* Stop the queue for every JVM (server crash); the reason goes to Q.stop. */
    static void stop(String why) {
        append(path + ".stop", ProcessHandle.current().pid() + "\t" + why + "\n");
    }

    static void log(String unit, long startMs, long endMs, boolean pass) {
        append(path + ".log." + ProcessHandle.current().pid(),
                unit + "\t" + startMs + "\t" + endMs + "\t" + (pass ? "pass" : "fail") + "\n");
    }

    private static void append(String file, String text) {
        try {
            Files.writeString(Paths.get(file), text, CREATE, APPEND);
        } catch (IOException e) {
            System.out.println("ConcurrentQueue: cannot write " + file + ": " + e.getMessage());
        }
    }
}

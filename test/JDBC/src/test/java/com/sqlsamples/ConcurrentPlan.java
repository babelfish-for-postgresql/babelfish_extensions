package com.sqlsamples;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.*;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/*
 * Splits the files of one run into the phases of a concurrent run: first (one JVM),
 * queue (units claimed by N JVMs, see ConcurrentQueue), serial and last (one JVM
 * each).
 *
 * A unit is the set of files that must run in one JVM, in runner order:
 *  - files with the same prefix (prepare/verify/cleanup, getFileNamePrefix);
 *  - prefixes of one dep/common family (X-dep-..., X_common..., when the base
 *    X or a sibling is also present);
 *  - units that include#!# each other's files or the same file, directly or
 *    through files that do not run themselves;
 *  - the units named on one line of the groups file (a chain, rarely needed:
 *    files that must run one after the other on one runner although nothing
 *    in them says so).
 *
 * The schedule file concurrent_schedule, in the style of jdbc_schedule: one entry per line,
 * <tag>#!#<test name>; a line starting with '#' is a comment. The tags (case-insensitive):
 *  - first and last: run before and after everything else;
 *  - non_concurrent: run after the queue, with nothing else running.
 * An entry puts its prefix/family unit in that phase. A unit not scheduled
 * whose file names start with 0_ or 1_ goes to first and with z_ to last (they
 * sort first and last in a serial run). Every other unit goes to the queue, the
 * unit with the most files first, so the long units start early; units with the
 * same number of files are ordered by name. With no schedule file every unit goes
 * to the queue.
 * A unit in first, serial or last runs with nothing else running, so it is not
 * joined with other units through include#!#.
 * Every file lands in exactly one phase; any conflict throws, and so does a
 * schedule or groups entry that names no file under the input directory (a typo),
 * a line that is not <tag>#!#<test name> (no #!#, unknown tag, no name, several names).
 */
final class ConcurrentPlan {

    static final String[] PHASES = {"first", "queue", "serial", "last"};
    private static final Pattern FAMILY = Pattern.compile("(?i)^(.+?)[-_](?:dep|common)(?:[-_].*)?$");

    /* units per phase, each unit its files in runner order; queue: most files first */
    final Map<String, List<List<String>>> phases = new LinkedHashMap<>();
    final Map<String, String> unitName = new HashMap<>();     // file -> unit
    final List<String> notes = new ArrayList<>();
    int files = 0;

    /*
     * liveIn: the files the run runs, in runner order (ignored files removed);
     * paths: file -> path; schedule: the concurrent_schedule file (may not exist);
     * groups: the groups file, or null for none.
     */
    ConcurrentPlan(List<String> liveIn, Map<String, String> paths, File schedule, File groups) throws IOException {
        // a name found in two directories runs twice in one runner call: keep one entry
        LinkedHashSet<String> liveSet = new LinkedHashSet<>(liveIn);
        if (liveSet.size() != liveIn.size())
            notes.add((liveIn.size() - liveSet.size()) + " file name(s) found more than once under the input directory; each runs as one entry");
        List<String> live = new ArrayList<>(liveSet);
        files = live.size();
        List<String> errors = new ArrayList<>();
        Set<String> inTree = names(new File(Config.inputFilesDirectoryPath));

        // 1. base units: the files of one prefix, and the prefixes of a dep/common family
        Set<String> prefixes = new TreeSet<>();
        for (String f : live) prefixes.add(TestQueryFile.getFileNamePrefix(f));
        Map<String, List<String>> members = new TreeMap<>();
        for (String px : prefixes) {
            Matcher m = FAMILY.matcher(px);
            members.computeIfAbsent(m.matches() ? m.group(1) : px, k -> new ArrayList<>()).add(px);
        }
        Map<String, String> unitOfPrefix = new HashMap<>();
        for (Map.Entry<String, List<String>> e : members.entrySet()) {
            List<String> ps = e.getValue();
            String u = ps.size() == 1 ? ps.get(0) : e.getKey();
            for (String px : ps) unitOfPrefix.put(px, u);
        }
        Map<String, String> baseUnit = new HashMap<>();
        Map<String, List<String>> filesOf = new TreeMap<>();
        for (String f : live) {
            String u = unitOfPrefix.get(TestQueryFile.getFileNamePrefix(f));
            baseUnit.put(f, u);
            filesOf.computeIfAbsent(u, k -> new ArrayList<>()).add(f);
        }

        // 2. the phase of each base unit: from the schedule file, else from its file names
        Map<String, String> phaseOfBase = new HashMap<>();
        Map<String, String> tagOfBase = new HashMap<>();
        Set<String> listed = new HashSet<>();
        if (!schedule.isFile()) {
            notes.add("no concurrent_schedule at " + schedule + ": every unit goes to the queue");
        } else {
            for (String[] en : readSchedule(schedule, errors)) {   // {phase, tag, name, "line N"}
                String e = en[2], where = schedule.getName() + " line " + en[3];
                if (!liveSet.contains(e)) {
                    if (inTree.contains(e)) notes.add(where + ": " + e + " is not scheduled in this run; skipped");
                    else errors.add(where + ": entry " + e + " names no test file (names have no extension)");
                    continue;
                }
                listed.add(e);
                String u = baseUnit.get(e);
                String was = phaseOfBase.put(u, en[0]);
                String wasTag = tagOfBase.put(u, en[1]);
                if (was != null && !was.equals(en[0]))
                    errors.add(where + ": unit " + u + " (" + filesOf.get(u).size() + " files) is under both " + wasTag + " and " + en[1]);
            }
        }
        // a serial run sorts 0_/1_ files first and z_ files last: keep them there when the schedule does not name them
        for (Map.Entry<String, List<String>> e : filesOf.entrySet()) {
            if (phaseOfBase.containsKey(e.getKey())) continue;
            for (String f : e.getValue()) {
                String ph = f.matches("[01]_.*") ? "first" : f.startsWith("z_") ? "last" : null;
                if (ph == null) continue;
                phaseOfBase.put(e.getKey(), ph);
                notes.add("unit " + e.getKey() + ": not listed, runs " + ph + " by its name " + f);
                break;
            }
        }

        // 3. units: base units joined through include#!# (a node per unit, and per included
        // file that does not run itself, whose own includes are followed too) and through
        // groups-file lines. A base unit with a phase is not joined through include#!#.
        // Includes resolve against the working directory, as the runner does.
        Map<String, String> unitOfPath = new HashMap<>();
        Deque<String> todo = new ArrayDeque<>();
        for (String f : live) {
            String ap = paths.get(f);
            if (ap == null) continue;
            unitOfPath.put(canon(ap), baseUnit.get(f));
            todo.add(canon(ap));
        }
        Map<String, String> parent = new HashMap<>();
        Set<String> scanned = new HashSet<>();
        while (!todo.isEmpty()) {
            String from = todo.poll();
            if (!scanned.add(from) || !new File(from).isFile()) continue;
            for (String inc : includes(Paths.get(from))) {
                String to = canon(inc);
                String a = unitOfPath.getOrDefault(from, "path:" + from), b = unitOfPath.getOrDefault(to, "path:" + to);
                if (!phaseOfBase.containsKey(a) && !phaseOfBase.containsKey(b)) union(parent, a, b);
                todo.add(to);
            }
        }
        if (groups != null) {
            int n = 0;
            for (List<String> line : readList(groups)) {
                String head = null;   // base unit of the first entry that runs
                for (String e : line) {
                    if (liveSet.contains(e)) {
                        if (head == null) {
                            head = baseUnit.get(e);
                            n++;
                        }
                        union(parent, head, baseUnit.get(e));
                    } else if (!inTree.contains(e)) {
                        errors.add(groups.getName() + ": entry " + e + " names no test file (names have no extension)");
                    }
                }
            }
            notes.add("groups file " + groups + ": " + n + " group(s) with files in this run");
        }
        Map<String, TreeSet<String>> sets = new HashMap<>();
        for (String u : filesOf.keySet()) sets.computeIfAbsent(find(parent, u), k -> new TreeSet<>()).add(u);
        Map<String, String> unitOfBase = new HashMap<>();
        for (TreeSet<String> s : sets.values()) for (String u : s) unitOfBase.put(u, s.first());
        Map<String, List<String>> units = new TreeMap<>();
        for (String f : live) {
            unitName.put(f, unitOfBase.get(baseUnit.get(f)));
            units.computeIfAbsent(unitName.get(f), k -> new ArrayList<>()).add(f);
        }
        for (List<String> es : units.values()) es.sort(TestQueryFile.RUNNER_ORDER);

        // 4. the phase of each unit: that of its base units
        Map<String, String> phaseOfUnit = new HashMap<>();
        for (Map.Entry<String, String> e : phaseOfBase.entrySet()) {
            String u = unitOfBase.get(e.getKey());
            String was = phaseOfUnit.put(u, e.getValue());
            if (was != null && !was.equals(e.getValue()))
                errors.add("unit " + u + " (" + units.get(u).size() + " files) goes to both " + was + " and " + e.getValue());
        }
        if (!errors.isEmpty())
            throw new IllegalStateException("concurrent schedule " + schedule + ":\n  " + String.join("\n  ", errors));
        for (Map.Entry<String, String> e : phaseOfUnit.entrySet()) {
            List<String> pulled = new ArrayList<>();
            for (String f : units.get(e.getKey())) if (!listed.contains(f)) pulled.add(f);
            if (!pulled.isEmpty() && pulled.size() < units.get(e.getKey()).size())
                notes.add("unit " + e.getKey() + " (" + e.getValue() + "): not listed, pulled in with it: " + String.join(" ", pulled));
        }

        for (String ph : PHASES) phases.put(ph, new ArrayList<>());
        List<String> queue = new ArrayList<>();
        for (String u : units.keySet()) {
            String ph = phaseOfUnit.get(u);
            if (ph == null) queue.add(u);
            else phases.get(ph).add(units.get(u));
        }
        // Known limit: the file count does not see a file that is slow on its own; a few units
        // that take much longer than their size suggests can start late and end the queue.
        queue.sort(Comparator.comparing((String u) -> -units.get(u).size()).thenComparing(Comparator.naturalOrder()));
        for (String u : queue) phases.get("queue").add(units.get(u));

        // 5. every file exactly once
        Map<String, Integer> seen = new HashMap<>();
        for (List<List<String>> us : phases.values())
            for (List<String> u : us) for (String f : u) seen.merge(f, 1, Integer::sum);
        List<String> bad = new ArrayList<>();
        for (String f : live) if (seen.getOrDefault(f, 0) != 1) bad.add(f + " x" + seen.getOrDefault(f, 0));
        for (String f : seen.keySet()) if (!liveSet.contains(f)) bad.add(f + " (not live)");
        if (!bad.isEmpty())
            throw new IllegalStateException("concurrent plan: files not placed exactly once: " + String.join(", ", bad));
    }

    int phaseFiles(String phase) {
        int n = 0;
        for (List<String> u : phases.get(phase)) n += u.size();
        return n;
    }

    /* Q (ConcurrentQueue format) and the static schedules phase_<name> (one entry per line). */
    void write(File dir) throws IOException {
        dir.mkdirs();
        List<String> q = new ArrayList<>();
        for (List<String> u : phases.get("queue")) q.add(String.join("\t", u));
        Files.write(new File(dir, "Q").toPath(), q);
        for (String ph : new String[] {"first", "serial", "last"}) {
            List<String> s = new ArrayList<>();
            s.add("# concurrent run, phase " + ph + ": generated by ConcurrentPlan");
            for (List<String> u : phases.get(ph)) s.addAll(u);
            Files.write(new File(dir, "phase_" + ph).toPath(), s);
        }
        Files.write(new File(dir, "plan.txt").toPath(), summary());
    }

    List<String> summary() {
        List<String> out = new ArrayList<>();
        out.add(String.format("files %d, units %d; queue order: most files first, ties by unit name", files, unitName.values().stream().distinct().count()));
        for (String ph : PHASES) {
            List<List<String>> us = phases.get(ph);
            String longest = ph.equals("queue") && !us.isEmpty()
                    ? String.format(" (largest unit %d files: %s)", us.get(0).size(), unitName.get(us.get(0).get(0))) : "";
            out.add(String.format("%-6s %4d units %5d files%s", ph, us.size(), phaseFiles(ph), longest));
        }
        for (String n : notes) out.add("note: " + n);
        return out;
    }

    /* The groups file: one line per chain, entries TAB- or space-separated; '#' starts a comment. */
    static List<List<String>> readList(File f) throws IOException {
        List<List<String>> out = new ArrayList<>();
        for (String l : Files.readAllLines(f.toPath())) {
            int h = l.indexOf('#');
            String t = (h < 0 ? l : l.substring(0, h)).trim();
            if (!t.isEmpty()) out.add(Arrays.asList(t.split("[\\t ]+")));
        }
        return out;
    }

    /*
     * The entries of a concurrent_schedule file as {phase, tag, name, line number}. A line is
     * <tag>#!#<test name>; a line whose first character (after blanks) is '#' is a comment and
     * blank lines are ignored. A line that is not of this form adds an error that names the line.
     */
    static List<String[]> readSchedule(File f, List<String> errors) throws IOException {
        List<String[]> out = new ArrayList<>();
        List<String> lines = Files.readAllLines(f.toPath());
        for (int i = 0; i < lines.size(); i++) {
            String t = lines.get(i).trim();
            if (t.isEmpty() || t.startsWith("#")) continue;
            String where = f.getName() + " line " + (i + 1);
            int sep = t.indexOf("#!#");
            if (sep < 0) {
                errors.add(where + ": expected <tag>#!#<test name>, found '" + t + "'");
                continue;
            }
            String rawTag = t.substring(0, sep).trim(), name = t.substring(sep + 3).trim();
            String tag = rawTag.toLowerCase(Locale.ROOT);
            String phase = tag.equals("first") ? "first" : tag.equals("non_concurrent") ? "serial" : tag.equals("last") ? "last" : null;
            if (phase == null) errors.add(where + ": unknown tag '" + rawTag + "' (use first, non_concurrent or last)");
            else if (name.isEmpty()) errors.add(where + ": tag '" + rawTag + "' has no test name");
            else if (name.matches(".*(\\s|#!#).*")) errors.add(where + ": one test name per line, found '" + name + "'");
            else out.add(new String[] {phase, tag, name, String.valueOf(i + 1)});
        }
        return out;
    }

    /* Test names (file names without extension) under dir, as createTestFilesListUtil finds them. */
    static Set<String> names(File dir) {
        Set<String> out = new HashSet<>();
        File[] fs = dir.listFiles();
        if (fs == null) return out;
        for (File f : fs) {
            if (f.getName().startsWith(".")) continue;
            if (f.isDirectory()) out.addAll(names(f));
            else out.add(f.getName().replaceFirst("[.][^.]+$", ""));
        }
        return out;
    }

    static List<String> includes(Path p) throws IOException {
        List<String> out = new ArrayList<>();
        for (String l : Files.readAllLines(p, StandardCharsets.ISO_8859_1)) {
            String t = l.trim();
            if (t.regionMatches(true, 0, "include#!#", 0, 10)) out.add(t.substring(10).trim());
        }
        return out;
    }

    static String canon(String p) {
        try {
            return new File(p).getCanonicalPath();
        } catch (IOException e) {
            return new File(p).getAbsolutePath();
        }
    }

    static String find(Map<String, String> parent, String x) {
        String r = x;
        while (parent.containsKey(r)) r = parent.get(r);
        return r;
    }

    static void union(Map<String, String> parent, String a, String b) {
        String ra = find(parent, a), rb = find(parent, b);
        if (!ra.equals(rb)) parent.put(ra, rb);
    }
}

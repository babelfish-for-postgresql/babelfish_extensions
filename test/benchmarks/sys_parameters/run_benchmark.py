#!/usr/bin/env python3
"""Non-gating benchmark: C implementation of sys.all_parameters / sys.parameters
against copies of the legacy SQL views and sp_procedure_params_100_managed.

For each corpus size the script recreates the T-SQL database bbfbench, loads
the routines from gen_routines.py, installs legacy_objects.sql and harness.sql,
checks that the new and legacy views return the same rows, and then measures:

  scan     count(*) and SELECT * on sys.all_parameters and sys.parameters
  filter   SELECT * ... WHERE object_id = <target> on both views
  func     SELECT * FROM sys.babelfish_get_parameters(m, <target>)
  exec     EXEC sys.sp_procedure_params_100_managed for the target procedure
  explain  EXPLAIN (COSTS OFF) of the new views and the lookup
  memory   memory of one full scan in a new session
  e2e      wall time of a sqlcmd process for SELECT * and EXEC (client side)

Timings of scan/filter/func run in the T-SQL session inside a PL/pgSQL loop
that fetches every row (bbf_time_query); exec runs in a T-SQL WHILE loop. Both
use clock_timestamp() on the server, so they exclude login and client time.

DROP DATABASE bbfbench runs at the start of each size. Run this only on a
scratch cluster (see setup_scratch_cluster.sh), never on a shared server.

Example:
  ./run_benchmark.py --prefix /tmp/bbf_t41/pg --pg-host /tmp/bbf_bench \\
      --pg-port 5491 --tds-port 14331 --sizes 1000,5000 --out /tmp/bbf_bench/report.md
"""

import argparse
import os
import platform
import statistics
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DB = "bbfbench"
TARGET = "bench_target_proc"
SCENARIOS = [
    "scan count(*) all_parameters", "scan SELECT * all_parameters",
    "scan count(*) parameters", "scan SELECT * parameters",
    "filter all_parameters object_id", "filter parameters object_id",
    "func babelfish_get_parameters(0, oid)", "func babelfish_get_parameters(1, oid)",
]
EXEC_AUTO = "EXEC sp_procedure_params_100_managed (plan_cache_mode auto)"
EXEC_CUSTOM = "EXEC sp_procedure_params_100_managed (force_custom_plan)"
SCENARIOS += [EXEC_AUTO, EXEC_CUSTOM]
REF_SPROC_VIEW = "reference: sys.sp_sproc_columns_view, same filter as the procedure, constants"


def lit(s):
    """T-SQL string literal."""
    return "'" + s.replace("'", "''") + "'"


class Bench:
    def __init__(self, a):
        self.a = a
        self.psql_cmd = [os.path.join(a.prefix, "bin", "psql"), "-h", a.pg_host,
                         "-p", str(a.pg_port), "-U", a.user, "-d", "babelfish_db",
                         "-v", "ON_ERROR_STOP=1", "-X", "-q"]
        self.sqlcmd_base = ["sqlcmd", "-N", "o", "-C", "-S", "127.0.0.1,%d" % a.tds_port,
                            "-U", a.user, "-P", a.password, "-b"]

    def log(self, msg):
        print("[%s] %s" % (time.strftime("%H:%M:%S"), msg), file=sys.stderr, flush=True)

    def psql(self, sql=None, file=None, tuples=True):
        cmd = list(self.psql_cmd)
        if tuples:
            cmd += ["-At", "-F", "|"]
        if file:
            cmd += ["-f", file]
        if sql:
            cmd += ["-c", sql]
        return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout

    def sqlcmd(self, query=None, db=DB, infile=None, out=None):
        cmd = list(self.sqlcmd_base) + ["-d", db, "-h", "-1", "-W"]
        if infile:
            cmd += ["-i", infile]
        else:
            cmd += ["-Q", "SET NOCOUNT ON; " + query]
        if out:
            cmd += ["-o", out]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0 or "Msg " in r.stdout:
            raise RuntimeError("sqlcmd failed: %s\n%s%s" % (query or infile, r.stdout, r.stderr))
        return r.stdout

    # ------------------------------------------------------------------ setup
    def setup(self, n):
        self.log("n=%d: recreate database %s" % (n, DB))
        self.sqlcmd("IF DB_ID('%s') IS NOT NULL DROP DATABASE %s; CREATE DATABASE %s" % (DB, DB, DB),
                    db="master")
        work = self.a.workdir
        os.makedirs(work, exist_ok=True)
        script = os.path.join(work, "routines_%d.sql" % n)
        with open(script, "w") as f:
            subprocess.run([sys.executable, os.path.join(HERE, "gen_routines.py"), str(n),
                            "--seed", str(self.a.seed)], check=True, stdout=f)
        self.log("n=%d: create routines" % n)
        t0 = time.time()
        self.sqlcmd(infile=script, out=os.path.join(work, "routines_%d.log" % n))
        with open(os.path.join(work, "routines_%d.log" % n)) as f:
            if "Msg " in f.read():
                raise RuntimeError("errors while creating routines; see routines_%d.log" % n)
        self.load_seconds = time.time() - t0
        self.psql(file=os.path.join(HERE, "legacy_objects.sql"))
        self.psql(file=os.path.join(HERE, "harness.sql"))
        if not self.a.skip_timings:
            self.psql("DELETE FROM bbf_bench.results WHERE n_routines = %d" % n)
        self.psql("DELETE FROM bbf_bench.memory WHERE n_routines = %d" % n)
        self.oid = int(self.sqlcmd("SELECT object_id('dbo.%s')" % TARGET).split()[0])
        self.psql("ANALYZE pg_catalog.pg_proc, pg_catalog.pg_type, sys.babelfish_identifier_mapping",
                  tuples=False)

    def corpus_stats(self, n):
        q = ("SELECT (SELECT count(*) FROM sys.objects WHERE type IN ('P','FN','TF','IF')),"
             " (SELECT count(DISTINCT object_id) FROM sys.parameters),"
             " (SELECT count(*) FROM sys.all_parameters), (SELECT count(*) FROM sys.parameters),"
             " (SELECT count(*) FROM sys.all_parameters WHERE object_id = %d)" % self.oid)
        v = [int(x) for x in self.sqlcmd(q).split()]
        return {"routines": v[0], "routines_with_rows": v[1], "all_rows": v[2],
                "user_rows": v[3], "target_rows": v[4]}

    def check_equal(self):
        """Same rows on both sides: multiset difference in both directions is empty."""
        res = {}
        for new, old in (("sys.all_parameters", "bbfbench_dbo.all_parameters_legacy"),
                         ("sys.parameters", "bbfbench_dbo.parameters_legacy")):
            d = int(self.sqlcmd("SELECT dbo.bbf_except_all('SELECT * FROM %s', 'SELECT * FROM %s')"
                                % (new, old)).split()[0])
            res[new] = d
            if d != 0:
                raise RuntimeError("new and legacy differ for %s: %d rows" % (new, d))
        return res

    # ----------------------------------------------------------------- timing
    def time_query(self, n, scenario, impl, sql, iters, warmup):
        self.sqlcmd("SELECT dbo.bbf_time_query(%d, %s, %s, %s, %d, %d)"
                    % (n, lit(scenario), lit(impl), lit(sql), iters, warmup))

    def time_exec(self, n, scenario, impl, proc, iters, warmup, plan_cache_mode="auto"):
        q = """DECLARE @x varchar(100) = pg_catalog.set_config('plan_cache_mode', '%s', 'false');
DECLARE @i int = 0, @t0 bigint, @r int;
WHILE @i < %d
BEGIN
    SET @t0 = dbo.bbf_now_us();
    EXEC %s @procedure_name = N'%s', @procedure_schema = N'dbo';
    SET @i = @i + 1;
    IF @i > %d SET @r = dbo.bbf_record(%d, '%s', '%s', @i - %d, dbo.bbf_now_us() - @t0);
END""" % (plan_cache_mode, warmup + iters, proc, TARGET, warmup, n, scenario, impl, warmup)
        self.sqlcmd(q, out=os.devnull)

    def run_timings(self, n):
        a = self.a
        oid = self.oid
        pairs = [
            ("scan count(*) all_parameters", "SELECT count(*) FROM sys.all_parameters",
             "SELECT count(*) FROM bbfbench_dbo.all_parameters_legacy", a.iters_scan),
            ("scan SELECT * all_parameters", "SELECT * FROM sys.all_parameters",
             "SELECT * FROM bbfbench_dbo.all_parameters_legacy", a.iters_scan),
            ("scan count(*) parameters", "SELECT count(*) FROM sys.parameters",
             "SELECT count(*) FROM bbfbench_dbo.parameters_legacy", a.iters_scan),
            ("scan SELECT * parameters", "SELECT * FROM sys.parameters",
             "SELECT * FROM bbfbench_dbo.parameters_legacy", a.iters_scan),
            ("filter all_parameters object_id",
             "SELECT * FROM sys.all_parameters WHERE object_id = %d" % oid,
             "SELECT * FROM bbfbench_dbo.all_parameters_legacy WHERE object_id = %d" % oid,
             a.iters_lookup),
            ("filter parameters object_id",
             "SELECT * FROM sys.parameters WHERE object_id = %d" % oid,
             "SELECT * FROM bbfbench_dbo.parameters_legacy WHERE object_id = %d" % oid,
             a.iters_lookup),
            ("func babelfish_get_parameters(0, oid)",
             "SELECT * FROM sys.babelfish_get_parameters(CAST(0 AS sys.bit), %d)" % oid,
             "SELECT * FROM bbfbench_dbo.all_parameters_legacy WHERE object_id = %d" % oid,
             a.iters_lookup),
            ("func babelfish_get_parameters(1, oid)",
             "SELECT * FROM sys.babelfish_get_parameters(CAST(1 AS sys.bit), %d)" % oid,
             "SELECT * FROM bbfbench_dbo.parameters_legacy WHERE object_id = %d" % oid,
             a.iters_lookup),
        ]
        for scenario, new_sql, old_sql, iters in pairs:
            warm = max(1, iters // 10)
            for impl, sql in (("new", new_sql), ("legacy", old_sql)):
                self.log("n=%d: %s [%s] x%d" % (n, scenario, impl, iters))
                self.time_query(n, scenario, impl, sql, iters, warm)
        # Reference (new only): the part of every EXEC that does not read parameters.
        self.log("n=%d: reference sp_sproc_columns_view x%d" % (n, a.iters_exec))
        # Same filter as the procedure's WHERE clause, with constants (a custom plan).
        self.time_query(n, REF_SPROC_VIEW, "new",
                        "SELECT * FROM sys.sp_sproc_columns_view AS v"
                        " WHERE (v.original_procedure_name = '{0}'"
                        " OR sys.babelfish_truncate_identifier(pg_catalog.lower(v.original_procedure_name))"
                        " = pg_catalog.lower('{0}')) AND v.procedure_owner = 'dbo'".format(TARGET),
                        a.iters_exec, max(1, a.iters_exec // 10))
        # The procedure's statement uses its parameters, so after five executions in a
        # session the plan cache may switch to a generic plan. The warm-up runs (at
        # least 5) make the "auto" numbers the steady state of a session; the
        # force_custom_plan runs show the cost with a plan for the actual values.
        warm = max(5, a.iters_exec // 10)
        for scenario, mode in ((EXEC_AUTO, "auto"), (EXEC_CUSTOM, "force_custom_plan")):
            for impl, proc in (("new", "sys.sp_procedure_params_100_managed"),
                               ("legacy", "dbo.bbf_sp_pp_legacy"),
                               ("legacy text on new view", "dbo.bbf_sp_pp_legacy_on_new_view")):
                self.log("n=%d: %s [%s] x%d" % (n, scenario, impl, a.iters_exec))
                self.time_exec(n, scenario, impl, proc, a.iters_exec, warm, mode)

    def run_memory(self, n):
        cases = [("SELECT * all_parameters", "new", "SELECT * FROM sys.all_parameters", None),
                 ("SELECT * all_parameters", "legacy", "SELECT * FROM bbfbench_dbo.all_parameters_legacy", None),
                 ("SELECT * parameters", "new", "SELECT * FROM sys.parameters", None),
                 ("SELECT * parameters", "legacy", "SELECT * FROM bbfbench_dbo.parameters_legacy", None),
                 # With a small work_mem the result spills early, so what is left
                 # is the memory that does not depend on the result size.
                 ("SELECT * all_parameters, work_mem=64kB", "new", "SELECT * FROM sys.all_parameters", "64kB"),
                 ("SELECT * all_parameters, work_mem=64kB", "legacy",
                  "SELECT * FROM bbfbench_dbo.all_parameters_legacy", "64kB")]
        for _ in range(self.a.iters_memory):
            for scenario, impl, sql, wm in cases:
                # one new session per measurement: this is its first statement
                self.sqlcmd("SELECT dbo.bbf_measure_memory(%d, %s, %s, %s, %s)"
                            % (n, lit(scenario), lit(impl), lit(sql), lit(wm) if wm else "NULL"))

    def explain(self):
        out = {}
        for label, sql in (
                ("sys.all_parameters", "SELECT * FROM sys.all_parameters"),
                ("sys.parameters", "SELECT * FROM sys.parameters"),
                ("sys.all_parameters WHERE object_id = X",
                 "SELECT * FROM sys.all_parameters WHERE object_id = %d" % self.oid),
                ("sys.babelfish_get_parameters(0, X)",
                 "SELECT * FROM sys.babelfish_get_parameters(CAST(0 AS sys.bit), %d)" % self.oid),
                ("legacy all_parameters (node count only)",
                 "SELECT * FROM bbfbench_dbo.all_parameters_legacy")):
            lines = self.sqlcmd("SELECT * FROM dbo.bbf_explain('%s')" % sql.replace("'", "''"))
            out[label] = [l.rstrip() for l in lines.splitlines() if l.strip()]
        lines = self.sqlcmd("SELECT * FROM dbo.bbf_explain_analyze('SELECT * FROM sys.all_parameters')")
        out["EXPLAIN ANALYZE sys.all_parameters"] = [l.rstrip() for l in lines.splitlines() if l.strip()]
        return out

    def e2e(self, n):
        """Client-side wall time of one sqlcmd process (login + query + output)."""
        res = {}
        cases = [("SELECT 1 (login overhead)", "SELECT 1"),
                 ("SELECT * FROM sys.all_parameters [new]", "SELECT * FROM sys.all_parameters"),
                 ("SELECT * FROM dbo.all_parameters_legacy [legacy]",
                  "SELECT * FROM dbo.all_parameters_legacy"),
                 ("EXEC sp_procedure_params_100_managed [new]",
                  "EXEC sys.sp_procedure_params_100_managed @procedure_name = N'%s', "
                  "@procedure_schema = N'dbo'" % TARGET),
                 ("EXEC legacy copy [legacy]",
                  "EXEC dbo.bbf_sp_pp_legacy @procedure_name = N'%s', @procedure_schema = N'dbo'"
                  % TARGET)]
        for label, q in cases:
            ts = []
            for i in range(self.a.iters_e2e + 1):
                t0 = time.perf_counter()
                self.sqlcmd(q, out=os.devnull)
                if i:
                    ts.append((time.perf_counter() - t0) * 1000)
            res[label] = ts
        return res

    # ---------------------------------------------------------------- report
    def summary(self, n):
        rows = self.psql(
            "SELECT scenario, impl, count(*), "
            " percentile_disc(0.5) WITHIN GROUP (ORDER BY elapsed_us),"
            " percentile_disc(0.9) WITHIN GROUP (ORDER BY elapsed_us),"
            " min(elapsed_us), max(elapsed_us), max(nrows)"
            " FROM bbf_bench.results WHERE n_routines = %d GROUP BY 1, 2" % n)
        out = {}
        for line in rows.splitlines():
            s, impl, cnt, med, p90, mn, mx, nr = line.split("|")
            out[(s, impl)] = dict(iters=int(cnt), med=int(med), p90=int(p90), min=int(mn),
                                  max=int(mx), rows=nr)
        return out

    def memory_summary(self, n):
        rows = self.psql(
            "SELECT scenario, impl, count(*), max(nrows),"
            " percentile_disc(0.5) WITHIN GROUP (ORDER BY ctx_end_bytes - ctx_base_bytes),"
            " percentile_disc(0.5) WITHIN GROUP (ORDER BY portal_end_bytes - portal_base_bytes),"
            " percentile_disc(0.5) WITHIN GROUP (ORDER BY cache_end_bytes - cache_base_bytes),"
            " percentile_disc(0.5) WITHIN GROUP (ORDER BY (hwm_kb - shmem_kb - file_kb)"
            "   - (base_hwm_kb - base_shmem_kb - base_file_kb)),"
            " percentile_disc(0.5) WITHIN GROUP (ORDER BY hwm_kb - base_hwm_kb)"
            " FROM bbf_bench.memory WHERE n_routines = %d GROUP BY 1, 2 ORDER BY 1, 2 DESC" % n)
        return [l.split("|") for l in rows.splitlines()]


def ms(us):
    return "%.2f" % (us / 1000.0)


def environment(a, b):
    def sh(cmd):
        try:
            return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout.strip()
        except OSError:
            return "?"
    cpu = sh("grep -m1 'model name' /proc/cpuinfo | cut -d: -f2").strip()
    return [
        ("Host", "%s, %s CPUs, %s" % (cpu, os.cpu_count(), platform.platform())),
        ("Server", b.psql("SELECT version()").strip()),
        ("Babelfish", b.psql("SELECT extversion FROM pg_extension WHERE extname = 'babelfishpg_tsql'").strip()),
        ("Engine configure", sh("%s --configure" % os.path.join(a.prefix, "bin", "pg_config"))),
        ("Engine CFLAGS", sh("%s --cflags" % os.path.join(a.prefix, "bin", "pg_config"))),
        ("Settings", b.psql("SELECT string_agg(name || '=' || setting || COALESCE(unit, ''), ', ' ORDER BY name)"
                            " FROM pg_settings WHERE name IN ('work_mem', 'shared_buffers',"
                            " 'jit', 'max_parallel_workers_per_gather', 'babelfishpg_tsql.migration_mode')").strip()
         + ", pg_jit_available=" + b.psql("SELECT pg_jit_available()").strip()),
        ("Repository", sh("git -C %s log -1 --format='%%h %%s'" % HERE)
         + (" plus uncommitted changes" if sh("git -C %s status --porcelain" % HERE) else "")),
    ]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--prefix", required=True, help="PostgreSQL install prefix (for psql/pg_config)")
    ap.add_argument("--pg-host", default="localhost", help="PG host or Unix socket directory")
    ap.add_argument("--pg-port", type=int, required=True)
    ap.add_argument("--tds-port", type=int, required=True)
    ap.add_argument("--user", default="jdbc_user")
    ap.add_argument("--password", default=os.environ.get("BBF_BENCH_PASSWORD", "12345678"))
    ap.add_argument("--sizes", default="1000,5000")
    ap.add_argument("--seed", type=int, default=20261222)
    ap.add_argument("--iters-scan", type=int, default=15)
    ap.add_argument("--iters-lookup", type=int, default=100)
    ap.add_argument("--iters-exec", type=int, default=50)
    ap.add_argument("--iters-memory", type=int, default=3)
    ap.add_argument("--iters-e2e", type=int, default=5)
    ap.add_argument("--workdir", default="/tmp/bbf_bench/work")
    ap.add_argument("--out", default="-")
    ap.add_argument("--skip-timings", action="store_true",
                    help="only the equality check, memory, EXPLAIN and client-side runs")
    ap.add_argument("--keep-db", action="store_true", help="leave bbfbench in place at the end")
    a = ap.parse_args()

    b = Bench(a)
    sizes = [int(x) for x in a.sizes.split(",")]
    report = {}
    for n in sizes:
        b.setup(n)
        stats = b.corpus_stats(n)
        eq = b.check_equal()
        b.log("n=%d: %s, equal: %s" % (n, stats, eq))
        if not a.skip_timings:
            b.run_timings(n)
        b.run_memory(n)
        report[n] = dict(stats=stats, load=b.load_seconds, oid=b.oid, summary=b.summary(n),
                         memory=b.memory_summary(n), explain=b.explain(), e2e=b.e2e(n), eq=eq)
    if not a.keep_db:
        b.sqlcmd("DROP DATABASE %s" % DB, db="master")

    out = []
    w = out.append
    w("# sys.parameters benchmark report\n")
    w("Generated %s by `test/benchmarks/sys_parameters/run_benchmark.py` (non-gating).\n"
      % time.strftime("%Y-%m-%d %H:%M:%S %Z"))
    w("## Environment\n")
    w("| Item | Value |\n| --- | --- |")
    for k, v in environment(a, b):
        w("| %s | %s |" % (k, v.replace("|", "\\|")))
    w("| Iterations | scan %d, lookup %d, exec %d (each after %s warm-up runs); memory %d sessions; e2e %d |\n"
      % (a.iters_scan, a.iters_lookup, a.iters_exec, "10% (at least 1)", a.iters_memory, a.iters_e2e))
    for n in sizes:
        r = report[n]
        st = r["stats"]
        w("## %d routines\n" % n)
        w("Corpus: %d routines in sys.objects, %d with rows in sys.parameters; sys.all_parameters %d rows,"
          " sys.parameters %d rows; target dbo.%s (object_id %d) has %d rows. Load time %.0f s."
          " Multiset difference new vs legacy, both directions: %s.\n"
          % (st["routines"], st["routines_with_rows"], st["all_rows"], st["user_rows"], TARGET,
             r["oid"], st["target_rows"], r["load"],
             "; ".join("%s %d rows" % (k, v) for k, v in r["eq"].items())))
        w("Server-side elapsed time per execution, ms (median / p90).\n")
        w("| Scenario | Rows | Iter | New median | New p90 | Legacy median | Legacy p90 | Legacy / new (median) |")
        w("| --- | --- | --- | --- | --- | --- | --- | --- |")
        s = r["summary"]
        for sc in SCENARIOS:
            if (sc, "new") not in s or (sc, "legacy") not in s:
                continue
            nw = s.get((sc, "new"))
            lg = s.get((sc, "legacy"))
            w("| %s | %s | %d | %s | %s | %s | %s | %.2fx |"
              % (sc, nw["rows"] if nw["rows"] != "" else "-", nw["iters"], ms(nw["med"]), ms(nw["p90"]),
                 ms(lg["med"]), ms(lg["p90"]), lg["med"] / max(nw["med"], 1)))
            v = s.get((sc, "legacy text on new view"))
            if v:
                w("| %s, legacy text on new view | - | %d | | | %s | %s | %.2fx |"
                  % (sc, v["iters"], ms(v["med"]), ms(v["p90"]), v["med"] / max(nw["med"], 1)))
        ref = s.get((REF_SPROC_VIEW, "new"))
        if ref:
            w("| %s (new only; the view all EXEC variants read) | %s | %d | %s | %s | | | |"
              % (REF_SPROC_VIEW, ref["rows"], ref["iters"], ms(ref["med"]), ms(ref["p90"])))
        w("")
        w("Memory of one full scan (first statement of a new session, median of %d sessions)."
          " Context growth = growth of the summed memory context sizes from before the scan to the"
          " moment after the last row is fetched, while the scan's cursor is still open: all contexts,"
          " the TopPortalContext subtree (executor state of the scan) and the CacheMemoryContext subtree"
          " (catalog caches). Private peak = growth of VmHWM - RssShmem - RssFile (approximate peak"
          " of private memory); VmHWM = growth of peak RSS, which also counts shared buffers touched"
          " for the first time.\n" % a.iters_memory)
        w("| Scenario | Impl | Rows | All contexts KiB | Portal KiB | Cache KiB | Private peak KiB | VmHWM KiB |")
        w("| --- | --- | --- | --- | --- | --- | --- | --- |")
        for sc, impl, cnt, nr, ctx, portal, cache, priv, hwm in r["memory"]:
            w("| %s | %s | %s | %d | %d | %d | %s | %s |"
              % (sc, impl, nr, int(ctx) // 1024, int(portal) // 1024, int(cache) // 1024, priv, hwm))
        w("")
        w("Client-side wall time of one sqlcmd process (login + query + output to /dev/null), ms, median of %d.\n"
          % a.iters_e2e)
        w("| Command | Median | Max |\n| --- | --- | --- |")
        for k, ts in r["e2e"].items():
            w("| %s | %.0f | %.0f |" % (k, statistics.median(ts), max(ts)))
        w("")
        w("EXPLAIN (COSTS OFF):\n")
        for k, lines in r["explain"].items():
            if k.startswith("legacy"):
                nodes = [l for l in lines if "->" in l or not l.startswith(" ")]
                w("- %s: %d plan lines, %d nodes" % (k, len(lines), len(nodes)))
            else:
                w("- %s:\n\n```\n%s\n```" % (k, "\n".join(lines)))
        w("")
    text = "\n".join(out) + "\n"
    if a.out == "-":
        sys.stdout.write(text)
    else:
        with open(a.out, "w") as f:
            f.write(text)
        b.log("report written to %s" % a.out)


if __name__ == "__main__":
    main()

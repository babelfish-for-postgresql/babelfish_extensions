# sys.parameters benchmark (non-gating)

This benchmark compares the C implementation of `sys.all_parameters` and
`sys.parameters` (the set-returning function `sys.babelfish_get_parameters`)
with copies of the SQL views and of `sys.sp_procedure_params_100_managed` as
they were before the change (commit `3ecbba689`). It is not part of any test
schedule or CI job, and it has no pass/fail threshold. Run it by hand and put
the report in the pull request description.

The script also checks, at every corpus size, that the new and the legacy views
return the same rows (multiset difference in both directions is 0), and stops
if they do not.

## Files

| File | Purpose |
| --- | --- |
| `setup_scratch_cluster.sh` | Creates a throwaway Babelfish cluster (multi-db, `jdbc_user`) on localhost with the ports you choose. |
| `gen_routines.py` | Writes a T-SQL script with N routines: about 50% procedures, 25% scalar functions, 15% multi-statement and 10% inline table functions, 0 to 12 parameters each, varied types and typmods, OUTPUT, CURSOR, table-valued and alias-type parameters, names of 100 characters and parameter names of at least 60 bytes. One routine is always `dbo.bench_target_proc` (12 parameters), used for the lookups. |
| `legacy_objects.sql` | Copies of the legacy views and procedure, renamed into `bbfbench_dbo`. The header lists the source lines and the changes. |
| `harness.sql` | Timing and memory helpers (PL/pgSQL), and the tables `bbf_bench.results` and `bbf_bench.memory` with the raw measurements. |
| `run_benchmark.py` | Runs everything and writes a Markdown report. |

## What is measured

For each corpus size (default 1,000 and 5,000 routines):

1. Full scan: `count(*)` and `SELECT *` on `sys.all_parameters` and
   `sys.parameters`, against the legacy copies.
2. `object_id` lookup through the view filter, `SELECT * ... WHERE object_id = X`,
   on both views against the legacy copies.
3. `object_id` lookup through the function argument,
   `sys.babelfish_get_parameters(0, X)` and `(1, X)`, against the legacy views
   filtered by `object_id`.
4. `EXEC sys.sp_procedure_params_100_managed` for `dbo.bench_target_proc`,
   against the legacy procedure on the legacy view, and against the legacy
   procedure text on the new view (the state before the procedure used the
   function's `object_id` argument). Each runs twice: with the default
   `plan_cache_mode` after at least 5 warm-up calls (the steady state of a
   session, which may use a generic plan), and with `force_custom_plan`. A
   reference row times `sys.sp_sproc_columns_view` filtered to the target
   procedure, the part of the procedure that does not read parameters.
5. `EXPLAIN (COSTS OFF)` of the new views and of the lookups (a single
   Function Scan), and the node count of the legacy plan.
6. Memory of one full scan, as the first statement of a new session: growth of
   the memory contexts (all, executor state, catalog caches) and of the peak
   RSS of the backend.
7. Client-side wall time of one `sqlcmd` process (login, query, output) for
   `SELECT *` and `EXEC`.

Items 1 to 3 run in a T-SQL session (TDS, database `bbfbench`, user `dbo`) in a
PL/pgSQL loop that fetches every row, so every column is computed. Item 4 runs
in a T-SQL `WHILE` loop. Both take `clock_timestamp()` on the server, so login
and client time are excluded. Each scenario runs a few warm-up iterations
(10%, at least 1) before the measured ones; the report gives the median and
the 90th percentile.

Notes on reading the results:

- `count(*)` on a legacy view does not compute the type helper columns
  (`max_length`, `precision`, `scale`), because the planner drops unused
  columns of a view. The C function always builds complete rows, so `count(*)`
  and `SELECT *` cost about the same on the new views.
- A view filter `WHERE object_id = X` on the new views runs after the function
  has built every row (the plan is `Function Scan` with a `Filter`), so it
  costs about as much as a full scan. Code that needs one routine should call
  `sys.babelfish_get_parameters(m, X)`, as `sp_procedure_params_100_managed`
  does.
- Most of the time of `sp_procedure_params_100_managed` goes to
  `sys.sp_sproc_columns_view`, which this change does not touch; compare the
  reference row with the `EXEC` rows.
- Memory: the executor memory of the new scan is the materialized result
  (bounded by `work_mem`, then spilled to a temporary file), because the
  per-routine memory context is reset after each routine. Catalog cache
  growth (one `pg_proc` cache entry per routine, from
  `pg_get_function_result`, as in the legacy view) stays for the session.
- Absolute times depend on the build. A build with `--enable-cassert` and
  without `-O2` is several times slower than a release build; compare ratios,
  not absolute numbers, across environments.

## How to run

Do not run the benchmark on a server that other tests use: it creates
thousands of routines and drops and recreates the T-SQL database `bbfbench`.

```bash
cd test/benchmarks/sys_parameters

# 1. A scratch cluster. PREFIX is a PostgreSQL install with the Babelfish
#    extensions installed; pick a new data directory and free ports.
./setup_scratch_cluster.sh "$PREFIX" /tmp/bbf_bench/data 5491 14331

# 2. The benchmark (about 30 minutes for 1,000 and 5,000 routines on a debug build).
./run_benchmark.py --prefix "$PREFIX" --pg-host /tmp/bbf_bench \
    --pg-port 5491 --tds-port 14331 --sizes 1000,5000 --out /tmp/bbf_bench/report.md

# 3. Stop the cluster (the data directory stays for reruns).
"$PREFIX/bin/pg_ctl" -D /tmp/bbf_bench/data stop
```

Requirements: `python3`, `sqlcmd` (ODBC Driver 18; the script passes
`-N o -C` because the TDS endpoint has no TLS here), and a login that is a
PostgreSQL superuser (`jdbc_user` from `setup_scratch_cluster.sh`). The
password defaults to the test password `12345678`; set `BBF_BENCH_PASSWORD` or
`--password` for another one.

Useful options: `--sizes`, `--iters-scan` (15), `--iters-lookup` (100),
`--iters-exec` (50), `--iters-memory` (3), `--iters-e2e` (5), `--seed`,
`--keep-db` (leave `bbfbench` in place for manual queries). Raw measurements
stay in `bbf_bench.results` and `bbf_bench.memory` in `babelfish_db`.

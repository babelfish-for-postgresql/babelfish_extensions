# Offline fuzz harness for sys.all_parameters and sys.parameters

`fuzz_sys_parameters.py` is a [Hypothesis](https://hypothesis.readthedocs.io/) harness for the C implementation of `sys.all_parameters` and `sys.parameters` (spec `sys-parameters-c-impl`, Requirements 3.1 and 4.1). It generates random T-SQL routines, creates them, compares both views with a copy of the legacy SQL views, and drops the routines again.

## Opt-in only

The harness is not part of any CI job:

- The python test job runs `pytest .` in `test/python`. Pytest collects only `test_*.py` / `*_test.py` files, and this directory has neither, so `pytest --collect-only fuzz/` reports "no tests collected".
- The file-driven runners (`test_main.py`, `sql_validation.py`, `upgrade_validation.py`) read only `test/python/input` or `test/JDBC/input`.

Run it by hand against a disposable server.

## What it checks

Each Hypothesis example creates, in a dedicated Babelfish database `bbffz_db`:

- 2 or 3 schemas from a pool with ASCII, mixed-case and multibyte names, and a name longer than 63 bytes once PostgreSQL prefixes it with the database name. `dbo` is used in some examples.
- 0 to 4 alias types over random system types with random typmods (boundaries included), and 0 to 2 table types (TVPs).
- 1 to 6 routines: procedures, scalar functions, multi-statement TVFs and inline TVFs. Each has 0 to 12 parameters whose types are system types, alias types, TVPs (`READONLY`), or `CURSOR VARYING OUTPUT` for procedures. Procedure parameters can be `OUTPUT`, and parameters can have `= NULL` defaults. Routine names have 1 to 128 characters and parameter names 1 to 127 characters plus `@`. Lengths cluster around 59, 60, 63 and 64, and names can be ASCII, multibyte or mixed, in mixed case. Some routine names also exist in a second schema with a different kind and signature.

The system types come from `sys.types` at startup. Each type is probed in every DDL context (procedure parameter, `OUTPUT`, function parameter, return type, table column, two columns in one table, alias base), so the generator picks up types added later and never generates DDL that Babelfish rejects.

After the DDL runs, the harness reads `dbo.fz_result` from a T-SQL connection whose current database is `bbffz_db`. That view is a thin T-SQL entry point over PostgreSQL-dialect views in schema `bbf_fuzz_oracle`. The views and the oracle are evaluated in the same statement, with the same current database and current user. A psql session has no Babelfish current database, which is why the comparison goes through T-SQL. All 21 columns are compared after normalizing them: strings and `default_value` become `text COLLATE "C"`, and `sys.bit`, `sys.tinyint` and `smallint` become `int`. `EXCEPT ALL` is applied in both directions. The checks are:

| Property | Check |
| --- | --- |
| 1 | `sys.all_parameters` = `all_parameters_legacy` |
| 3 | `sys.parameters` = `parameters_legacy`, and = `sys.all_parameters` minus routines in `sys` and shipped objects |
| 5 | `sys.babelfish_get_parameters(m, oid)` = the view filtered by `object_id = oid`, for m = 0 and 1, for every example routine, for 0, -1, 2147483647, and for one `sys` routine |
| 4 | In about half of the examples, a second login (`bbffz_exec_login`, user `bbffz_exec_user`) gets `EXECUTE` on a random subset S, which can be empty. Properties 1, 3 and 5 run again as that user. The routines it sees in each view must be exactly the routines in S that have rows for `dbo` |

The filtered checks cover the example's routines (every routine of `bbffz_db` outside `sys`) plus the lookup ids above. Every `--full-every` examples, and at start and end, `dbo.fz_result_full` compares the unfiltered views, including all `sys` routines. As a guard against vacuous passes, the harness also asserts that `sys.all_parameters` returns the expected number of rows for the example routines: one per parameter, plus the return value of a scalar function.

The legacy views are the `bbf_params_oracle` section of `test/JDBC/input/views/sys-parameters-c-equivalence-vu-prepare.mix`, a verbatim copy of `sys_views.sql` at commit 3ecbba689. At startup the harness reads that section from the file and installs it under the schema name `bbf_fuzz_oracle`, so the two copies cannot drift apart.

## Known difference: corrupted catalogs (not exercised)

Requirement 8.4 documents one accepted difference. Suppose a routine of the current database has a `typmod_array` that cannot be read (malformed JSON or a non-integer element), and a view query filters `object_id` to a different routine. The new views then raise 22P02, and the legacy views return rows. This needs a hand-edited `pg_proc.probin`. The harness only creates routines through T-SQL DDL, which always writes valid `typmod_array` JSON, and it never modifies catalogs. The edge-case test `test/JDBC/input/views/sys-parameters-c-edge.mix` covers that case.

## Setup

Use a scratch server, not a shared one. The harness needs:

- A Babelfish server in multi-db mode, initialized as in `test/JDBC/init.sh`. The login it connects with (default `jdbc_user`) must also be a PostgreSQL superuser, because the harness creates views in Babelfish schemas through psql.
- `psql` for that server.
- An ODBC driver for SQL Server (`odbcinst -q -d`).
- No existing `bbffz_db` database, `bbffz_exec_login` login or `bbf_fuzz_oracle` schema. The harness refuses to start if any of them exists. At the end it drops all three, unless you pass `--keep`.

Create a virtual environment (no root needed):

```bash
python3 -m venv /tmp/bbf_fuzz/venv
/tmp/bbf_fuzz/venv/bin/pip install -r test/python/fuzz/sys_parameters/requirements.txt
```

## Running

Connection settings come from environment variables or options. The defaults match the CI layout (`127.0.0.1`, TDS 1433, PostgreSQL 5432, `jdbc_user` / `12345678`, database `babelfish_db`):

| Variable | Option | Default |
| --- | --- | --- |
| `BBF_FUZZ_HOST` | `--host` | `127.0.0.1` |
| `BBF_FUZZ_TDS_PORT` | `--tds-port` | `1433` |
| `BBF_FUZZ_PG_HOST` | `--pg-host` (host or socket directory) | `127.0.0.1` |
| `BBF_FUZZ_PG_PORT` | `--pg-port` | `5432` |
| `BBF_FUZZ_USER` / `BBF_FUZZ_PASSWORD` | `--user` | `jdbc_user` / `12345678` |
| `BBF_FUZZ_PG_DATABASE` | `--pg-database` | `babelfish_db` |
| `BBF_FUZZ_PSQL` | `--psql` | `psql` |
| `BBF_FUZZ_ODBC_DRIVER` | `--odbc-driver` | `ODBC Driver 18 for SQL Server` |
| `BBF_FUZZ_MAX_EXAMPLES` | `--max-examples` | `100` (per Hypothesis run) |
| `BBF_FUZZ_DEADLINE_MS` | `--deadline` | `0` (no deadline) |
| `BBF_FUZZ_SEED` | `--seed` | random (printed) |
| `BBF_FUZZ_TIME_BUDGET` | `--time-budget` (seconds) | unset: one run |
| `BBF_FUZZ_FULL_EVERY` | `--full-every` | `25` |
| `BBF_FUZZ_FAILURE_DIR` | `--failure-dir` | `failures/` next to the script |
| `BBF_FUZZ_EXAMPLE_DB` | `--example-db` | unset: no Hypothesis example database |

Examples:

```bash
cd test/python/fuzz/sys_parameters
PY=/tmp/bbf_fuzz/venv/bin/python

# 300 examples with a fixed seed
$PY fuzz_sys_parameters.py --max-examples 300 --seed 1

# About 20 minutes: repeated runs of 200 examples with seeds 1000, 1001, ...
$PY fuzz_sys_parameters.py --time-budget 1200 --max-examples 200 --seed 1000

# Scratch server on non-default ports and a psql socket directory
BBF_FUZZ_TDS_PORT=14337 BBF_FUZZ_PG_PORT=5497 BBF_FUZZ_PG_HOST=/tmp/bbf_fuzz \
BBF_FUZZ_PSQL=/tmp/bbf_fuzz/pg/bin/psql $PY fuzz_sys_parameters.py --max-examples 300
```

Other options: `--print-ddl` prints every example, `-v` prints the check rows, and `--keep` leaves the database, login and oracle schema in place.

`--mutate-oracle` is a self-test. It breaks the oracle's `is_output` rule for `OUTPUT` procedure parameters, so the run must fail and shrink to a procedure with one `OUTPUT` parameter. Use it to confirm that the harness detects differences.

The last lines of the output are `RESULT: PASS`, `RESULT: FAIL` (property violation, exit code 1) or `RESULT: HARNESS ERROR` (setup or generated DDL failed, exit code 2), followed by a `stats:` line that counts examples executed, including Hypothesis shrink attempts.

## Turning a failure into a regression test

When a property fails, Hypothesis shrinks the example and prints it as a T-SQL script, together with the differing rows (`fz_diff`). The harness also writes the same script to `failures/failure_<timestamp>_seed<seed>.sql`. Hypothesis replays the minimal example last, so the file holds the minimal example. The script contains the `CREATE` statements, any `GRANT`s, and the cleanup as comments, so it can be pasted into a JDBC `.mix` test next to the comparison used in `sys-parameters-c-equivalence-vu-verify.mix`. Rerun with the same `--seed` to reproduce the failure.

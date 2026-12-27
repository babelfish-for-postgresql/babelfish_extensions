#!/usr/bin/env python3
"""Offline Hypothesis fuzz harness for sys.all_parameters and sys.parameters.

Feature: sys-parameters-c-impl. Checks Properties 1, 3, 4 and 5 of the design
(Requirements 3.1 and 4.1) against a copy of the legacy SQL views over randomly
generated T-SQL routines. Opt-in only: the default python test run
(`pytest .` in test/python) does not collect this file, because its name does
not match test_*.py and it lives outside ./input. See README.md.

Usage (see --help):
    python fuzz_sys_parameters.py --max-examples 300 --seed 1
    python fuzz_sys_parameters.py --time-budget 1800 --max-examples 50
"""

import argparse
import dataclasses
import datetime
import os
import secrets
import subprocess
import sys
import time
from pathlib import Path
from typing import List, Optional

import pyodbc
from hypothesis import HealthCheck, Phase, given, note, settings
from hypothesis import seed as hypothesis_seed
from hypothesis import strategies as st

HERE = Path(__file__).resolve().parent
ORACLE_SOURCE = HERE.parents[2] / "JDBC" / "input" / "views" / "sys-parameters-c-equivalence-vu-prepare.mix"

ORACLE_SCHEMA = "bbf_fuzz_oracle"
FUZZ_DB = "bbffz_db"
FUZZ_DB_DBO = FUZZ_DB + "_dbo"
EXEC_LOGIN = "bbffz_exec_login"
EXEC_USER = "bbffz_exec_user"
TYPE_PREFIX = "fzt_"

# Schema pool: ASCII, mixed case, multibyte, and a name longer than 63 bytes
# once prefixed with the database name (PostgreSQL truncates it).
SCHEMA_POOL = ["fz_a", "Fz_Mixed", "fz_schéma_Ωü", "fz_long_" + "x" * 70]

ASCII_LETTERS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
ASCII_REST = ASCII_LETTERS + "0123456789_"
MB_LETTERS = "éßЖжΩωαβγ中文あいñüÅ"


# --------------------------------------------------------------------------
# Configuration
# --------------------------------------------------------------------------

@dataclasses.dataclass
class Config:
    host: str
    tds_port: int
    pg_port: int
    pg_host: str
    user: str
    password: str
    pg_database: str
    psql: str
    odbc_driver: str
    max_examples: int
    deadline: Optional[int]
    seed: Optional[int]
    time_budget: Optional[int]
    full_every: int
    keep: bool
    failure_dir: Path
    example_db: Optional[str]
    verbose: bool
    print_ddl: bool = False
    mutate_oracle: bool = False


def parse_args(argv) -> Config:
    env = os.environ.get
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default=env("BBF_FUZZ_HOST", "127.0.0.1"), help="TDS host (BBF_FUZZ_HOST)")
    ap.add_argument("--tds-port", type=int, default=int(env("BBF_FUZZ_TDS_PORT", "1433")), help="TDS port (BBF_FUZZ_TDS_PORT)")
    ap.add_argument("--pg-host", default=env("BBF_FUZZ_PG_HOST", "127.0.0.1"),
                    help="PostgreSQL host or socket directory for psql (BBF_FUZZ_PG_HOST)")
    ap.add_argument("--pg-port", type=int, default=int(env("BBF_FUZZ_PG_PORT", "5432")), help="PostgreSQL port (BBF_FUZZ_PG_PORT)")
    ap.add_argument("--user", default=env("BBF_FUZZ_USER", "jdbc_user"),
                    help="Babelfish login that is also a PostgreSQL superuser (BBF_FUZZ_USER)")
    ap.add_argument("--pg-database", default=env("BBF_FUZZ_PG_DATABASE", "babelfish_db"),
                    help="PostgreSQL database that hosts Babelfish (BBF_FUZZ_PG_DATABASE)")
    ap.add_argument("--psql", default=env("BBF_FUZZ_PSQL", "psql"), help="psql binary (BBF_FUZZ_PSQL)")
    ap.add_argument("--odbc-driver", default=env("BBF_FUZZ_ODBC_DRIVER", "ODBC Driver 18 for SQL Server"),
                    help="ODBC driver name (BBF_FUZZ_ODBC_DRIVER)")
    ap.add_argument("--max-examples", type=int, default=int(env("BBF_FUZZ_MAX_EXAMPLES", "100")),
                    help="Hypothesis max_examples per run (BBF_FUZZ_MAX_EXAMPLES)")
    ap.add_argument("--deadline", type=int, default=int(env("BBF_FUZZ_DEADLINE_MS", "0")),
                    help="Hypothesis deadline in ms, 0 = none (BBF_FUZZ_DEADLINE_MS)")
    ap.add_argument("--seed", type=int, default=int(env("BBF_FUZZ_SEED")) if env("BBF_FUZZ_SEED") else None,
                    help="Hypothesis seed; default random (BBF_FUZZ_SEED)")
    ap.add_argument("--time-budget", type=int,
                    default=int(env("BBF_FUZZ_TIME_BUDGET")) if env("BBF_FUZZ_TIME_BUDGET") else None,
                    help="Seconds; repeat runs of --max-examples with seeds seed, seed+1, ... until spent "
                         "(BBF_FUZZ_TIME_BUDGET)")
    ap.add_argument("--full-every", type=int, default=int(env("BBF_FUZZ_FULL_EVERY", "25")),
                    help="Also compare the unfiltered views every N examples, 0 = only at start/end")
    ap.add_argument("--keep", action="store_true", help="Keep the fuzz database and oracle schema at the end")
    ap.add_argument("--failure-dir", default=env("BBF_FUZZ_FAILURE_DIR", str(HERE / "failures")),
                    help="Directory for DDL of failing examples (BBF_FUZZ_FAILURE_DIR)")
    ap.add_argument("--example-db", default=env("BBF_FUZZ_EXAMPLE_DB"),
                    help="Hypothesis example database directory; default none (BBF_FUZZ_EXAMPLE_DB)")
    ap.add_argument("--print-ddl", action="store_true", help="Print the DDL of every example")
    ap.add_argument("--mutate-oracle", action="store_true",
                    help="Self-test: break the oracle's is_output rule for OUTPUT procedure parameters; "
                         "the run must then fail and shrink to a small example")
    ap.add_argument("-v", "--verbose", action="store_true")
    a = ap.parse_args(argv)
    return Config(host=a.host, tds_port=a.tds_port, pg_port=a.pg_port, pg_host=a.pg_host, user=a.user,
                  password=env("BBF_FUZZ_PASSWORD", "12345678"), pg_database=a.pg_database, psql=a.psql,
                  odbc_driver=a.odbc_driver, max_examples=a.max_examples, deadline=a.deadline or None,
                  seed=a.seed, time_budget=a.time_budget, full_every=a.full_every, keep=a.keep,
                  failure_dir=Path(a.failure_dir), example_db=a.example_db, verbose=a.verbose,
                  print_ddl=a.print_ddl, mutate_oracle=a.mutate_oracle)


# --------------------------------------------------------------------------
# Connections
# --------------------------------------------------------------------------

class HarnessError(Exception):
    """Setup or generated DDL failed; not a property violation."""


class PropertyViolation(AssertionError):
    pass


def tds_connect(cfg: Config, user: str, password: str, database: str):
    cs = (f"DRIVER={{{cfg.odbc_driver}}};SERVER={cfg.host},{cfg.tds_port};UID={user};PWD={password};"
          f"DATABASE={database};Encrypt=no;TrustServerCertificate=yes")
    conn = pyodbc.connect(cs, autocommit=True, timeout=30)
    conn.timeout = 600
    cur = conn.cursor()
    # timestamp/rowversion parameters need this escape hatch (session scope)
    cur.execute("EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore'")
    while cur.nextset():
        pass
    return conn


def tsql_exec(conn, sql: str):
    cur = conn.cursor()
    cur.execute(sql)
    while cur.nextset():
        pass


def tsql_query(conn, sql: str, params=()):
    cur = conn.cursor()
    cur.execute(sql, params)
    rows = cur.fetchall()
    return [tuple(r) for r in rows]


def psql(cfg: Config, sql: str, fetch=False) -> List[List[str]]:
    envv = dict(os.environ, PGPASSWORD=cfg.password)
    cmd = [cfg.psql, "-X", "-q", "-v", "ON_ERROR_STOP=1", "-h", cfg.pg_host, "-p", str(cfg.pg_port),
           "-U", cfg.user, "-d", cfg.pg_database]
    if fetch:
        cmd += ["-A", "-t", "-F", "\x1f"]
    r = subprocess.run(cmd, input=sql, text=True, capture_output=True, env=envv)
    if r.returncode != 0:
        raise HarnessError(f"psql failed: {r.stderr.strip()}\n--- SQL ---\n{sql[:2000]}")
    if not fetch:
        return []
    return [line.split("\x1f") for line in r.stdout.splitlines() if line != ""]


# --------------------------------------------------------------------------
# Oracle and comparison views (PostgreSQL dialect)
# --------------------------------------------------------------------------

MUTATION = ("WHEN ss.proargmodes[(ss.x).n] in ('o', 'b', 't') THEN 1",
            "WHEN ss.proargmodes[(ss.x).n] in ('o', 't') THEN 1")


def extract_oracle_sql(mutate: bool = False) -> str:
    """The bbf_params_oracle section of the JDBC prepare file (legacy views at 3ecbba689)."""
    text = ORACLE_SOURCE.read_text(encoding="utf-8")
    start = text.index("CREATE SCHEMA bbf_params_oracle;")
    end_marker = "GRANT SELECT ON bbf_params_oracle.parameters_legacy TO PUBLIC;"
    end = text.index(end_marker) + len(end_marker)
    body = text[start:end]
    body = "\n".join(line for line in body.splitlines() if line.strip() != "GO")
    if mutate:
        if MUTATION[0] not in body:
            raise HarnessError("--mutate-oracle: pattern not found in the oracle text")
        body = body.replace(MUTATION[0], MUTATION[1])
    return body.replace("bbf_params_oracle", ORACLE_SCHEMA)


NORM = ("X.object_id, X.name::text COLLATE \"C\" AS name, X.parameter_id, X.system_type_id, X.user_type_id, "
        "X.max_length::int AS max_length, X.precision::int AS precision, X.scale::int AS scale, "
        "X.is_output::int AS is_output, X.is_cursor_ref::int AS is_cursor_ref, "
        "X.has_default_value::int AS has_default_value, X.is_xml_document::int AS is_xml_document, "
        "X.default_value::text COLLATE \"C\" AS default_value, X.xml_collection_id, "
        "X.is_readonly::int AS is_readonly, X.is_nullable::int AS is_nullable, X.encryption_type, "
        "X.encryption_type_desc::text COLLATE \"C\" AS encryption_type_desc, "
        "X.encryption_algorithm_name::text COLLATE \"C\" AS encryption_algorithm_name, "
        "X.column_encryption_key_id, "
        "X.column_encryption_key_database_name::text COLLATE \"C\" AS column_encryption_key_database_name")


def comparison_sql() -> str:
    o = ORACLE_SCHEMA
    norm = lambda src: f"SELECT {NORM} FROM {src} AS X"
    return f"""
CREATE VIEW {o}.n_all_new AS {norm('sys.all_parameters')};
CREATE VIEW {o}.n_all_old AS {norm(o + '.all_parameters_legacy')};
CREATE VIEW {o}.n_par_new AS {norm('sys.parameters')};
CREATE VIEW {o}.n_par_old AS {norm(o + '.parameters_legacy')};

-- Routines of the current Babelfish database outside sys: only the routines of
-- the current example exist there, because every example drops what it creates.
CREATE VIEW {o}.ex_ids AS
SELECT p.oid::int AS object_id
  FROM pg_catalog.pg_proc AS p
  JOIN pg_catalog.pg_namespace AS n ON n.oid = p.pronamespace
  JOIN sys.babelfish_namespace_ext AS e ON e.nspname = n.nspname
 WHERE e.dbid = sys.db_id();

-- Lookup ids for Property 5: the example routines, ids that identify no routine,
-- and one sys routine (rows for m = 0, none for m = 1).
CREATE VIEW {o}.lk_ids AS
SELECT object_id FROM {o}.ex_ids
UNION ALL SELECT v FROM (VALUES (0), (-1), (2147483647)) AS t(v)
UNION ALL SELECT (SELECT pg_catalog.min(p.oid)::int FROM pg_catalog.pg_proc AS p
                   WHERE p.proname = 'sp_columns' AND p.pronamespace = 'sys'::regnamespace);

-- user rows of the new sys.all_parameters (Property 3, second clause)
CREATE VIEW {o}.n_all_new_user AS
SELECT a.* FROM {o}.n_all_new AS a
  JOIN pg_catalog.pg_proc AS p ON p.oid = CAST(a.object_id AS oid)
  JOIN pg_catalog.pg_namespace AS s ON s.oid = p.pronamespace
 WHERE s.nspname <> 'sys'
   AND NOT EXISTS (SELECT 1 FROM sys.shipped_objects_not_in_sys AS nis
                    WHERE nis.schemaid = p.pronamespace AND nis.name = p.proname
                      AND nis.type IN ('P', 'FN', 'IF', 'TF', 'AF'));

-- Filtered checks (example routines + lookup ids). One row per check:
-- rows_a, rows_b, a_minus_b, b_minus_a (EXCEPT ALL both directions).
CREATE VIEW {o}.fz_result AS
WITH lk AS (SELECT object_id FROM {o}.lk_ids WHERE object_id IS NOT NULL),
     an AS (SELECT * FROM {o}.n_all_new WHERE object_id IN (SELECT object_id FROM lk)),
     ao AS (SELECT * FROM {o}.n_all_old WHERE object_id IN (SELECT object_id FROM lk)),
     pn AS (SELECT * FROM {o}.n_par_new WHERE object_id IN (SELECT object_id FROM lk)),
     po AS (SELECT * FROM {o}.n_par_old WHERE object_id IN (SELECT object_id FROM lk)),
     au AS (SELECT * FROM {o}.n_all_new_user WHERE object_id IN (SELECT object_id FROM lk)),
     f0 AS (SELECT {NORM.replace('X.', 'g.')} FROM lk,
              LATERAL sys.babelfish_get_parameters(CAST(0 AS sys.bit), lk.object_id) AS g),
     f1 AS (SELECT {NORM.replace('X.', 'g.')} FROM lk,
              LATERAL sys.babelfish_get_parameters(CAST(1 AS sys.bit), lk.object_id) AS g)
SELECT 'P1 all_parameters = legacy'::text AS chk,
       (SELECT pg_catalog.count(*) FROM an)::int AS rows_a, (SELECT pg_catalog.count(*) FROM ao)::int AS rows_b,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM an EXCEPT ALL SELECT * FROM ao) d)::int AS a_minus_b,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM ao EXCEPT ALL SELECT * FROM an) d)::int AS b_minus_a
UNION ALL
SELECT 'P3 parameters = legacy',
       (SELECT pg_catalog.count(*) FROM pn)::int, (SELECT pg_catalog.count(*) FROM po)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM pn EXCEPT ALL SELECT * FROM po) d)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM po EXCEPT ALL SELECT * FROM pn) d)::int
UNION ALL
SELECT 'P3 parameters = all_parameters minus sys/shipped',
       (SELECT pg_catalog.count(*) FROM pn)::int, (SELECT pg_catalog.count(*) FROM au)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM pn EXCEPT ALL SELECT * FROM au) d)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM au EXCEPT ALL SELECT * FROM pn) d)::int
UNION ALL
SELECT 'P5 lookup(0, oid) = all_parameters filtered',
       (SELECT pg_catalog.count(*) FROM f0)::int, (SELECT pg_catalog.count(*) FROM an)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM f0 EXCEPT ALL SELECT * FROM an) d)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM an EXCEPT ALL SELECT * FROM f0) d)::int
UNION ALL
SELECT 'P5 lookup(1, oid) = parameters filtered',
       (SELECT pg_catalog.count(*) FROM f1)::int, (SELECT pg_catalog.count(*) FROM pn)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM f1 EXCEPT ALL SELECT * FROM pn) d)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM pn EXCEPT ALL SELECT * FROM f1) d)::int;

-- Unfiltered checks (every routine of the current database and sys).
CREATE VIEW {o}.fz_result_full AS
WITH an AS (SELECT * FROM {o}.n_all_new), ao AS (SELECT * FROM {o}.n_all_old),
     pn AS (SELECT * FROM {o}.n_par_new), po AS (SELECT * FROM {o}.n_par_old),
     au AS (SELECT * FROM {o}.n_all_new_user)
SELECT 'P1 all_parameters = legacy (unfiltered)'::text AS chk,
       (SELECT pg_catalog.count(*) FROM an)::int AS rows_a, (SELECT pg_catalog.count(*) FROM ao)::int AS rows_b,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM an EXCEPT ALL SELECT * FROM ao) d)::int AS a_minus_b,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM ao EXCEPT ALL SELECT * FROM an) d)::int AS b_minus_a
UNION ALL
SELECT 'P3 parameters = legacy (unfiltered)',
       (SELECT pg_catalog.count(*) FROM pn)::int, (SELECT pg_catalog.count(*) FROM po)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM pn EXCEPT ALL SELECT * FROM po) d)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM po EXCEPT ALL SELECT * FROM pn) d)::int
UNION ALL
SELECT 'P3 parameters = all_parameters minus sys/shipped (unfiltered)',
       (SELECT pg_catalog.count(*) FROM pn)::int, (SELECT pg_catalog.count(*) FROM au)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM pn EXCEPT ALL SELECT * FROM au) d)::int,
       (SELECT pg_catalog.count(*) FROM (SELECT * FROM au EXCEPT ALL SELECT * FROM pn) d)::int;

-- Difference rows for diagnostics (example routines only).
CREATE VIEW {o}.fz_diff AS
WITH an AS (SELECT * FROM {o}.n_all_new WHERE object_id IN (SELECT object_id FROM {o}.ex_ids)),
     ao AS (SELECT * FROM {o}.n_all_old WHERE object_id IN (SELECT object_id FROM {o}.ex_ids)),
     pn AS (SELECT * FROM {o}.n_par_new WHERE object_id IN (SELECT object_id FROM {o}.ex_ids)),
     po AS (SELECT * FROM {o}.n_par_old WHERE object_id IN (SELECT object_id FROM {o}.ex_ids))
SELECT 'all_parameters only'::text AS side, d.* FROM (SELECT * FROM an EXCEPT ALL SELECT * FROM ao) d
UNION ALL SELECT 'all_parameters_legacy only', d.* FROM (SELECT * FROM ao EXCEPT ALL SELECT * FROM an) d
UNION ALL SELECT 'parameters only', d.* FROM (SELECT * FROM pn EXCEPT ALL SELECT * FROM po) d
UNION ALL SELECT 'parameters_legacy only', d.* FROM (SELECT * FROM po EXCEPT ALL SELECT * FROM pn) d;

GRANT USAGE ON SCHEMA {o} TO PUBLIC;
GRANT SELECT ON ALL TABLES IN SCHEMA {o} TO PUBLIC;
"""


def tsql_entry_views_sql() -> str:
    o, d = ORACLE_SCHEMA, FUZZ_DB_DBO
    out = []
    for v in ("fz_result", "fz_result_full", "fz_diff"):
        out.append(f"CREATE VIEW {d}.{v} AS SELECT * FROM {o}.{v};")
        out.append(f"GRANT SELECT ON {d}.{v} TO PUBLIC;")
    return "\n".join(out)


# --------------------------------------------------------------------------
# Type discovery
# --------------------------------------------------------------------------

@dataclasses.dataclass
class SysType:
    spelling: str
    user_type_id: int
    proc_param: bool = False
    proc_output: bool = False
    func_param: bool = False
    ret: bool = False
    column: bool = False
    column_twice: bool = False   # two columns of this type allowed in one table
    alias_base: bool = False


def typmod_family(spelling: str) -> str:
    s = spelling.lower()
    if s in ("char", "nchar", "binary"):
        return "fixed"
    if s in ("varchar", "nvarchar", "varbinary"):
        return "var"
    if s in ("decimal", "numeric"):
        return "dec"
    if s in ("datetime2", "datetimeoffset", "time"):
        return "frac"
    if s == "float":
        return "float"
    return "none"


def discover_types(cfg: Config, dbo) -> List[SysType]:
    """System rows of sys.types (read from T-SQL, so visibility matches a T-SQL
    session), spelled by name, or by the PostgreSQL type name when a name
    appears more than once (timestamp / rowversion). Each type is then probed
    in every DDL context, so types added to sys.types later are picked up."""
    rows = tsql_query(dbo, "SELECT name, user_type_id FROM sys.types WHERE is_user_defined = 0")
    ids = ",".join(str(r[1]) for r in rows)
    pgnames = {int(r[0]): r[1] for r in psql(cfg, f"SELECT oid, typname FROM pg_catalog.pg_type WHERE oid IN ({ids})",
                                             fetch=True)}
    counts = {}
    for name, _ in rows:
        counts[name.lower()] = counts.get(name.lower(), 0) + 1
    types = []
    for name, tid in rows:
        sp = pgnames[tid] if counts[name.lower()] > 1 else name.lower()
        types.append(SysType(spelling=sp, user_type_id=tid))
    types.sort(key=lambda t: t.spelling)

    tsql_exec(dbo, "CREATE SCHEMA fzprobe")
    created = []
    try:
        for i, t in enumerate(types):
            probes = [
                ("proc_param", f"PROCEDURE fzprobe.pp{i}", f"@a {t.spelling} AS SELECT 1"),
                ("proc_output", f"PROCEDURE fzprobe.po{i}", f"@a {t.spelling} OUTPUT AS SELECT 1"),
                ("func_param", f"FUNCTION fzprobe.fp{i}", f"(@a {t.spelling}) RETURNS INT AS BEGIN RETURN 1; END"),
                ("ret", f"FUNCTION fzprobe.fr{i}", f"() RETURNS {t.spelling} AS BEGIN RETURN NULL; END"),
                ("column", f"TYPE fzprobe.tt{i}", f"AS TABLE (c {t.spelling})"),
                ("column_twice", f"TYPE fzprobe.tu{i}", f"AS TABLE (c {t.spelling}, d {t.spelling})"),
                ("alias_base", f"TYPE fzprobe.al{i}", f"FROM {t.spelling}"),
            ]
            for attr, obj, rest in probes:
                try:
                    tsql_exec(dbo, f"CREATE {obj} {rest}")
                except pyodbc.Error:
                    continue
                setattr(t, attr, True)
                created.append(obj)
    finally:
        for obj in reversed(created):
            tsql_exec(dbo, f"DROP {obj}")
        tsql_exec(dbo, "DROP SCHEMA fzprobe")
    return types


# --------------------------------------------------------------------------
# Scenario model and DDL rendering
# --------------------------------------------------------------------------

def br(name: str) -> str:
    return "[" + name + "]"


def qual(schema: str, name: str) -> str:
    return br(schema) + "." + br(name)


@dataclasses.dataclass
class AliasDef:
    schema: str
    name: str
    base: str  # with typmod


@dataclasses.dataclass
class TvpDef:
    schema: str
    name: str
    columns: List[str]


@dataclasses.dataclass
class Param:
    name: str       # without '@'
    type_sql: str   # rendered type, or 'CURSOR'
    kind: str       # sys / alias / tvp / cursor
    output: bool
    default_null: bool

    def render(self) -> str:
        if self.kind == "cursor":
            return f"@{self.name} CURSOR VARYING OUTPUT"
        d = f"@{self.name} {self.type_sql}"
        if self.kind == "tvp":
            return d + " READONLY"
        if self.default_null:
            d += " = NULL"
        if self.output:
            d += " OUTPUT"
        return d


@dataclasses.dataclass
class Routine:
    kind: str  # P, FN, TF, IF
    schema: str
    name: str
    params: List[Param]
    ret: Optional[str] = None           # FN return type
    columns: List[str] = dataclasses.field(default_factory=list)  # TF columns
    ncols: int = 1                      # IF select list
    granted: bool = False

    def create_sql(self) -> str:
        args = ", ".join(p.render() for p in self.params)
        qn = qual(self.schema, self.name)
        if self.kind == "P":
            return f"CREATE PROCEDURE {qn} {args} AS BEGIN SELECT 1 AS c; END"
        if self.kind == "FN":
            return f"CREATE FUNCTION {qn}({args}) RETURNS {self.ret} AS BEGIN RETURN NULL; END"
        if self.kind == "TF":
            cols = ", ".join(f"c{i + 1} {c}" for i, c in enumerate(self.columns))
            return f"CREATE FUNCTION {qn}({args}) RETURNS @fz_r TABLE ({cols}) AS BEGIN RETURN; END"
        sel = ", ".join(f"{i + 1} AS c{i + 1}" for i in range(self.ncols))
        return f"CREATE FUNCTION {qn}({args}) RETURNS TABLE AS RETURN (SELECT {sel})"

    def drop_sql(self) -> str:
        return f"DROP {'PROCEDURE' if self.kind == 'P' else 'FUNCTION'} {qual(self.schema, self.name)}"

    def expected_rows(self) -> int:
        """Rows each view returns to dbo (sanity guard against vacuous comparisons)."""
        return len(self.params) + (1 if self.kind == "FN" else 0)


@dataclasses.dataclass
class Scenario:
    schemas: List[str]          # non-dbo schemas to create
    aliases: List[AliasDef]
    tvps: List[TvpDef]
    routines: List[Routine]
    second_login: bool

    def setup_statements(self) -> List[str]:
        out = [f"CREATE SCHEMA {br(s)}" for s in self.schemas]
        out += [f"CREATE TYPE {qual(a.schema, a.name)} FROM {a.base}" for a in self.aliases]
        out += [f"CREATE TYPE {qual(t.schema, t.name)} AS TABLE ("
                + ", ".join(f"c{i + 1} {c}" for i, c in enumerate(t.columns)) + ")" for t in self.tvps]
        out += [r.create_sql() for r in self.routines]
        return out

    def grant_statements(self) -> List[str]:
        if not self.second_login:
            return []
        return [f"GRANT EXECUTE ON {qual(r.schema, r.name)} TO {EXEC_USER}" for r in self.routines if r.granted]

    def drop_statements(self) -> List[str]:
        out = [r.drop_sql() for r in reversed(self.routines)]
        out += [f"DROP TYPE {qual(t.schema, t.name)}" for t in reversed(self.tvps)]
        out += [f"DROP TYPE {qual(a.schema, a.name)}" for a in reversed(self.aliases)]
        out += [f"DROP SCHEMA {br(s)}" for s in reversed(self.schemas)]
        return out

    def script(self) -> str:
        """T-SQL script that recreates the example (for a regression test)."""
        lines = [f"-- generated by {Path(__file__).name}", f"USE {FUZZ_DB};", "GO",
                 "EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore';", "GO"]
        for s in self.setup_statements() + self.grant_statements():
            lines += [s + ";", "GO"]
        lines.append(f"-- second login ({EXEC_LOGIN}) checks: {'yes' if self.second_login else 'no'}")
        lines.append("-- cleanup:")
        lines += ["-- " + s + ";" for s in self.drop_statements()]
        return "\n".join(lines)

    def __repr__(self):
        return "Scenario(\n" + self.script() + "\n)"


# --------------------------------------------------------------------------
# Strategies
# --------------------------------------------------------------------------

@st.composite
def identifiers(draw, max_len: int, boundaries=(1, 59, 60, 63, 64)):
    """Identifier body of 1..max_len characters: ASCII, multibyte or mixed,
    with random letter case; lengths biased towards the byte boundaries of
    Babelfish identifier truncation (63 bytes) and the long-name rule (60)."""
    bnd = [b for b in boundaries if b <= max_len] + [max_len]
    length = draw(st.one_of(st.sampled_from(bnd), st.integers(1, 12), st.integers(1, max_len)))
    charset = draw(st.sampled_from(["ascii", "multibyte", "mixed"]))
    if charset == "ascii":
        first, rest = ASCII_LETTERS + "_", ASCII_REST
    elif charset == "multibyte":
        first, rest = MB_LETTERS, MB_LETTERS + "_0123456789"
    else:
        first, rest = ASCII_LETTERS + MB_LETTERS, ASCII_REST + MB_LETTERS
    head = draw(st.sampled_from(first))
    tail = draw(st.text(alphabet=rest, min_size=length - 1, max_size=length - 1))
    return head + tail


class TypePools:
    def __init__(self, types: List[SysType]):
        self.proc = [t for t in types if t.proc_param]
        self.proc_output = {t.spelling for t in types if t.proc_output}
        self.func = [t for t in types if t.func_param]
        self.ret = [t for t in types if t.ret]
        self.column = [t for t in types if t.column]
        self.column_once = {t.spelling for t in types if t.column and not t.column_twice}
        self.column_names = {t.spelling for t in self.column}
        self.func_names = {t.spelling for t in self.func}
        self.ret_names = {t.spelling for t in self.ret}
        self.alias_base = [t for t in types if t.alias_base]
        if not (self.proc and self.func and self.ret and self.column and self.alias_base):
            raise HarnessError("type discovery found an empty pool: " + repr(types))


@st.composite
def typmod_for(draw, spelling: str) -> str:
    fam = typmod_family(spelling)
    s = spelling.lower()
    if fam in ("fixed", "var"):
        lim = 4000 if s.startswith("n") else 8000
        choices = [st.just(""), st.just("(1)"), st.just(f"({lim})"),
                   st.integers(1, lim).map(lambda n: f"({n})")]
        if fam == "var":
            choices.append(st.just("(max)"))
        return draw(st.one_of(*choices))
    if fam == "dec":
        p = draw(st.one_of(st.sampled_from([1, 38]), st.integers(1, 38)))
        sc = draw(st.one_of(st.sampled_from([0, p]), st.integers(0, p)))
        return draw(st.sampled_from(["", f"({p})", f"({p},{sc})"]))
    if fam == "frac":
        return draw(st.one_of(st.just(""), st.integers(0, 7).map(lambda n: f"({n})")))
    if fam == "float":
        return draw(st.one_of(st.just(""), st.sampled_from([1, 24, 25, 53]).map(lambda n: f"({n})"),
                              st.integers(1, 53).map(lambda n: f"({n})")))
    return ""


@st.composite
def sys_type_sql(draw, pool: List[SysType]) -> str:
    t = draw(st.sampled_from(pool))
    return t.spelling + draw(typmod_for(t.spelling))


@st.composite
def column_list(draw, pools: TypePools, extra=()):
    """1-3 column types. extra: (alias name, base spelling) pairs of dbo alias
    types. A type that may appear only once per table (timestamp/rowversion),
    directly or through an alias, is not repeated."""
    extra = [e for e in extra if e[1] in pools.column_names]
    cols, once_used = [], False
    for _ in range(draw(st.integers(1, 3))):
        if extra and draw(st.integers(0, 4)) == 0:
            c, base = draw(st.sampled_from(extra))
        else:
            c = draw(sys_type_sql(pools.column))
            base = c.split("(")[0]
        if base in pools.column_once:
            if once_used:
                continue
            once_used = True
        cols.append(c)
    return cols


@st.composite
def scenarios(draw, pools: TypePools):
    n_extra = draw(st.integers(2, 3))
    pool_schemas = draw(st.permutations(SCHEMA_POOL))[:n_extra]
    use_dbo = draw(st.booleans())
    schemas = (["dbo"] if use_dbo else []) + list(pool_schemas)
    create_schemas = [s for s in schemas if s != "dbo"]

    # Alias types (some in dbo so they can be used in RETURNS and columns,
    # which reject schema-qualified alias types) and table types.
    aliases = []
    for i in range(draw(st.integers(0, 4))):
        sch = draw(st.sampled_from(["dbo"] + create_schemas))
        aliases.append(AliasDef(sch, f"{TYPE_PREFIX}al{i}", draw(sys_type_sql(pools.alias_base))))
    tvps = []
    for i in range(draw(st.integers(0, 2))):
        sch = draw(st.sampled_from(["dbo"] + create_schemas))
        cols = draw(column_list(pools))
        tvps.append(TvpDef(sch, f"{TYPE_PREFIX}tt{i}", cols))
    base_of = lambda a: a.base.split("(")[0]
    dbo_aliases = [(a.name, base_of(a)) for a in aliases if a.schema == "dbo"]
    ret_aliases = [n for n, b in dbo_aliases if b in pools.ret_names]
    func_aliases = [a for a in aliases if base_of(a) in pools.func_names]

    def param_type(kind):
        usable = aliases if kind == "P" else func_aliases
        options = ["sys"] * 6 + (["alias"] if usable else []) + (["tvp"] if tvps else [])
        if kind == "P":
            options.append("cursor")
        pk = draw(st.sampled_from(options))
        if pk == "sys":
            t = draw(sys_type_sql(pools.proc if kind == "P" else pools.func))
            return pk, t, t.split("(")[0]
        if pk == "alias":
            a = draw(st.sampled_from(usable))
            spell = (a.name if a.schema == "dbo" and draw(st.booleans()) else qual(a.schema, a.name))
            return pk, spell, base_of(a)
        if pk == "tvp":
            t = draw(st.sampled_from(tvps))
            return pk, (t.name if t.schema == "dbo" and draw(st.booleans()) else qual(t.schema, t.name)), None
        return "cursor", "CURSOR", None

    def draw_routine(kind, schema, name):
        pnames = draw(st.lists(identifiers(127, boundaries=(1, 59, 60, 63, 64, 127)), min_size=0, max_size=12,
                               unique_by=lambda s: s.casefold()))
        params = []
        for pn in pnames:
            pk, tsql, base = param_type(kind)
            out = False
            if kind == "P" and pk in ("sys", "alias"):
                out = draw(st.booleans()) and base in pools.proc_output
            dflt = pk in ("sys", "alias") and draw(st.integers(0, 5)) == 0
            params.append(Param(pn, tsql, pk, out, dflt))
        r = Routine(kind, schema, name, params)
        if kind == "FN":
            if ret_aliases and draw(st.integers(0, 4)) == 0:
                r.ret = draw(st.sampled_from(ret_aliases))
            else:
                r.ret = draw(sys_type_sql(pools.ret))
        elif kind == "TF":
            r.columns = draw(column_list(pools, dbo_aliases))
        elif kind == "IF":
            r.ncols = draw(st.integers(1, 3))
        return r

    second_login = draw(st.booleans())
    routines = []
    taken = set()
    for _ in range(draw(st.integers(1, 6))):
        kind = draw(st.sampled_from(["P", "FN", "TF", "IF"]))
        schema = draw(st.sampled_from(schemas))
        name = draw(identifiers(128, boundaries=(1, 59, 60, 63, 64, 128)))
        if name.casefold().startswith(TYPE_PREFIX) or (schema, name.casefold()) in taken:
            continue
        taken.add((schema, name.casefold()))
        routines.append(draw_routine(kind, schema, name))
        # same routine name in another schema, with its own kind and signature
        others = [s for s in schemas if s != schema and (s, name.casefold()) not in taken]
        if others and draw(st.integers(0, 2)) == 0:
            s2 = draw(st.sampled_from(others))
            taken.add((s2, name.casefold()))
            routines.append(draw_routine(draw(st.sampled_from(["P", "FN", "TF", "IF"])), s2, name))
    for r in routines:
        r.granted = second_login and draw(st.booleans())
    return Scenario(create_schemas, aliases, tvps, routines, second_login)


# --------------------------------------------------------------------------
# Harness
# --------------------------------------------------------------------------

class Harness:
    def __init__(self, cfg: Config):
        self.cfg = cfg
        self.exec_password = "Fz" + secrets.token_hex(12) + "!"
        self.dbo = None
        self.execc = None
        self.examples = 0
        self.full_checks = 0
        self.filtered_rows = 0
        self.p4_checks = 0
        self.run_tag = "setup"
        self.failure_file = None
        self.started = time.time()

    # ---- setup / teardown ----
    def setup(self):
        cfg = self.cfg
        master = tds_connect(cfg, cfg.user, cfg.password, "master")
        if tsql_query(master, "SELECT COUNT(*) FROM sys.databases WHERE name = ?", (FUZZ_DB,))[0][0]:
            raise HarnessError(f"database {FUZZ_DB} already exists; drop it (or run with a clean server) first")
        if psql(cfg, f"SELECT 1 FROM pg_namespace WHERE nspname = '{ORACLE_SCHEMA}'", fetch=True):
            raise HarnessError(f"schema {ORACLE_SCHEMA} already exists; drop it first")
        if tsql_query(master, "SELECT COUNT(*) FROM sys.server_principals WHERE name = ?", (EXEC_LOGIN,))[0][0]:
            raise HarnessError(f"login {EXEC_LOGIN} already exists; drop it first")
        tsql_exec(master, f"CREATE DATABASE {FUZZ_DB}")
        tsql_exec(master, f"CREATE LOGIN {EXEC_LOGIN} WITH PASSWORD = '{self.exec_password}'")
        master.close()

        # legacy views at 3ecbba689 (copied from the JDBC prepare file) + comparison views
        psql(cfg, "SET search_path TO sys, pg_catalog;\n" + extract_oracle_sql(cfg.mutate_oracle))
        psql(cfg, "SET search_path TO sys, pg_catalog;\n" + comparison_sql())
        psql(cfg, tsql_entry_views_sql())

        self.dbo = tds_connect(cfg, cfg.user, cfg.password, FUZZ_DB)
        tsql_exec(self.dbo, f"CREATE USER {EXEC_USER} FOR LOGIN {EXEC_LOGIN}")
        self.execc = tds_connect(cfg, EXEC_LOGIN, self.exec_password, FUZZ_DB)
        self.types = discover_types(cfg, self.dbo)
        self.pools = TypePools(self.types)
        self.assert_clean()
        self.full_check("setup")

    def teardown(self):
        cfg = self.cfg
        if self.execc is not None:
            self.execc.close()
        if self.dbo is not None:
            self.dbo.close()
        if cfg.keep:
            print(f"--keep: left database {FUZZ_DB}, login {EXEC_LOGIN} and schema {ORACLE_SCHEMA} in place")
            return
        psql(cfg, f"DROP VIEW IF EXISTS {FUZZ_DB_DBO}.fz_result, {FUZZ_DB_DBO}.fz_result_full, {FUZZ_DB_DBO}.fz_diff;")
        master = tds_connect(cfg, cfg.user, cfg.password, "master")
        tsql_exec(master, f"DROP DATABASE IF EXISTS {FUZZ_DB}")
        tsql_exec(master, f"IF SUSER_ID('{EXEC_LOGIN}') IS NOT NULL DROP LOGIN {EXEC_LOGIN}")
        master.close()
        psql(cfg, f"DROP SCHEMA IF EXISTS {ORACLE_SCHEMA} CASCADE;")

    # ---- checks ----
    def residue(self):
        return tsql_query(self.dbo, """
            SELECT (SELECT COUNT(*) FROM sys.objects WHERE type IN ('P', 'FN', 'IF', 'TF')),
                   (SELECT COUNT(*) FROM sys.types WHERE is_user_defined = 1),
                   (SELECT COUNT(*) FROM sys.schemas WHERE name NOT IN ('dbo', 'guest'))""")[0]

    def assert_clean(self):
        r = self.residue()
        if any(r):
            raise HarnessError(f"{FUZZ_DB} is not clean (routines, user types, schemas) = {r}")

    def check_result(self, conn, view: str, who: str, failures: List[str]):
        try:
            rows = tsql_query(conn, f"SELECT chk, rows_a, rows_b, a_minus_b, b_minus_a FROM dbo.{view}")
        except pyodbc.Error as e:
            failures.append(f"[{who}] query on dbo.{view} raised: {e}")
            return []
        for chk, ra, rb, amb, bma in rows:
            if amb or bma:
                failures.append(f"[{who}] {chk}: rows {ra} vs {rb}, a-b={amb}, b-a={bma}")
        return rows

    def full_check(self, label: str):
        if self.cfg.mutate_oracle:
            return  # the broken oracle also differs on sys routines; the self-test needs example failures
        failures = []
        rows = self.check_result(self.dbo, "fz_result_full", "dbo", failures)
        self.full_checks += 1
        if self.cfg.verbose:
            print(f"full check ({label}): {rows}")
        if failures:
            raise PropertyViolation("unfiltered comparison failed (" + label + "):\n" + "\n".join(failures))

    def object_ids(self, sc: Scenario):
        sql = " UNION ALL ".join(
            f"SELECT {i}, OBJECT_ID(N'{qual(r.schema, r.name)}')" for i, r in enumerate(sc.routines))
        ids = dict(tsql_query(self.dbo, sql))
        missing = [sc.routines[i].name for i, oid in ids.items() if oid is None]
        if missing:
            raise HarnessError(f"OBJECT_ID returned NULL for {missing}")
        return [ids[i] for i in range(len(sc.routines))]

    def rows_by_object(self, conn, view: str, ids) -> dict:
        idl = ",".join(str(i) for i in ids)
        return dict(tsql_query(conn, f"SELECT object_id, COUNT(*) FROM {view} WHERE object_id IN ({idl}) "
                                     f"GROUP BY object_id"))

    def run_example(self, sc: Scenario):
        self.examples += 1
        note(sc.script())
        if self.cfg.print_ddl:
            print(f"-- example {self.examples}\n{sc.script()}")
        created = []
        failures: List[str] = []
        try:
            for stmt in sc.setup_statements() + sc.grant_statements():
                try:
                    tsql_exec(self.dbo, stmt)
                except pyodbc.Error as e:
                    raise HarnessError(f"generated DDL failed: {stmt}\n{e}")
                created.append(stmt)

            # Properties 1, 3, 5 as dbo
            rows = self.check_result(self.dbo, "fz_result", "dbo", failures)
            ids = self.object_ids(sc)
            # sanity: the example's routines are what the filtered comparison sees
            expected = sum(r.expected_rows() for r in sc.routines)
            got = self.rows_by_object(self.dbo, "sys.all_parameters", ids)
            if sum(got.values()) != expected:
                failures.append(f"[dbo] sanity: sys.all_parameters returned {sum(got.values())} rows for the "
                                f"example routines, expected {expected} (per routine {got})")
            self.filtered_rows += sum(got.values())

            # Property 4 (and 1, 3, 5 again) as a user with EXECUTE on a subset
            if sc.second_login:
                self.p4_checks += 1
                self.check_result(self.execc, "fz_result", EXEC_USER, failures)
                granted = {oid for oid, r in zip(ids, sc.routines) if r.granted}
                for view in ("sys.all_parameters", "sys.parameters"):
                    dbo_rows = got if view == "sys.all_parameters" else self.rows_by_object(self.dbo, view, ids)
                    seen = set(self.rows_by_object(self.execc, view, ids))
                    if not seen <= granted:
                        failures.append(f"[{EXEC_USER}] P4 {view}: rows for non-granted routines "
                                        f"{sorted(seen - granted)}")
                    want = {oid for oid in granted if dbo_rows.get(oid)}
                    if seen != want:
                        failures.append(f"[{EXEC_USER}] P4 {view}: visible {sorted(seen)}, expected {sorted(want)}")

            if (self.cfg.full_every and self.examples % self.cfg.full_every == 0
                    and not self.cfg.mutate_oracle):
                frows = self.check_result(self.dbo, "fz_result_full", "dbo", failures)
                self.full_checks += 1
                if self.cfg.verbose:
                    print(f"full check: {frows}")

            if failures:
                try:
                    diff = tsql_query(self.dbo, "SELECT TOP 40 * FROM dbo.fz_diff")
                    failures += ["  diff: " + repr(d) for d in diff]
                except pyodbc.Error as e:
                    failures.append(f"  (fz_diff raised {e})")
            if self.cfg.verbose:
                print(f"example {self.examples}: {len(sc.routines)} routines, {expected} rows, checks {rows}")
        finally:
            self.cleanup(sc)
        if failures:
            self.save_failure(sc, failures)
            raise PropertyViolation("\n".join(failures))

    def cleanup(self, sc: Scenario):
        errs = []
        for stmt in sc.drop_statements():
            try:
                tsql_exec(self.dbo, stmt)
            except pyodbc.Error as e:
                # objects that were never created (DDL failed part-way)
                errs.append((stmt, str(e)))
        r = self.residue()
        if any(r):
            raise HarnessError(f"cleanup left objects behind {r}; drop errors: {errs}")

    def save_failure(self, sc: Scenario, failures: List[str]):
        self.cfg.failure_dir.mkdir(parents=True, exist_ok=True)
        # One file per run: Hypothesis replays the shrunk example last, so the
        # file ends up holding the minimal failing example.
        path = self.cfg.failure_dir / f"failure_{self.run_tag}.sql"
        path.write_text("-- failures:\n" + "\n".join("-- " + f for f in failures) + "\n" + sc.script() + "\n",
                        encoding="utf-8")
        self.failure_file = path


def run(cfg: Config) -> int:
    h = Harness(cfg)
    status = 0
    runs = 0
    try:
        h.setup()
        print(f"types: {len(h.types)} system types; proc {len(h.pools.proc)}, func {len(h.pools.func)}, "
              f"return {len(h.pools.ret)}, column {len(h.pools.column)}, alias base {len(h.pools.alias_base)}")
        base_seed = cfg.seed if cfg.seed is not None else secrets.randbelow(2 ** 31)
        db = None
        if cfg.example_db:
            from hypothesis.database import DirectoryBasedExampleDatabase
            db = DirectoryBasedExampleDatabase(cfg.example_db)
        while True:
            run_seed = base_seed + runs
            runs += 1
            h.run_tag = f"{datetime.datetime.now():%Y%m%d_%H%M%S}_seed{run_seed}"
            print(f"run {runs}: seed {run_seed}, max_examples {cfg.max_examples}", flush=True)

            @hypothesis_seed(run_seed)
            @settings(max_examples=cfg.max_examples, deadline=cfg.deadline, database=db,
                      suppress_health_check=list(HealthCheck), print_blob=True,
                      phases=[Phase.explicit, Phase.reuse, Phase.generate, Phase.target, Phase.shrink],
                      verbosity=settings.default.verbosity)
            @given(sc=scenarios(h.pools))
            def prop(sc):
                h.run_example(sc)

            prop()
            if cfg.time_budget is None or time.time() - h.started >= cfg.time_budget:
                break
        h.full_check("end")
        print("RESULT: PASS")
    except PropertyViolation as e:
        print(f"RESULT: FAIL\n{e}", file=sys.stderr)
        if h.failure_file:
            print(f"minimal failing example (T-SQL): {h.failure_file}", file=sys.stderr)
        status = 1
    except HarnessError as e:
        print(f"RESULT: HARNESS ERROR\n{e}", file=sys.stderr)
        status = 2
    finally:
        elapsed = time.time() - h.started
        print(f"stats: runs {runs}, examples executed {h.examples}, second-login examples {h.p4_checks}, "
              f"example parameter rows compared {h.filtered_rows}, unfiltered checks {h.full_checks}, "
              f"elapsed {elapsed:.0f} s")
        try:
            h.teardown()
        except Exception as e:  # report, keep the original status
            print(f"teardown failed: {e}", file=sys.stderr)
            status = status or 2
    return status


if __name__ == "__main__":
    sys.exit(run(parse_args(sys.argv[1:])))

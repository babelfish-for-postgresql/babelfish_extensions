#!/usr/bin/env python3
"""Generate a T-SQL script that creates N routines for the sys.parameters benchmark.

The mix is fixed by a seed: about 50% procedures, 25% scalar functions,
15% multi-statement table functions and 10% inline table functions, each with
0 to 12 parameters of varied types and typmods, including alias types,
table-valued parameters (not in inline table functions), and OUTPUT and CURSOR
parameters (procedures only, as T-SQL requires). About 4% of routines have names of
100 characters and about 4% of parameters have names of at least 60 bytes,
which Babelfish stores truncated with an entry in
sys.babelfish_identifier_mapping. Routines go into the schemas dbo and bs2.

One routine is always dbo.bench_target_proc with 12 parameters; the benchmark
uses its object_id for the lookups. The other N - 1 are random.

Usage: gen_routines.py N [--seed S] > routines.sql
Run the output with sqlcmd in the benchmark database.
"""

import argparse
import random

SCALAR_TYPES = [
    lambda r: "int",
    lambda r: "bigint",
    lambda r: "smallint",
    lambda r: "tinyint",
    lambda r: "bit",
    lambda r: "decimal(%d,%d)" % _prec_scale(r),
    lambda r: "numeric(%d,%d)" % _prec_scale(r),
    lambda r: "float",
    lambda r: "real",
    lambda r: "money",
    lambda r: "smallmoney",
    lambda r: "char(%d)" % r.randint(1, 200),
    lambda r: "varchar(%d)" % r.randint(1, 8000),
    lambda r: "varchar(max)",
    lambda r: "nchar(%d)" % r.randint(1, 200),
    lambda r: "nvarchar(%d)" % r.randint(1, 4000),
    lambda r: "nvarchar(max)",
    lambda r: "binary(%d)" % r.randint(1, 200),
    lambda r: "varbinary(%d)" % r.randint(1, 8000),
    lambda r: "varbinary(max)",
    lambda r: "date",
    lambda r: "time(%d)" % r.randint(0, 7),
    lambda r: "datetime",
    lambda r: "datetime2(%d)" % r.randint(0, 7),
    lambda r: "datetimeoffset(%d)" % r.randint(0, 7),
    lambda r: "smalldatetime",
    lambda r: "uniqueidentifier",
    lambda r: "sql_variant",
    lambda r: "xml",
    lambda r: "sysname",
    lambda r: "dbo.bench_alias_int",
    lambda r: "dbo.bench_alias_vc",
]


def _prec_scale(r):
    p = r.randint(1, 38)
    return p, r.randint(0, p)


def param_name(r, i):
    if r.random() < 0.04:
        # at least 60 bytes: stored truncated, original kept in the mapping
        return "@p%02d_" % i + "long_parameter_name_" * 4
    return "@p%02d" % i


def routine_name(r, kind, i):
    base = "bench_%s_%05d" % (kind, i)
    if r.random() < 0.04:
        base = (base + "_" + "long_routine_name_" * 6)[:100]
    return base


def params(r, n, allow_out, allow_tvp, allow_cursor=False):
    out = []
    for i in range(n):
        name = param_name(r, i)
        if allow_cursor and r.random() < 0.02:
            out.append("%s CURSOR VARYING OUTPUT" % name)
            continue
        if allow_tvp and r.random() < 0.02:
            out.append("%s dbo.bench_tt READONLY" % name)
            continue
        t = r.choice(SCALAR_TYPES)(r)
        if allow_out and r.random() < 0.2:
            out.append("%s %s OUTPUT" % (name, t))
        else:
            out.append("%s %s" % (name, t))
    return out


def routine(r, i):
    schema = "dbo" if r.random() < 0.8 else "bs2"
    k = r.random()
    n = r.randint(0, 12)
    if k < 0.50:
        name = routine_name(r, "p", i)
        ps = params(r, n, True, True, True)
        return "CREATE PROCEDURE %s.%s %s\nAS SELECT 1;" % (
            schema, name, ", ".join(ps))
    if k < 0.75:
        name = routine_name(r, "f", i)
        ps = params(r, n, False, True)
        ret = r.choice(SCALAR_TYPES[:30])(r)
        return ("CREATE FUNCTION %s.%s (%s)\nRETURNS %s\nAS BEGIN RETURN NULL; END;"
                % (schema, name, ", ".join(ps), ret))
    if k < 0.90:
        name = routine_name(r, "tf", i)
        ps = params(r, n, False, True)
        return ("CREATE FUNCTION %s.%s (%s)\nRETURNS @t TABLE (a int, b nvarchar(20))\n"
                "AS BEGIN RETURN; END;" % (schema, name, ", ".join(ps)))
    name = routine_name(r, "if", i)
    ps = params(r, n, False, False)
    return ("CREATE FUNCTION %s.%s (%s)\nRETURNS TABLE\nAS RETURN (SELECT 1 AS a);"
            % (schema, name, ", ".join(ps)))


TARGET = """CREATE PROCEDURE dbo.bench_target_proc
    @p00 int, @p01 bigint OUTPUT, @p02 decimal(18,4), @p03 varchar(100),
    @p04 nvarchar(max), @p05 datetime2(3), @p06 varbinary(16) OUTPUT,
    @p07 dbo.bench_alias_vc, @p08 dbo.bench_tt READONLY, @p09 CURSOR VARYING OUTPUT,
    @p10_long_parameter_name_long_parameter_name_long_parameter_name_ nchar(10),
    @p11 uniqueidentifier
AS SELECT 1;"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("n", type=int)
    ap.add_argument("--seed", type=int, default=20261222)
    a = ap.parse_args()
    r = random.Random(a.seed)
    print("SET NOCOUNT ON;\nGO")
    print("CREATE SCHEMA bs2;\nGO")
    print("CREATE TYPE dbo.bench_alias_int FROM int;\nGO")
    print("CREATE TYPE dbo.bench_alias_vc FROM varchar(40);\nGO")
    print("CREATE TYPE dbo.bench_tt AS TABLE (a int, b varchar(10));\nGO")
    print(TARGET + "\nGO")
    for i in range(1, a.n):
        print(routine(r, i) + "\nGO")


if __name__ == "__main__":
    main()

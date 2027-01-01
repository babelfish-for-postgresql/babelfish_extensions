------------------------------------------------------------------------------
---- Include changes related to other datatypes except spatial types here ----
------------------------------------------------------------------------------

-- complain if script is sourced in psql, rather than via ALTER EXTENSION
\echo Use "ALTER EXTENSION ""babelfishpg_common"" UPDATE TO '6.4.0'" to load this file. \quit

/*
 * UUIDv7 (time-ordered) generator, backed by PG 18 uuidv7(). It returns
 * UNIQUEIDENTIFIER so that it can be sent to TDS clients, unlike pg_catalog.uuidv7().
 * The built-in uuidv7 exists only in PostgreSQL 18 and later.
 */
CREATE OR REPLACE FUNCTION sys.uuidv7()
RETURNS sys.UNIQUEIDENTIFIER
AS 'uuidv7'
LANGUAGE internal VOLATILE STRICT PARALLEL SAFE;

-- datetime vs pg_catalog.date
CREATE OR REPLACE FUNCTION sys.datetime_eq_date(sys.DATETIME, pg_catalog.date)
RETURNS bool
AS 'timestamp_eq_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.datetime_ne_date(sys.DATETIME, pg_catalog.date)
RETURNS bool
AS 'timestamp_ne_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.datetime_lt_date(sys.DATETIME, pg_catalog.date)
RETURNS bool
AS 'timestamp_lt_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.datetime_le_date(sys.DATETIME, pg_catalog.date)
RETURNS bool
AS 'timestamp_le_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.datetime_gt_date(sys.DATETIME, pg_catalog.date)
RETURNS bool
AS 'timestamp_gt_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.datetime_ge_date(sys.DATETIME, pg_catalog.date)
RETURNS bool
AS 'timestamp_ge_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

-- pg_catalog.date vs datetime
CREATE OR REPLACE FUNCTION sys.date_eq_datetime(pg_catalog.date, sys.DATETIME)
RETURNS bool
AS 'date_eq_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.date_ne_datetime(pg_catalog.date, sys.DATETIME)
RETURNS bool
AS 'date_ne_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.date_lt_datetime(pg_catalog.date, sys.DATETIME)
RETURNS bool
AS 'date_lt_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.date_le_datetime(pg_catalog.date, sys.DATETIME)
RETURNS bool
AS 'date_le_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.date_gt_datetime(pg_catalog.date, sys.DATETIME)
RETURNS bool
AS 'date_gt_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.date_ge_datetime(pg_catalog.date, sys.DATETIME)
RETURNS bool
AS 'date_ge_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.datetime_date_cmp(sys.DATETIME, pg_catalog.date)
RETURNS INT4
AS 'timestamp_cmp_date'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.date_datetime_cmp(pg_catalog.date, sys.DATETIME)
RETURNS INT4
AS 'date_cmp_timestamp'
LANGUAGE internal IMMUTABLE STRICT PARALLEL SAFE;

-- Operators between datetime and date. All 12 are created in one block, so they
-- exist together or not at all, and checking one of them is enough.
DO $$
BEGIN
IF NOT EXISTS (SELECT 1 FROM pg_catalog.pg_operator WHERE oprname = '<' AND oprleft = 'sys.datetime'::regtype AND oprright = 'pg_catalog.date'::regtype AND oprnamespace = 'sys'::regnamespace) THEN
CREATE OPERATOR sys.= (
    LEFTARG    = sys.DATETIME,
    RIGHTARG   = pg_catalog.date,
    COMMUTATOR = OPERATOR(sys.=),
    NEGATOR    = OPERATOR(sys.<>),
    PROCEDURE  = sys.datetime_eq_date,
    RESTRICT   = eqsel,
    JOIN       = eqjoinsel,
    MERGES
);

CREATE OPERATOR sys.<> (
    LEFTARG    = sys.DATETIME,
    RIGHTARG   = pg_catalog.date,
    NEGATOR    = OPERATOR(sys.=),
    COMMUTATOR = OPERATOR(sys.<>),
    PROCEDURE  = sys.datetime_ne_date,
    RESTRICT   = neqsel,
    JOIN       = neqjoinsel
);

CREATE OPERATOR sys.< (
    LEFTARG    = sys.DATETIME,
    RIGHTARG   = pg_catalog.date,
    NEGATOR    = OPERATOR(sys.>=),
    COMMUTATOR = OPERATOR(sys.>),
    PROCEDURE  = sys.datetime_lt_date,
    RESTRICT   = scalarltsel,
    JOIN       = scalarltjoinsel
);

CREATE OPERATOR sys.<= (
    LEFTARG    = sys.DATETIME,
    RIGHTARG   = pg_catalog.date,
    NEGATOR    = OPERATOR(sys.>),
    COMMUTATOR = OPERATOR(sys.>=),
    PROCEDURE  = sys.datetime_le_date,
    RESTRICT   = scalarlesel,
    JOIN       = scalarlejoinsel
);

CREATE OPERATOR sys.> (
    LEFTARG    = sys.DATETIME,
    RIGHTARG   = pg_catalog.date,
    NEGATOR    = OPERATOR(sys.<=),
    COMMUTATOR = OPERATOR(sys.<),
    PROCEDURE  = sys.datetime_gt_date,
    RESTRICT   = scalargtsel,
    JOIN       = scalargtjoinsel
);

CREATE OPERATOR sys.>= (
    LEFTARG    = sys.DATETIME,
    RIGHTARG   = pg_catalog.date,
    NEGATOR    = OPERATOR(sys.<),
    COMMUTATOR = OPERATOR(sys.<=),
    PROCEDURE  = sys.datetime_ge_date,
    RESTRICT   = scalargesel,
    JOIN       = scalargejoinsel
);

CREATE OPERATOR sys.= (
    LEFTARG    = pg_catalog.date,
    RIGHTARG   = sys.DATETIME,
    COMMUTATOR = OPERATOR(sys.=),
    NEGATOR    = OPERATOR(sys.<>),
    PROCEDURE  = sys.date_eq_datetime,
    RESTRICT   = eqsel,
    JOIN       = eqjoinsel,
    MERGES
);

CREATE OPERATOR sys.<> (
    LEFTARG    = pg_catalog.date,
    RIGHTARG   = sys.DATETIME,
    NEGATOR    = OPERATOR(sys.=),
    COMMUTATOR = OPERATOR(sys.<>),
    PROCEDURE  = sys.date_ne_datetime,
    RESTRICT   = neqsel,
    JOIN       = neqjoinsel
);

CREATE OPERATOR sys.< (
    LEFTARG    = pg_catalog.date,
    RIGHTARG   = sys.DATETIME,
    NEGATOR    = OPERATOR(sys.>=),
    COMMUTATOR = OPERATOR(sys.>),
    PROCEDURE  = sys.date_lt_datetime,
    RESTRICT   = scalarltsel,
    JOIN       = scalarltjoinsel
);

CREATE OPERATOR sys.<= (
    LEFTARG    = pg_catalog.date,
    RIGHTARG   = sys.DATETIME,
    NEGATOR    = OPERATOR(sys.>),
    COMMUTATOR = OPERATOR(sys.>=),
    PROCEDURE  = sys.date_le_datetime,
    RESTRICT   = scalarlesel,
    JOIN       = scalarlejoinsel
);

CREATE OPERATOR sys.> (
    LEFTARG    = pg_catalog.date,
    RIGHTARG   = sys.DATETIME,
    NEGATOR    = OPERATOR(sys.<=),
    COMMUTATOR = OPERATOR(sys.<),
    PROCEDURE  = sys.date_gt_datetime,
    RESTRICT   = scalargtsel,
    JOIN       = scalargtjoinsel
);

CREATE OPERATOR sys.>= (
    LEFTARG    = pg_catalog.date,
    RIGHTARG   = sys.DATETIME,
    NEGATOR    = OPERATOR(sys.<),
    COMMUTATOR = OPERATOR(sys.<=),
    PROCEDURE  = sys.date_ge_datetime,
    RESTRICT   = scalargesel,
    JOIN       = scalargejoinsel
);
END IF;
END $$;

-- Operator class for datetime_ops to incorporate the operators between datetime and date for Index scan
DO $$
BEGIN
IF NOT EXISTS (SELECT 1 FROM pg_catalog.pg_opclass opc JOIN pg_catalog.pg_opfamily opf ON opc.opcfamily = opf.oid WHERE opc.opcname = 'datetime_date_ops' AND opc.opcnamespace = 'sys'::regnamespace AND opf.opfname = 'datetime_ops' AND opf.opfnamespace = 'sys'::regnamespace) THEN
CREATE OPERATOR CLASS sys.datetime_date_ops
FOR TYPE sys.DATETIME USING btree FAMILY sys.datetime_ops AS
    OPERATOR    1   sys.<  (sys.DATETIME, pg_catalog.date),
    OPERATOR    2   sys.<= (sys.DATETIME, pg_catalog.date),
    OPERATOR    3   sys.=  (sys.DATETIME, pg_catalog.date),
    OPERATOR    4   sys.>= (sys.DATETIME, pg_catalog.date),
    OPERATOR    5   sys.>  (sys.DATETIME, pg_catalog.date),
    FUNCTION    1   sys.datetime_date_cmp(sys.DATETIME, pg_catalog.date);
END IF;
END $$;

-- Operator class for datetime_ops to incorporate the operators between date and datetime for Index scan
DO $$
BEGIN
IF NOT EXISTS (SELECT 1 FROM pg_catalog.pg_opclass opc JOIN pg_catalog.pg_opfamily opf ON opc.opcfamily = opf.oid WHERE opc.opcname = 'date_datetime_ops' AND opc.opcnamespace = 'sys'::regnamespace AND opf.opfname = 'datetime_ops' AND opf.opfnamespace = 'sys'::regnamespace) THEN
CREATE OPERATOR CLASS sys.date_datetime_ops
FOR TYPE sys.DATETIME USING btree FAMILY sys.datetime_ops AS
    OPERATOR    1   sys.<  (pg_catalog.date, sys.DATETIME),
    OPERATOR    2   sys.<= (pg_catalog.date, sys.DATETIME),
    OPERATOR    3   sys.=  (pg_catalog.date, sys.DATETIME),
    OPERATOR    4   sys.>= (pg_catalog.date, sys.DATETIME),
    OPERATOR    5   sys.>  (pg_catalog.date, sys.DATETIME),
    FUNCTION    1   sys.date_datetime_cmp(pg_catalog.date, sys.DATETIME);
END IF;
END $$;

-- A merge join on datetime = date needs the date vs date operators in the same
-- family, as in pg_catalog.datetime_ops
DO $$
BEGIN
IF NOT EXISTS (SELECT 1 FROM pg_catalog.pg_amop amop JOIN pg_catalog.pg_opfamily opf ON amop.amopfamily = opf.oid WHERE opf.opfname = 'datetime_ops' AND opf.opfnamespace = 'sys'::regnamespace AND opf.opfmethod = (SELECT oid FROM pg_catalog.pg_am WHERE amname = 'btree') AND amop.amoplefttype = 'pg_catalog.date'::regtype AND amop.amoprighttype = 'pg_catalog.date'::regtype) THEN
ALTER OPERATOR FAMILY sys.datetime_ops USING btree ADD
    OPERATOR    1   pg_catalog.<  (pg_catalog.date, pg_catalog.date),
    OPERATOR    2   pg_catalog.<= (pg_catalog.date, pg_catalog.date),
    OPERATOR    3   pg_catalog.=  (pg_catalog.date, pg_catalog.date),
    OPERATOR    4   pg_catalog.>= (pg_catalog.date, pg_catalog.date),
    OPERATOR    5   pg_catalog.>  (pg_catalog.date, pg_catalog.date),
    FUNCTION    1   (pg_catalog.date, pg_catalog.date) pg_catalog.date_cmp(pg_catalog.date, pg_catalog.date);
END IF;
END $$;

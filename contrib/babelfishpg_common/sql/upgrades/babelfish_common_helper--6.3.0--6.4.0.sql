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
-- fixeddecimal -> int assignment casts moved from PL/pgSQL to C (BABEL-7315)
CREATE OR REPLACE FUNCTION sys._round_fixeddecimal_to_int8(In arg sys.fixeddecimal)
RETURNS INT8
AS 'babelfishpg_common', 'fixeddecimal_round_int8'
LANGUAGE C STABLE STRICT;

CREATE OR REPLACE FUNCTION sys._round_fixeddecimal_to_int4(In arg sys.fixeddecimal)
RETURNS INT4
AS 'babelfishpg_common', 'fixeddecimal_round_int4'
LANGUAGE C STABLE STRICT;

CREATE OR REPLACE FUNCTION sys._round_fixeddecimal_to_int2(In arg sys.fixeddecimal)
RETURNS INT2
AS 'babelfishpg_common', 'fixeddecimal_round_int2'
LANGUAGE C STABLE STRICT;

-- numeric -> int assignment casts and bit -> datetime casts moved to C (BABEL-7315)
CREATE OR REPLACE FUNCTION sys._trunc_numeric_to_int8(In arg numeric)
RETURNS INT8
AS 'babelfishpg_common', 'numeric_trunc_int8'
LANGUAGE C STABLE STRICT;

CREATE OR REPLACE FUNCTION sys._trunc_numeric_to_int4(In arg numeric)
RETURNS INT4
AS 'babelfishpg_common', 'numeric_trunc_int4'
LANGUAGE C STABLE STRICT;

CREATE OR REPLACE FUNCTION sys._trunc_numeric_to_int2(In arg numeric)
RETURNS INT2
AS 'babelfishpg_common', 'numeric_trunc_int2'
LANGUAGE C STABLE STRICT;

CREATE OR REPLACE FUNCTION sys.bit2datetime(IN num sys.BIT)
RETURNS sys.DATETIME
AS 'babelfishpg_common', 'bit_datetime'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.bit2smalldatetime(IN num sys.BIT)
RETURNS sys.SMALLDATETIME
AS 'babelfishpg_common', 'bit_datetime'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

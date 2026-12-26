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

-- tinyint operators, smallmoney with tinyint operators and int2/int4/int8
-- divided by money: C functions instead of SQL bodies that cannot be inlined.
CREATE OR REPLACE FUNCTION sys.tinyintum(sys.TINYINT)
RETURNS sys.TINYINT
AS 'babelfishpg_common', 'tinyintum'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintpl(sys.TINYINT, sys.TINYINT)
RETURNS sys.TINYINT
AS 'babelfishpg_common', 'tinyintpl'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintmi(sys.TINYINT, sys.TINYINT)
RETURNS sys.TINYINT
AS 'babelfishpg_common', 'tinyintmi'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintmul(sys.TINYINT, sys.TINYINT)
RETURNS sys.TINYINT
AS 'babelfishpg_common', 'tinyintmul'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintdiv(sys.TINYINT, sys.TINYINT)
RETURNS sys.TINYINT
AS 'babelfishpg_common', 'tinyintdiv'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.smallmoneytinyintpl(sys.SMALLMONEY, sys.TINYINT)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'smallmoneytinyintpl'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.smallmoneytinyintmi(sys.SMALLMONEY, sys.TINYINT)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'smallmoneytinyintmi'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.smallmoneytinyintmul(sys.SMALLMONEY, sys.TINYINT)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'smallmoneytinyintmul'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.smallmoneytinyintdiv(sys.SMALLMONEY, sys.TINYINT)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'smallmoneytinyintdiv'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintsmallmoneypl(sys.TINYINT, sys.SMALLMONEY)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'tinyintsmallmoneypl'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintsmallmoneymi(sys.TINYINT, sys.SMALLMONEY)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'tinyintsmallmoneymi'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintsmallmoneymul(sys.TINYINT, sys.SMALLMONEY)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'tinyintsmallmoneymul'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.tinyintsmallmoneydiv(sys.TINYINT, sys.SMALLMONEY)
RETURNS sys.SMALLMONEY
AS 'babelfishpg_money', 'tinyintsmallmoneydiv'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.int2fixeddecimaldiv_money(INT2, sys.FIXEDDECIMAL)
RETURNS sys.MONEY
AS 'babelfishpg_money', 'int2fixeddecimaldiv_money'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.int4fixeddecimaldiv_money(INT4, sys.FIXEDDECIMAL)
RETURNS sys.MONEY
AS 'babelfishpg_money', 'int4fixeddecimaldiv_money'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION sys.int8fixeddecimaldiv_money(INT8, sys.FIXEDDECIMAL)
RETURNS sys.MONEY
AS 'babelfishpg_money', 'int8fixeddecimaldiv_money'
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

------------------------------------------------------------------------------
---- Include changes related to other datatypes except spatial types here ----
------------------------------------------------------------------------------

-- complain if script is sourced in psql, rather than via ALTER EXTENSION
\echo Use "ALTER EXTENSION ""babelfishpg_common"" UPDATE TO '6.4.0'" to load this file. \quit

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

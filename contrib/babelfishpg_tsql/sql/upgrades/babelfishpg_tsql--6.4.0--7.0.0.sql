-- complain if script is sourced in psql, rather than via ALTER EXTENSION
\echo Use "ALTER EXTENSION ""babelfishpg_tsql"" UPDATE TO '7.0.0'" to load this file. \quit
-- add 'sys' to search path for the convenience
SELECT set_config('search_path', 'sys, '||current_setting('search_path'), false);

CREATE OR REPLACE PROCEDURE babelfish_drop_deprecated_object(object_type varchar, schema_name varchar, object_name varchar, arg_types varchar DEFAULT '') AS
$$
DECLARE
    error_msg text;
    query1 text;
    query2 text;
    full_object_name text;
BEGIN
    -- Construct full object name with argument types if provided (for aggregates)
    IF arg_types <> '' THEN
        full_object_name := pg_catalog.format('%s.%s(%s)', schema_name, object_name, arg_types);
    ELSE
        full_object_name := pg_catalog.format('%s.%s', schema_name, object_name);
    END IF;

    query1 := pg_catalog.format('alter extension babelfishpg_tsql drop %s %s', object_type, full_object_name);
    query2 := pg_catalog.format('drop %s %s', object_type, full_object_name);
    execute query1;
    execute query2;
EXCEPTION
    when object_not_in_prerequisite_state then --if 'alter extension' statement fails
        GET STACKED DIAGNOSTICS error_msg = MESSAGE_TEXT;
        raise warning '%', error_msg;
    when dependent_objects_still_exist then --if 'drop view' statement fails
        GET STACKED DIAGNOSTICS error_msg = MESSAGE_TEXT;
        raise warning '%', error_msg;
    when undefined_function then --if 'Deprecated function does not exist'
        GET STACKED DIAGNOSTICS error_msg = MESSAGE_TEXT;
        raise warning '%', error_msg;
end
$$
LANGUAGE plpgsql;

-- please add your SQL here
/*
 * Note: These SQL statements may get executed multiple times specially when some features get backpatched.
 * So make sure that any SQL statement (DDL/DML) being added here can be executed multiple times without affecting
 * final behaviour.
 */

-- BABEL-7236: parse-affecting session settings for the routine ANTLR parse cache.
-- Existing rows get NULL. They were cached by an older version, so they miss on antlr_parse_cache_bbf_version anyway.
SET allow_system_table_mods = on;
ALTER TABLE sys.babelfish_function_ext ADD COLUMN IF NOT EXISTS antlr_parse_cache_settings BYTEA DEFAULT NULL;
RESET allow_system_table_mods;

-- Session settings that change the ANTLR parse, to find why a parse cache lookup misses.
-- With a routine OID, also the values stored with its cached parse tree.
CREATE OR REPLACE FUNCTION sys.antlr_parse_cache_settings(
    IN routine_oid OID DEFAULT NULL,
    OUT setting_name TEXT,
    OUT session_value TEXT,
    OUT cached_value TEXT,
    OUT is_match BOOLEAN
) RETURNS SETOF RECORD
AS 'babelfishpg_tsql', 'antlr_parse_cache_settings'
LANGUAGE C VOLATILE PARALLEL RESTRICTED;

CREATE OR REPLACE FUNCTION sys.babelfish_update_server_collation_name() RETURNS VOID
LANGUAGE C
AS 'babelfishpg_common', 'babelfish_update_server_collation_name';

DO
LANGUAGE plpgsql
$$
BEGIN
    -- Check if the GUC is empty
    IF current_setting('babelfishpg_tsql.restored_server_collation_name', true) <> '' THEN
        -- Call the function to update the collation
        EXECUTE 'SELECT sys.babelfish_update_server_collation_name()';
    END IF;
END;
$$;

DROP FUNCTION sys.babelfish_update_server_collation_name();

-- reset babelfishpg_tsql.restored_server_collation_name GUC
do
language plpgsql
$$
    declare
        query text;
    begin
        query := pg_catalog.format('alter database %s reset babelfishpg_tsql.restored_server_collation_name', CURRENT_DATABASE());
        execute query;
    end;
$$;

-- Several types tie on DATA_TYPE, AUTO_INCREMENT, MONEY and USERTYPE, so row
-- order was implementation-dependent. TYPE_NAME is unique and makes it total.
CREATE OR REPLACE VIEW sys.sp_datatype_info_view_odbc_version_2 AS 
SELECT TYPE_NAME, DATA_TYPE, "PRECISION", LITERAL_PREFIX, LITERAL_SUFFIX,
       CAST(CREATE_PARAMS AS CHAR(20)) AS CREATE_PARAMS, 
       NULLABLE, CASE_SENSITIVE, SEARCHABLE,
       UNSIGNED_ATTRIBUTE, MONEY, AUTO_INCREMENT, LOCAL_TYPE_NAME,
       MINIMUM_SCALE, MAXIMUM_SCALE, SQL_DATA_TYPE, SQL_DATETIME_SUB,
       NUM_PREC_RADIX, INTERVAL_PRECISION, USERTYPE
FROM sys.sp_datatype_info_helper(2::smallint, false) 
ORDER BY DATA_TYPE, AUTO_INCREMENT, MONEY, USERTYPE, TYPE_NAME;

GRANT SELECT ON sys.sp_datatype_info_view_odbc_version_2 TO PUBLIC;

CREATE OR REPLACE VIEW sys.sp_datatype_info_view_odbc_version_3 AS 
SELECT TYPE_NAME, DATA_TYPE, "PRECISION", LITERAL_PREFIX, LITERAL_SUFFIX,
       CAST(CREATE_PARAMS AS CHAR(20)) AS CREATE_PARAMS, 
       NULLABLE, CASE_SENSITIVE, SEARCHABLE,
       UNSIGNED_ATTRIBUTE, MONEY, AUTO_INCREMENT, LOCAL_TYPE_NAME,
       MINIMUM_SCALE, MAXIMUM_SCALE, SQL_DATA_TYPE, SQL_DATETIME_SUB,
       NUM_PREC_RADIX, INTERVAL_PRECISION, USERTYPE
FROM sys.sp_datatype_info_helper(3::smallint, false) 
ORDER BY DATA_TYPE, AUTO_INCREMENT, MONEY, USERTYPE, TYPE_NAME;

GRANT SELECT ON sys.sp_datatype_info_view_odbc_version_3 TO PUBLIC;

CREATE OR REPLACE VIEW sys.sp_datatype_info_100_view_odbc_version_2 AS 
SELECT TYPE_NAME, DATA_TYPE, "PRECISION", LITERAL_PREFIX, LITERAL_SUFFIX,
       CAST(CREATE_PARAMS AS CHAR(20)) AS CREATE_PARAMS, 
       NULLABLE, CASE_SENSITIVE, SEARCHABLE,
       UNSIGNED_ATTRIBUTE, MONEY, AUTO_INCREMENT, LOCAL_TYPE_NAME,
       MINIMUM_SCALE, MAXIMUM_SCALE, SQL_DATA_TYPE, SQL_DATETIME_SUB,
       NUM_PREC_RADIX, INTERVAL_PRECISION, USERTYPE
FROM sys.sp_datatype_info_helper(2::smallint, true) 
ORDER BY DATA_TYPE, AUTO_INCREMENT, MONEY, USERTYPE, TYPE_NAME;

GRANT SELECT ON sys.sp_datatype_info_100_view_odbc_version_2 TO PUBLIC;

CREATE OR REPLACE VIEW sys.sp_datatype_info_100_view_odbc_version_3 AS 
SELECT TYPE_NAME, DATA_TYPE, "PRECISION", LITERAL_PREFIX, LITERAL_SUFFIX,
       CAST(CREATE_PARAMS AS CHAR(20)) AS CREATE_PARAMS, 
       NULLABLE, CASE_SENSITIVE, SEARCHABLE,
       UNSIGNED_ATTRIBUTE, MONEY, AUTO_INCREMENT, LOCAL_TYPE_NAME,
       MINIMUM_SCALE, MAXIMUM_SCALE, SQL_DATA_TYPE, SQL_DATETIME_SUB,
       NUM_PREC_RADIX, INTERVAL_PRECISION, USERTYPE
FROM sys.sp_datatype_info_helper(3::smallint, true) 
ORDER BY DATA_TYPE, AUTO_INCREMENT, MONEY, USERTYPE, TYPE_NAME;

GRANT SELECT ON sys.sp_datatype_info_100_view_odbc_version_3 TO PUBLIC;

-- Upgrades through 6.0.0 created sp_datatype_info[_100]_view_version_{2,3} and pointed the
-- procedures at them, while a fresh install uses the _odbc_ views above. Point the procedures
-- at the _odbc_ views and drop the old views.
CREATE OR REPLACE PROCEDURE sys.sp_datatype_info(
    "@data_type" int = 0, 
    "@odbcver" smallint = 2)
AS $$
BEGIN
    IF @odbcver = 3
    BEGIN
        SELECT * FROM sys.sp_datatype_info_view_odbc_version_3
        WHERE @data_type = 0 OR DATA_TYPE = @data_type;
    END
    ELSE
    BEGIN
        SELECT * FROM sys.sp_datatype_info_view_odbc_version_2
        WHERE @data_type = 0 OR DATA_TYPE = @data_type;
    END
END;
$$
LANGUAGE pltsql;

CREATE OR REPLACE PROCEDURE sys.sp_datatype_info_100(
    "@data_type" int = 0,
    "@odbcver" smallint = 2)
AS $$
BEGIN
    IF @odbcver = 3
    BEGIN
        SELECT * FROM sys.sp_datatype_info_100_view_odbc_version_3
        WHERE @data_type = 0 OR DATA_TYPE = @data_type;
    END
    ELSE
    BEGIN
        SELECT * FROM sys.sp_datatype_info_100_view_odbc_version_2
        WHERE @data_type = 0 OR DATA_TYPE = @data_type;
    END
END;
$$
LANGUAGE pltsql;

DO $$
DECLARE
    exception_message text;
BEGIN
    ALTER VIEW sys.sp_datatype_info_view_version_2 RENAME TO sp_datatype_info_view_version_2_deprecated_in_7_0_0;
    CALL sys.babelfish_drop_deprecated_object('view', 'sys', 'sp_datatype_info_view_version_2_deprecated_in_7_0_0');
EXCEPTION WHEN undefined_table THEN
    GET STACKED DIAGNOSTICS
    exception_message = MESSAGE_TEXT;
    RAISE WARNING '%', exception_message;
END;
$$;

DO $$
DECLARE
    exception_message text;
BEGIN
    ALTER VIEW sys.sp_datatype_info_view_version_3 RENAME TO sp_datatype_info_view_version_3_deprecated_in_7_0_0;
    CALL sys.babelfish_drop_deprecated_object('view', 'sys', 'sp_datatype_info_view_version_3_deprecated_in_7_0_0');
EXCEPTION WHEN undefined_table THEN
    GET STACKED DIAGNOSTICS
    exception_message = MESSAGE_TEXT;
    RAISE WARNING '%', exception_message;
END;
$$;

DO $$
DECLARE
    exception_message text;
BEGIN
    ALTER VIEW sys.sp_datatype_info_100_view_version_2 RENAME TO sp_datatype_info_100_view_version_2_deprecated_in_7_0_0;
    CALL sys.babelfish_drop_deprecated_object('view', 'sys', 'sp_datatype_info_100_view_version_2_deprecated_in_7_0_0');
EXCEPTION WHEN undefined_table THEN
    GET STACKED DIAGNOSTICS
    exception_message = MESSAGE_TEXT;
    RAISE WARNING '%', exception_message;
END;
$$;

DO $$
DECLARE
    exception_message text;
BEGIN
    ALTER VIEW sys.sp_datatype_info_100_view_version_3 RENAME TO sp_datatype_info_100_view_version_3_deprecated_in_7_0_0;
    CALL sys.babelfish_drop_deprecated_object('view', 'sys', 'sp_datatype_info_100_view_version_3_deprecated_in_7_0_0');
EXCEPTION WHEN undefined_table THEN
    GET STACKED DIAGNOSTICS
    exception_message = MESSAGE_TEXT;
    RAISE WARNING '%', exception_message;
END;
$$;

-- Drops the temporary procedure used by the upgrade script.
-- Please have this be one of the last statements executed in this upgrade script.
DROP PROCEDURE sys.babelfish_drop_deprecated_object(varchar, varchar, varchar, varchar);

-- After upgrade, always run analyze for all babelfish catalogs.
CALL sys.analyze_babelfish_catalogs();

-- Reset search_path to not affect any subsequent scripts
SELECT set_config('search_path', trim(leading 'sys, ' from current_setting('search_path')), false);

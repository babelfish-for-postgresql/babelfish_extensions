-- complain if script is sourced in psql, rather than via ALTER EXTENSION
\echo Use "ALTER EXTENSION ""babelfishpg_tsql"" UPDATE TO '7.1.0'" to load this file. \quit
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

-- sys.sp_rename passes the internal procedure whether the new name is the
-- generated name of another DEFAULT of the table.
DO $$
DECLARE
    exception_message text;
BEGIN
    ALTER PROCEDURE sys.babelfish_sp_rename_internal(sys.nvarchar, sys.SYSNAME, sys.nvarchar, char, sys.nvarchar) RENAME TO babelfish_sp_rename_internal_deprecated_in_7_1_0;
    CALL sys.babelfish_drop_deprecated_object('procedure', 'sys', 'babelfish_sp_rename_internal_deprecated_in_7_1_0');
EXCEPTION WHEN undefined_function THEN
    GET STACKED DIAGNOSTICS
    exception_message = MESSAGE_TEXT;
    RAISE WARNING '%', exception_message;
END;
$$;
CREATE OR REPLACE PROCEDURE sys.babelfish_sp_rename_internal(
	IN "@objname" sys.nvarchar(776),
	IN "@newname" sys.SYSNAME,
	IN "@schemaname" sys.nvarchar(776),
	IN "@objtype" char(2) DEFAULT NULL,
	IN "@curr_relname" sys.nvarchar(776) DEFAULT NULL,
	-- whether @newname is the generated name of another DEFAULT of the table
	IN "@generated_name_in_use" sys.bit DEFAULT 0
) AS 'babelfishpg_tsql', 'sp_rename_internal' LANGUAGE C;
-- sys.sp_rename runs as its caller and calls this, so PUBLIC needs EXECUTE. For a
-- constraint or DEFAULT, the C function checks owner or db_ddladmin before any
-- catalog write; other renames, a plain index too, run ALTER statements that check
-- the owner themselves.
GRANT EXECUTE on PROCEDURE sys.babelfish_sp_rename_internal TO PUBLIC;

-- sys.sp_rename renames CHECK, DEFAULT, FOREIGN KEY, PRIMARY KEY and UNIQUE
-- constraints; no Caution after an error.
CREATE OR REPLACE PROCEDURE sys.sp_rename(
	IN "@objname" sys.nvarchar(776) = NULL,
	IN "@newname" sys.SYSNAME = NULL,
	IN "@objtype" sys.varchar(13) DEFAULT NULL
)
LANGUAGE 'pltsql'
AS $$
BEGIN
	SET @objtype = sys.TRIM(@objtype);
	If @objtype IS NULL
		BEGIN
			THROW 33557097, N'Please provide @objtype that is supported in Babelfish', 1;
		END
	ELSE IF @objtype = 'STATISTICS'
		BEGIN
			THROW 33557097, N'Feature not supported: renaming object type Statistics', 1;
		END
	ELSE IF @objtype = 'DATABASE'
		BEGIN
			exec sys.sp_renamedb @objname, @newname;
		END
	ELSE
		BEGIN
			DECLARE @subname sys.nvarchar(776);
			DECLARE @schemaname sys.nvarchar(776);
			DECLARE @dbname sys.nvarchar(776);
			DECLARE @curr_relname sys.nvarchar(776);
			
			EXEC sys.babelfish_sp_rename_word_parse @objname, @objtype, @subname OUT, @curr_relname OUT, @schemaname OUT, @dbname OUT;

			DECLARE @currtype char(2);

			-- whether @newname is the generated name of another DEFAULT of the table
			DECLARE @generated_name_in_use sys.bit = 0;
			-- set when only the DEFAULT list can find @subname (db_ddladmin)
			DECLARE @find_default sys.bit = 0;
			DECLARE @relid INT = 0;
			DECLARE @parent_id INT;
			DECLARE @con_id INT;

			IF @objtype = 'COLUMN'
				BEGIN
					DECLARE @col_count INT;
					SELECT @col_count = COUNT(*)FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = sys.babelfish_truncate_identifier(pg_catalog.lower(@curr_relname)) and COLUMN_NAME = sys.babelfish_truncate_identifier(pg_catalog.lower(@subname));
					IF @col_count < 0
						BEGIN
							THROW 33557097, N'There is no object with the given @objname.', 1;
						END
					SET @currtype = 'CO';
				END
			ELSE IF @objtype = 'INDEX'
				BEGIN
					DECLARE @index_count INT;
					-- Look the table up in pg_class by its physical name: the truncated, lowercased form of
					-- either its original or its physical name. Scanning sys.objects here is far slower.
					SELECT @relid = CAST(c.oid AS INT) FROM pg_class c INNER JOIN sys.schemas s1 ON c.relnamespace = s1.schema_id WHERE s1.name = @schemaname AND c.relname = sys.babelfish_truncate_identifier(pg_catalog.lower(@curr_relname));
					IF @relid = 0
						BEGIN
							THROW 33557097, N'There is no object with the given @objname.', 1;
						END
					SELECT @index_count = COUNT(*) FROM pg_index i JOIN pg_class c ON i.indexrelid = c.oid
						WHERE i.indrelid = @relid AND c.relname = sys.babelfish_construct_unique_index_name(pg_catalog.lower(@subname), pg_catalog.lower(@curr_relname));
					IF @index_count < 0
						BEGIN
							THROW 33557097, N'There is no object with the given @objname.', 1;
						END
					SET @currtype = 'IX';
				END
			ELSE IF @objtype = 'USERDATATYPE'
				BEGIN
					DECLARE @alias_count INT;
					SELECT @alias_count = COUNT(*) FROM sys.types t1 INNER JOIN sys.schemas s1 ON t1.schema_id = s1.schema_id 
					WHERE s1.name = @schemaname AND t1.name = @subname;
					IF @alias_count > 1
						BEGIN
							THROW 33557097, N'There are multiple objects with the given @objname.', 1;
						END
					IF @alias_count < 1
						BEGIN
							THROW 33557097, N'There is no object with the given @objname.', 1;
						END
					SET @currtype = 'AL';				
				END
			ELSE IF @objtype = 'OBJECT'
				BEGIN
					DECLARE @count INT;
					SELECT o1.type, o1.object_id, o1.parent_object_id INTO #tempTable FROM sys.objects o1 INNER JOIN sys.schemas s1 ON o1.schema_id = s1.schema_id 
					WHERE s1.name = @schemaname AND (o1.name = @subname OR o1.object_id = OBJECT_ID(sys.babelfish_truncate_identifier(pg_catalog.lower(@schemaname)) + '.' + sys.babelfish_truncate_identifier(pg_catalog.lower(@subname))));
					SELECT @count = COUNT(*) FROM #tempTable;

					IF @count < 1
						BEGIN
							-- sys.objects does not show routines which current user cannot execute but
							-- roles like db_ddladmin allow renaming a procedure even though they cannot
							-- execute it, so search again in pg_proc if count is zero
							DROP TABLE #tempTable;
							SELECT CAST(CASE 
											WHEN p.prokind = 'p' THEN 'P'
											WHEN p.prokind = 'a' THEN 'AF'
											WHEN format_type(p.prorettype, NULL) = 'trigger' THEN 'TR'
											ELSE 'FN'
										END as sys.bpchar(2)) AS type, CAST(NULL AS INT) AS object_id, CAST(NULL AS INT) AS parent_object_id INTO #tempTable
							FROM pg_proc p INNER JOIN sys.schemas s1 ON p.pronamespace = s1.schema_id
							WHERE s1.name = @schemaname AND CAST(p.proname AS sys.sysname) = sys.babelfish_truncate_identifier(pg_catalog.lower(@subname));
							SELECT @count = COUNT(*) FROM #tempTable;
						END
					IF @count > 1
						BEGIN
							THROW 33557097, N'There are multiple objects with the given @objname.', 1;
						END
					IF @count < 1
						BEGIN
							-- TABLE TYPE: check if there is a match in sys.table_types (if we cannot alter sys.objects table_type naming)
							SELECT @count = COUNT(*) FROM sys.table_types tt1 INNER JOIN sys.schemas s1 ON tt1.schema_id = s1.schema_id 
							WHERE s1.name = @schemaname AND tt1.name = @subname;
							IF @count > 1
								BEGIN
									THROW 33557097, N'There are multiple objects with the given @objname.', 1;
								END
							ELSE IF @count < 1 AND @subname IS NOT NULL AND sys.db_name() IS NOT NULL
								AND sys.is_member('db_ddladmin') = 1 AND sys.is_member('db_owner') = 0
								-- sys.objects shows a DEFAULT only to a user with a privilege on
								-- its table and column, which db_ddladmin need not have (db_owner
								-- sees them all), so it is looked for in the DEFAULT list below;
								-- this is not the rights check, which the internal procedure
								-- makes. Roles are only known with a current database.
								SET @find_default = 1;
							ELSE IF @count < 1
								BEGIN
									THROW 33557097, N'There is no object with the given @objname.', 1;
								END
							ELSE
								BEGIN
									SET @currtype = 'TT'
								END
						END
					IF @currtype IS NULL
						BEGIN
							SELECT @currtype = type from #tempTable;
						END
					IF @currtype = 'TR' OR @currtype = 'TA'
						BEGIN
							DECLARE @physical_schema_name sys.nvarchar(776) = '';
							SELECT @physical_schema_name = nspname FROM sys.babelfish_namespace_ext WHERE dbid = sys.db_id() AND orig_name = @schemaname;
							SELECT @curr_relname = relname FROM pg_catalog.pg_trigger tr LEFT JOIN pg_catalog.pg_class c ON tr.tgrelid = c.oid LEFT JOIN pg_catalog.pg_namespace n ON c.relnamespace = n.oid 
							WHERE tr.tgname = @subname AND n.nspname = @physical_schema_name;
						END
					IF @currtype IN ('C', 'D', 'F', 'PK', 'UQ')
						SELECT @parent_id = parent_object_id, @con_id = object_id FROM #tempTable;
				END
			ELSE
				BEGIN
					THROW 33557097, N'Provided @objtype is not currently supported in Babelfish', 1;
				END
			-- DEFAULTs, named as sys.default_constraints names them, of the table of a
			-- constraint or index renamed (all of the schema only for @find_default).
			-- That view lists a DEFAULT only to a user with a privilege on its table and column,
			-- which db_ddladmin need not have, so the catalog is read, as for routines above.
			IF @find_default = 1 OR @currtype IN ('IX', 'C', 'D', 'F', 'PK', 'UQ')
				BEGIN
					DECLARE @defaults_of INT = CASE WHEN @currtype = 'IX' THEN @relid ELSE @parent_id END;
					SELECT CAST(d.oid AS INT) AS object_id, CAST(d.adrelid AS INT) AS parent_object_id,
						CAST(COALESCE(CAST(bim.original_identifier_name AS sys.nvarchar(128)),
							'DF_' + COALESCE(CASE WHEN pg_catalog.octet_length(c.relname) >= 60 THEN
								(SELECT TOP 1 pg_catalog.lower(pg_catalog.substring(opt, 23)) FROM pg_catalog.unnest(c.reloptions) AS opt
								WHERE opt LIKE 'bbf_original_rel_name=%') END,
							CAST(c.relname AS sys.nvarchar(128))) + '_' + CAST(d.oid AS sys.varchar(10))) AS sys.sysname)
							COLLATE DATABASE_DEFAULT AS name,
						CASE WHEN bim.original_identifier_name IS NULL THEN 1 ELSE 0 END AS is_system_named
					INTO #defaults
					FROM pg_catalog.pg_attrdef d
					INNER JOIN pg_catalog.pg_attribute a ON a.attrelid = d.adrelid AND a.attnum = d.adnum
					INNER JOIN pg_catalog.pg_class c ON c.oid = d.adrelid
					INNER JOIN pg_catalog.pg_namespace n ON n.oid = c.relnamespace
					INNER JOIN sys.schemas s1 ON s1.schema_id = c.relnamespace
					LEFT JOIN sys.babelfish_identifier_mapping bim ON bim.nspname = n.nspname
						AND bim.pg_catalog_type = CAST(CAST('pg_catalog.pg_attrdef' AS pg_catalog.regclass) AS pg_catalog.oid)
						AND bim.parent_name = c.relname AND bim.truncated_identifier_name = a.attname
					WHERE s1.name = @schemaname AND a.attgenerated = '' AND c.relkind IN ('r', 'p') AND c.relispartition = 0
						AND (@defaults_of IS NULL OR d.adrelid = @defaults_of)
						AND NOT EXISTS (SELECT 1 FROM pg_catalog.pg_depend dep
							WHERE dep.classid = CAST(CAST('pg_catalog.pg_class' AS pg_catalog.regclass) AS pg_catalog.oid)
							AND dep.objid = c.oid AND dep.objsubid = 0
							AND dep.refclassid = CAST(CAST('pg_catalog.pg_type' AS pg_catalog.regclass) AS pg_catalog.oid)
							AND dep.deptype = 'i');
					IF @find_default = 1
						BEGIN
							DROP TABLE #tempTable;
							SELECT CAST('D' AS sys.bpchar(2)) AS type, object_id, parent_object_id INTO #tempTable
							FROM #defaults WHERE name = @subname;
							SELECT @count = COUNT(*) FROM #tempTable;
							IF @count > 1
								THROW 33557097, N'There are multiple objects with the given @objname.', 1;
							IF @count < 1
								THROW 33557097, N'There is no object with the given @objname.', 1;
							SET @currtype = 'D';
							SELECT @parent_id = parent_object_id, @con_id = object_id FROM #tempTable;
						END
					IF @currtype <> 'IX'
						BEGIN
							-- the rename works on the table of the constraint, and a DEFAULT
							-- is named by its column
							SELECT @curr_relname = c.relname FROM pg_catalog.pg_class c WHERE c.oid = @parent_id;
							IF @currtype = 'D'
								SELECT @subname = a.attname FROM pg_catalog.pg_attrdef d INNER JOIN pg_catalog.pg_attribute a ON a.attrelid = d.adrelid AND a.attnum = d.adnum
								WHERE d.oid = @con_id;
						END
					IF EXISTS (SELECT 1 FROM #defaults WHERE parent_object_id = COALESCE(@parent_id, @relid) AND is_system_named = 1
						AND (@currtype <> 'D' OR object_id <> @con_id) AND name = @newname)
						SET @generated_name_in_use = 1;
				END
			EXEC sys.babelfish_sp_rename_internal @subname, @newname, @schemaname, @currtype, @curr_relname, @generated_name_in_use;
			-- A statement-level error (15248, 15335) lets the procedure go on;
			-- T-SQL prints no Caution then and returns 1.
			IF @@ERROR <> 0
				RETURN 1;
			PRINT 'Caution: Changing any part of an object name could break scripts and stored procedures.';
		END
END;
$$;
GRANT EXECUTE on PROCEDURE sys.sp_rename(IN sys.nvarchar(776), IN sys.SYSNAME, IN sys.varchar(13)) TO PUBLIC;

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


-- Planner support function for sys.year, sys.month and sys.day.
-- CREATE OR REPLACE of those functions resets SUPPORT, so repeat the ALTER after it.
CREATE OR REPLACE FUNCTION sys.babelfish_datepart_support(internal)
RETURNS internal
AS 'babelfishpg_tsql', 'babelfish_datepart_support'
LANGUAGE C STRICT;

ALTER FUNCTION sys.day(ANYELEMENT) SUPPORT sys.babelfish_datepart_support;
ALTER FUNCTION sys.month(ANYELEMENT) SUPPORT sys.babelfish_datepart_support;
ALTER FUNCTION sys.year(ANYELEMENT) SUPPORT sys.babelfish_datepart_support;

-- Drops the temporary procedure used by the upgrade script.
-- Please have this be one of the last statements executed in this upgrade script.
DROP PROCEDURE sys.babelfish_drop_deprecated_object(varchar, varchar, varchar, varchar);

-- After upgrade, always run analyze for all babelfish catalogs.
CALL sys.analyze_babelfish_catalogs();

-- Reset search_path to not affect any subsequent scripts
SELECT set_config('search_path', trim(leading 'sys, ' from current_setting('search_path')), false);

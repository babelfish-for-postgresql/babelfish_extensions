-- complain if script is sourced in psql, rather than via ALTER EXTENSION
\echo Use "ALTER EXTENSION ""babelfishpg_tsql"" UPDATE TO '6.5.0'" to load this file. \quit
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


-- Partition copies of CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE constraints,
-- and the copies of a FOREIGN KEY that references a partitioned table, are not
-- shown; the parent constraint is listed once. Recreated below: sp_fkeys_view,
-- sys.all_objects, sys.sysforeignkeys, sys.foreign_key_columns,
-- sys.foreign_keys, sys.check_constraints, sys.key_constraints, and in
-- information_schema_tsql table_constraints_internal(), CONSTRAINT_COLUMN_USAGE
-- and key_column_usage.
CREATE OR REPLACE VIEW sys.sp_fkeys_view AS
SELECT
CAST(nsp_ext2.dbname AS sys.sysname) AS PKTABLE_QUALIFIER,
CAST(bbf_nsp2.orig_name AS sys.sysname) AS PKTABLE_OWNER ,
COALESCE(
    CASE WHEN pg_catalog.octet_length(c2.relname) >= 60 THEN
        (SELECT pg_catalog.lower(pg_catalog.substring(opt, 23) COLLATE "C")
         FROM pg_catalog.unnest(c2.reloptions) opt
         WHERE opt LIKE 'bbf_original_rel_name=%'
         LIMIT 1)
    END,
    c2.relname::text)::sys.sysname AS PKTABLE_NAME,
CAST(COALESCE(
    (SELECT pg_catalog.substring(opt, pg_catalog.length('bbf_original_name=') + 1) COLLATE "C"
     FROM pg_catalog.unnest(a2.attoptions) opt
     WHERE opt LIKE 'bbf_original_name=%'
     LIMIT 1),
    a2.attname) AS sys.sysname) AS PKCOLUMN_NAME,
CAST(nsp_ext.dbname AS sys.sysname) AS FKTABLE_QUALIFIER,
CAST(bbf_nsp.orig_name AS sys.sysname) AS FKTABLE_OWNER ,
COALESCE(
    CASE WHEN pg_catalog.octet_length(c.relname) >= 60 THEN
        (SELECT pg_catalog.lower(pg_catalog.substring(opt, 23) COLLATE "C")
         FROM pg_catalog.unnest(c.reloptions) opt
         WHERE opt LIKE 'bbf_original_rel_name=%'
         LIMIT 1)
    END,
    c.relname::text)::sys.sysname AS FKTABLE_NAME,
CAST(COALESCE(
    (SELECT pg_catalog.substring(opt, pg_catalog.length('bbf_original_name=') + 1) COLLATE "C"
     FROM pg_catalog.unnest(a.attoptions) opt
     WHERE opt LIKE 'bbf_original_name=%'
     LIMIT 1),
    a.attname) AS sys.sysname) AS FKCOLUMN_NAME,
CAST(nr AS smallint) AS KEY_SEQ,
CASE
   WHEN const1.confupdtype = 'c' THEN CAST(0 AS smallint) -- cascade
   WHEN const1.confupdtype = 'a' THEN CAST(1 AS smallint) -- no action
   WHEN const1.confupdtype = 'n' THEN CAST(2 AS smallint) -- set null
   WHEN const1.confupdtype = 'd' THEN CAST(3 AS smallint) -- set default
END AS UPDATE_RULE,

CASE
   WHEN const1.confdeltype = 'c' THEN CAST(0 AS smallint) -- cascade
   WHEN const1.confdeltype = 'a' THEN CAST(1 AS smallint) -- no action
   WHEN const1.confdeltype = 'n' THEN CAST(2 AS smallint) -- set null
   WHEN const1.confdeltype = 'd' THEN CAST(3 AS smallint) -- set default
   ELSE CAST(0 AS smallint)
END AS DELETE_RULE,
CAST(COALESCE(
		CASE WHEN octet_length(const1.conname) >= 60 THEN
			(SELECT pg_catalog.lower(m.original_identifier_name COLLATE "C")
			 FROM sys.babelfish_identifier_mapping m
			 WHERE m.truncated_identifier_name = const1.conname
				 AND m.nspname = nsp_ext.nspname
				 AND m.pg_catalog_type = 'pg_constraint'::regclass::oid
				 AND m.parent_name = c.relname
			 LIMIT 1)
		END,
		const1.conname::text) AS sys.sysname) AS FK_NAME,
CAST(COALESCE(
		CASE WHEN octet_length(const2.conname) >= 60 THEN
			(SELECT pg_catalog.lower(m.original_identifier_name COLLATE "C")
			 FROM sys.babelfish_identifier_mapping m
			 WHERE m.truncated_identifier_name = const2.conname
				 AND m.nspname = nsp_ext2.nspname
				 AND m.pg_catalog_type = 'pg_constraint'::regclass::oid
				 AND m.parent_name = c2.relname
			 LIMIT 1)
		END,
		const2.conname::text) AS sys.sysname) AS PK_NAME,
CASE
   WHEN const1.condeferrable = false THEN CAST(7 as smallint) -- not deferrable
   ELSE (CASE WHEN const1.condeferred = false THEN CAST(6 as smallint) --  not deferred by default
              ELSE CAST(5 as smallint) -- deferred by default
         END)
END AS DEFERRABILITY

FROM (pg_constraint const1
-- join with nsp_Ext to get constraints in current namespace
JOIN sys.pg_namespace_ext nsp_ext ON nsp_ext.oid = const1.connamespace
--get the table names corresponding to foreign keys
JOIN pg_class c ON const1.conrelid = c.oid AND const1.contype ='f' AND const1.conparentid = 0
-- join wiht bbf_nsp to get all constraint related to tsql endpoint and the owner of foreign key
JOIN sys.babelfish_namespace_ext bbf_nsp ON bbf_nsp.nspname = nsp_ext.nspname AND bbf_nsp.dbid = sys.db_id()
-- lateral join to use the conkey and confkey to join with pg_attribute to get column names
CROSS JOIN LATERAL unnest(const1.conkey,const1.confkey) WITH ORDINALITY AS ak(j, k, nr)
            LEFT JOIN pg_attribute a
                       ON (a.attrelid = const1.conrelid AND a.attnum = ak.j)
            LEFT JOIN pg_attribute a2
                       ON (a2.attrelid = const1.confrelid AND a2.attnum = ak.k)
)
-- get the index that foreign key depends on
LEFT JOIN pg_depend d1 ON d1.objid = const1.oid AND d1.classid = 'pg_constraint'::regclass
           AND d1.refclassid = 'pg_class'::regclass AND d1.refobjsubid = 0
-- get the pkey/ukey constraint for this index
LEFT JOIN pg_depend d2 ON d2.refclassid = 'pg_constraint'::regclass AND d2.classid = 'pg_class'::regclass AND d2.objid = d1.refobjid AND d2.objsubid = 0 AND d2.deptype = 'i'
-- get the constraint name from new pg_constraint
LEFT JOIN pg_constraint const2 ON const2.oid = d2.refobjid AND const2.contype IN ('p', 'u') AND const2.conrelid = const1.confrelid
-- get the namespace name for primary key
LEFT JOIN sys.pg_namespace_ext nsp_ext2 ON const2.connamespace = nsp_ext2.oid
-- get the owner name for primary key
LEFT JOIN sys.babelfish_namespace_ext bbf_nsp2 ON bbf_nsp2.nspname = nsp_ext2.nspname AND bbf_nsp2.dbid = sys.db_id()
-- get the table name for primary key
LEFT JOIN pg_class c2 ON const2.conrelid = c2.oid AND const2.contype IN ('p', 'u');

GRANT SELECT ON sys.sp_fkeys_view TO PUBLIC;

create or replace view sys.all_objects as
WITH tt_internal AS MATERIALIZED (
  SELECT typrelid FROM sys.table_types_internal
)
select 
    name collate sys.database_default
  , cast (object_id as integer) 
  , cast ( principal_id as integer)
  , cast (schema_id as integer)
  , cast (parent_object_id as integer)
  , type collate sys.database_default
  , cast (type_desc as sys.nvarchar(60))
  , cast (create_date as sys.datetime)
  , cast (modify_date as sys.datetime)
  , is_ms_shipped
  , cast (is_published as sys.bit)
  , cast (is_schema_published as sys.bit)
from
(
-- Currently for pg_class, pg_proc UNIONs, we separated user defined objects and system objects because the 
-- optimiser will be able to make a better estimation of number of rows(in case the query contains a filter on 
-- is_ms_shipped column) and in turn chooses a better query plan. 

-- details of system tables
select
    t.relname::sys.sysname as name
  , t.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , 0 as parent_object_id
  , 'U'::char(2) as type
  , 'USER_TABLE' as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , 1::sys.bit as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_class t inner join pg_namespace s on s.oid = t.relnamespace
left join tt_internal tt on t.oid = tt.typrelid
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = t.relname and nis.schemaid = s.oid and nis.type = 'U'
where t.relpersistence in ('p', 'u', 't')
and t.relkind = 'r'
and (s.nspname = 'sys' or (nis.name is not null and ext.nspname is not null))
and tt.typrelid is null
and has_table_privilege(t.oid, 'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,TRIGGER')
 
union all
-- details of user defined tables
select
    COALESCE(
        CASE WHEN pg_catalog.octet_length(t.relname) >= 60 THEN
            (SELECT pg_catalog.lower(pg_catalog.substring(opt, 23) COLLATE "C")
             FROM pg_catalog.unnest(t.reloptions) opt
             WHERE opt LIKE 'bbf_original_rel_name=%'
             LIMIT 1)
        END,
        t.relname::text)::sys.sysname as name
  , t.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , 0 as parent_object_id
  , 'U'::char(2) as type
  , 'USER_TABLE' as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , 0::sys.bit as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_class t inner join pg_namespace s on s.oid = t.relnamespace
left join tt_internal tt on t.oid = tt.typrelid
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = t.relname and nis.schemaid = s.oid and nis.type = 'U'
where t.relpersistence in ('p', 'u', 't')
and (t.relkind = 'r' or t.relkind = 'p')
and t.relispartition = false
and s.nspname <> 'sys' and nis.name is null
and ext.nspname is not null
and tt.typrelid is null
and has_table_privilege(t.oid, 'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,TRIGGER')
 
union all
-- details of system views
select
    t.relname::sys.sysname as name
  , t.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , 0 as parent_object_id
  , 'V'::char(2) as type
  , 'VIEW'::varchar(60) as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , 1::sys.bit as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_class t inner join pg_namespace s on s.oid = t.relnamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = t.relname and nis.schemaid = s.oid and nis.type = 'V'
where t.relkind = 'v'
and (s.nspname = 'sys' or (nis.name is not null and ext.nspname is not null))
and has_table_privilege(t.oid, 'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,TRIGGER')
union all
-- Details of user defined views
select
    COALESCE(
        CASE WHEN pg_catalog.octet_length(t.relname) >= 60 THEN
            (SELECT pg_catalog.lower(pg_catalog.substring(opt, 23) COLLATE "C")
             FROM pg_catalog.unnest(t.reloptions) opt
             WHERE opt LIKE 'bbf_original_rel_name=%'
             LIMIT 1)
        END,
        t.relname::text)::sys.sysname as name
  , t.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , 0 as parent_object_id
  , 'V'::char(2) as type
  , 'VIEW'::varchar(60) as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , 0::sys.bit as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_class t inner join pg_namespace s on s.oid = t.relnamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = t.relname and nis.schemaid = s.oid and nis.type = 'V'
where t.relkind = 'v'
and s.nspname <> 'sys' and nis.name is null
and ext.nspname is not null
and has_table_privilege(t.oid, 'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,TRIGGER')
union all
-- details of user defined and system foreign key constraints
select
    COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = c.connamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text)::sys.sysname as name
  , c.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , c.conrelid as parent_object_id
  , 'F'::char(2) as type
  , 'FOREIGN_KEY_CONSTRAINT'
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , CAST ((s.nspname = 'sys' or nis.name is not null) as sys.bit ) as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_constraint c
inner join pg_namespace s on s.oid = c.connamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = c.conname and nis.schemaid = s.oid and nis.type = 'F'
where 
c.contype = 'f' and c.conparentid = 0
and (s.nspname = 'sys' or ext.nspname is not null)
union all
-- details of user defined and system primary key constraints
select
    COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = c.connamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text)::sys.sysname as name
  , c.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , c.conrelid as parent_object_id
  , 'PK'::char(2) as type
  , 'PRIMARY_KEY_CONSTRAINT' as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , CAST ((s.nspname = 'sys' or nis.name is not null) as sys.bit) as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_constraint c
inner join pg_namespace s on s.oid = c.connamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = c.conname and nis.schemaid = s.oid and nis.type = 'PK'
where 
c.contype = 'p' and c.conparentid = 0
and (s.nspname = 'sys' or ext.nspname is not null)
union all
-- details of system defined procedures
select
    p.proname::sys.sysname as name 
  , case
    when t.typname = 'trigger' then tr.oid else p.oid
  end as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , cast (case when tr.tgrelid is not null 
  		       then tr.tgrelid 
  		       else 0 end as int) 
    as parent_object_id
  , case p.prokind
      when 'p' then 'P'::char(2)
      when 'a' then 'AF'::char(2)
      else
        case 
          when t.typname = 'trigger'
            then 'TR'::char(2)
          when p.proretset then
            case 
              when t.typtype = 'c'
                then 'TF'::char(2)
              else 'IF'::char(2)
            end
          else 'FN'::char(2)
        end
    end as type
  , case p.prokind
      when 'p' then 'SQL_STORED_PROCEDURE'::varchar(60)
      when 'a' then 'AGGREGATE_FUNCTION'::varchar(60)
      else
        case 
          when t.typname = 'trigger'
            then 'SQL_TRIGGER'::varchar(60)
          when p.proretset then
            case 
              when t.typtype = 'c'
                then 'SQL_TABLE_VALUED_FUNCTION'::varchar(60)
              else 'SQL_INLINE_TABLE_VALUED_FUNCTION'::varchar(60)
            end
          else 'SQL_SCALAR_FUNCTION'::varchar(60)
        end
    end as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , 1::sys.bit as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_proc p
inner join pg_namespace s on s.oid = p.pronamespace
inner join pg_catalog.pg_type t on t.oid = p.prorettype
left join pg_trigger tr on tr.tgfoid = p.oid
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = p.proname and nis.schemaid = s.oid 
and nis.type = (case p.prokind
      when 'p' then 'P'::char(2)
      when 'a' then 'AF'::char(2)
      else
        case 
          when t.typname = 'trigger'
            then 'TR'::char(2)
          when p.proretset then
            case 
              when t.typtype = 'c'
                then 'TF'::char(2)
              else 'IF'::char(2)
            end
          else 'FN'::char(2)
        end
    end)
where (s.nspname = 'sys' or (nis.name is not null and ext.nspname is not null))
and has_function_privilege(p.oid, 'EXECUTE')
and p.proname != 'pltsql_call_handler'
 
union all
-- details of user defined procedures
select
    COALESCE(CASE WHEN pg_catalog.octet_length(p.proname) >= 60 THEN (SELECT pg_catalog.lower(bfe.orig_name COLLATE "C") FROM sys.babelfish_function_ext bfe WHERE bfe.funcname = p.proname AND bfe.nspname = s.nspname LIMIT 1) END, p.proname::text)::sys.sysname as name 
  , case
      when t.typname = 'trigger' then tr.oid else p.oid
    end as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , cast (case when tr.tgrelid is not null 
  		       then tr.tgrelid 
  		       else 0 end as int) 
    as parent_object_id
  , case p.prokind
      when 'p' then 'P'::char(2)
      when 'a' then 'AF'::char(2)
      else
        case 
          when t.typname = 'trigger'
            then 'TR'::char(2)
          when p.proretset then
            case 
              when t.typtype = 'c'
                then 'TF'::char(2)
              else 'IF'::char(2)
            end
          else 'FN'::char(2)
        end
    end as type
  , case p.prokind
      when 'p' then 'SQL_STORED_PROCEDURE'::varchar(60)
      when 'a' then 'AGGREGATE_FUNCTION'::varchar(60)
      else
        case 
          when t.typname = 'trigger'
            then 'SQL_TRIGGER'::varchar(60)
          when p.proretset then
            case 
              when t.typtype = 'c'
                then 'SQL_TABLE_VALUED_FUNCTION'::varchar(60)
              else 'SQL_INLINE_TABLE_VALUED_FUNCTION'::varchar(60)
            end
          else 'SQL_SCALAR_FUNCTION'::varchar(60)
        end
    end as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , 0::sys.bit as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_proc p
inner join pg_namespace s on s.oid = p.pronamespace
inner join pg_catalog.pg_type t on t.oid = p.prorettype
left join pg_trigger tr on tr.tgfoid = p.oid
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = p.proname and nis.schemaid = s.oid 
and nis.type = (case p.prokind
      when 'p' then 'P'::char(2)
      when 'a' then 'AF'::char(2)
      else
        case 
          when t.typname = 'trigger'
            then 'TR'::char(2)
          when p.proretset then
            case 
              when t.typtype = 'c'
                then 'TF'::char(2)
              else 'IF'::char(2)
            end
          else 'FN'::char(2)
        end
    end)
where s.nspname <> 'sys' and nis.name is null
and ext.nspname is not null
and has_function_privilege(p.oid, 'EXECUTE')
 
union all
-- details of all default constraints
select
    COALESCE(bim.original_identifier_name::text,
      'DF_' || COALESCE(
        CASE WHEN pg_catalog.octet_length(o.relname) >= 60 THEN
            (SELECT pg_catalog.lower(pg_catalog.substring(opt, 23) COLLATE "C")
             FROM pg_catalog.unnest(o.reloptions) opt
             WHERE opt LIKE 'bbf_original_rel_name=%'
             LIMIT 1)
        END,
        o.relname::text) || '_' || d.oid)::sys.sysname as name
  , d.oid as object_id
  , null::int as principal_id
  , o.relnamespace as schema_id
  , d.adrelid as parent_object_id
  , 'D'::char(2) as type
  , 'DEFAULT_CONSTRAINT'::sys.nvarchar(60) AS type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , CAST ((s.nspname = 'sys' or nis.name is not null) as sys.bit) as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_catalog.pg_attrdef d
inner join pg_attribute a on a.attrelid = d.adrelid and d.adnum = a.attnum
inner join pg_class o on d.adrelid = o.oid
inner join pg_namespace s on s.oid = o.relnamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = ('DF_' || o.relname || '_' || d.oid) and nis.schemaid = s.oid and nis.type = 'D'
left join sys.babelfish_identifier_mapping bim on bim.nspname = s.nspname
  and bim.pg_catalog_type = 'pg_attrdef'::regclass::oid
  and bim.parent_name = o.relname and bim.truncated_identifier_name = a.attname
where a.attgenerated = ''
and (s.nspname = 'sys' or ext.nspname is not null)
and has_column_privilege(a.attrelid, a.attname, 'SELECT,INSERT,UPDATE,REFERENCES')
union all
-- details of all check constraints
select
    COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = c.connamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text)::sys.sysname
  , c.oid::integer as object_id
  , NULL::integer as principal_id 
  , s.oid as schema_id
  , c.conrelid::integer as parent_object_id
  , 'C'::char(2) as type
  , 'CHECK_CONSTRAINT'::sys.nvarchar(60) as type_desc
  , null::sys.datetime as create_date
  , null::sys.datetime as modify_date
  , CAST ((s.nspname = 'sys' or nis.name is not null) as sys.bit) as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_catalog.pg_constraint as c
inner join pg_namespace s on s.oid = c.connamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = c.conname and nis.schemaid = s.oid and nis.type = 'C'
where 
c.contype = 'c' and c.conrelid != 0 and c.conislocal
and (s.nspname = 'sys' or ext.nspname is not null)
union all
-- details of user defined and system defined sequence objects
select
  COALESCE(CASE WHEN pg_catalog.octet_length(p.relname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = p.relname AND bim.nspname = p.relnamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_class'::regclass::oid AND bim.parent_name = '' LIMIT 1) END, p.relname::text)::sys.sysname as name
  , p.oid as object_id
  , null::integer as principal_id
  , s.oid as schema_id
  , 0 as parent_object_id
  , 'SO'::char(2) as type
  , 'SEQUENCE_OBJECT'::varchar(60) as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , CAST ((s.nspname = 'sys' or nis.name is not null) as sys.bit ) as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from pg_class p
inner join pg_namespace s on s.oid = p.relnamespace
left join sys.babelfish_namespace_ext ext on (s.nspname = ext.nspname and ext.dbid = sys.db_id())
left join sys.shipped_objects_not_in_sys nis on nis.name = p.relname and nis.schemaid = s.oid and nis.type = 'SO'
where p.relkind = 'S'
and (s.nspname = 'sys' or ext.nspname is not null)
union all
-- details of user defined table types
select
    ('TT_' || tt.name || '_' || tt.type_table_object_id)::sys.sysname as name
  , tt.type_table_object_id as object_id
  , tt.principal_id as principal_id
  , tt.schema_id as schema_id
  , 0 as parent_object_id
  , 'TT'::char(2) as type
  , 'TABLE_TYPE'::varchar(60) as type_desc
  , null::timestamp as create_date
  , null::timestamp as modify_date
  , CAST ((tt.schema_id::regnamespace::text = 'sys' or nis.name is not null) as sys.bit ) as is_ms_shipped
  , 0 as is_published
  , 0 as is_schema_published
from sys.table_types tt
left join sys.shipped_objects_not_in_sys nis on nis.name = ('TT_' || tt.name || '_' || tt.type_table_object_id)::name and nis.schemaid = tt.schema_id and nis.type = 'TT'
) ot;
GRANT SELECT ON sys.all_objects TO PUBLIC;

CREATE OR replace view sys.foreign_key_columns as
SELECT DISTINCT
  CAST(c.oid AS INT) AS constraint_object_id
  ,CAST((generate_series(1,ARRAY_LENGTH(c.conkey,1))) AS INT) AS constraint_column_id
  ,CAST(c.conrelid AS INT) AS parent_object_id
  ,CAST((UNNEST (c.conkey)) AS INT) AS parent_column_id
  ,CAST(c.confrelid AS INT) AS referenced_object_id
  ,CAST((UNNEST(c.confkey)) AS INT) AS referenced_column_id
FROM pg_constraint c
WHERE c.contype = 'f' AND c.conparentid = 0
AND (c.connamespace IN (SELECT schema_id FROM sys.schemas));
GRANT SELECT ON sys.foreign_key_columns TO PUBLIC;

create or replace view sys.sysforeignkeys as
select
  CAST(c.oid as int) as constid
  , CAST(c.conrelid as int) as fkeyid
  , CAST(c.confrelid as int) as rkeyid
  , a_con.attnum as fkey
  , a_conf.attnum as rkey
  , a_conf.attnum as keyno
from pg_constraint c
inner join pg_attribute a_con on a_con.attrelid = c.conrelid and a_con.attnum = any(c.conkey)
inner join pg_attribute a_conf on a_conf.attrelid = c.confrelid and a_conf.attnum = any(c.confkey)
where c.contype = 'f' and c.conparentid = 0
and (c.connamespace in (select schema_id from sys.schemas));
GRANT SELECT ON sys.sysforeignkeys TO PUBLIC;

CREATE OR replace view sys.foreign_keys AS
SELECT
  CAST(COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = c.connamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text) AS sys.sysname) AS name
, CAST(c.oid AS INT) AS object_id
, CAST(NULL AS INT) AS principal_id
, CAST(sch.schema_id AS INT) AS schema_id
, CAST(c.conrelid AS INT) AS parent_object_id
, CAST('F' AS sys.bpchar(2)) AS type
, CAST('FOREIGN_KEY_CONSTRAINT' AS NVARCHAR(60)) AS type_desc
, CAST(NULL AS sys.DATETIME) AS create_date
, CAST(NULL AS sys.DATETIME) AS modify_date
, CAST(0 AS sys.BIT) AS is_ms_shipped
, CAST(0 AS sys.BIT) AS is_published
, CAST(0 AS sys.BIT) as is_schema_published
, CAST(c.confrelid AS INT) AS referenced_object_id
, CAST(c.conindid AS INT) AS key_index_id
, CAST(0 AS sys.BIT) AS is_disabled
, CAST(0 AS sys.BIT) AS is_not_for_replication
, CAST(0 AS sys.BIT) AS is_not_trusted
, CAST(
    (CASE c.confdeltype
    WHEN 'a' THEN 0
    WHEN 'r' THEN 0
    WHEN 'c' THEN 1
    WHEN 'n' THEN 2
    WHEN 'd' THEN 3
    END) 
    AS sys.TINYINT) AS delete_referential_action
, CAST(
    (CASE c.confdeltype
    WHEN 'a' THEN 'NO_ACTION'
    WHEN 'r' THEN 'NO_ACTION'
    WHEN 'c' THEN 'CASCADE'
    WHEN 'n' THEN 'SET_NULL'
    WHEN 'd' THEN 'SET_DEFAULT'
    END) 
    AS sys.NVARCHAR(60)) AS delete_referential_action_desc
, CAST(
    (CASE c.confupdtype
    WHEN 'a' THEN 0
    WHEN 'r' THEN 0
    WHEN 'c' THEN 1
    WHEN 'n' THEN 2
    WHEN 'd' THEN 3
    END)
    AS sys.TINYINT) AS update_referential_action
, CAST(
    (CASE c.confupdtype
    WHEN 'a' THEN 'NO_ACTION'
    WHEN 'r' THEN 'NO_ACTION'
    WHEN 'c' THEN 'CASCADE'
    WHEN 'n' THEN 'SET_NULL'
    WHEN 'd' THEN 'SET_DEFAULT'
    END)
    AS sys.NVARCHAR(60)) update_referential_action_desc
, CAST(1 AS sys.BIT) AS is_system_named
FROM pg_constraint c
INNER JOIN sys.schemas sch ON sch.schema_id = c.connamespace
WHERE c.contype = 'f' AND c.conparentid = 0;
GRANT SELECT ON sys.foreign_keys TO PUBLIC;

CREATE or replace VIEW sys.check_constraints AS
SELECT CAST(COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = c.connamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text) as sys.sysname) as name
  , CAST(oid as integer) as object_id
  , CAST(NULL as integer) as principal_id 
  , CAST(c.connamespace as integer) as schema_id
  , CAST(conrelid as integer) as parent_object_id
  , CAST('C' as sys.bpchar(2)) as type
  , CAST('CHECK_CONSTRAINT' as sys.nvarchar(60)) as type_desc
  , CAST(null as sys.datetime) as create_date
  , CAST(null as sys.datetime) as modify_date
  , CAST(0 as sys.bit) as is_ms_shipped
  , CAST(0 as sys.bit) as is_published
  , CAST(0 as sys.bit) as is_schema_published
  , CAST(0 as sys.bit) as is_disabled
  , CAST(0 as sys.bit) as is_not_for_replication
  , CAST(0 as sys.bit) as is_not_trusted
  , CAST(c.conkey[1] as integer) AS parent_column_id
  , CAST(tsql_get_constraintdef(c.oid) as sys.nvarchar) AS definition
  , CAST(1 as sys.bit) as uses_database_collation
  , CAST(0 as sys.bit) as is_system_named
FROM pg_catalog.pg_constraint as c
INNER JOIN sys.schemas s on c.connamespace = s.schema_id
WHERE 
c.contype = 'c' and c.conrelid != 0 and c.conislocal;
GRANT SELECT ON sys.check_constraints TO PUBLIC;

CREATE OR replace view sys.key_constraints AS
SELECT
    CAST(COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = c.connamespace::regnamespace::name AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text) AS sysname) AS name
  , CAST(c.oid AS INT) AS object_id
  , CAST(0 AS INT) AS principal_id
  , CAST(sch.schema_id AS INT) AS schema_id
  , CAST(c.conrelid AS INT) AS parent_object_id
  , CAST(
    (CASE contype
      WHEN 'p' THEN CAST('PK' as sys.bpchar(2))
      WHEN 'u' THEN CAST('UQ' as sys.bpchar(2))
    END) 
    AS sys.bpchar(2)) AS type
  , CAST(
    (CASE contype
      WHEN 'p' THEN 'PRIMARY_KEY_CONSTRAINT'
      WHEN 'u' THEN 'UNIQUE_CONSTRAINT'
    END)
    AS NVARCHAR(60)) AS type_desc
  , CAST(NULL AS DATETIME) AS create_date
  , CAST(NULL AS DATETIME) AS modify_date
  , CAST(c.conindid AS INT) AS unique_index_id
  , CAST(0 AS sys.BIT) AS is_ms_shipped
  , CAST(0 AS sys.BIT) AS is_published
  , CAST(0 AS sys.BIT) AS is_schema_published
  , CAST(1 as sys.BIT) as is_system_named
FROM pg_constraint c
INNER JOIN sys.schemas sch ON sch.schema_id = c.connamespace
WHERE 
c.contype IN ('p', 'u') AND c.conparentid = 0;
GRANT SELECT ON sys.key_constraints TO PUBLIC;

CREATE OR REPLACE FUNCTION information_schema_tsql.table_constraints_internal()
RETURNS TABLE (
    "CONSTRAINT_CATALOG" sys.nvarchar(128),
    "CONSTRAINT_SCHEMA" sys.nvarchar(128),
    "CONSTRAINT_NAME" sys.sysname,
    "TABLE_CATALOG" sys.nvarchar(128),
    "TABLE_SCHEMA" sys.nvarchar(128),
    "TABLE_NAME" sys.sysname,
    "CONSTRAINT_TYPE" sys.varchar(11),
    "IS_DEFERRABLE" sys.varchar(2),
    "INITIALLY_DEFERRED" sys.varchar(2)
)
AS
$$
BEGIN
    RETURN QUERY
    SELECT CAST(db_name AS sys.nvarchar(128)) AS "CONSTRAINT_CATALOG",
           CAST(ext.orig_name AS sys.nvarchar(128)) AS "CONSTRAINT_SCHEMA",
           COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = nsp.nspname AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text)::sys.sysname AS "CONSTRAINT_NAME",
           CAST(db_name AS sys.nvarchar(128)) AS "TABLE_CATALOG",
           CAST(ext.orig_name AS sys.nvarchar(128)) AS "TABLE_SCHEMA",
           CAST(COALESCE(
				CASE WHEN octet_length(r.relname) >= 60 THEN
					(SELECT pg_catalog.lower(substring(opt, 23) COLLATE "C")
					 FROM unnest(r.reloptions) AS opt
					 WHERE opt LIKE 'bbf_original_rel_name=%'
					 LIMIT 1)
				END,
				r.relname::text) AS sys.sysname) AS "TABLE_NAME",
           CAST(
             CASE c.contype WHEN 'c' THEN 'CHECK'
                            WHEN 'f' THEN 'FOREIGN KEY'
                            WHEN 'p' THEN 'PRIMARY KEY'
                            WHEN 'u' THEN 'UNIQUE' END
             AS sys.varchar(11)) COLLATE sys.database_default AS "CONSTRAINT_TYPE",
           CAST('NO' AS sys.varchar(2)) AS "IS_DEFERRABLE",
           CAST('NO' AS sys.varchar(2)) AS "INITIALLY_DEFERRED"
    FROM 
        pg_constraint c
        INNER JOIN pg_class r ON c.conrelid = r.oid
        INNER JOIN pg_namespace nsp ON r.relnamespace = nsp.oid
        INNER JOIN sys.babelfish_namespace_ext ext ON nsp.nspname = ext.nspname AND ext.dbid = sys.db_id()
        , sys.db_name() AS db_name
    WHERE 
        c.contype IN ('c', 'f', 'p', 'u')
          AND r.relkind IN ('r', 'p')
          AND relispartition = false
          AND c.conparentid = 0
          AND (pg_has_role(r.relowner, 'USAGE')
               OR has_table_privilege(r.oid, 'SELECT, INSERT, UPDATE, DELETE, TRUNCATE, REFERENCES, TRIGGER')
               OR has_any_column_privilege(r.oid, 'SELECT, INSERT, UPDATE, REFERENCES') );
END;
$$
LANGUAGE plpgsql STABLE PARALLEL SAFE;

CREATE OR REPLACE VIEW information_schema_tsql.CONSTRAINT_COLUMN_USAGE AS
SELECT    CAST(tblcat AS sys.nvarchar(128)) AS "TABLE_CATALOG",
          CAST(tblschema AS sys.nvarchar(128)) AS "TABLE_SCHEMA",
          CAST(tblname AS sys.nvarchar(128)) AS "TABLE_NAME" ,
          CAST(colname AS sys.nvarchar(128)) AS "COLUMN_NAME",
          CAST(cstrcat AS sys.nvarchar(128)) AS "CONSTRAINT_CATALOG",
          CAST(cstrschema AS sys.nvarchar(128)) AS "CONSTRAINT_SCHEMA",
          CAST(COALESCE(
				CASE WHEN octet_length(cstrname) >= 60 THEN
					(SELECT pg_catalog.lower(m.original_identifier_name COLLATE "C")
					 FROM sys.babelfish_identifier_mapping m
					 WHERE m.truncated_identifier_name = cstrname
						 AND m.nspname = cstrnspname
						 AND m.pg_catalog_type = 'pg_constraint'::regclass::oid
						 AND m.parent_name = phystblname
					 LIMIT 1)
				END,
				cstrname::text) AS sys.nvarchar(128)) AS "CONSTRAINT_NAME"

FROM (
        /* check constraints */
   SELECT DISTINCT extr.orig_name,
          COALESCE(
				CASE WHEN octet_length(r.relname) >= 60 THEN
					(SELECT pg_catalog.lower(substring(opt, 23) COLLATE "C")
					 FROM unnest(r.reloptions) AS opt
					 WHERE opt LIKE 'bbf_original_rel_name=%'
					 LIMIT 1)
				END,
				r.relname::text) AS relname,
          r.relname AS physrelname,
          r.relowner,
          COALESCE(
				CASE WHEN octet_length(a.attname) >= 60 THEN
					(SELECT CASE WHEN a.attname = pg_catalog.lower(a.attname COLLATE "C")
								THEN pg_catalog.lower(substring(opt, 19) COLLATE "C")
								ELSE substring(opt, 19) END
					 FROM unnest(a.attoptions) AS opt
					 WHERE opt LIKE 'bbf_original_name=%'
					 LIMIT 1)
				END,
				a.attname::text) AS attname,
          extc.orig_name, c.conname, nr.dbname, nc.dbname, nc.nspname
     FROM sys.pg_namespace_ext nc LEFT OUTER JOIN sys.babelfish_namespace_ext extc ON nc.nspname = extc.nspname,
          sys.pg_namespace_ext nr LEFT OUTER JOIN sys.babelfish_namespace_ext extr ON nr.nspname = extr.nspname,
          pg_attribute a,
          pg_constraint c,
          pg_class r, pg_depend d

     WHERE nr.oid = r.relnamespace
          AND r.oid = a.attrelid
          AND d.refclassid = 'pg_catalog.pg_class'::regclass
          AND d.refobjid = r.oid
          AND d.refobjsubid = a.attnum
          AND d.classid = 'pg_catalog.pg_constraint'::regclass
          AND d.objid = c.oid
          AND c.connamespace = nc.oid
          AND c.contype = 'c'
          AND r.relkind IN ('r', 'p')
          AND r.relispartition = false
          AND NOT a.attisdropped
	  AND (pg_has_role(r.relowner, 'USAGE')
		OR has_table_privilege(r.oid, 'SELECT, INSERT, UPDATE, DELETE, TRUNCATE, REFERENCES, TRIGGER')
		OR has_any_column_privilege(r.oid, 'SELECT, INSERT, UPDATE, REFERENCES'))

       UNION ALL

        /* unique/primary key/foreign key constraints */
   SELECT extr.orig_name,
          COALESCE(
				CASE WHEN octet_length(r.relname) >= 60 THEN
					(SELECT pg_catalog.lower(substring(opt, 23) COLLATE "C")
					 FROM unnest(r.reloptions) AS opt
					 WHERE opt LIKE 'bbf_original_rel_name=%'
					 LIMIT 1)
				END,
				r.relname::text) AS relname,
          r.relname AS physrelname,
          r.relowner,
          COALESCE(
				CASE WHEN octet_length(a.attname) >= 60 THEN
					(SELECT CASE WHEN a.attname = pg_catalog.lower(a.attname COLLATE "C")
								THEN pg_catalog.lower(substring(opt, 19) COLLATE "C")
								ELSE substring(opt, 19) END
					 FROM unnest(a.attoptions) AS opt
					 WHERE opt LIKE 'bbf_original_name=%'
					 LIMIT 1)
				END,
				a.attname::text) AS attname,
          extc.orig_name, c.conname, nr.dbname, nc.dbname, nc.nspname
     FROM sys.pg_namespace_ext nc LEFT OUTER JOIN sys.babelfish_namespace_ext extc ON nc.nspname = extc.nspname,
          sys.pg_namespace_ext nr LEFT OUTER JOIN sys.babelfish_namespace_ext extr ON nr.nspname = extr.nspname,
          pg_attribute a,
          pg_constraint c,
          pg_class r
     WHERE nr.oid = r.relnamespace
          AND r.oid = a.attrelid
          AND nc.oid = c.connamespace
          AND r.oid = c.conrelid
          AND a.attnum = ANY (c.conkey)
          AND NOT a.attisdropped
          AND c.contype IN ('p', 'u', 'f')
          AND r.relkind IN ('r', 'p')
          AND r.relispartition = false
          AND c.conparentid = 0
	  AND (pg_has_role(r.relowner, 'USAGE')
		OR has_table_privilege(r.oid, 'SELECT, INSERT, UPDATE, DELETE, TRUNCATE, REFERENCES, TRIGGER')
		OR has_any_column_privilege(r.oid, 'SELECT, INSERT, UPDATE, REFERENCES'))

      ) AS x (tblschema, tblname, phystblname, tblowner, colname, cstrschema, cstrname, tblcat, cstrcat, cstrnspname);

GRANT SELECT ON information_schema_tsql.CONSTRAINT_COLUMN_USAGE TO PUBLIC;

CREATE OR REPLACE VIEW information_schema_tsql.key_column_usage AS
	SELECT
		CAST(db_name AS sys.nvarchar(128)) AS "CONSTRAINT_CATALOG",
		CAST(ext.orig_name AS sys.nvarchar(128)) AS "CONSTRAINT_SCHEMA",
		COALESCE(CASE WHEN pg_catalog.octet_length(c.conname) >= 60 THEN (SELECT pg_catalog.lower(bim.original_identifier_name COLLATE "C") FROM sys.babelfish_identifier_mapping bim WHERE bim.truncated_identifier_name = c.conname AND bim.nspname = nsp.nspname AND bim.pg_catalog_type = 'pg_constraint'::regclass::oid AND ((SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid) IS NULL OR bim.parent_name = (SELECT relname FROM pg_catalog.pg_class WHERE oid = c.conrelid)) LIMIT 1) END, c.conname::text)::sys.nvarchar(128) AS "CONSTRAINT_NAME",
		CAST(db_name AS sys.nvarchar(128)) AS "TABLE_CATALOG",
		CAST(ext.orig_name AS sys.nvarchar(128)) AS "TABLE_SCHEMA",
		CAST(COALESCE(
				CASE WHEN octet_length(r.relname) >= 60 THEN
					(SELECT pg_catalog.lower(substring(opt, 23) COLLATE "C")
					 FROM unnest(r.reloptions) AS opt
					 WHERE opt LIKE 'bbf_original_rel_name=%'
					 LIMIT 1)
				END,
				r.relname::text) AS sys.nvarchar(128)) AS "TABLE_NAME",
		CAST(COALESCE(
			CASE WHEN pg_catalog.octet_length(a.attname) >= 60 THEN
				(SELECT CASE
				            WHEN a.attname = pg_catalog.lower(a.attname COLLATE "C")
				                THEN pg_catalog.lower(pg_catalog.substring(opt, 19) COLLATE "C")
				            ELSE pg_catalog.substring(opt, 19)
				        END
				 FROM pg_catalog.unnest(a.attoptions) opt
				 WHERE opt LIKE 'bbf_original_name=%'
				 LIMIT 1)
			END,
			a.attname::text) AS sys.nvarchar(128)) AS "COLUMN_NAME",
		CAST(ord AS int) AS "ORDINAL_POSITION"	
	FROM
		pg_constraint c 
		JOIN pg_class r ON r.oid = c.conrelid AND c.contype in ('p','u','f') AND r.relkind in ('r','p') AND r.relispartition = false AND c.conparentid = 0
		JOIN pg_namespace nsp ON r.relnamespace = nsp.oid
		JOIN sys.babelfish_namespace_ext ext ON ext.nspname = nsp.nspname AND ext.dbid = sys.db_id()
		CROSS JOIN unnest(c.conkey) WITH ORDINALITY AS ak(j,ord) 
		LEFT JOIN pg_attribute a ON a.attrelid = r.oid AND a.attnum = ak.j
		, sys.db_name() AS db_name
	WHERE
		pg_has_role(r.relowner, 'USAGE'::text) 
  		OR has_column_privilege(r.oid, a.attnum, 'SELECT, INSERT, UPDATE, REFERENCES'::text)
	;
GRANT SELECT ON information_schema_tsql.key_column_usage TO PUBLIC;

-- PIVOT whose source query refers to T-SQL variables or parameters ($1..$n)
CREATE OR REPLACE FUNCTION sys.bbf_pivot(IN src_sql TEXT, IN cat_sql TEXT, IN agg_func TEXT, VARIADIC params "any")
RETURNS setof record
AS 'babelfishpg_tsql', 'bbf_pivot'
LANGUAGE C STABLE;

-- Replace the SQL bodies of sys.all_parameters and sys.parameters with a C
-- implementation. Keep this text identical to sys_views.sql. The views keep
-- their columns, so CREATE OR REPLACE VIEW keeps user views that depend on them.

-- Computes the rows of sys.all_parameters (user_objects_only = 0) and
-- sys.parameters (user_objects_only = 1) in C. A non-NULL object_id limits
-- the result to the rows of that routine, which sys.sp_procedure_params_100_managed
-- uses; NULL means all routines. It checks the privileges of the current user
-- on each routine, so EXECUTE can be granted to PUBLIC.
CREATE OR REPLACE FUNCTION sys.babelfish_get_parameters(IN user_objects_only sys.bit, IN object_id INT DEFAULT NULL)
RETURNS TABLE (
    object_id INT
  , name sys.SYSNAME
  , parameter_id INT
  , system_type_id INT
  , user_type_id INT
  , max_length SMALLINT
  , "precision" sys.TINYINT
  , scale sys.TINYINT
  , is_output sys.BIT
  , is_cursor_ref sys.BIT
  , has_default_value sys.BIT
  , is_xml_document sys.BIT
  , default_value sys.SQL_VARIANT
  , xml_collection_id INT
  , is_readonly sys.BIT
  , is_nullable sys.BIT
  , encryption_type INT
  , encryption_type_desc sys.NVARCHAR(64)
  , encryption_algorithm_name sys.SYSNAME
  , column_encryption_key_id INT
  , column_encryption_key_database_name sys.SYSNAME
)
AS 'babelfishpg_tsql', 'babelfish_get_parameters'
LANGUAGE C STABLE PARALLEL RESTRICTED ROWS 1000;
GRANT EXECUTE ON FUNCTION sys.babelfish_get_parameters(sys.bit, INT) TO PUBLIC;

CREATE OR REPLACE VIEW sys.all_parameters
AS
SELECT
    object_id
  , name
  , parameter_id
  , system_type_id
  , user_type_id
  , max_length
  , "precision"
  , scale
  , is_output
  , is_cursor_ref
  , has_default_value
  , is_xml_document
  , default_value
  , xml_collection_id
  , is_readonly
  , is_nullable
  , encryption_type
  -- Function result columns carry no typmod, so restore nvarchar(64) here
  , CAST(encryption_type_desc AS sys.nvarchar(64)) AS encryption_type_desc
  , encryption_algorithm_name
  , column_encryption_key_id
  , column_encryption_key_database_name
FROM sys.babelfish_get_parameters(CAST(0 AS sys.bit));
GRANT SELECT ON sys.all_parameters TO PUBLIC;

CREATE OR REPLACE VIEW sys.parameters
AS
SELECT
    object_id
  , name
  , parameter_id
  , system_type_id
  , user_type_id
  , max_length
  , "precision"
  , scale
  , is_output
  , is_cursor_ref
  , has_default_value
  , is_xml_document
  , default_value
  , xml_collection_id
  , is_readonly
  , is_nullable
  , encryption_type
  -- Function result columns carry no typmod, so restore nvarchar(64) here
  , CAST(encryption_type_desc AS sys.nvarchar(64)) AS encryption_type_desc
  , encryption_algorithm_name
  , column_encryption_key_id
  , column_encryption_key_database_name
FROM sys.babelfish_get_parameters(CAST(1 AS sys.bit));
GRANT SELECT ON sys.parameters TO PUBLIC;

-- Reads the parameters of the named routine through sys.babelfish_get_parameters.
CREATE OR REPLACE PROCEDURE sys.sp_procedure_params_100_managed(IN "@procedure_name" sys.sysname, 
                                                                IN "@group_number" integer DEFAULT 1, 
                                                                IN "@procedure_schema" sys.sysname DEFAULT NULL, 
                                                                IN "@parameter_name" sys.sysname DEFAULT NULL)
AS $$
BEGIN
	IF @procedure_schema IS NULL OR @procedure_schema = ''
		BEGIN
			SELECT @procedure_schema = default_schema_name from sys.babelfish_authid_user_ext WHERE orig_username = user_name() AND database_name = sys.bbf_cur_db() collate database_default;
		END

        SELECT 	v.column_name AS [PARAMETER_NAME],
		CAST (CASE v.column_type
			WHEN 5 THEN 4
                        WHEN 3 THEN 4
                        ELSE v.column_type END
                     	AS smallint) AS [PARAMETER_TYPE],
        	CAST (CASE
			WHEN p.is_readonly = 1 THEN 30 -- table-valued parameter
			ELSE CASE bt.type_name
			WHEN 'int' THEN 8
                        WHEN 'nchar' THEN 10
                        WHEN 'char' THEN 3
                        WHEN 'date' THEN 31
                        WHEN 'nvarchar' THEN 12
                        WHEN 'varchar' THEN 22
                        WHEN 'table' THEN 23
                        WHEN 'datetime' THEN 4
                        WHEN 'datetime2' THEN 33
                        WHEN 'datetimeoffset' THEN 34
                        WHEN 'smalldatetime' THEN 15
			WHEN 'time' THEN 32
                        WHEN 'decimal' THEN 5
			WHEN 'numeric' THEN 5
                        WHEN 'float' THEN 6
                        WHEN 'real' THEN 13
                        WHEN 'nchar' THEN 10
                        WHEN 'flag' THEN 2
                        WHEN 'money' THEN 9
                        WHEN 'smallmoney' THEN 17
                        WHEN 'tinyint' THEN 20
                        WHEN 'smallint' THEN 16
                        WHEN 'bigint' THEN 0
                        WHEN 'bit' THEN 2
			WHEN 'text' THEN 18
			WHEN 'ntext' THEN 11
			WHEN 'binary' THEN 1
			WHEN 'varbinary' THEN 21
			WHEN 'image' THEN 7
			WHEN 'uniqueidentifier' THEN 14
			WHEN 'sql_variant' THEN 23
			WHEN 'xml' THEN 25
			WHEN 'timestamp' THEN 19
			WHEN 'rowversion' THEN 19
                        ELSE 0 END END
                	AS smallint) AS [MANAGED_DATA_TYPE],
        	CAST (CASE 
			WHEN bt.type_name IN (N'nchar', N'nvarchar') AND p.max_length <> -1 THEN p.max_length / 2
			WHEN bt.type_name IN (N'char', N'varchar', N'binary', N'varbinary', N'timestamp', N'rowversion') AND p.max_length <> -1 THEN p.max_length
			WHEN bt.type_name IN (N'nvarchar', N'varchar', N'varbinary') AND p.max_length = -1 THEN 0
                	WHEN bt.type_name IN (N'text', N'image') THEN 2147483647
                	WHEN bt.type_name = 'ntext' THEN 1073741823
                	ELSE NULL END 
			AS INT) AS [CHARACTER_MAXIMUM_LENGTH],
        	CAST(CASE 
			WHEN bt.type_name = N'float' THEN 15
			WHEN bt.type_name = N'real' THEN 7
			WHEN bt.type_name IN (N'int', N'smallint', N'bigint', N'tinyint', N'decimal', N'numeric', N'money', N'smallmoney') 
				THEN COALESCE(p.precision, v.PRECISION)
			ELSE NULL END 
			AS smallint) AS [NUMERIC_PRECISION],
        	CAST(CASE 
			WHEN bt.type_name IN (N'decimal', N'numeric') THEN COALESCE(p.scale, v.SCALE)
			ELSE NULL END 
			AS smallint ) AS [NUMERIC_SCALE],
        	CAST(CASE WHEN p.is_readonly = 1 THEN DB_NAME() ELSE NULL END
			AS sys.nvarchar(128)) AS [TYPE_CATALOG_NAME],
        	CAST(CASE WHEN p.is_readonly = 1
				THEN SCHEMA_NAME((SELECT t.schema_id FROM sys.types AS t WHERE t.user_type_id = p.user_type_id))
			ELSE NULL END
			AS sys.nvarchar(128)) AS [TYPE_SCHEMA_NAME],
        	CAST(CASE
			WHEN p.is_cursor_ref = 1 THEN 'int'
			WHEN p.is_readonly = 1 THEN v.TYPE_NAME
			WHEN v.TYPE_NAME = 'sysname' THEN bt.type_name
			WHEN bt.type_name <> v.TYPE_NAME THEN NULL -- alias type
			ELSE v.TYPE_NAME END
			AS sys.nvarchar(128)) AS [TYPE_NAME],
        	CAST(NULL AS sys.nvarchar(128)) AS XML_CATALOGNAME,
        	CAST(NULL AS sys.nvarchar(128)) AS XML_SCHEMANAME,
        	CAST(NULL AS sys.nvarchar(128)) AS XML_SCHEMACOLLECTIONNAME,
        	CAST(CASE
			WHEN bt.type_name = 'datetime' THEN 3
                    	WHEN bt.type_name IN (N'datetime2', N'datetimeoffset', N'time')
				THEN CASE WHEN tm.typmod >= 0 THEN tm.typmod -- declared scale
					ELSE 7 END -- no scale declared: the T-SQL default
			WHEN bt.type_name IN (N'date', N'smalldatetime') THEN 0
                    	ELSE NULL END AS int) AS [SS_DATETIME_PRECISION]
   	FROM sys.sp_sproc_columns_view v
   	-- reads only the parameters of the named routine (the rows of sys.all_parameters
	-- with that object_id). An unknown name gives object_id 0, which matches no routine,
	-- so every p column is NULL; a NULL argument would mean all routines.
   	LEFT OUTER JOIN sys.babelfish_get_parameters(CAST(0 AS sys.bit),
		COALESCE(object_id(PG_CATALOG.CONCAT(@procedure_schema, '.', @procedure_name)), 0)) AS p
	ON (v.column_name = p.name OR (v.column_name = '@RETURN_VALUE' AND p.parameter_id = 0))
	-- alias types are described by their base type (a CURSOR parameter's is int). sysname is
	-- described as nvarchar(128), as in SQL Server, because sys.types lists it as a base type.
	CROSS APPLY (SELECT CAST(CASE WHEN TYPE_NAME(p.system_type_id) = 'sysname' THEN 'nvarchar'
		ELSE COALESCE(TYPE_NAME(p.system_type_id), v.type_name) END AS sys.sysname)) AS bt(type_name)
	-- declared typmod (-1 when none was declared): an alias type's own, else the parameter's,
	-- where the return value comes after the arguments
	OUTER APPLY (SELECT CASE WHEN bt.type_name <> v.type_name
			THEN (SELECT ut.typtypmod FROM pg_catalog.pg_type AS ut WHERE ut.oid = CAST(p.user_type_id AS oid))
			ELSE (SELECT CAST(pg_catalog.json_array_element_text(
				pg_catalog.json_extract_path(CAST(pr.probin AS pg_catalog.json), 'typmod_array'),
				CASE WHEN p.parameter_id = 0 THEN pr.pronargs ELSE p.parameter_id - 1 END) AS INT)
				FROM pg_catalog.pg_proc AS pr WHERE pr.oid = CAST(p.object_id AS oid)) END) AS tm(typmod)
   	WHERE (v.original_procedure_name = @procedure_name OR sys.babelfish_truncate_identifier(pg_catalog.lower(v.original_procedure_name)) = pg_catalog.lower(@procedure_name))
    	AND v.procedure_owner = @procedure_schema
	AND (@parameter_name IS NULL OR column_name = @parameter_name)
	AND @group_number = 1
    	ORDER BY PROCEDURE_OWNER, PROCEDURE_NAME, ORDINAL_POSITION;
END;
$$ LANGUAGE pltsql;
GRANT EXECUTE ON PROCEDURE sys.sp_procedure_params_100_managed TO PUBLIC;

-- Drops the temporary procedure used by the upgrade script.
-- Please have this be one of the last statements executed in this upgrade script.
DROP PROCEDURE sys.babelfish_drop_deprecated_object(varchar, varchar, varchar, varchar);

-- After upgrade, always run analyze for all babelfish catalogs.
CALL sys.analyze_babelfish_catalogs();

-- Reset search_path to not affect any subsequent scripts
SELECT set_config('search_path', trim(leading 'sys, ' from current_setting('search_path')), false);

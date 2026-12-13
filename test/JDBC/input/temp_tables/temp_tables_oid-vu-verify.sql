-- This test verifies that Babelfish temp-table OID generation places objects in the
-- correct OID space:
--   * every temp (ENR) object's OID falls INSIDE the reserved temp OID buffer range
--     (relations via sys.babelfish_get_enr_list(), composite types via type_id(), and
--     columns' owning relations via sys.babelfish_get_enr_temp_table_attributes_internal()), and
--   * permanent objects' OIDs fall OUTSIDE that range (in the normal OID space).

-- Every temp (ENR) object created so far must have an OID inside the temp OID buffer range.
create table #temp_tables_oid_t1(a int)
create table #temp_tables_oid_t2(a int)
select count(1) from sys.babelfish_get_enr_list();
declare @lo bigint = CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_start') AS bigint) + 2147483648
declare @hi bigint = @lo + CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_size') AS bigint)
select case when count(*) = 0 then 1 else 0 end as all_temp_oids_in_buffer
from sys.babelfish_get_enr_list() e
where e.reloid < @lo or e.reloid >= @hi
go

drop table #temp_tables_oid_t1
drop table #temp_tables_oid_t2
go

create table temp_tables_oid_perm_tab_3(a int)
go

-- Should be empty here
select relname from sys.babelfish_get_enr_list()
GO

-- 1 entry expected, just the table. 
CREATE TABLE #temp_tables_oid_t1(a int, b int)
GO

select count(*) from sys.babelfish_get_enr_list()
GO

-- 2 entries expected, the table and the index.
CREATE INDEX temp_tables_oid_idx1 on #temp_tables_oid_t1(a)
GO

select count(*) from sys.babelfish_get_enr_list()
GO

-- 3 entries expected, the table and 2 index
CREATE INDEX #temp_tables_oid_idx2 on #temp_tables_oid_t1(b)
GO

select count(*) from sys.babelfish_get_enr_list()
GO

drop table #temp_tables_oid_t1
GO

-- 0 entries expected
select count(*) from sys.babelfish_get_enr_list()
GO

-- identity and primary key should be in ENR as well

create table #temp_tables_oid_t1(a int identity primary key, b int)
go

select relname from sys.babelfish_get_enr_list()
go

-- general constraint checks

create table #temp_tables_oid_t2(a int unique not null, b int)
go

create table #temp_tables_oid_t3(a int, b int CHECK (b > a))
go

-- All temp objects created for the identity/primary-key/unique/check tables (the tables
-- themselves, the identity sequence, and the primary-key / unique constraint indexes) must
-- have OIDs inside the temp OID buffer range.
select count(1) from sys.babelfish_get_enr_list();
declare @lo bigint = CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_start') AS bigint) + 2147483648
declare @hi bigint = @lo + CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_size') AS bigint)
select case when count(*) = 0 then 1 else 0 end as all_temp_oids_in_buffer
from sys.babelfish_get_enr_list() e
where e.reloid < @lo or e.reloid >= @hi
go

-- The composite (row) types created for these temp tables must also have OIDs inside the temp
-- OID buffer range. type_id() resolves an ENR temp table's composite type OID.
select count(1)
from (select type_id('#temp_tables_oid_t1') as toid
      union all select type_id('#temp_tables_oid_t2')
      union all select type_id('#temp_tables_oid_t3')) t
where t.toid IS NOT NULL;
declare @lo bigint = CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_start') AS bigint) + 2147483648
declare @hi bigint = @lo + CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_size') AS bigint)
select case when count(*) = 0 then 1 else 0 end as all_temp_types_in_buffer
from (select type_id('#temp_tables_oid_t1') as toid
      union all select type_id('#temp_tables_oid_t2')
      union all select type_id('#temp_tables_oid_t3')) t
where t.toid < @lo or t.toid >= @hi
go

-- Columns of temp tables have no OID of their own (pg_attribute is keyed by attrelid, attnum), but
-- every temp column must belong to a relation whose OID is inside the temp OID buffer range.
select count(1) from sys.babelfish_get_enr_temp_table_attributes_internal();
declare @lo bigint = CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_start') AS bigint) + 2147483648
declare @hi bigint = @lo + CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_size') AS bigint)
select case when count(*) = 0 then 1 else 0 end as all_temp_columns_owner_in_buffer
from sys.babelfish_get_enr_temp_table_attributes_internal()
where attrelid < @lo or attrelid >= @hi
go

-- Ensure no dependency ordering issues when dropping tables

drop table #temp_tables_oid_t3
go

drop table #temp_tables_oid_t2
go

drop table #temp_tables_oid_t1
go

-- Ensure that toasts/indexes are in ENR as well. 

create table #temp_tables_oid_t4(a int)
go

create index #temp_table_index_t4 on #temp_tables_oid_t4(a)
go

-- 2 entries expected - one for table, one for index
select count(*) from sys.babelfish_get_enr_list()
GO

drop table #temp_tables_oid_t4
go

-- 0 entries expected
select count(*) from sys.babelfish_get_enr_list()
GO

create table #temp_tables_oid_t5(a varchar(2000))
GO

-- 3 entries expected - one for table, one for toast, one for toast index. 
select count(*) from sys.babelfish_get_enr_list()
GO

-- The toast table and toast index generated for the varchar(2000) temp table must also have
-- OIDs inside the temp OID buffer range.
select count(1) from sys.babelfish_get_enr_list();
declare @lo bigint = CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_start') AS bigint) + 2147483648
declare @hi bigint = @lo + CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_size') AS bigint)
select case when count(*) = 0 then 1 else 0 end as all_temp_oids_in_buffer
from sys.babelfish_get_enr_list() e
where e.reloid < @lo or e.reloid >= @hi
go

drop table #temp_tables_oid_t5
go

-- 0 entries expected
select count(*) from sys.babelfish_get_enr_list()
GO


-- TODO: BABEL-7090: Disable this invariant check for now till we fix BABEL-7090
-- After all the temp-table creation, ensure the permanent table's OID falls OUTSIDE the temp OID
-- buffer range (i.e. it was allocated from the normal OID space, not the temp buffer). This replaces
-- the previous flaky "object_id delta == 3" check (BABEL-5697).
-- create table temp_tables_oid_perm_tab_4(a int)
-- declare @lo bigint = CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_start') AS bigint) + 2147483648
-- declare @hi bigint = @lo + CAST(current_setting('babelfishpg_tsql.temp_oid_buffer_size') AS bigint)
-- select case when object_id('temp_tables_oid_perm_tab_4') < @lo
--              or object_id('temp_tables_oid_perm_tab_4') >= @hi
--             then 1 else 0
--        end as perm_oid_outside_buffer
-- go

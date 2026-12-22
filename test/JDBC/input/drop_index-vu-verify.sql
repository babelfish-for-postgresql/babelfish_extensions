-- This covers BABEL-1483 (Support DROP INDEX table.index syntax) and BABEL-1652 (Support DROP INDEX ix ON schema.table syntax)
use master
go

-- tests with '[schema_name.]table_name.index_name' syntax
create table dbo.h9b3245_t1_drop_index(a int)
go
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go

create table guest.h9b3245_t1_drop_index(a int)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go

drop index guest.h9b3245_t1_drop_index.h9b3245_ix1
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
drop index guest.h9b3245_t1_drop_index.h9b3245_ix1
go
drop index if exists guest.h9b3245_t1_drop_index.h9b3245_ix1
go
drop index guest.h9b3245_t1_drop_index.ix2
go
drop index if exists guest.h9b3245_t1_drop_index.ix2
go

drop index dbo.h9b3245_t1_drop_index.h9b3245_ix1
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
drop index dbo.h9b3245_t1_drop_index.h9b3245_ix1
go
drop index if exists dbo.h9b3245_t1_drop_index.h9b3245_ix1
go
drop index dbo.h9b3245_t1_drop_index.ix2
go
drop index if exists dbo.h9b3245_t1_drop_index.ix2
go

create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go

drop index h9b3245_t1_drop_index.h9b3245_ix1
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
drop index h9b3245_t1_drop_index.h9b3245_ix1
go
drop index if exists h9b3245_t1_drop_index.h9b3245_ix1
go

-- dynamic SQL
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
execute('drop index guest.h9b3245_t1_drop_index.h9b3245_ix1')
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
execute('drop index guest.h9b3245_t1_drop_index.h9b3245_ix1')
go
execute('drop index if exists guest.h9b3245_t1_drop_index.h9b3245_ix1')
go

execute('drop index h9b3245_t1_drop_index.h9b3245_ix1')
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
execute('drop index h9b3245_t1_drop_index.h9b3245_ix1')
go
execute('drop index if exists h9b3245_t1_drop_index.h9b3245_ix1')
go

-- stored proc
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
execute h9b3245_p1_drop_index
go
execute h9b3245_p1_drop_index
go
execute h9b3245_p1_drop_index 1
go

-- non-existing schema/table
drop index nosuchtable.h9b3245_ix1
go
drop index if exists nosuchtable.h9b3245_ix1
go
drop index nosuchschema.nosuchtable.h9b3245_ix1
go
drop index if exists nosuchschema.nosuchtable.h9b3245_ix1
go


use master
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go

use tempdb
go
create table dbo.h9b3245_t1_drop_index(a int)
go
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
create table guest.h9b3245_t1_drop_index(a int)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go
drop index guest.h9b3245_t1_drop_index.h9b3245_ix1
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go
use master
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go
drop index dbo.h9b3245_t1_drop_index.h9b3245_ix1
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go
use tempdb
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go
use master
go
drop index guest.h9b3245_t1_drop_index.h9b3245_ix1
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go
use tempdb
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go

-- cross-db reference: always error with 3-part table name
use master
go
drop index tempdb.dbo.sometable.someindex
go
drop index if exists tempdb.dbo.sometable.someindex
go

-- tests with 'index_name ON [schema_name.]table_name' syntax

use master
go
drop table dbo.h9b3245_t1_drop_index
go
drop table guest.h9b3245_t1_drop_index
go

create table dbo.h9b3245_t1_drop_index(a int)
go
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go

create table guest.h9b3245_t1_drop_index(a int)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go

drop index h9b3245_ix1 on guest.h9b3245_t1_drop_index
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
drop index h9b3245_ix1 on guest.h9b3245_t1_drop_index
go
drop index if exists h9b3245_ix1 on guest.h9b3245_t1_drop_index
go
drop index ix2 on guest.h9b3245_t1_drop_index
go
drop index if exists ix2 on guest.h9b3245_t1_drop_index
go

drop index h9b3245_ix1 on dbo.h9b3245_t1_drop_index
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
drop index h9b3245_ix1 on dbo.h9b3245_t1_drop_index
go
drop index if exists h9b3245_ix1 on dbo.h9b3245_t1_drop_index
go
drop index ix2 on dbo.h9b3245_t1_drop_index
go
drop index if exists ix2 on dbo.h9b3245_t1_drop_index
go

create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go

drop index h9b3245_ix1 on h9b3245_t1_drop_index
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
drop index h9b3245_ix1 on h9b3245_t1_drop_index
go
drop index if exists h9b3245_ix1 on h9b3245_t1_drop_index
go

-- dynamic SQL
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
execute('drop index h9b3245_ix1 on guest.h9b3245_t1_drop_index')
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
execute('drop index h9b3245_ix1 on guest.h9b3245_t1_drop_index')
go
execute('drop index if exists h9b3245_ix1 on guest.h9b3245_t1_drop_index')
go

execute('drop index h9b3245_ix1 on h9b3245_t1_drop_index')
go
select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4
go
execute('drop index h9b3245_ix1 on h9b3245_t1_drop_index')
go
execute('drop index if exists h9b3245_ix1 on h9b3245_t1_drop_index')
go

-- stored proc
create index h9b3245_ix1 on dbo.h9b3245_t1_drop_index(a)
go
create index h9b3245_ix1 on guest.h9b3245_t1_drop_index(a)
go
execute h9b3245_p2_drop_index
go
execute h9b3245_p2_drop_index
go
execute h9b3245_p2_drop_index 1
go

-- non-existing schema/table
drop index h9b3245_ix1 on nosuchtable
go
drop index if exists h9b3245_ix1 on nosuchtable
go
drop index h9b3245_ix1 on nosuchschema.nosuchtable
go
drop index if exists h9b3245_ix1 on nosuchschema.nosuchtable
go

-- always error with cross-db syntax (3-part table name) and remote syntax (4-part table name)
use master
go
drop index someindex ON tempdb.dbo.sometable
go
drop index if exists someindex ON tempdb.dbo.sometable
go
drop index someindex ON someserver.tempdb.dbo.sometable
go
drop index if exists someindex ON someserver.tempdb.dbo.sometable
go

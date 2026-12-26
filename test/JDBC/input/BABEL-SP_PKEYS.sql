-- sla_for_parallel_query_enforced 60000
create database hc981da_db1
go


create table hc981da_t1(a int, primary key(a))
go
create table hc981da_t2(a int, b int, c int, primary key(b, c))
go
create table hc981da_t3(a int, b int, c int, primary key(c, b))
go
create table hc981da_t4(a int)
go

-- syntax error: @table_name is required
exec sp_pkeys
go

exec sp_pkeys @table_name = 'hc981da_t1'
go

exec sp_pkeys @table_name = 'hc981da_t2', @table_qualifier = 'master'
go

exec sp_pkeys @table_name = 'hc981da_t3', @table_owner = 'dbo'
go

-- unnamed invocation
exec sp_pkeys 'hc981da_t1', 'dbo', 'master'
go

-- cross reference schema 
create schema spkeys
go
create table spkeys.hc981da_t1(a int, primary key(a))
go
exec sp_pkeys @table_name = 'hc981da_t1'
go


-- cross reference database 
use hc981da_db1
go
create table hc981da_t1(a int, primary key(a))
go
create table hc981da_t2(a int, b int, c int, primary key(b, c))
go
create table hc981da_t3(a int, b int, c int, primary key(c, b))
go
create table hc981da_t4(a int)
go

-- syntax error: @table_name is required
exec sp_pkeys
go

exec sp_pkeys @table_name = 'hc981da_t1'
go

exec sp_pkeys @table_name = 'hc981da_t2', @table_qualifier = 'hc981da_db1'
go

exec sp_pkeys @table_name = 'hc981da_t2', @table_qualifier = 'master'
go

exec sp_pkeys @table_name = 'hc981da_t3', @table_owner = 'dbo'
go

-- unnamed invocation
exec sp_pkeys 'hc981da_t1', 'dbo', 'hc981da_db1'
go

-- case-insensative invocation
EXEC SP_PKEYS @TABLE_NAME = 'hc981da_t2', @TABLE_OWNER = 'dbo', @TABLE_QUALIFIER = 'hc981da_db1'
GO

drop table hc981da_t1
go
drop table hc981da_t2
go
drop table hc981da_t3
go
drop table hc981da_t4
go
use master
go
drop table hc981da_t1
go
drop table hc981da_t2
go
drop table hc981da_t3
go
drop table hc981da_t4
go
drop table spkeys.hc981da_t1
go
drop schema spkeys
go
drop database hc981da_db1
go

create database hc981da_db1 COLLATE bbf_unicode_cp1_ci_ai;
go


create table hc981da_t1(a int, primary key(a))
go
create table hc981da_t2(a int, b int, c int, primary key(b, c))
go
create table hc981da_t3(a int, b int, c int, primary key(c, b))
go
create table hc981da_t4(a int)
go

-- syntax error: @table_name is required
exec sp_pkeys
go

exec sp_pkeys @table_name = 'hc981da_t1'
go

exec sp_pkeys @table_name = 'hc981da_t2', @table_qualifier = 'master'
go

exec sp_pkeys @table_name = 'hc981da_t3', @table_owner = 'dbo'
go

-- unnamed invocation
exec sp_pkeys 'hc981da_t1', 'dbo', 'master'
go

-- cross reference schema 
create schema spkeys
go
create table spkeys.hc981da_t1(a int, primary key(a))
go
exec sp_pkeys @table_name = 'hc981da_t1'
go


-- cross reference database 
use hc981da_db1
go
create table hc981da_t1(a int, primary key(a))
go
create table hc981da_t2(a int, b int, c int, primary key(b, c))
go
create table hc981da_t3(a int, b int, c int, primary key(c, b))
go
create table hc981da_t4(a int)
go

-- syntax error: @table_name is required
exec sp_pkeys
go

exec sp_pkeys @table_name = 'hc981da_t1'
go

exec sp_pkeys @table_name = 'hc981da_t2', @table_qualifier = 'hc981da_db1'
go

exec sp_pkeys @table_name = 'hc981da_t2', @table_qualifier = 'master'
go

exec sp_pkeys @table_name = 'hc981da_t3', @table_owner = 'dbo'
go

-- unnamed invocation
exec sp_pkeys 'hc981da_t1', 'dbo', 'hc981da_db1'
go

-- case-insensative invocation
EXEC SP_PKEYS @TABLE_NAME = 'hc981da_t2', @TABLE_OWNER = 'dbo', @TABLE_QUALIFIER = 'hc981da_db1'
GO

drop table hc981da_t1
go
drop table hc981da_t2
go
drop table hc981da_t3
go
drop table hc981da_t4
go
use master
go
drop table hc981da_t1
go
drop table hc981da_t2
go
drop table hc981da_t3
go
drop table hc981da_t4
go
drop table spkeys.hc981da_t1
go
drop schema spkeys
go
drop database hc981da_db1
go

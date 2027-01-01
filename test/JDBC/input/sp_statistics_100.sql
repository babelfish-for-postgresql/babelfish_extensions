create table hb18251_t1(a int)
go

create index hb18251_i1 on hb18251_t1(a)
go

create table hb18251_t2(a int, b int not null primary key)
go

create index hb18251_i2 on hb18251_t2(a,b)
go

create table hb18251_t3(a int)
go

-- syntax error: @table_name is required
exec [sys].sp_statistics_100
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t1'
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t2', @table_owner = 'dbo'
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t2', @table_qualifier = 'master'
go

exec [sys].sp_statistics_100 'hb18251_t1', 'dbo'
go

exec sp_statistics_100 N'hb18251_t1',N'dbo',NULL,N'%',N'Y',N'Q'
go

exec sp_statistics_100 N'hb18251_t2',N'dbo',NULL,N'%',N'Y',N'Q'
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t3'
go

create database hb18251_db1
go

use hb18251_db1
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t2', @table_owner = 'dbo'
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t1', @table_qualifier = 'master'
go

use master
go

--cleanup
drop index hb18251_i1 on hb18251_t1
go

drop index hb18251_i2 on hb18251_t2
go

drop table hb18251_t1
go

drop table hb18251_t2
go

drop table hb18251_t3
go

drop database hb18251_db1
go

--Using Collation BBF_Unicode_CP1_CI_AI
create table hb18251_t1(a int)
go

create index hb18251_i1 on hb18251_t1(a)
go

create table hb18251_t2(a int, b int not null primary key)
go

create index hb18251_i2 on hb18251_t2(a,b)
go

create table hb18251_t3(a int)
go

create database hb18251_db1 collate BBF_Unicode_CP1_CI_AI
go

use hb18251_db1
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t2', @table_owner = 'dbo'
go

exec [sys].sp_statistics_100 @table_name = 'hb18251_t1', @table_qualifier = 'master'
go

use master
go

--cleanup
drop index hb18251_i1 on hb18251_t1
go

drop index hb18251_i2 on hb18251_t2
go

drop table hb18251_t1
go

drop table hb18251_t2
go

drop table hb18251_t3
go

drop database hb18251_db1
go


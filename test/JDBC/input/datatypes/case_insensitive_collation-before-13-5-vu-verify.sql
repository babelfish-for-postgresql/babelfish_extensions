-- sla 100000
select name from sys.columns where name = 'hc6e93b_Test';
go

select name from sys.columns where name = 'hc6e93b_TesT';
go

select COUNT(*) FROM sys.tables WHERE name = 'hc6e93b_cameltable';
go

select COUNT(*) FROM sys.tables WHERE name = 'hc6e93b_CAMELTABLE';
go

select COUNT(*) FROM sys.tables WHERE name = 'hc6e93b_CaMeLtAbLe';
go

SELECT COUNT(*) FROM sys.columns WHERE name = 'cAmElCoLuMn';
go

select name from sys.databases where name = 'hc6e93b_test';
go

select name from sys.databases where name = 'hc6e93b_TEST';
go

select * from hc6e93b_vB;
go

SELECT t.TABLE_NAME
FROM INFORMATION_SCHEMA.TABLES AS t
JOIN sys.objects o ON t.TABLE_NAME = o.name where o.name = 'hc6e93b_mytable';
go

-- [BABEL-2981]
-- sys.sysname and other string types in Babelfish need to have the correct collation
select typ.typname, coll.collname from pg_type typ join pg_collation coll on typ.typcollation = coll.oid
 where typnamespace = (select oid from pg_namespace where nspname = 'sys') order by typ.typname;
go

create table hc6e93b_t_rcv16 (a [dbo].[hc6e93b_myTyp6]);
go

create table hc6e93b_t_rcv17(a dbo.hc6e93b_myTyp6);
go

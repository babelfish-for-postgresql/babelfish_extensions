-- sla 90000
select name from sys.columns where name = 'h405a7e_Test';
go

select name from sys.columns where name = 'h405a7e_TesT';
go

select COUNT(*) FROM sys.tables WHERE name = 'h405a7e_cameltable';
go

select COUNT(*) FROM sys.tables WHERE name = 'h405a7e_CAMELTABLE';
go

select COUNT(*) FROM sys.tables WHERE name = 'h405a7e_CaMeLtAbLe';
go

SELECT COUNT(*) FROM sys.columns WHERE name = 'cAmElCoLuMn';
go

select name from sys.databases where name = 'h405a7e_test';
go

select name from sys.databases where name = 'h405a7e_TEST';
go

select * from h405a7e_vB;
go

SELECT t.TABLE_NAME
FROM INFORMATION_SCHEMA.TABLES AS t
JOIN sys.objects o ON t.TABLE_NAME = o.name where o.name = 'h405a7e_mytable';
go

-- [BABEL-2981]
-- sys.sysname and other string types in Babelfish need to have the correct collation
select typ.typname, coll.collname from pg_type typ join pg_collation coll on typ.typcollation = coll.oid
 where typnamespace = (select oid from pg_namespace where nspname = 'sys') order by typ.typname;
go

create table h405a7e_t_rcv16 (a [dbo].[h405a7e_myTyp6]);
go

create table h405a7e_t_rcv17(a dbo.h405a7e_myTyp6);
go

use master
go

create schema testschema
go

create procedure testschema.h042312_proc1 as select 1
go

create table testschema.h042312_table1 (a int primary key);
go

create view testschema.view1 as select a from testschema.h042312_table1;
go

create procedure dbo.h042312_proc2 as select 1
go

create table dbo.h042312_table2 (a int primary key);
go

create view dbo.view2 as select a from dbo.h042312_table2;
go

-- test procedure, table, constraint and view are visible for testschema
select name from sys.objects where name ='h042312_proc1' or name = 'h042312_table1' or name = 'view1' or name = 'h042312_table1_pkey';
go

-- test procedure, table, constraint and view are visible for dbo schema
select name from sys.objects where name ='h042312_proc2' or name = 'h042312_table2' or name = 'view2' or name = 'h042312_table2_pkey';
go

-- test proc1 and proc2 are visible in sys.procedures
select name from sys.procedures where name ='h042312_proc1'
go

select name from sys.procedures where name ='h042312_proc2'
go

--Clean up
drop procedure testschema.h042312_proc1;
drop view testschema.view1;
drop table testschema.h042312_table1;
drop schema testschema;
drop procedure dbo.h042312_proc2;
drop view dbo.view2;
drop table dbo.h042312_table2;
go

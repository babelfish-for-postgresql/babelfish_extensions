create schema [Routines Sc Mixed];
go

create procedure [Routines Sc Mixed].routines_proc_mixed AS SELECT 1;
go

create function [Routines Sc Mixed].routines_fn_mixed() RETURNS int AS BEGIN RETURN 1; END;
go

create table [Routines Sc Mixed].routines_trg_t (a int);
go

create trigger [Routines Sc Mixed].routines_trg ON [Routines Sc Mixed].routines_trg_t AFTER INSERT AS SELECT 1;
go

create database [Db_Routines_Second];
go

use [Db_Routines_Second];
go

create schema [Routines Sc Mixed];
go

create procedure [Routines Sc Mixed].routines_proc_mixed AS SELECT 2;
go

use master;
go

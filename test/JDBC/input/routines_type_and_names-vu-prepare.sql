create schema [ha89880_Routines Sc Mixed];
go

create procedure [ha89880_Routines Sc Mixed].ha89880_routines_proc_mixed AS SELECT 1;
go

create function [ha89880_Routines Sc Mixed].ha89880_routines_fn_mixed() RETURNS int AS BEGIN RETURN 1; END;
go

create table [ha89880_Routines Sc Mixed].ha89880_routines_trg_t (a int);
go

create trigger [ha89880_Routines Sc Mixed].ha89880_routines_trg ON [ha89880_Routines Sc Mixed].ha89880_routines_trg_t AFTER INSERT AS SELECT 1;
go

create database [ha89880_Db_Routines_Second];
go

use [ha89880_Db_Routines_Second];
go

create schema [ha89880_Routines Sc Mixed];
go

create procedure [ha89880_Routines Sc Mixed].ha89880_routines_proc_mixed AS SELECT 2;
go

use master;
go

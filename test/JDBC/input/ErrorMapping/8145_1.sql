-- simple batch start

EXEC sp_columns @NotAParm = 'SomeTable'
GO

begin transaction
GO

EXEC sp_columns @NotAParm = 'SomeTable'
GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

-- simple batch end

create schema hc6e632_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase

create table hc6e632_error_mapping.hc6e632_temp1 (a int)
GO

create procedure hc6e632_error_mapping.hc6e632_ErrorHandling1 as
begin
insert into hc6e632_error_mapping.hc6e632_temp1 values(1)
EXEC sp_columns @NotAParm = 'SomeTable'
end
GO

create table hc6e632_error_mapping.hc6e632_temp2 (a int)
GO

insert into hc6e632_error_mapping.hc6e632_temp2 values(1)
EXEC sp_columns @NotAParm = 'SomeTable'
GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
create table hc6e632_error_mapping.hc6e632_temp3 (a int)
GO

insert into hc6e632_error_mapping.hc6e632_temp3 values(1)
exec hc6e632_error_mapping.hc6e632_ErrorHandling1;
GO

if ((select count(*) from hc6e632_error_mapping.hc6e632_temp1) = 0 and (select count(*) from hc6e632_error_mapping.hc6e632_temp2) = 0 and (select count(*) from hc6e632_error_mapping.hc6e632_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
GO
drop table hc6e632_error_mapping.hc6e632_temp1;
drop table hc6e632_error_mapping.hc6e632_temp2;
drop table hc6e632_error_mapping.hc6e632_temp3;
GO

-- Parse analysis phase end

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1

create procedure hc6e632_error_mapping.hc6e632_ErrorHandling1 as
begin
EXEC sp_columns @NotAParm = 'SomeTable'
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end
GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure hc6e632_error_mapping.hc6e632_ErrorHandling1 as
begin
EXEC sp_columns @NotAParm = 'SomeTable'
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end
GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO

begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure hc6e632_error_mapping.hc6e632_ErrorHandling1 as
begin
EXEC sp_columns @NotAParm = 'SomeTable'
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end
GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000

create procedure hc6e632_error_mapping.hc6e632_ErrorHandling1 as
begin
EXEC sp_columns @NotAParm = 'SomeTable'
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end
GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hc6e632_error_mapping.hc6e632_ErrorHandling2 as
begin
exec hc6e632_error_mapping.hc6e632_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end
GO

begin transaction;
GO
exec hc6e632_error_mapping.hc6e632_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

set xact_abort ON;
GO
-- Executing test error_mapping.ErrorHandling10000000

create procedure hc6e632_error_mapping.hc6e632_ErrorHandling1 as
begin
EXEC sp_columns @NotAParm = 'SomeTable'
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end
GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hc6e632_error_mapping.hc6e632_ErrorHandling2 as
begin
exec hc6e632_error_mapping.hc6e632_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end
GO

begin transaction;
GO
exec hc6e632_error_mapping.hc6e632_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

set xact_abort OFF;
GO

-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000

begin try
select 1
EXEC sp_columns @NotAParm = 'SomeTable'
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling1;
drop procedure hc6e632_error_mapping.hc6e632_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

drop schema hc6e632_error_mapping;
GO

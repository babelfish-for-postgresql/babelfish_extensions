-- simple batch start


GO
RAISERROR('Hello %q', 16, 1, 'as')
GO

GO

begin transaction
GO

GO
RAISERROR('Hello %q', 16, 1, 'as')
GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO


GO

-- simple batch end
GO

create schema haa2300_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table haa2300_error_mapping.haa2300_temp1 (a int)
GO


GO
create procedure haa2300_error_mapping.haa2300_ErrorHandling1 as
begin
insert into haa2300_error_mapping.haa2300_temp1 values(1)
RAISERROR('Hello %q', 16, 1, 'as')
end
GO


GO

create table haa2300_error_mapping.haa2300_temp2 (a int)
GO


GO
insert into haa2300_error_mapping.haa2300_temp2 values(1)
RAISERROR('Hello %q', 16, 1, 'as')
GO


GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table haa2300_error_mapping.haa2300_temp3 (a int)
GO


GO
insert into haa2300_error_mapping.haa2300_temp3 values(1)
exec haa2300_error_mapping.haa2300_ErrorHandling1;
GO


GO

if ((select count(*) from haa2300_error_mapping.haa2300_temp1) = 0 and (select count(*) from haa2300_error_mapping.haa2300_temp2) = 0 and (select count(*) from haa2300_error_mapping.haa2300_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
GO
drop table haa2300_error_mapping.haa2300_temp1;
drop table haa2300_error_mapping.haa2300_temp2;
drop table haa2300_error_mapping.haa2300_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1

GO

create procedure haa2300_error_mapping.haa2300_ErrorHandling1 as
begin
RAISERROR('Hello %q', 16, 1, 'as')
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO



GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure haa2300_error_mapping.haa2300_ErrorHandling1 as
begin
RAISERROR('Hello %q', 16, 1, 'as')
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO

GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO

GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure haa2300_error_mapping.haa2300_ErrorHandling1 as
begin
RAISERROR('Hello %q', 16, 1, 'as')
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO

GO
set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000

GO

create procedure haa2300_error_mapping.haa2300_ErrorHandling1 as
begin
RAISERROR('Hello %q', 16, 1, 'as')
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure haa2300_error_mapping.haa2300_ErrorHandling2 as
begin
exec haa2300_error_mapping.haa2300_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec haa2300_error_mapping.haa2300_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO


set xact_abort ON;
GO
-- Executing test error_mapping.ErrorHandling10000000

GO

create procedure haa2300_error_mapping.haa2300_ErrorHandling1 as
begin
RAISERROR('Hello %q', 16, 1, 'as')
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure haa2300_error_mapping.haa2300_ErrorHandling2 as
begin
exec haa2300_error_mapping.haa2300_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec haa2300_error_mapping.haa2300_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO



set xact_abort OFF;
GO

-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000

GO

begin try
select 1
RAISERROR('Hello %q', 16, 1, 'as')
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling1;
drop procedure haa2300_error_mapping.haa2300_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO



GO
drop schema haa2300_error_mapping;
GO

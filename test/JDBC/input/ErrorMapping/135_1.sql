-- simple batch start

--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
--Generate the error
BREAK
GO
--Post
GO

begin transaction
GO
--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
--Generate the error
BREAK
GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

--Post
GO

-- simple batch end
GO

create schema hbdcf2a_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table hbdcf2a_error_mapping.hbdcf2a_temp1 (a int)
GO

--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
create procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1 as
begin
insert into hbdcf2a_error_mapping.hbdcf2a_temp1 values(1)
--Generate the error
BREAK
end
GO

--Post
GO

create table hbdcf2a_error_mapping.hbdcf2a_temp2 (a int)
GO

--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
insert into hbdcf2a_error_mapping.hbdcf2a_temp2 values(1)
--Generate the error
BREAK
GO

--Post
GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table hbdcf2a_error_mapping.hbdcf2a_temp3 (a int)
GO

--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
insert into hbdcf2a_error_mapping.hbdcf2a_temp3 values(1)
exec hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1;
GO

--Post
GO

if ((select count(*) from hbdcf2a_error_mapping.hbdcf2a_temp1) = 0 and (select count(*) from hbdcf2a_error_mapping.hbdcf2a_temp2) = 0 and (select count(*) from hbdcf2a_error_mapping.hbdcf2a_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1;
GO
drop table hbdcf2a_error_mapping.hbdcf2a_temp1;
drop table hbdcf2a_error_mapping.hbdcf2a_temp2;
drop table hbdcf2a_error_mapping.hbdcf2a_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO

create procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1 as
begin
--Generate the error
BREAK
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
GO


--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1 as
begin
--Generate the error
BREAK
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1 as
begin
--Generate the error
BREAK
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hbdcf2a_error_mapping.hbdcf2a_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
GO
set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000
--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
--GO
--
--create procedure error_mapping.ErrorHandling1 as
--begin
----Generate the error
--BREAK
--if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
--select @@trancount;
--end
--
--GO
--
--if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
--GO
--create procedure error_mapping.ErrorHandling2 as
--begin
--exec error_mapping.ErrorHandling1;
--if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
--end
--
--GO
--
--begin transaction;
--GO
--exec error_mapping.ErrorHandling2;
--GO
--declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
--if @@trancount > 0 rollback transaction;
--drop procedure error_mapping.ErrorHandling1;
--drop procedure error_mapping.ErrorHandling2;
--set xact_abort OFF;
--set implicit_transactions OFF;
--GO
----Post
--GO
--
--
--set xact_abort ON;
--GO
---- Executing test error_mapping.ErrorHandling10000000
----135 BREAK when not in WHILE loop
--
----Could not find this error in excel file
--
----Pre
--GO
--
--create procedure error_mapping.ErrorHandling1 as
--begin
----Generate the error
--BREAK
--if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
--select @@trancount;
--end
--
--GO
--
--if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
--GO
--create procedure error_mapping.ErrorHandling2 as
--begin
--exec error_mapping.ErrorHandling1;
--if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
--end
--
--GO
--
--begin transaction;
--GO
--exec error_mapping.ErrorHandling2;
--GO
--declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
--if @@trancount > 0 rollback transaction;
--drop procedure error_mapping.ErrorHandling1;
--drop procedure error_mapping.ErrorHandling2;
--set xact_abort OFF;
--set implicit_transactions OFF;
--GO
----Post
--GO
--
--
--
--set xact_abort OFF;
--GO
--
-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000
--135 BREAK when not in WHILE loop

--Could not find this error in excel file

--Pre
GO

begin try
select 1
--Generate the error
BREAK
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
--drop procedure error_mapping.ErrorHandling1;
--drop procedure error_mapping.ErrorHandling2;
--set xact_abort OFF;
--set implicit_transactions OFF;
--GO
----Post
--GO
--
--
--
GO
drop schema hbdcf2a_error_mapping;
GO

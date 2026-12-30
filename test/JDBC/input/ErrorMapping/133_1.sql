-- simple batch start

--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
GO
---------------------------------------------------------------------------
--Post
GO

begin transaction
GO
--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

---------------------------------------------------------------------------
--Post
GO

-- simple batch end
GO

create schema h2bd885_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table h2bd885_error_mapping.h2bd885_temp1 (a int)
GO

--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
create procedure h2bd885_error_mapping.h2bd885_ErrorHandling1 as
begin
insert into h2bd885_error_mapping.h2bd885_temp1 values(1)
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
end
GO

---------------------------------------------------------------------------
--Post
GO

create table h2bd885_error_mapping.h2bd885_temp2 (a int)
GO

--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
insert into h2bd885_error_mapping.h2bd885_temp2 values(1)
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
GO

---------------------------------------------------------------------------
--Post
GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table h2bd885_error_mapping.h2bd885_temp3 (a int)
GO

--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
insert into h2bd885_error_mapping.h2bd885_temp3 values(1)
exec h2bd885_error_mapping.h2bd885_ErrorHandling1;
GO

---------------------------------------------------------------------------
--Post
GO

if ((select count(*) from h2bd885_error_mapping.h2bd885_temp1) = 0 and (select count(*) from h2bd885_error_mapping.h2bd885_temp2) = 0 and (select count(*) from h2bd885_error_mapping.h2bd885_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure h2bd885_error_mapping.h2bd885_ErrorHandling1;
GO
drop table h2bd885_error_mapping.h2bd885_temp1;
drop table h2bd885_error_mapping.h2bd885_temp2;
drop table h2bd885_error_mapping.h2bd885_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO

create procedure h2bd885_error_mapping.h2bd885_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h2bd885_error_mapping.h2bd885_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
---------------------------------------------------------------------------
--Post
GO


--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h2bd885_error_mapping.h2bd885_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h2bd885_error_mapping.h2bd885_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
---------------------------------------------------------------------------
--Post
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h2bd885_error_mapping.h2bd885_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h2bd885_error_mapping.h2bd885_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
---------------------------------------------------------------------------
--Post
GO
set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000
--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
--GO
--
--create procedure error_mapping.ErrorHandling1 as
--begin
-----------------------------------------------------------------------------
----Generate the error
--GOTO lbl2
--blb3:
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
-----------------------------------------------------------------------------
----Post
--GO
--
--
--set xact_abort ON;
--GO
---- Executing test error_mapping.ErrorHandling10000000
----133 Reference non-existing label in GOTO
--
----Could not find this PG error in excel file
--
-----------------------------------------------------------------------------
----Pre
--GO
--
--create procedure error_mapping.ErrorHandling1 as
--begin
-----------------------------------------------------------------------------
----Generate the error
--GOTO lbl2
--blb3:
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
-----------------------------------------------------------------------------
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
--133 Reference non-existing label in GOTO

--Could not find this PG error in excel file

---------------------------------------------------------------------------
--Pre
GO

begin try
select 1
---------------------------------------------------------------------------
--Generate the error
GOTO lbl2
blb3:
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
-----------------------------------------------------------------------------
----Post
--GO
--
--
--
GO
drop schema h2bd885_error_mapping;
GO

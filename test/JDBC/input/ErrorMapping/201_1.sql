-- simple batch start

--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO

begin transaction
GO
--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO

-- simple batch end
GO

create schema hfac158_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table hfac158_error_mapping.hfac158_temp1 (a int)
GO

--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
create procedure hfac158_error_mapping.hfac158_ErrorHandling1 as
begin
insert into hfac158_error_mapping.hfac158_temp1 values(1)
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
end
GO

---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO

create table hfac158_error_mapping.hfac158_temp2 (a int)
GO

--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
insert into hfac158_error_mapping.hfac158_temp2 values(1)
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
GO

---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table hfac158_error_mapping.hfac158_temp3 (a int)
GO

--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
insert into hfac158_error_mapping.hfac158_temp3 values(1)
exec hfac158_error_mapping.hfac158_ErrorHandling1;
GO

---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO

if ((select count(*) from hfac158_error_mapping.hfac158_temp1) = 0 and (select count(*) from hfac158_error_mapping.hfac158_temp2) = 0 and (select count(*) from hfac158_error_mapping.hfac158_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
GO
drop table hfac158_error_mapping.hfac158_temp1;
drop table hfac158_error_mapping.hfac158_temp2;
drop table hfac158_error_mapping.hfac158_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO

create procedure hfac158_error_mapping.hfac158_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO


--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure hfac158_error_mapping.hfac158_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure hfac158_error_mapping.hfac158_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO
set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000
--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO

create procedure hfac158_error_mapping.hfac158_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hfac158_error_mapping.hfac158_ErrorHandling2 as
begin
exec hfac158_error_mapping.hfac158_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hfac158_error_mapping.hfac158_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO


set xact_abort ON;
GO
-- Executing test error_mapping.ErrorHandling10000000
--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO

create procedure hfac158_error_mapping.hfac158_ErrorHandling1 as
begin
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hfac158_error_mapping.hfac158_ErrorHandling2 as
begin
exec hfac158_error_mapping.hfac158_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hfac158_error_mapping.hfac158_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO



set xact_abort OFF;
GO

-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000
--201, Too few arguments for proc


---------------------------------------------------------------------------
--Pre
CREATE PROC hfac158_p313(@a int) 
AS 
BEGIN 
 RETURN 42
END
GO

begin try
select 1
---------------------------------------------------------------------------
--Generate the error
EXEC hfac158_p313
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling1;
drop procedure hfac158_error_mapping.hfac158_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
---------------------------------------------------------------------------
--Post
DROP PROC hfac158_p313
GO



GO
drop schema hfac158_error_mapping;
GO

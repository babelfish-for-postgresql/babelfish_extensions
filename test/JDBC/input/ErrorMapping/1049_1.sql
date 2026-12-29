-- simple batch start

CREATE TABLE t1049 (c1 INT)
GO

DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

GO
DROP TABLE t1049
GO


begin transaction
GO
CREATE TABLE t1049 (c1 INT)
GO

DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

DROP TABLE t1049
GO


-- simple batch end
GO

create schema h84323e_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table h84323e_error_mapping.h84323e_temp1 (a int)
GO

CREATE TABLE t1049 (c1 INT)
GO

create procedure h84323e_error_mapping.h84323e_ErrorHandling1 as
begin
insert into h84323e_error_mapping.h84323e_temp1 values(1)
DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

end
GO

DROP TABLE t1049
GO


create table h84323e_error_mapping.h84323e_temp2 (a int)
GO

CREATE TABLE t1049 (c1 INT)
GO

insert into h84323e_error_mapping.h84323e_temp2 values(1)
DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

GO

DROP TABLE t1049
GO


-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table h84323e_error_mapping.h84323e_temp3 (a int)
GO

CREATE TABLE t1049 (c1 INT)
GO

insert into h84323e_error_mapping.h84323e_temp3 values(1)
exec h84323e_error_mapping.h84323e_ErrorHandling1;
GO

DROP TABLE t1049
GO


if ((select count(*) from h84323e_error_mapping.h84323e_temp1) = 0 and (select count(*) from h84323e_error_mapping.h84323e_temp2) = 0 and (select count(*) from h84323e_error_mapping.h84323e_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure h84323e_error_mapping.h84323e_ErrorHandling1;
GO
drop table h84323e_error_mapping.h84323e_temp1;
drop table h84323e_error_mapping.h84323e_temp2;
drop table h84323e_error_mapping.h84323e_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
CREATE TABLE t1049 (c1 INT)
GO


create procedure h84323e_error_mapping.h84323e_ErrorHandling1 as
begin
DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h84323e_error_mapping.h84323e_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1049
GO



CREATE TABLE t1049 (c1 INT)
GO

begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h84323e_error_mapping.h84323e_ErrorHandling1 as
begin
DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h84323e_error_mapping.h84323e_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t1049
GO



-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE t1049 (c1 INT)
GO

begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h84323e_error_mapping.h84323e_ErrorHandling1 as
begin
DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h84323e_error_mapping.h84323e_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t1049
GO

set xact_abort OFF;
GO

-- comiple time error portion end --
---- Next portion is for runtime error --
--
---- Executing test error_mapping.ErrorHandling10000000
--CREATE TABLE t1049 (c1 INT)
--GO
--
--
--create procedure error_mapping.ErrorHandling1 as
--begin
--DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
--FOR SELECT c1  FROM t1049
--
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
--DROP TABLE t1049
--GO
--
--
--
--set xact_abort ON;
--GO
---- Executing test error_mapping.ErrorHandling10000000
--CREATE TABLE t1049 (c1 INT)
--GO
--
--
--create procedure error_mapping.ErrorHandling1 as
--begin
--DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
--FOR SELECT c1  FROM t1049
--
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
--DROP TABLE t1049
--GO
--
--
--
--
--set xact_abort OFF;
--GO

-- Error classification is done --

CREATE TABLE t1049 (c1 INT)
GO


begin try
select 1
DECLARE cur1049 SCROLL CURSOR FAST_FORWARD READ_ONLY 
FOR SELECT c1  FROM t1049

end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h84323e_error_mapping.h84323e_ErrorHandling1;
drop procedure h84323e_error_mapping.ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1049
GO




GO
drop schema h84323e_error_mapping;
GO

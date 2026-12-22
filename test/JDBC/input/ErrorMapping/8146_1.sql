-- simple batch start

CREATE PROCEDURE p8146
AS 
SELECT 1
GO

EXEC p8146 1

GO
DROP PROCEDURE p8146
GO


begin transaction
GO
CREATE PROCEDURE p8146
AS 
SELECT 1
GO

EXEC p8146 1

GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

DROP PROCEDURE p8146
GO


-- simple batch end
GO

create schema h04cbfa_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table h04cbfa_error_mapping.h04cbfa_temp1 (a int)
GO

CREATE PROCEDURE p8146
AS 
SELECT 1
GO

create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1 as
begin
insert into h04cbfa_error_mapping.h04cbfa_temp1 values(1)
EXEC p8146 1

end
GO

DROP PROCEDURE p8146
GO


create table h04cbfa_error_mapping.h04cbfa_temp2 (a int)
GO

CREATE PROCEDURE p8146
AS 
SELECT 1
GO

insert into h04cbfa_error_mapping.h04cbfa_temp2 values(1)
EXEC p8146 1

GO

DROP PROCEDURE p8146
GO


-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table h04cbfa_error_mapping.h04cbfa_temp3 (a int)
GO

CREATE PROCEDURE p8146
AS 
SELECT 1
GO

insert into h04cbfa_error_mapping.h04cbfa_temp3 values(1)
exec h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
GO

DROP PROCEDURE p8146
GO


if ((select count(*) from h04cbfa_error_mapping.h04cbfa_temp1) = 0 and (select count(*) from h04cbfa_error_mapping.h04cbfa_temp2) = 0 and (select count(*) from h04cbfa_error_mapping.h04cbfa_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
GO
drop table h04cbfa_error_mapping.h04cbfa_temp1;
drop table h04cbfa_error_mapping.h04cbfa_temp2;
drop table h04cbfa_error_mapping.h04cbfa_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
CREATE PROCEDURE p8146
AS 
SELECT 1
GO


create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1 as
begin
EXEC p8146 1

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP PROCEDURE p8146
GO



CREATE PROCEDURE p8146
AS 
SELECT 1
GO

begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1 as
begin
EXEC p8146 1

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP PROCEDURE p8146
GO



-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE PROCEDURE p8146
AS 
SELECT 1
GO

begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1 as
begin
EXEC p8146 1

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP PROCEDURE p8146
GO

set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000
CREATE PROCEDURE p8146
AS 
SELECT 1
GO


create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1 as
begin
EXEC p8146 1

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling2 as
begin
exec h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h04cbfa_error_mapping.h04cbfa_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP PROCEDURE p8146
GO



set xact_abort ON;
GO
-- Executing test error_mapping.ErrorHandling10000000
CREATE PROCEDURE p8146
AS 
SELECT 1
GO


create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1 as
begin
EXEC p8146 1

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling2 as
begin
exec h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h04cbfa_error_mapping.h04cbfa_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP PROCEDURE p8146
GO




set xact_abort OFF;
GO

-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000
CREATE PROCEDURE p8146
AS 
SELECT 1
GO


begin try
select 1
EXEC p8146 1

end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling1;
drop procedure h04cbfa_error_mapping.h04cbfa_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP PROCEDURE p8146
GO




GO
drop schema h04cbfa_error_mapping;
GO

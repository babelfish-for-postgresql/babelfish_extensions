USE master;
GO

-- simple batch start

CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO

begin transaction
GO
CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
GO

if (@@trancount > 0) select cast('Txn is not rolledback' as text) else select cast('Txn is rolledback' as text)
GO

if (@@trancount > 0) rollback tran
GO

DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO

-- simple batch end
GO

create schema h0ba2c1_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table h0ba2c1_error_mapping.h0ba2c1_temp1 (a int)
GO

CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1 as
begin
insert into h0ba2c1_error_mapping.h0ba2c1_temp1 values(1)
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
end
GO

DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO

create table h0ba2c1_error_mapping.h0ba2c1_temp2 (a int)
GO

CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
insert into h0ba2c1_error_mapping.h0ba2c1_temp2 values(1)
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
GO

DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table h0ba2c1_error_mapping.h0ba2c1_temp3 (a int)
GO

CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
insert into h0ba2c1_error_mapping.h0ba2c1_temp3 values(1)
exec h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
GO

DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO

if ((select count(*) from h0ba2c1_error_mapping.h0ba2c1_temp1) = 0 and (select count(*) from h0ba2c1_error_mapping.h0ba2c1_temp2) = 0 and (select count(*) from h0ba2c1_error_mapping.h0ba2c1_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
GO
drop table h0ba2c1_error_mapping.h0ba2c1_temp1;
drop table h0ba2c1_error_mapping.h0ba2c1_temp2;
drop table h0ba2c1_error_mapping.h0ba2c1_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO

create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1 as
begin
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO


CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1 as
begin
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1 as
begin
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO
set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000
CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO

create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1 as
begin
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2 as
begin
exec h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO


set xact_abort ON;
GO
-- Executing test error_mapping.ErrorHandling10000000
CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO

create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1 as
begin
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2 as
begin
exec h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO



set xact_abort OFF;
GO

-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000
CREATE TABLE h0ba2c1_t102__2(c1 int); 
GO

begin try
select 1
--Windowing framing cannot have negative PRECEEDING
SELECT *, SUM(c1) OVER (ORDER BY c1 ROWS BETWEEN -1 PRECEDING AND 3 FOLLOWING) FROM h0ba2c1_t102__2;
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling1;
drop procedure h0ba2c1_error_mapping.h0ba2c1_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h0ba2c1_t102__2;
GO

DROP TABLE @t102;
GO



GO
drop schema h0ba2c1_error_mapping;
GO

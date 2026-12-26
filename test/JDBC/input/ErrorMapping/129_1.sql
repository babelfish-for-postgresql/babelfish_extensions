USE master;
GO

-- simple batch start

CREATE TABLE t129(id int)
GO
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
GO
DROP TABLE t129 
GO

begin transaction
GO
CREATE TABLE t129(id int)
GO
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
GO

-- Below output is only applicable if query is special case. for example, CREATE/ALTER TRIGGER, CREATE/ALTER FUNCTION, CREATE/ALTER PROC, CREATE/ALTER VIEW etc

if (@@trancount > 0) select cast('compile time error' as text) else select cast('runtime error' as text)
GO

if (@@trancount > 0) rollback tran
GO

DROP TABLE t129 
GO

-- simple batch end
GO

create schema h61b4f6_error_mapping;
GO
-- Next portion is to check if error is being raised during parse analysis phase
GO

create table h61b4f6_error_mapping.h61b4f6_temp1 (a int)
GO

CREATE TABLE t129(id int)
GO
create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1 as
begin
insert into h61b4f6_error_mapping.h61b4f6_temp1 values(1)
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
end
GO

DROP TABLE t129 
GO

create table h61b4f6_error_mapping.h61b4f6_temp2 (a int)
GO

CREATE TABLE t129(id int)
GO
insert into h61b4f6_error_mapping.h61b4f6_temp2 values(1)
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
GO

DROP TABLE t129 
GO

-- Here we are assuming that error_mapping.ErrorHandling1 is created with no error
GO

create table h61b4f6_error_mapping.h61b4f6_temp3 (a int)
GO

CREATE TABLE t129(id int)
GO
insert into h61b4f6_error_mapping.h61b4f6_temp3 values(1)
exec h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
GO

DROP TABLE t129 
GO

if ((select count(*) from h61b4f6_error_mapping.h61b4f6_temp1) = 0 and (select count(*) from h61b4f6_error_mapping.h61b4f6_temp2) = 0 and (select count(*) from h61b4f6_error_mapping.h61b4f6_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
GO
drop table h61b4f6_error_mapping.h61b4f6_temp1;
drop table h61b4f6_error_mapping.h61b4f6_temp2;
drop table h61b4f6_error_mapping.h61b4f6_temp3;
GO

-- Parse analysis phase end
GO

-- compile time error portion

-- Executing test error_mapping.ErrorHandling1
CREATE TABLE t129(id int)
GO

create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1 as
begin
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t129 
GO


CREATE TABLE t129(id int)
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1 as
begin
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t129 
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE t129(id int)
GO
begin transaction
GO
-- Executing test error_mapping.ErrorHandling1
create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1 as
begin
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t129 
GO
set xact_abort OFF;
GO

-- comiple time error portion end --
-- Next portion is for runtime error --

-- Executing test error_mapping.ErrorHandling10000000
CREATE TABLE t129(id int)
GO

create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1 as
begin
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling2 as
begin
exec h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h61b4f6_error_mapping.h61b4f6_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t129 
GO


set xact_abort ON;
GO
-- Executing test error_mapping.ErrorHandling10000000
CREATE TABLE t129(id int)
GO

create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1 as
begin
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling2 as
begin
exec h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h61b4f6_error_mapping.h61b4f6_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t129 
GO



set xact_abort OFF;
GO

-- Error classification is done --

-- Executing test error_mapping.ErrorHandling10000000
CREATE TABLE t129(id int)
GO

begin try
select 1
CREATE INDEX i129 ON t129 (id)
WITH (FILLFACTOR = 1000)
GO 
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling1;
drop procedure h61b4f6_error_mapping.h61b4f6_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t129 
GO



GO
drop schema h61b4f6_error_mapping;
GO

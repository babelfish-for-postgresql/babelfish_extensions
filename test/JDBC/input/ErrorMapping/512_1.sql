# Executing test hdcd3bd_ErrorHandling1
--Pre
CREATE TABLE t512(c1 int); 
INSERT INTO t512 VALUES(1), (5);
GO

create procedure hdcd3bd_ErrorHandling1 as
begin
--Generate the error
SELECT * FROM t512 WHERE c1 = (SELECT c1 FROM t512);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hdcd3bd_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t512;
GO


--Pre
CREATE TABLE t512(c1 int); 
INSERT INTO t512 VALUES(1), (5);
GO
begin transaction
GO
# Executing test hdcd3bd_ErrorHandling1
create procedure hdcd3bd_ErrorHandling1 as
begin
--Generate the error
SELECT * FROM t512 WHERE c1 = (SELECT c1 FROM t512);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hdcd3bd_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
DROP TABLE t512;
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
--Pre
CREATE TABLE t512(c1 int); 
INSERT INTO t512 VALUES(1), (5);
GO
begin transaction
GO
# Executing test hdcd3bd_ErrorHandling1
create procedure hdcd3bd_ErrorHandling1 as
begin
--Generate the error
SELECT * FROM t512 WHERE c1 = (SELECT c1 FROM t512);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hdcd3bd_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
DROP TABLE t512;
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE t512(c1 int); 
INSERT INTO t512 VALUES(1), (5);
GO

create procedure hdcd3bd_ErrorHandling1 as
begin
--Generate the error
SELECT * FROM t512 WHERE c1 = (SELECT c1 FROM t512);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hdcd3bd_ErrorHandling2 as
begin
exec hdcd3bd_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hdcd3bd_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hdcd3bd_ErrorHandling1;
drop procedure hdcd3bd_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t512;
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE t512(c1 int); 
INSERT INTO t512 VALUES(1), (5);
GO

create procedure hdcd3bd_ErrorHandling1 as
begin
--Generate the error
SELECT * FROM t512 WHERE c1 = (SELECT c1 FROM t512);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hdcd3bd_ErrorHandling2 as
begin
exec hdcd3bd_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hdcd3bd_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hdcd3bd_ErrorHandling1;
drop procedure hdcd3bd_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t512;
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE t512(c1 int); 
INSERT INTO t512 VALUES(1), (5);
GO

begin try
select 1
--Generate the error
SELECT * FROM t512 WHERE c1 = (SELECT c1 FROM t512);
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure hdcd3bd_ErrorHandling1;
drop procedure hdcd3bd_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t512;
GO



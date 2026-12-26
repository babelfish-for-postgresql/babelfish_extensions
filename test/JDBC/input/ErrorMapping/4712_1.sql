# Executing test hd0978a_ErrorHandling1
--Pre
CREATE TABLE t4712_1(c1 int primary key, c2 int)
GO
CREATE TABLE t4712_2(c1 int primary key, c2 int, constraint hd0978a_fk foreign key (c2) references t4712_1(c1))
GO
INSERT INTO t4712_1 VALUES(1, 10)
INSERT INTO t4712_2 VALUES(100, 1)
GO

create procedure hd0978a_ErrorHandling1 as
begin
--CHECK constraint conflict, when adding constraint
TRUNCATE TABLE t4712_1
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hd0978a_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t4712_2
GO
DROP TABLE t4712_1
GO


--Pre
CREATE TABLE t4712_1(c1 int primary key, c2 int)
GO
CREATE TABLE t4712_2(c1 int primary key, c2 int, constraint hd0978a_fk foreign key (c2) references t4712_1(c1))
GO
INSERT INTO t4712_1 VALUES(1, 10)
INSERT INTO t4712_2 VALUES(100, 1)
GO
begin transaction
GO
# Executing test hd0978a_ErrorHandling1
create procedure hd0978a_ErrorHandling1 as
begin
--CHECK constraint conflict, when adding constraint
TRUNCATE TABLE t4712_1
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hd0978a_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
DROP TABLE t4712_2
GO
DROP TABLE t4712_1
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
--Pre
CREATE TABLE t4712_1(c1 int primary key, c2 int)
GO
CREATE TABLE t4712_2(c1 int primary key, c2 int, constraint hd0978a_fk foreign key (c2) references t4712_1(c1))
GO
INSERT INTO t4712_1 VALUES(1, 10)
INSERT INTO t4712_2 VALUES(100, 1)
GO
begin transaction
GO
# Executing test hd0978a_ErrorHandling1
create procedure hd0978a_ErrorHandling1 as
begin
--CHECK constraint conflict, when adding constraint
TRUNCATE TABLE t4712_1
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hd0978a_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
DROP TABLE t4712_2
GO
DROP TABLE t4712_1
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE t4712_1(c1 int primary key, c2 int)
GO
CREATE TABLE t4712_2(c1 int primary key, c2 int, constraint hd0978a_fk foreign key (c2) references t4712_1(c1))
GO
INSERT INTO t4712_1 VALUES(1, 10)
INSERT INTO t4712_2 VALUES(100, 1)
GO

create procedure hd0978a_ErrorHandling1 as
begin
--CHECK constraint conflict, when adding constraint
TRUNCATE TABLE t4712_1
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hd0978a_ErrorHandling2 as
begin
exec hd0978a_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hd0978a_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hd0978a_ErrorHandling1;
drop procedure hd0978a_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t4712_2
GO
DROP TABLE t4712_1
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE t4712_1(c1 int primary key, c2 int)
GO
CREATE TABLE t4712_2(c1 int primary key, c2 int, constraint hd0978a_fk foreign key (c2) references t4712_1(c1))
GO
INSERT INTO t4712_1 VALUES(1, 10)
INSERT INTO t4712_2 VALUES(100, 1)
GO

create procedure hd0978a_ErrorHandling1 as
begin
--CHECK constraint conflict, when adding constraint
TRUNCATE TABLE t4712_1
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hd0978a_ErrorHandling2 as
begin
exec hd0978a_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hd0978a_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hd0978a_ErrorHandling1;
drop procedure hd0978a_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t4712_2
GO
DROP TABLE t4712_1
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE t4712_1(c1 int primary key, c2 int)
GO
CREATE TABLE t4712_2(c1 int primary key, c2 int, constraint hd0978a_fk foreign key (c2) references t4712_1(c1))
GO
INSERT INTO t4712_1 VALUES(1, 10)
INSERT INTO t4712_2 VALUES(100, 1)
GO

begin try
select 1
--CHECK constraint conflict, when adding constraint
TRUNCATE TABLE t4712_1
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure hd0978a_ErrorHandling1;
drop procedure hd0978a_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE t4712_2
GO
DROP TABLE t4712_1
GO



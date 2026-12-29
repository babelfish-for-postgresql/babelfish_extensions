# Executing test h74166c_ErrorHandling1
--Pre
CREATE TABLE h74166c_t220_1(c1 tinyint);
CREATE TABLE h74166c_t220_2(c1 smallint);
GO

create procedure h74166c_ErrorHandling1 as
begin
INSERT INTO h74166c_t220_1(c1) VALUES(1000);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h74166c_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE h74166c_t220_1
GO
DROP TABLE h74166c_t220_2
GO


--Pre
CREATE TABLE h74166c_t220_1(c1 tinyint);
CREATE TABLE h74166c_t220_2(c1 smallint);
GO
begin transaction
GO
# Executing test h74166c_ErrorHandling1
create procedure h74166c_ErrorHandling1 as
begin
INSERT INTO h74166c_t220_1(c1) VALUES(1000);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h74166c_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
DROP TABLE h74166c_t220_1
GO
DROP TABLE h74166c_t220_2
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
--Pre
CREATE TABLE h74166c_t220_1(c1 tinyint);
CREATE TABLE h74166c_t220_2(c1 smallint);
GO
begin transaction
GO
# Executing test h74166c_ErrorHandling1
create procedure h74166c_ErrorHandling1 as
begin
INSERT INTO h74166c_t220_1(c1) VALUES(1000);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h74166c_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
--Post
DROP TABLE h74166c_t220_1
GO
DROP TABLE h74166c_t220_2
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE h74166c_t220_1(c1 tinyint);
CREATE TABLE h74166c_t220_2(c1 smallint);
GO

create procedure h74166c_ErrorHandling1 as
begin
INSERT INTO h74166c_t220_1(c1) VALUES(1000);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h74166c_ErrorHandling2 as
begin
exec h74166c_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h74166c_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h74166c_ErrorHandling1;
drop procedure h74166c_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE h74166c_t220_1
GO
DROP TABLE h74166c_t220_2
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE h74166c_t220_1(c1 tinyint);
CREATE TABLE h74166c_t220_2(c1 smallint);
GO

create procedure h74166c_ErrorHandling1 as
begin
INSERT INTO h74166c_t220_1(c1) VALUES(1000);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h74166c_ErrorHandling2 as
begin
exec h74166c_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h74166c_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h74166c_ErrorHandling1;
drop procedure h74166c_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE h74166c_t220_1
GO
DROP TABLE h74166c_t220_2
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
--Pre
CREATE TABLE h74166c_t220_1(c1 tinyint);
CREATE TABLE h74166c_t220_2(c1 smallint);
GO

begin try
select 1
INSERT INTO h74166c_t220_1(c1) VALUES(1000);
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h74166c_ErrorHandling1;
drop procedure h74166c_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
--Post
DROP TABLE h74166c_t220_1
GO
DROP TABLE h74166c_t220_2
GO



# Executing test h02ad05_ErrorHandling1
CREATE TABLE h02ad05_t4924(c1 int, c2 int)
GO


create procedure h02ad05_ErrorHandling1 as
begin
ALTER TABLE h02ad05_t4924 DROP COLUMN NonExisting




if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h02ad05_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h02ad05_t4924
GO




CREATE TABLE h02ad05_t4924(c1 int, c2 int)
GO

begin transaction
GO
# Executing test h02ad05_ErrorHandling1
create procedure h02ad05_ErrorHandling1 as
begin
ALTER TABLE h02ad05_t4924 DROP COLUMN NonExisting




if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h02ad05_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE h02ad05_t4924
GO




-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE h02ad05_t4924(c1 int, c2 int)
GO

begin transaction
GO
# Executing test h02ad05_ErrorHandling1
create procedure h02ad05_ErrorHandling1 as
begin
ALTER TABLE h02ad05_t4924 DROP COLUMN NonExisting




if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h02ad05_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE h02ad05_t4924
GO


set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE TABLE h02ad05_t4924(c1 int, c2 int)
GO


create procedure h02ad05_ErrorHandling1 as
begin
ALTER TABLE h02ad05_t4924 DROP COLUMN NonExisting




if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h02ad05_ErrorHandling2 as
begin
exec h02ad05_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h02ad05_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h02ad05_ErrorHandling1;
drop procedure h02ad05_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h02ad05_t4924
GO




set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE TABLE h02ad05_t4924(c1 int, c2 int)
GO


create procedure h02ad05_ErrorHandling1 as
begin
ALTER TABLE h02ad05_t4924 DROP COLUMN NonExisting




if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h02ad05_ErrorHandling2 as
begin
exec h02ad05_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h02ad05_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h02ad05_ErrorHandling1;
drop procedure h02ad05_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h02ad05_t4924
GO





set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE TABLE h02ad05_t4924(c1 int, c2 int)
GO


begin try
select 1
ALTER TABLE h02ad05_t4924 DROP COLUMN NonExisting




end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h02ad05_ErrorHandling1;
drop procedure h02ad05_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE h02ad05_t4924
GO





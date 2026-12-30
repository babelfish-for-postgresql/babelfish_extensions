# Executing test ErrorHandling1
CREATE SEQUENCE hde794c_s11704
start with 5
increment by 1
GO

create procedure hde794c_ErrorHandling1 as
begin
ALTER SEQUENCE hde794c_s11704 
   MINVALUE 6;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hde794c_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP SEQUENCE hde794c_s11704
GO


CREATE SEQUENCE hde794c_s11704
start with 5
increment by 1
GO
begin transaction
GO
# Executing test ErrorHandling1
create procedure hde794c_ErrorHandling1 as
begin
ALTER SEQUENCE hde794c_s11704 
   MINVALUE 6;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hde794c_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP SEQUENCE hde794c_s11704
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE SEQUENCE hde794c_s11704
start with 5
increment by 1
GO
begin transaction
GO
# Executing test ErrorHandling1
create procedure hde794c_ErrorHandling1 as
begin
ALTER SEQUENCE hde794c_s11704 
   MINVALUE 6;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hde794c_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP SEQUENCE hde794c_s11704
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE SEQUENCE hde794c_s11704
start with 5
increment by 1
GO

create procedure hde794c_ErrorHandling1 as
begin
ALTER SEQUENCE hde794c_s11704 
   MINVALUE 6;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hde794c_ErrorHandling2 as
begin
exec hde794c_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hde794c_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hde794c_ErrorHandling1;
drop procedure hde794c_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP SEQUENCE hde794c_s11704
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE SEQUENCE hde794c_s11704
start with 5
increment by 1
GO

create procedure hde794c_ErrorHandling1 as
begin
ALTER SEQUENCE hde794c_s11704 
   MINVALUE 6;
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hde794c_ErrorHandling2 as
begin
exec hde794c_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hde794c_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hde794c_ErrorHandling1;
drop procedure hde794c_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP SEQUENCE hde794c_s11704
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE SEQUENCE hde794c_s11704
start with 5
increment by 1
GO

begin try
select 1
ALTER SEQUENCE hde794c_s11704 
   MINVALUE 6;
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure hde794c_ErrorHandling1;
drop procedure hde794c_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP SEQUENCE hde794c_s11704
GO



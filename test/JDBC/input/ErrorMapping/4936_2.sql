# Executing test ErrorHandling1
CREATE TABLE hb77560_t4936 (c1 DATETIME, c2 INT)
GO


create procedure hb77560_ErrorHandling1 as
begin
CREATE TABLE t4936b
(
    c1 INT,
    c2 AS GETDATE() persisted
)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure hb77560_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE hb77560_t4936
GO


CREATE TABLE hb77560_t4936 (c1 DATETIME, c2 INT)
GO

begin transaction
GO
# Executing test ErrorHandling1
create procedure hb77560_ErrorHandling1 as
begin
CREATE TABLE t4936b
(
    c1 INT,
    c2 AS GETDATE() persisted
)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hb77560_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE hb77560_t4936
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE hb77560_t4936 (c1 DATETIME, c2 INT)
GO

begin transaction
GO
# Executing test ErrorHandling1
create procedure hb77560_ErrorHandling1 as
begin
CREATE TABLE t4936b
(
    c1 INT,
    c2 AS GETDATE() persisted
)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hb77560_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE hb77560_t4936
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE TABLE hb77560_t4936 (c1 DATETIME, c2 INT)
GO


create procedure hb77560_ErrorHandling1 as
begin
CREATE TABLE t4936b
(
    c1 INT,
    c2 AS GETDATE() persisted
)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hb77560_ErrorHandling2 as
begin
exec hb77560_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hb77560_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hb77560_ErrorHandling1;
drop procedure hb77560_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE hb77560_t4936
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE TABLE hb77560_t4936 (c1 DATETIME, c2 INT)
GO


create procedure hb77560_ErrorHandling1 as
begin
CREATE TABLE t4936b
(
    c1 INT,
    c2 AS GETDATE() persisted
)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure hb77560_ErrorHandling2 as
begin
exec hb77560_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec hb77560_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure hb77560_ErrorHandling1;
drop procedure hb77560_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE hb77560_t4936
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE TABLE hb77560_t4936 (c1 DATETIME, c2 INT)
GO


begin try
select 1
CREATE TABLE t4936b
(
    c1 INT,
    c2 AS GETDATE() persisted
)
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure hb77560_ErrorHandling1;
drop procedure hb77560_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE hb77560_t4936
GO



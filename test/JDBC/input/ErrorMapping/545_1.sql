# Executing test he8c6c3_ErrorHandling1
CREATE TABLE t545
(
 c1 int IDENTITY
,c2 int
)

GO



create procedure he8c6c3_ErrorHandling1 as
begin
SET IDENTITY_INSERT t545 ON 

INSERT INTO t545 (c2) VALUES(2)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure he8c6c3_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t545

GO




CREATE TABLE t545
(
 c1 int IDENTITY
,c2 int
)

GO


begin transaction
GO
# Executing test he8c6c3_ErrorHandling1
create procedure he8c6c3_ErrorHandling1 as
begin
SET IDENTITY_INSERT t545 ON 

INSERT INTO t545 (c2) VALUES(2)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure he8c6c3_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t545

GO




-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE t545
(
 c1 int IDENTITY
,c2 int
)

GO


begin transaction
GO
# Executing test he8c6c3_ErrorHandling1
create procedure he8c6c3_ErrorHandling1 as
begin
SET IDENTITY_INSERT t545 ON 

INSERT INTO t545 (c2) VALUES(2)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure he8c6c3_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t545

GO


set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE TABLE t545
(
 c1 int IDENTITY
,c2 int
)

GO



create procedure he8c6c3_ErrorHandling1 as
begin
SET IDENTITY_INSERT t545 ON 

INSERT INTO t545 (c2) VALUES(2)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure he8c6c3_ErrorHandling2 as
begin
exec he8c6c3_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec he8c6c3_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure he8c6c3_ErrorHandling1;
drop procedure he8c6c3_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t545

GO




set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE TABLE t545
(
 c1 int IDENTITY
,c2 int
)

GO



create procedure he8c6c3_ErrorHandling1 as
begin
SET IDENTITY_INSERT t545 ON 

INSERT INTO t545 (c2) VALUES(2)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure he8c6c3_ErrorHandling2 as
begin
exec he8c6c3_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec he8c6c3_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure he8c6c3_ErrorHandling1;
drop procedure he8c6c3_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t545

GO





set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE TABLE t545
(
 c1 int IDENTITY
,c2 int
)

GO



begin try
select 1
SET IDENTITY_INSERT t545 ON 

INSERT INTO t545 (c2) VALUES(2)

end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure he8c6c3_ErrorHandling1;
drop procedure he8c6c3_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t545

GO





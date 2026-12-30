# Executing test h8ce6de_ErrorHandling1
CREATE TABLE t3930_1(c1 int primary key, c2 int)
GO
CREATE TABLE t3930_2(c1 int primary key, c2 int, constraint fk foreign key (c2) references t3930_1(c1))
GO
CREATE TABLE t3930 (a int)
GO

create procedure h8ce6de_ErrorHandling1 as
begin
begin tran
        begin try
                TRUNCATE TABLE t3930_1;
        end try
        begin catch
                select xact_state();
                drop table t3930;
        end catch
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h8ce6de_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t3930_2
GO
DROP TABLE t3930_1
GO
DROP TABLE t3930
GO


CREATE TABLE t3930_1(c1 int primary key, c2 int)
GO
CREATE TABLE t3930_2(c1 int primary key, c2 int, constraint fk foreign key (c2) references t3930_1(c1))
GO
CREATE TABLE t3930 (a int)
GO
begin transaction
GO
# Executing test h8ce6de_ErrorHandling1
create procedure h8ce6de_ErrorHandling1 as
begin
begin tran
        begin try
                TRUNCATE TABLE t3930_1;
        end try
        begin catch
                select xact_state();
                drop table t3930;
        end catch
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h8ce6de_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t3930_2
GO
DROP TABLE t3930_1
GO
DROP TABLE t3930
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE t3930_1(c1 int primary key, c2 int)
GO
CREATE TABLE t3930_2(c1 int primary key, c2 int, constraint fk foreign key (c2) references t3930_1(c1))
GO
CREATE TABLE t3930 (a int)
GO
begin transaction
GO
# Executing test h8ce6de_ErrorHandling1
create procedure h8ce6de_ErrorHandling1 as
begin
begin tran
        begin try
                TRUNCATE TABLE t3930_1;
        end try
        begin catch
                select xact_state();
                drop table t3930;
        end catch
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h8ce6de_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t3930_2
GO
DROP TABLE t3930_1
GO
DROP TABLE t3930
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE TABLE t3930_1(c1 int primary key, c2 int)
GO
CREATE TABLE t3930_2(c1 int primary key, c2 int, constraint fk foreign key (c2) references t3930_1(c1))
GO
CREATE TABLE t3930 (a int)
GO

create procedure h8ce6de_ErrorHandling1 as
begin
begin tran
        begin try
                TRUNCATE TABLE t3930_1;
        end try
        begin catch
                select xact_state();
                drop table t3930;
        end catch
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h8ce6de_ErrorHandling2 as
begin
exec h8ce6de_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h8ce6de_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h8ce6de_ErrorHandling1;
drop procedure h8ce6de_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t3930_2
GO
DROP TABLE t3930_1
GO
DROP TABLE t3930
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE TABLE t3930_1(c1 int primary key, c2 int)
GO
CREATE TABLE t3930_2(c1 int primary key, c2 int, constraint fk foreign key (c2) references t3930_1(c1))
GO
CREATE TABLE t3930 (a int)
GO

create procedure h8ce6de_ErrorHandling1 as
begin
begin tran
        begin try
                TRUNCATE TABLE t3930_1;
        end try
        begin catch
                select xact_state();
                drop table t3930;
        end catch
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h8ce6de_ErrorHandling2 as
begin
exec h8ce6de_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h8ce6de_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h8ce6de_ErrorHandling1;
drop procedure h8ce6de_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t3930_2
GO
DROP TABLE t3930_1
GO
DROP TABLE t3930
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE TABLE t3930_1(c1 int primary key, c2 int)
GO
CREATE TABLE t3930_2(c1 int primary key, c2 int, constraint fk foreign key (c2) references t3930_1(c1))
GO
CREATE TABLE t3930 (a int)
GO

begin try
select 1
begin tran
        begin try
                TRUNCATE TABLE t3930_1;
        end try
        begin catch
                select xact_state();
                drop table t3930;
        end catch
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h8ce6de_ErrorHandling1;
drop procedure h8ce6de_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t3930_2
GO
DROP TABLE t3930_1
GO
DROP TABLE t3930
GO

# Executing test h41ab1f_ErrorHandling1
CREATE TABLE t1774a( 
    c1 int,
    c2 int,
    primary key(c1,c2)
    ) 

GO


create procedure h41ab1f_ErrorHandling1 as
begin
CREATE TABLE t1774b
( 
c1 int,
foreign key(c1) references t1774a
) 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h41ab1f_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1774a
GO



CREATE TABLE t1774a( 
    c1 int,
    c2 int,
    primary key(c1,c2)
    ) 

GO

begin transaction
GO
# Executing test h41ab1f_ErrorHandling1
create procedure h41ab1f_ErrorHandling1 as
begin
CREATE TABLE t1774b
( 
c1 int,
foreign key(c1) references t1774a
) 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h41ab1f_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t1774a
GO



-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE t1774a( 
    c1 int,
    c2 int,
    primary key(c1,c2)
    ) 

GO

begin transaction
GO
# Executing test h41ab1f_ErrorHandling1
create procedure h41ab1f_ErrorHandling1 as
begin
CREATE TABLE t1774b
( 
c1 int,
foreign key(c1) references t1774a
) 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h41ab1f_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t1774a
GO

set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE TABLE t1774a( 
    c1 int,
    c2 int,
    primary key(c1,c2)
    ) 

GO


create procedure h41ab1f_ErrorHandling1 as
begin
CREATE TABLE t1774b
( 
c1 int,
foreign key(c1) references t1774a
) 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h41ab1f_ErrorHandling2 as
begin
exec h41ab1f_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h41ab1f_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h41ab1f_ErrorHandling1;
drop procedure h41ab1f_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1774a
GO



set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE TABLE t1774a( 
    c1 int,
    c2 int,
    primary key(c1,c2)
    ) 

GO


create procedure h41ab1f_ErrorHandling1 as
begin
CREATE TABLE t1774b
( 
c1 int,
foreign key(c1) references t1774a
) 
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h41ab1f_ErrorHandling2 as
begin
exec h41ab1f_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h41ab1f_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h41ab1f_ErrorHandling1;
drop procedure h41ab1f_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1774a
GO




set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE TABLE t1774a( 
    c1 int,
    c2 int,
    primary key(c1,c2)
    ) 

GO


begin try
select 1
CREATE TABLE t1774b
( 
c1 int,
foreign key(c1) references t1774a
) 
end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h41ab1f_ErrorHandling1;
drop procedure h41ab1f_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1774a
GO




# Executing test ErrorHandling1
CREATE TABLE t1765_1
(
 c1 int PRIMARY KEY
,c2 int
)
GO





create procedure h484e81_ErrorHandling1 as
begin
--SET QUOTED_IDENTIFIER ON
--GO

CREATE TABLE t1765_2
(
 c1 int PRIMARY KEY
,c2 AS c1 + 1 PERSISTED
,  FOREIGN KEY (c2) 
   REFERENCES t1765_1(c1) ON DELETE SET NULL)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('Compile time error' as text);
if @@trancount > 0 rollback transaction;
drop procedure h484e81_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1765_1
GO

DROP TABLE t1765_2
GO


CREATE TABLE t1765_1
(
 c1 int PRIMARY KEY
,c2 int
)
GO




begin transaction
GO
# Executing test ErrorHandling1
create procedure h484e81_ErrorHandling1 as
begin
--SET QUOTED_IDENTIFIER ON
--GO

CREATE TABLE t1765_2
(
 c1 int PRIMARY KEY
,c2 AS c1 + 1 PERSISTED
,  FOREIGN KEY (c2) 
   REFERENCES t1765_1(c1) ON DELETE SET NULL)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h484e81_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t1765_1
GO

DROP TABLE t1765_2
GO


-- Checking xact_abort_flag for compile time error --
set xact_abort ON;
GO
CREATE TABLE t1765_1
(
 c1 int PRIMARY KEY
,c2 int
)
GO




begin transaction
GO
# Executing test ErrorHandling1
create procedure h484e81_ErrorHandling1 as
begin
--SET QUOTED_IDENTIFIER ON
--GO

CREATE TABLE t1765_2
(
 c1 int PRIMARY KEY
,c2 AS c1 + 1 PERSISTED
,  FOREIGN KEY (c2) 
   REFERENCES t1765_1(c1) ON DELETE SET NULL)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end

GO

declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h484e81_ErrorHandling1;
set xact_abort OFF;
set implicit_transactions OFF;
GO

GO
DROP TABLE t1765_1
GO

DROP TABLE t1765_2
GO
set xact_abort OFF;
GO

-- Next portion is for runtime error --
# Executing test ErrorHandling10000000
CREATE TABLE t1765_1
(
 c1 int PRIMARY KEY
,c2 int
)
GO





create procedure h484e81_ErrorHandling1 as
begin
--SET QUOTED_IDENTIFIER ON
--GO

CREATE TABLE t1765_2
(
 c1 int PRIMARY KEY
,c2 AS c1 + 1 PERSISTED
,  FOREIGN KEY (c2) 
   REFERENCES t1765_1(c1) ON DELETE SET NULL)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h484e81_ErrorHandling2 as
begin
exec h484e81_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h484e81_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h484e81_ErrorHandling1;
drop procedure h484e81_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1765_1
GO

DROP TABLE t1765_2
GO


set xact_abort ON;
GO
# Executing test ErrorHandling10000000
CREATE TABLE t1765_1
(
 c1 int PRIMARY KEY
,c2 int
)
GO





create procedure h484e81_ErrorHandling1 as
begin
--SET QUOTED_IDENTIFIER ON
--GO

CREATE TABLE t1765_2
(
 c1 int PRIMARY KEY
,c2 AS c1 + 1 PERSISTED
,  FOREIGN KEY (c2) 
   REFERENCES t1765_1(c1) ON DELETE SET NULL)

if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end

GO

if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
GO
create procedure h484e81_ErrorHandling2 as
begin
exec h484e81_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end

GO

begin transaction;
GO
exec h484e81_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
drop procedure h484e81_ErrorHandling1;
drop procedure h484e81_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1765_1
GO

DROP TABLE t1765_2
GO



set xact_abort OFF;
GO

-- Error classification is done --
# Executing test ErrorHandling10000000
CREATE TABLE t1765_1
(
 c1 int PRIMARY KEY
,c2 int
)
GO





begin try
select 1
--SET QUOTED_IDENTIFIER ON
--GO

CREATE TABLE t1765_2
(
 c1 int PRIMARY KEY
,c2 AS c1 + 1 PERSISTED
,  FOREIGN KEY (c2) 
   REFERENCES t1765_1(c1) ON DELETE SET NULL)

end try
begin catch
	select xact_state();
end catch

if @@trancount > 0 rollback transaction;
drop procedure h484e81_ErrorHandling1;
drop procedure h484e81_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO
DROP TABLE t1765_1
GO

DROP TABLE t1765_2
GO



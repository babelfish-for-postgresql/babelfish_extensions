CREATE TABLE t547_1(c1 int);
INSERT INTO t547_1 VALUES(1), (30);
GO

ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
GO

BEGIN TRAN
GO

ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
GO

if (@@trancount > 0) select cast('transaction did not rolled back' as text) else select cast('transaction rolled back' as text)
GO

if (@@trancount > 0) rollback tran
GO

create schema h2e93f4_error_mapping;
GO

create table h2e93f4_error_mapping.h2e93f4_temp1 (a int)
GO

create procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling1 as
begin
insert into h2e93f4_error_mapping.h2e93f4_temp1 values(1)
ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
end
GO

create table h2e93f4_error_mapping.h2e93f4_temp2 (a int)
GO

insert into h2e93f4_error_mapping.h2e93f4_temp2 values(1)
ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
GO


create table h2e93f4_error_mapping.h2e93f4_temp3 (a int)
GO

insert into h2e93f4_error_mapping.h2e93f4_temp3 values(1)
exec h2e93f4_error_mapping.h2e93f4_ErrorHandling1;
GO


if ((select count(*) from h2e93f4_error_mapping.h2e93f4_temp1) = 0 and (select count(*) from h2e93f4_error_mapping.h2e93f4_temp2) = 0 and (select count(*) from h2e93f4_error_mapping.h2e93f4_temp3) > 0) select cast('parse analysis phase error' as text)
GO

drop procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling1;
GO
drop table h2e93f4_error_mapping.h2e93f4_temp1;
drop table h2e93f4_error_mapping.h2e93f4_temp2;
drop table h2e93f4_error_mapping.h2e93f4_temp3;
GO


create procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling1 as
begin
ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end
GO

create procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling2 as
begin
exec h2e93f4_error_mapping.h2e93f4_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end
GO

begin transaction;
GO
exec h2e93f4_error_mapping.h2e93f4_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
GO

drop procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling1;
drop procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling2;
GO

set xact_abort ON;
GO

create procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling1 as
begin
ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
select @@trancount;
end
GO

create procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling2 as
begin
exec h2e93f4_error_mapping.h2e93f4_ErrorHandling1;
if @@error > 0 select cast('CURRENT BATCH TERMINATING ERROR' as text);
end
GO

begin transaction;
GO
exec h2e93f4_error_mapping.h2e93f4_ErrorHandling2;
GO
declare @err int = @@error; if (@err > 0 and @@trancount > 0) select cast('BATCH ONLY TERMINATING' as text) else if @err > 0 select cast('BATCH TERMINATING\ txn rolledback' as text);
if @@trancount > 0 rollback transaction;
GO

drop procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling1;
drop procedure h2e93f4_error_mapping.h2e93f4_ErrorHandling2;
set xact_abort OFF;
set implicit_transactions OFF;
GO

set xact_abort OFF;
GO

create table h2e93f4_babel_2880(a int)
GO

begin try
insert into h2e93f4_babel_2880 values(1);
ALTER TABLE t547_1 ADD CONSTRAINT cnstr CHECK(c1 > 10);
end try
begin catch
	select * from h2e93f4_babel_2880;
	select xact_state();
end catch
GO

select * from h2e93f4_babel_2880;
GO

if @@trancount > 0 rollback transaction;
GO

set xact_abort OFF;
set implicit_transactions OFF;
GO

DROP TABLE t547_1
GO

drop table h2e93f4_babel_2880
GO

drop schema h2e93f4_error_mapping;
GO


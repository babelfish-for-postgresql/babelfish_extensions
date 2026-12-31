create table h7bc307_t1(a int);
go
create table h7bc307_t2(a int);
go
create procedure sp_trancount as
select @@trancount;
GO
create procedure h7bc307_sp_commit_no_begin as
insert into h7bc307_t1 values(3);
commit;
select * from h7bc307_t1;
GO
create procedure h7bc307_sp_rollback_no_begin as
insert into h7bc307_t1 values(4);
rollback;
select * from h7bc307_t1;
GO
create procedure h7bc307_sp_rollback_with_begin as
begin tran;
insert into h7bc307_t1 values(4);
rollback;
select * from h7bc307_t1;
go

select @@trancount;
go
-- trancount inside normal EXEC should be same as outside
exec sp_trancount;
go
-- trancount inside INSERT-EXEC should be 1 more than outside
insert into h7bc307_t1 exec sp_trancount;
go
select * from h7bc307_t1;
go
delete h7bc307_t1;
go

-- zero level - normal EXEC should succeed with warning for no BEGIN TRAN on the
-- COMMIT
exec h7bc307_sp_commit_no_begin;
go
-- zero level - INSERT-EXEC should fail with error message about the COMMIT
-- inside INSERT-EXEC must have a BEGIN TRAN
delete h7bc307_t1;
go
insert into h7bc307_t2 exec h7bc307_sp_commit_no_begin;
go
select count(*) from h7bc307_t1;
select count(*) from h7bc307_t2;
go

-- one level - should fail and abort that level of transaction
begin tran;
go
select @@trancount;
go
insert into h7bc307_t2 execute h7bc307_sp_commit_no_begin;
go
select @@trancount;
go
select count(*) from h7bc307_t1;
select count(*) from h7bc307_t2;
go

-- previous level aborted, this should be the same as before
begin tran;
go
select @@trancount;
go
insert into h7bc307_t2 execute h7bc307_sp_commit_no_begin;
go
select count(*) from h7bc307_t1;
select count(*) from h7bc307_t2;
go

-- normal EXEC with COMMIT is allowed with one level - should succeed with
-- unbalanced level warning from 1 to 0
begin tran;
go
select @@trancount;
go
execute h7bc307_sp_commit_no_begin;
go
select count(*) from h7bc307_t1;
select count(*) from h7bc307_t2;
go

-- two levels - should succeed with unbalanced level warning from 2 to 1, and
-- should not send any Row tokens
select @@trancount;
go
begin tran;
go
begin tran;
go
select @@trancount;
go
insert into h7bc307_t2 execute h7bc307_sp_commit_no_begin;
go
select count(*) from h7bc307_t1;
select count(*) from h7bc307_t2;
go
select @@trancount;
go
commit;
go

-- INSERT-EXEC with ROLLBACK in one level of transaction - should fail and abort
-- that level of transaction
begin tran;
go
select @@trancount;
go
insert into h7bc307_t2 exec h7bc307_sp_rollback_no_begin;
go
select @@trancount;
go

begin tran;
go
select @@trancount;
go
insert into h7bc307_t2 exec h7bc307_sp_rollback_with_begin;
go
select @@trancount;
go

-- cleanup
drop table h7bc307_t1;
go
drop table h7bc307_t2;
go
drop procedure sp_trancount;
go
drop procedure h7bc307_sp_commit_no_begin;
go
drop procedure h7bc307_sp_rollback_no_begin;
go
drop procedure h7bc307_sp_rollback_with_begin;
go

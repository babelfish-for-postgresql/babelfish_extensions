create table h55a918_triggerTab1(c1 int, c2 varchar(30), check (c1 < 5))
go

create table h55a918_triggerTab2(c1 int, check (c1 < 5))
go

create table h55a918_triggerTab3(c1 int, check (c1 < 5))
go

insert into h55a918_triggerTab1 values(1, 'first')
go

insert into h55a918_triggerTab2 values(1)
go

insert into h55a918_triggerTab3 values(1)
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
begin tran;
update h55a918_triggerTab2 set c1 = 2;
commit;
select * from h55a918_triggerTab2 order by c1;
select * from inserted;
go

create trigger h55a918_txnTrig2 on h55a918_triggerTab2 instead of update as
save tran sp1;
save tran sp2;
delete from h55a918_triggerTab3;
rollback tran sp1;
go

create trigger h55a918_txnTrig3 on h55a918_triggerTab3 instead of delete as
select * from h55a918_triggerTab3 order by c1;
insert into h55a918_triggerTab3 values(1);
select * from deleted;
rollback tran sp2;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

begin tran;
go
insert into h55a918_triggerTab1 values(3, 'third');
go
commit;
go

update h55a918_triggerTab2 set c1 = 6;
GO

begin tran
go
update h55a918_triggerTab2 set c1 = 6;
go
if (@@trancount > 0) rollback;
go

begin tran
go
insert into h55a918_triggerTab1 values(6, 'six');
go
if (@@trancount > 0) rollback;
go

drop trigger h55a918_txnTrig1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
begin tran;
update h55a918_triggerTab2 set c1 = 6;
commit;
select * from h55a918_triggerTab2 order by c1;
select * from inserted;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

begin tran;
go
insert into h55a918_triggerTab1 values(3, 'third');
go
if (@@trancount > 0) rollback;
go

drop trigger h55a918_txnTrig1;
go

drop trigger h55a918_txnTrig3;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
begin tran;
update h55a918_triggerTab2 set c1 = 2;
commit;
select * from h55a918_triggerTab2 order by c1;
select * from inserted;
go

create trigger h55a918_txnTrig3 on h55a918_triggerTab3 instead of delete as
select * from h55a918_triggerTab3 order by c1;
insert into h55a918_triggerTab3 values(6);
select * from deleted;
rollback tran sp2;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

begin tran;
go
insert into h55a918_triggerTab1 values(3, 'third');
go
if (@@trancount > 0) rollback;
go

drop trigger h55a918_txnTrig3;
go

create trigger h55a918_txnTrig3 on h55a918_triggerTab3 instead of delete as
select * from h55a918_triggerTab3 order by c1;
insert into h55a918_triggerTab3 values(1);
select * from deleted;
rollback tran sp2;
go

drop trigger h55a918_txnTrig1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
commit;
update h55a918_triggerTab2 set c1 = 2;
select * from h55a918_triggerTab2 order by c1;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

begin tran;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

drop trigger h55a918_txnTrig1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
rollback;
update h55a918_triggerTab2 set c1 = 3;
select * from h55a918_triggerTab2 order by c1;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

begin tran;
go

insert into h55a918_triggerTab1 values(2, 'second');
go

create procedure h55a918_triggerProc1 as
save tran sp1;
insert into h55a918_triggerTab1 values(3, 'third');
rollback tran sp1;
go

create procedure h55a918_triggerProc2 as
begin tran;
exec h55a918_triggerProc1;
insert into h55a918_triggerTab1 values(3, 'third');
commit;
go

exec h55a918_triggerProc2;
go

drop procedure h55a918_triggerProc2;
go

drop trigger h55a918_txnTrig1
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
commit;
update h55a918_triggerTab2 set c1 = 6;
select * from h55a918_triggerTab2 order by c1;
go

create procedure h55a918_triggerProc2 as
begin tran;
exec h55a918_triggerProc1;
insert into h55a918_triggerTab1 values(6, 'six');
commit;
go

exec h55a918_triggerProc2;
go

if (@@trancount>0) commit;
go

drop trigger h55a918_txnTrig1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
begin tran;
update h55a918_triggerTab2 set c1 = 2;
commit;
select * from h55a918_triggerTab2 order by c1;
select * from inserted;
go

drop procedure h55a918_triggerProc1;
go
drop procedure h55a918_triggerProc2;
go

create table h55a918_tmp__1 (a int not null);
go

insert into h55a918_tmp__1 values (1)
go

create procedure h55a918_triggerProc1 as
save tran sp1;
insert into h55a918_tmp__1 values (null);
rollback tran sp1;
go

create procedure h55a918_triggerProc2 as
begin tran;
exec h55a918_triggerProc1;
insert into h55a918_triggerTab1 values(3, 'third');
commit;
go

exec h55a918_triggerProc2;
go

drop table h55a918_tmp__1 
go

create table h55a918_triggerErrorTab(c1 int not null);
go

create trigger h55a918_triggerErr on h55a918_triggerErrorTab instead of insert as
insert into h55a918_triggerErrorTab values(NULL);
insert into invalidTab values(1);
go

insert into h55a918_triggerErrorTab values(1);
go


drop procedure h55a918_triggerProc1;
go
drop procedure h55a918_triggerProc2;
go
drop trigger h55a918_txnTrig1
go


create procedure h55a918_triggerProc1 as
commit;
go

create procedure h55a918_triggerProc2 as
exec h55a918_triggerProc1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
exec h55a918_triggerProc2;
go

insert into h55a918_triggerTab1 values(1, 'value1');
go

drop procedure h55a918_triggerProc1;
go
drop procedure h55a918_triggerProc2;
go
drop trigger h55a918_txnTrig1
go


create procedure h55a918_triggerProc1 as
rollback;
go

create procedure h55a918_triggerProc2 as
exec h55a918_triggerProc1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
exec h55a918_triggerProc2;
go

insert into h55a918_triggerTab1 values(1, 'value2');
go

drop procedure h55a918_triggerProc1;
go
drop procedure h55a918_triggerProc2;
go
drop trigger h55a918_txnTrig1
go


create procedure h55a918_triggerProc1 as
rollback tran sp1;
go

create procedure h55a918_triggerProc2 as
exec h55a918_triggerProc1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
save tran sp1;
exec h55a918_triggerProc2;
go

insert into h55a918_triggerTab1 values(1, 'value3');
go


drop procedure h55a918_triggerProc1;
go
drop procedure h55a918_triggerProc2;
go
drop table h55a918_triggerTab1;
go
drop table h55a918_triggerTab2;
go
drop table h55a918_triggerTab3;
go
drop table h55a918_triggerErrorTab
go

create table h55a918_triggerTab1(c1 int, c2 varchar(30), check (c1 < 5))
go

create table h55a918_triggerTab2(c1 int, check (c1 < 5))
go

create table h55a918_triggerTab3(c1 int, check (c1 < 5))
go

insert into h55a918_triggerTab1 values(1, 'first')
go

insert into h55a918_triggerTab2 values(1)
go

insert into h55a918_triggerTab3 values(1)
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
insert into h55a918_triggerTab2 values (2);
go

create trigger h55a918_txnTrig2 on h55a918_triggerTab2 instead of insert as
insert into h55a918_triggerTab3 values (2);
go

create trigger h55a918_txnTrig3 on h55a918_triggerTab3 instead of insert as
select 'nest level 3'
go

insert into h55a918_triggerTab1 values(2, 'two')
go

begin tran
go
insert into h55a918_triggerTab1 values(6, 'six')
go
if (@@trancount > 0) rollback tran;
go

select * from h55a918_triggerTab1;
GO

select * from h55a918_triggerTab2;
GO

select * from h55a918_triggerTab3;
GO

drop trigger h55a918_txnTrig1;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
insert into h55a918_triggerTab2 values (6);
go

insert into h55a918_triggerTab2 values(2)
go

begin tran
go
insert into h55a918_triggerTab2 values(6)
go
if (@@trancount > 0) rollback tran;
go

begin tran
go
insert into h55a918_triggerTab1 values(3, 'three')
go
if (@@trancount > 0) rollback tran;
go

select * from h55a918_triggerTab1;
GO

select * from h55a918_triggerTab2;
GO

select * from h55a918_triggerTab3;
GO

drop trigger h55a918_txnTrig1;
go
drop trigger h55a918_txnTrig2;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
insert into h55a918_triggerTab2 values (2);
go

create trigger h55a918_txnTrig2 on h55a918_triggerTab2 instead of insert as
insert into h55a918_triggerTab3 values (6);
go

insert into h55a918_triggerTab3 values(2)
go

begin tran
go
insert into h55a918_triggerTab3 values(6)
go
if (@@trancount > 0) rollback tran;
go

begin tran
go
insert into h55a918_triggerTab1 values(3, 'three')
go
if (@@trancount > 0) rollback tran;
go

select * from h55a918_triggerTab1;
GO
select * from h55a918_triggerTab2;
GO
select * from h55a918_triggerTab3;
GO

drop table h55a918_triggerTab1;
go
drop table h55a918_triggerTab2;
go
drop table h55a918_triggerTab3;
go

create table h55a918_triggerTab1(c1 int not null)
go

create table h55a918_triggerTab2(c1 int not null)
go

create table h55a918_triggerTab3(c1 int not null)
go

insert into h55a918_triggerTab1 values(1)
go

insert into h55a918_triggerTab2 values(1)
go

insert into h55a918_triggerTab3 values(1)
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
select 'nest level 1'
insert into h55a918_triggerTab2 values (2);
go

create trigger h55a918_txnTrig2 on h55a918_triggerTab2 instead of insert as
select 'nest level 2'
insert into h55a918_triggerTab3 values (null);
go

create trigger h55a918_txnTrig3 on h55a918_triggerTab3 instead of insert as
select 'nest level 3'
go

begin tran
go
insert into h55a918_triggerTab1 values(2)
go
if (@@trancount > 0) rollback tran;
go

begin tran
go
insert into h55a918_triggerTab1 values(NULL)
go
if (@@trancount > 0) rollback tran;
go

select * from h55a918_triggerTab1;
go
select * from h55a918_triggerTab2;
go
select * from h55a918_triggerTab3;
go

drop trigger h55a918_txnTrig1;
go

drop trigger h55a918_txnTrig2;
go

create trigger h55a918_txnTrig1 on h55a918_triggerTab1 instead of insert as
select 'nest level 1'
insert into h55a918_triggerTab2 values (NULL);
go

create trigger h55a918_txnTrig2 on h55a918_triggerTab2 instead of insert as
select 'nest level 2'
insert into h55a918_triggerTab3 values (3);
go

begin tran
go
insert into h55a918_triggerTab1 values(3)
go
if (@@trancount > 0) rollback tran;
go

select * from h55a918_triggerTab1;
go
select * from h55a918_triggerTab2;
go
select * from h55a918_triggerTab3;
go

drop table h55a918_triggerTab1;
go
drop table h55a918_triggerTab2;
go
drop table h55a918_triggerTab3;
go

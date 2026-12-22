insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

begin tran;
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'third');
go
commit;
go

update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 6;
GO

begin tran
go
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 6;
go
if (@@trancount > 0) rollback;
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(6, 'six');
go
if (@@trancount > 0) rollback;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
begin tran;
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 6;
commit;
select * from insteadoftriggers_with_transaction_vu_prepare_t2 order by c1;
select * from inserted;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

begin tran;
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'third');
go
if (@@trancount > 0) rollback;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig3;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
begin tran;
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 2;
commit;
select * from insteadoftriggers_with_transaction_vu_prepare_t2 order by c1;
select * from inserted;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig3 on insteadoftriggers_with_transaction_vu_prepare_t3 instead of delete as
select * from insteadoftriggers_with_transaction_vu_prepare_t3 order by c1;
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values(6);
select * from deleted;
rollback tran sp2;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

begin tran;
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'third');
go
if (@@trancount > 0) rollback;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig3;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig3 on insteadoftriggers_with_transaction_vu_prepare_t3 instead of delete as
select * from insteadoftriggers_with_transaction_vu_prepare_t3 order by c1;
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values(1);
select * from deleted;
rollback tran sp2;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
commit;
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 2;
select * from insteadoftriggers_with_transaction_vu_prepare_t2 order by c1;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

begin tran;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
rollback;
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 3;
select * from insteadoftriggers_with_transaction_vu_prepare_t2 order by c1;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

begin tran;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'second');
go

create procedure hc23018_triggerProc1 as
save tran sp1;
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'third');
rollback tran sp1;
go

create procedure hc23018_triggerProc2 as
begin tran;
exec hc23018_triggerProc1;
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'third');
commit;
go

exec hc23018_triggerProc2;
go

drop procedure hc23018_triggerProc2;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
commit;
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 6;
select * from insteadoftriggers_with_transaction_vu_prepare_t2 order by c1;
go

create procedure hc23018_triggerProc2 as
begin tran;
exec hc23018_triggerProc1;
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(6, 'six');
commit;
go

exec hc23018_triggerProc2;
go

if (@@trancount>0) commit;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
begin tran;
update insteadoftriggers_with_transaction_vu_prepare_t2 set c1 = 2;
commit;
select * from insteadoftriggers_with_transaction_vu_prepare_t2 order by c1;
select * from inserted;
go

drop procedure hc23018_triggerProc1;
go
drop procedure hc23018_triggerProc2;
go

create table insteadoftriggers_with_transaction_vu_prepare_tmp__1 (a int not null);
go

insert into insteadoftriggers_with_transaction_vu_prepare_tmp__1 values (1)
go

create procedure hc23018_triggerProc1 as
save tran sp1;
insert into insteadoftriggers_with_transaction_vu_prepare_tmp__1 values (null);
rollback tran sp1;
go

create procedure hc23018_triggerProc2 as
begin tran;
exec hc23018_triggerProc1;
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'third');
commit;
go

exec hc23018_triggerProc2;
go

drop table insteadoftriggers_with_transaction_vu_prepare_tmp__1 
go

create table hc23018_triggerErrorTab(c1 int not null);
go

create trigger hc23018_triggerErr on hc23018_triggerErrorTab instead of insert as
insert into hc23018_triggerErrorTab values(NULL);
insert into invalidTab values(1);
go

insert into hc23018_triggerErrorTab values(1);
go


drop procedure hc23018_triggerProc1;
go
drop procedure hc23018_triggerProc2;
go
drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1
go


create procedure hc23018_triggerProc1 as
commit;
go

create procedure hc23018_triggerProc2 as
exec hc23018_triggerProc1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
exec hc23018_triggerProc2;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(1, 'value1');
go

drop procedure hc23018_triggerProc1;
go
drop procedure hc23018_triggerProc2;
go
drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1
go


create procedure hc23018_triggerProc1 as
rollback;
go

create procedure hc23018_triggerProc2 as
exec hc23018_triggerProc1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
exec hc23018_triggerProc2;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(1, 'value2');
go

drop procedure hc23018_triggerProc1;
go
drop procedure hc23018_triggerProc2;
go
drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1
go


create procedure hc23018_triggerProc1 as
rollback tran sp1;
go

create procedure hc23018_triggerProc2 as
exec hc23018_triggerProc1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
save tran sp1;
exec hc23018_triggerProc2;
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(1, 'value3');
go


drop procedure hc23018_triggerProc1;
go
drop procedure hc23018_triggerProc2;
go
drop table insteadoftriggers_with_transaction_vu_prepare_t1;
go
drop table insteadoftriggers_with_transaction_vu_prepare_t2;
go
drop table insteadoftriggers_with_transaction_vu_prepare_t3;
go
drop table hc23018_triggerErrorTab
go

create table insteadoftriggers_with_transaction_vu_prepare_t1(c1 int, c2 varchar(30), check (c1 < 5))
go

create table insteadoftriggers_with_transaction_vu_prepare_t2(c1 int, check (c1 < 5))
go

create table insteadoftriggers_with_transaction_vu_prepare_t3(c1 int, check (c1 < 5))
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(1, 'first')
go

insert into insteadoftriggers_with_transaction_vu_prepare_t2 values(1)
go

insert into insteadoftriggers_with_transaction_vu_prepare_t3 values(1)
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
insert into insteadoftriggers_with_transaction_vu_prepare_t2 values (2);
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig2 on insteadoftriggers_with_transaction_vu_prepare_t2 instead of insert as
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values (2);
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig3 on insteadoftriggers_with_transaction_vu_prepare_t3 instead of insert as
select 'nest level 3'
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2, 'two')
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(6, 'six')
go
if (@@trancount > 0) rollback tran;
go

select * from insteadoftriggers_with_transaction_vu_prepare_t1;
GO

select * from insteadoftriggers_with_transaction_vu_prepare_t2;
GO

select * from insteadoftriggers_with_transaction_vu_prepare_t3;
GO

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
insert into insteadoftriggers_with_transaction_vu_prepare_t2 values (6);
go

insert into insteadoftriggers_with_transaction_vu_prepare_t2 values(2)
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t2 values(6)
go
if (@@trancount > 0) rollback tran;
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'three')
go
if (@@trancount > 0) rollback tran;
go

select * from insteadoftriggers_with_transaction_vu_prepare_t1;
GO

select * from insteadoftriggers_with_transaction_vu_prepare_t2;
GO

select * from insteadoftriggers_with_transaction_vu_prepare_t3;
GO

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go
drop trigger insteadoftriggers_with_transaction_vu_prepare_trig2;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
insert into insteadoftriggers_with_transaction_vu_prepare_t2 values (2);
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig2 on insteadoftriggers_with_transaction_vu_prepare_t2 instead of insert as
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values (6);
go

insert into insteadoftriggers_with_transaction_vu_prepare_t3 values(2)
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values(6)
go
if (@@trancount > 0) rollback tran;
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3, 'three')
go
if (@@trancount > 0) rollback tran;
go

select * from insteadoftriggers_with_transaction_vu_prepare_t1;
GO
select * from insteadoftriggers_with_transaction_vu_prepare_t2;
GO
select * from insteadoftriggers_with_transaction_vu_prepare_t3;
GO

drop table insteadoftriggers_with_transaction_vu_prepare_t1;
go
drop table insteadoftriggers_with_transaction_vu_prepare_t2;
go
drop table insteadoftriggers_with_transaction_vu_prepare_t3;
go

create table insteadoftriggers_with_transaction_vu_prepare_t1(c1 int not null)
go

create table insteadoftriggers_with_transaction_vu_prepare_t2(c1 int not null)
go

create table insteadoftriggers_with_transaction_vu_prepare_t3(c1 int not null)
go

insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(1)
go

insert into insteadoftriggers_with_transaction_vu_prepare_t2 values(1)
go

insert into insteadoftriggers_with_transaction_vu_prepare_t3 values(1)
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
select 'nest level 1'
insert into insteadoftriggers_with_transaction_vu_prepare_t2 values (2);
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig2 on insteadoftriggers_with_transaction_vu_prepare_t2 instead of insert as
select 'nest level 2'
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values (null);
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig3 on insteadoftriggers_with_transaction_vu_prepare_t3 instead of insert as
select 'nest level 3'
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(2)
go
if (@@trancount > 0) rollback tran;
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(NULL)
go
if (@@trancount > 0) rollback tran;
go

select * from insteadoftriggers_with_transaction_vu_prepare_t1;
go
select * from insteadoftriggers_with_transaction_vu_prepare_t2;
go
select * from insteadoftriggers_with_transaction_vu_prepare_t3;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig1;
go

drop trigger insteadoftriggers_with_transaction_vu_prepare_trig2;
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig1 on insteadoftriggers_with_transaction_vu_prepare_t1 instead of insert as
select 'nest level 1'
insert into insteadoftriggers_with_transaction_vu_prepare_t2 values (NULL);
go

create trigger insteadoftriggers_with_transaction_vu_prepare_trig2 on insteadoftriggers_with_transaction_vu_prepare_t2 instead of insert as
select 'nest level 2'
insert into insteadoftriggers_with_transaction_vu_prepare_t3 values (3);
go

begin tran
go
insert into insteadoftriggers_with_transaction_vu_prepare_t1 values(3)
go
if (@@trancount > 0) rollback tran;
go

select * from insteadoftriggers_with_transaction_vu_prepare_t1;
go
select * from insteadoftriggers_with_transaction_vu_prepare_t2;
go
select * from insteadoftriggers_with_transaction_vu_prepare_t3;
go
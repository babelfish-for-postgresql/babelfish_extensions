create table hbeb5e2_t1(c1 int)
GO

insert into hbeb5e2_t1 values(1)
GO

alter table hbeb5e2_t1 add c2 char
GO

select * from hbeb5e2_t1;
GO

insert into hbeb5e2_t1 values(1, 'a')
GO

select * from hbeb5e2_t1;
GO

drop table hbeb5e2_t1;
GO

create table hbeb5e2_t1(c1 int)
GO

insert into hbeb5e2_t1 values(1)
GO

alter table hbeb5e2_t1 add c2 varchar
GO

select * from hbeb5e2_t1;
GO

insert into hbeb5e2_t1 values(1, 'a')
GO

select * from hbeb5e2_t1;
GO

drop table hbeb5e2_t1;
GO

create table hbeb5e2_t2 (a varchar(1))
GO

insert into hbeb5e2_t2 values ('D')
GO

alter table hbeb5e2_t2 alter column a char
GO

select * from hbeb5e2_t2;
GO

drop table hbeb5e2_t2;
GO

create table hbeb5e2_t2 (a varchar(2))
GO

insert into hbeb5e2_t2 values ('De')
GO

insert into hbeb5e2_t2 values ('D')
GO

alter table hbeb5e2_t2 alter column a char
GO

select * from hbeb5e2_t2;
GO

alter table hbeb5e2_t2 alter column a char(2)
GO

select * from hbeb5e2_t2;
GO

insert into hbeb5e2_t2 values ('A')
GO

select * from hbeb5e2_t2;
GO

drop table hbeb5e2_t2;
GO
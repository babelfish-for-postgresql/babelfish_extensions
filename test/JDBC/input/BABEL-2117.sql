use master;
go

-- simple repro

create table t2117(a int);
create table t2117_2(b int);
go
create view v2117 as select * from t2117 inner join t2117_2 h00b0b5_do on t2117.a = h00b0b5_do.b;
go
select * from v2117;
go
drop view v2117;
go

create view v2117 as select h00b0b5_do.a offset from t2117 h00b0b5_do where h00b0b5_do.a = 1 order by offset;
go
drop view v2117
go

create table h00b0b5_do(offset int);
go

create view v2117 as select h00b0b5_do.offset from h00b0b5_do where offset = 1;
go
drop view v2117;
go

drop table t2117
drop table t2117_2
drop table h00b0b5_do
go

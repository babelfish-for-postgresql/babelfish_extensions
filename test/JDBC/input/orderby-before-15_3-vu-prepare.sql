drop table if exists hc4d268_t1;
GO

create table hc4d268_t1(a int);
GO

insert hc4d268_t1 values (1);
insert hc4d268_t1 values (3);
insert hc4d268_t1 values (null);
GO

create view hc4d268_orderby_vu_view_1 as with t1cte AS (
select top(3) a from hc4d268_t1 order by 1
)
select * from t1cte; 
GO

create view hc4d268_orderby_vu_view_2 as 
select top(3) a from hc4d268_t1 order by 1; 
GO

create view hc4d268_orderby_vu_view_3 as
select * from (select top(3) a from hc4d268_t1 order by 1) as b;
GO

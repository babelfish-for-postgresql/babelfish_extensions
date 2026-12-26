drop table if exists h6c24d9_t2;
GO

create table h6c24d9_t2(a int);
GO

insert h6c24d9_t2 values (1);
insert h6c24d9_t2 values (3);
insert h6c24d9_t2 values (null);
GO

create view h6c24d9_orderby_vu_view_1 as with t1cte AS (
select top(3) a from h6c24d9_t2 order by 1
)
select * from t1cte; 
GO

create view h6c24d9_orderby_vu_view_2 as 
select top(3) a from h6c24d9_t2 order by 1; 
GO

create view h6c24d9_orderby_vu_view_3 as
select * from (select top(3) a from h6c24d9_t2 order by 1) as b;
GO

-------------------------------------------------------------
-- BABEL-2020
-------------------------------------------------------------
drop procedure if exists h6dd026_babel_2020_delete_ct;
go

create procedure h6dd026_babel_2020_delete_ct as
begin
    drop table if exists h6dd026_babel_2020_delete_t1
    create table h6dd026_babel_2020_delete_t1 (a int)
    insert into h6dd026_babel_2020_delete_t1 values (1), (2), (NULL)
    drop table if exists h6dd026_babel_2020_delete_t2
    create table h6dd026_babel_2020_delete_t2 (a int)
    insert into h6dd026_babel_2020_delete_t2 values (2), (3), (NULL)
end
go

-- single tables in FROM clause
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x where x.a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output deleted.a
from h6dd026_babel_2020_delete_t1 x where x.a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output deleted.a
from h6dd026_babel_2020_delete_t1 where a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output deleted.a
from h6dd026_babel_2020_delete_t1 where h6dd026_babel_2020_delete_t1.a = 2;
go

-- multiple tables in FROM clause
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, h6dd026_babel_2020_delete_t2 y;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, h6dd026_babel_2020_delete_t2 y where x.a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, h6dd026_babel_2020_delete_t2 y where y.a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, h6dd026_babel_2020_delete_t2 y where x.a = y.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output y.*
from h6dd026_babel_2020_delete_t1 x, h6dd026_babel_2020_delete_t2 y where x.a = y.a;
go

-- JOIN clause
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x join h6dd026_babel_2020_delete_t2 y on 1 = 1;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x join h6dd026_babel_2020_delete_t2 y on x.a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x join h6dd026_babel_2020_delete_t2 y on y.a = 2;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x join h6dd026_babel_2020_delete_t2 y on x.a = y.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output deleted.a, y.a
from h6dd026_babel_2020_delete_t1 x join h6dd026_babel_2020_delete_t2 y on x.a = y.a;
go


-- subqueries
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from (select * from h6dd026_babel_2020_delete_t1) x;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, (select * from h6dd026_babel_2020_delete_t1) y;
go

-- self join
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, (select * from h6dd026_babel_2020_delete_t1) y where x.a + 1 = y.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 y, (select * from h6dd026_babel_2020_delete_t1) x where x.a + 1 = y.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x join h6dd026_babel_2020_delete_t1 on h6dd026_babel_2020_delete_t1.a + 1 = x.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 join h6dd026_babel_2020_delete_t1 x on h6dd026_babel_2020_delete_t1.a + 1 = x.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x, h6dd026_babel_2020_delete_t1 y where x.a + 1 = y.a;
go

-- outer joins
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x left outer join h6dd026_babel_2020_delete_t2 on h6dd026_babel_2020_delete_t2.a = x.a;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output deleted.*, h6dd026_babel_2020_delete_t2.*
from h6dd026_babel_2020_delete_t1 x left outer join h6dd026_babel_2020_delete_t2 
on h6dd026_babel_2020_delete_t2.a = x.a;
go

-- will be tracked in BABEL-3910
drop procedure if exists h6dd026_babel_3910_init_tables
go

create procedure h6dd026_babel_3910_init_tables as
begin
    drop table if exists h6dd026_t1_3910
    create table h6dd026_t1_3910 (a int)
    insert into h6dd026_t1_3910 values (1), (2), (3), (4), (NULL)
    drop table if exists h6dd026_t2_3910
    create table h6dd026_t2_3910 (a int)
    insert into h6dd026_t2_3910 values (2), (3), (4), (5), (NULL)
    drop table if exists h6dd026_t3_3910
    create table h6dd026_t3_3910 (a int)
    insert into h6dd026_t3_3910 values (3), (4), (5), (6), (NULL)
    drop table if exists h6dd026_t4_3910
    create table h6dd026_t4_3910 (a int)
    insert into h6dd026_t4_3910 values (4), (5), (6), (7), (NULL)
end
go

exec h6dd026_babel_3910_init_tables;
delete h6dd026_t1_3910 from h6dd026_t2_3910 left outer join h6dd026_t1_3910 on h6dd026_t2_3910.a = h6dd026_t1_3910.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete h6dd026_t1_3910 from h6dd026_t1_3910 right outer join h6dd026_t2_3910 on h6dd026_t2_3910.a = h6dd026_t1_3910.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete h6dd026_t1_3910 from h6dd026_t1_3910 full outer join h6dd026_t2_3910 on h6dd026_t2_3910.a = h6dd026_t1_3910.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables
delete h6dd026_t1_3910 
from (h6dd026_t1_3910 right join h6dd026_t2_3910 on h6dd026_t1_3910.a = h6dd026_t2_3910.a) 
    join h6dd026_t3_3910 on h6dd026_t2_3910.a = h6dd026_t3_3910.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables
delete h6dd026_t1_3910 
from (h6dd026_t2_3910 left join h6dd026_t1_3910 on h6dd026_t1_3910.a = h6dd026_t2_3910.a) 
    join h6dd026_t3_3910 on h6dd026_t2_3910.a = h6dd026_t3_3910.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables
delete h6dd026_t1_3910 output deleted.*
from (h6dd026_t2_3910 left join h6dd026_t1_3910 on h6dd026_t1_3910.a = h6dd026_t2_3910.a) 
    join h6dd026_t3_3910 on h6dd026_t2_3910.a = h6dd026_t3_3910.a;
go

exec h6dd026_babel_3910_init_tables
delete h6dd026_t1_3910
from    
        (h6dd026_t3_3910 left join 
            (h6dd026_t1_3910 join h6dd026_t2_3910 on h6dd026_t1_3910.a = h6dd026_t2_3910.a) 
        on h6dd026_t3_3910.a = h6dd026_t2_3910.a) 
    join h6dd026_t4_3910 on h6dd026_t3_3910.a = h6dd026_t4_3910.a
GO

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete h6dd026_t1_3910 from h6dd026_t2_3910 left outer join h6dd026_t1_3910 x on h6dd026_t2_3910.a = x.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete h6dd026_t1_3910 from h6dd026_t2_3910 t2 left outer join h6dd026_t1_3910 t1 on t2.a = t1.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete h6dd026_t1_3910 from h6dd026_t2_3910 t2 left outer join h6dd026_t1_3910 t1 on t2.a = t1.a
where t2.a = 2
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete t1 from h6dd026_t2_3910 t2 left outer join h6dd026_t1_3910 t1 on t2.a = t1.a
where 0 < t1.a OR t1.a < 10;
go

exec h6dd026_babel_3910_init_tables;
delete t1 output t2.*
from h6dd026_t2_3910 t2 left outer join h6dd026_t1_3910 t1 on t2.a = t1.a
where 0 < t1.a OR t1.a < 10;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete t1 from h6dd026_t3_3910 t3, h6dd026_t2_3910 t2 left outer join h6dd026_t1_3910 t1 on t2.a = t1.a
where t3.a = t2.a;
go

select a from h6dd026_t1_3910;
go

exec h6dd026_babel_3910_init_tables;
delete t1 from h6dd026_t3_3910 t3, (h6dd026_t2_3910 t2 left outer join h6dd026_t1_3910 t1 on t2.a = t1.a), h6dd026_t4_3910 t4
where t3.a = t2.a and t4.a = t3.a;
go

select a from h6dd026_t1_3910;
go

drop procedure if exists h6dd026_babel_3910_init_tables;
drop table if exists h6dd026_t1_3910;
drop table if exists h6dd026_t2_3910;
drop table if exists h6dd026_t3_3910;
drop table if exists h6dd026_t4_3910;
go

-- null filters
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x where x.a is null;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t2 left outer join h6dd026_babel_2020_delete_t1 x on x.a is null;
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output h6dd026_babel_2020_delete_t2.*
from h6dd026_babel_2020_delete_t2 left outer join h6dd026_babel_2020_delete_t1 x on x.a is null;
go

-- updatable views
drop view if exists babel_2020_delete_v1;
go

exec h6dd026_babel_2020_delete_ct;
go

create view babel_2020_delete_v1 as select * from h6dd026_babel_2020_delete_t1 where h6dd026_babel_2020_delete_t1.a is not null;
go

delete babel_2020_delete_v1 from babel_2020_delete_v1 x where x.a = 2;
go

drop view if exists babel_2020_delete_v1;
go

-- semi joins
exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x where x.a in (select a from h6dd026_babel_2020_delete_t1 where h6dd026_babel_2020_delete_t1.a = x.a);
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x where not exists (select a from h6dd026_babel_2020_delete_t1 y where y.a + 1 = x.a);
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 from h6dd026_babel_2020_delete_t1 x where exists (select a from h6dd026_babel_2020_delete_t1 y where y.a + 1 = x.a);
go

exec h6dd026_babel_2020_delete_ct;
delete h6dd026_babel_2020_delete_t1 output deleted.*
from h6dd026_babel_2020_delete_t1 x where exists 
(select a from h6dd026_babel_2020_delete_t1 y where y.a + 1 = x.a);
go

drop procedure if exists h6dd026_babel_2020_delete_ct;
drop table if exists h6dd026_babel_2020_delete_t1;
drop table if exists h6dd026_babel_2020_delete_t2;
go

CREATE TABLE h6dd026_babel_delete_tbl1(a INT, b VARCHAR(10));
CREATE TABLE h6dd026_babel_delete_tbl2(a INT, b VARCHAR(10));
CREATE TABLE h6dd026_babel_delete_tbl3 (a INT, c INT);
INSERT INTO h6dd026_babel_delete_tbl1 VALUES (1, 'left'), (2, 'inner');
INSERT INTO h6dd026_babel_delete_tbl2 VALUES (10, 'inner'), (30, 'right');
INSERT INTO h6dd026_babel_delete_tbl3 VALUES (1, 10), (3, 10);
go
CREATE VIEW babel_delete_view AS SELECT * FROM h6dd026_babel_delete_tbl1 WHERE h6dd026_babel_delete_tbl1.a > 1;
go
CREATE SCHEMA h6dd026_babel_delete_schema
go
CREATE TABLE h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1(a INT);
INSERT INTO h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1 VALUES (1), (2);
go

-------------------------------------------------------------
-- DELETE with alias as target
-- BABEL-2020 already covers test cases to use alias in FROM
-------------------------------------------------------------

-- alias + plain delete
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 AS t1
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
GO

BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 t1
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
GO

BEGIN TRAN
DELETE t1 OUTPUT deleted.*
FROM h6dd026_babel_delete_tbl1 t1
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
GO

-- alias + subquery
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 t1
INNER JOIN (SELECT * FROM h6dd026_babel_delete_tbl1) t2
ON t1.b = t2.b
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
GO

BEGIN TRAN
DELETE t1 OUTPUT t2.b
FROM h6dd026_babel_delete_tbl1 t1
INNER JOIN (SELECT * FROM h6dd026_babel_delete_tbl1) t2
ON t1.b = t2.b
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
GO

-- alias + join
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl2 t2
JOIN h6dd026_babel_delete_tbl1 t1
ON t2.b = t1.b
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
go

-- alias + self join
-- BABEL-1330
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 t1 
INNER JOIN h6dd026_babel_delete_tbl1 t2
ON t1.b = t2.b
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
go

-- alias + inner join
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 AS t1 
INNER JOIN h6dd026_babel_delete_tbl2 AS t2
ON t1.b = t2.b
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
go

-- alias + non-ANSI inner join
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 t2, h6dd026_babel_delete_tbl3 t1
WHERE c > 1
SELECT * FROM h6dd026_babel_delete_tbl3
ROLLBACK
go

BEGIN TRAN
DELETE t1 output deleted.*
FROM h6dd026_babel_delete_tbl1 t2, h6dd026_babel_delete_tbl3 t1
WHERE c > 1
SELECT * FROM h6dd026_babel_delete_tbl3
ROLLBACK
go

-- alias + outer join
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 AS t1 
LEFT OUTER JOIN h6dd026_babel_delete_tbl1 t2
ON t2.b = t1.b
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
go

-- alias + semi join
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_tbl1 AS t1
WHERE t1.a IN
(
	SELECT a FROM h6dd026_babel_delete_tbl1
	WHERE h6dd026_babel_delete_tbl1.a = t1.a
)
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
go

-- alias + updatable view
BEGIN TRAN
INSERT INTO h6dd026_babel_delete_tbl1 VALUES (3, 'extra')
DELETE v1
FROM babel_delete_view v1
WHERE a = 2
SELECT * FROM babel_delete_view
SELECT * FROM h6dd026_babel_delete_tbl1
ROLLBACK
go

-- alias + table ref with schema
BEGIN TRAN
DELETE t1
FROM h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1 t1
SELECT * fROM h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
ROLLBACK
GO

BEGIN TRAN
DELETE t1 output deleted.*
FROM h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1 t1
SELECT * fROM h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
ROLLBACK
GO

-- target with schema
BEGIN TRAN
DELETE h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
SELECT * fROM h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
ROLLBACK
GO

-- should fail, same exposed names
DELETE h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
FROM h6dd026_babel_delete_tbl1
GO

-- should fail, same exposed names
DELETE h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
FROM h6dd026_babel_delete_tbl2 AS h6dd026_babel_delete_tbl1
GO

DROP VIEW babel_delete_view
go
DROP TABLE h6dd026_babel_delete_tbl1
DROP TABLE h6dd026_babel_delete_tbl2
DROP TABLE h6dd026_babel_delete_tbl3
DROP TABLE h6dd026_babel_delete_schema.h6dd026_babel_delete_tbl1
go
DROP SCHEMA h6dd026_babel_delete_schema
go

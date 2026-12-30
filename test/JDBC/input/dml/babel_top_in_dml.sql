create table hf91e1c_t (a int, b int)
go

insert hf91e1c_t values(1,1)
insert hf91e1c_t values(2,2)
insert hf91e1c_t values(3,3)
insert hf91e1c_t values(4,4)
insert hf91e1c_t values(5,5)
go

select * from hf91e1c_t
go

update hf91e1c_t set b = b*-1 where b > 0
go

select * from hf91e1c_t
go

update top(2) hf91e1c_t set b = b*-1 where b < 0
go

select count(*) from hf91e1c_t where b > 0
go

delete top(2) from hf91e1c_t where b < 0
go

select count(*) from hf91e1c_t
go

declare @a int
set @a = 1
delete top (@a) from hf91e1c_t
go

select count(*) from hf91e1c_t
go

-- test TOP clause in UPDATE together with JOIN
create table hf91e1c_t1 (a int, b int)
go

insert hf91e1c_t1 values(1,1)
insert hf91e1c_t1 values(2,2)
insert hf91e1c_t1 values(3,3)
insert hf91e1c_t1 values(4,4)
insert hf91e1c_t1 values(5,5)
go

create table hf91e1c_t2 (a int, b int)
go

insert hf91e1c_t2 values(1,-1)
insert hf91e1c_t2 values(2,2)
insert hf91e1c_t2 values(3,3)
insert hf91e1c_t2 values(400,4)
insert hf91e1c_t2 values(500,5)
go

update top(2) hf91e1c_t1 set hf91e1c_t1.a = hf91e1c_t1.a*-1 from hf91e1c_t1 inner join hf91e1c_t2 alias2 on hf91e1c_t1.a = alias2.a
go

select count(*) from hf91e1c_t1 where a < 0
go

-- test TOP clause in DELETE together with JOIN
create table hf91e1c_t3 (a int, b int)
go

insert hf91e1c_t3 values(1,1)
insert hf91e1c_t3 values(2,2)
insert hf91e1c_t3 values(-3,-3)
go

create table hf91e1c_t4 (a int, b int)
go

insert hf91e1c_t4 values(1,-1)
insert hf91e1c_t4 values(2,2)
insert hf91e1c_t4 values(3,3)
insert hf91e1c_t4 values(400,4)
insert hf91e1c_t4 values(500,5)
go

delete top(1) hf91e1c_t3 from hf91e1c_t3 alias3 inner join hf91e1c_t4 alias4 on alias3.b = alias4.b
go

select count(*) from hf91e1c_t3
go

-- test error message on TOP n PERCENT
-- TOP 100 PERCENT should be supported
update top (100) percent hf91e1c_t3 set b = 100
go

select count(*) from hf91e1c_t3 where b = 100
go

delete top (100) percent from hf91e1c_t3
go

select count(*) from hf91e1c_t3
go

-- other percentage should report unsupported error
update top (10) percent hf91e1c_t4 set b = 100
go

delete top (10) percent from hf91e1c_t4
go

drop table hf91e1c_t
go

drop table hf91e1c_t1
go

drop table hf91e1c_t2
go

drop table hf91e1c_t3
go

drop table hf91e1c_t4
go

-------------------------------------------------------------
-- Tests for UPDATE
-------------------------------------------------------------

CREATE TABLE hf91e1c_update_test_tbl (
    age int,
    fname char(10),
    lname char(10),
    city nchar(20)
);
go

INSERT INTO hf91e1c_update_test_tbl(age, fname, lname, city) 
VALUES  (50, 'fname1', 'lname1', 'london'),
        (34, 'fname2', 'lname2', 'paris'),
        (35, 'fname3', 'lname3', 'brussels'),
        (90, 'fname4', 'lname4', 'new york'),
        (26, 'fname5', 'lname5', 'los angeles'),
        (74, 'fname6', 'lname6', 'tokyo'),
        (44, 'fname7', 'lname7', 'oslo'),
        (19, 'fname8', 'lname8', 'hong kong'),
        (61, 'fname9', 'lname9', 'shanghai'),
        (29, 'fname10', 'lname10', 'mumbai');

CREATE TABLE hf91e1c_update_test_tbl2 (
    year int,
    lname char(10),
);
go

INSERT INTO hf91e1c_update_test_tbl2(year, lname) 
VALUES  (51, 'lname1'),
        (34, 'lname3'),
        (25, 'lname8'),
        (95, 'lname9'),
        (36, 'lname10');
go

CREATE TABLE hf91e1c_update_test_tbl3 (
    lname char(10),
    city char(10),
);
go

INSERT INTO hf91e1c_update_test_tbl3(lname, city)
VALUES  ('lname8','london'),
        ('lname9','tokyo'),
        ('lname10','mumbai');
go

-- Simple update
UPDATE top(2) hf91e1c_update_test_tbl SET fname = 'fname11';
go

-- Update with where clause
UPDATE top(1) hf91e1c_update_test_tbl SET fname = 'fname12'
WHERE age > 30 AND city IN ('london','mumbai', 'new york' );
go

-- Update with inner join
UPDATE top(1) hf91e1c_update_test_tbl SET fname = 'fname13'
FROM hf91e1c_update_test_tbl hf91e1c_t1
INNER JOIN hf91e1c_update_test_tbl2 hf91e1c_t2
ON hf91e1c_t1.lname = hf91e1c_t2.lname
WHERE year > 50;
go

UPDATE top(1) hf91e1c_update_test_tbl SET fname = 'fname14'
FROM hf91e1c_update_test_tbl2 hf91e1c_t2
INNER JOIN hf91e1c_update_test_tbl hf91e1c_t1
ON hf91e1c_t1.lname = hf91e1c_t2.lname
WHERE year < 100 AND city in ('tokyo', 'hong kong');
go

-- Update with outer join
UPDATE top(1) hf91e1c_update_test_tbl SET fname = 'fname15'
FROM hf91e1c_update_test_tbl2 hf91e1c_t2
LEFT JOIN hf91e1c_update_test_tbl hf91e1c_t1
ON hf91e1c_t1.lname = hf91e1c_t2.lname
WHERE year > 50;
go

UPDATE top(1) hf91e1c_update_test_tbl SET fname = 'fname16'
FROM hf91e1c_update_test_tbl2 hf91e1c_t2
FULL JOIN hf91e1c_update_test_tbl hf91e1c_t1
ON hf91e1c_t1.lname = hf91e1c_t2.lname
WHERE year > 50 AND age > 0;
go

-- update with outer join on multiple tables
UPDATE top(1) hf91e1c_update_test_tbl
SET fname = 'fname17'
FROM hf91e1c_update_test_tbl3 hf91e1c_t3
LEFT JOIN hf91e1c_update_test_tbl hf91e1c_t1
ON hf91e1c_t3.city = hf91e1c_t1.city
LEFT JOIN hf91e1c_update_test_tbl2 hf91e1c_t2
ON hf91e1c_t1.lname = hf91e1c_t2.lname
WHERE hf91e1c_t3.city in ('mumbai', 'tokyo');
go

-- update when target table not shown in JoinExpr
UPDATE top(5) hf91e1c_update_test_tbl
SET fname = 'fname19'
from hf91e1c_update_test_tbl2 hf91e1c_t2
FULL JOIN hf91e1c_update_test_tbl3 hf91e1c_t3
ON hf91e1c_t2.lname = hf91e1c_t3.lname;
go

-- update with self join
UPDATE top(7) hf91e1c_update_test_tbl SET lname='lname13'
FROM hf91e1c_update_test_tbl c
JOIN
(SELECT lname, fname, age from hf91e1c_update_test_tbl) b
on b.lname = c.lname
JOIN
(SELECT lname, city, age from hf91e1c_update_test_tbl) a
on a.city = c.city;
go

-- update when target table only appears in subselect
UPDATE top(2) hf91e1c_update_test_tbl SET lname='lname14'
FROM
(SELECT lname, fname, age from hf91e1c_update_test_tbl) b
JOIN
(SELECT lname, city, age from hf91e1c_update_test_tbl) a
on a.lname = b.lname;
go

DROP TABLE hf91e1c_update_test_tbl;
go
DROP TABLE hf91e1c_update_test_tbl2;
go
DROP TABLE hf91e1c_update_test_tbl3;
go

-------------------------------------------------------------
-- BABEL-2020
-------------------------------------------------------------
drop procedure if exists hf91e1c_babel_2020_update_ct;
go

create procedure hf91e1c_babel_2020_update_ct as
begin
    drop table if exists hf91e1c_babel_2020_update_t1
    create table hf91e1c_babel_2020_update_t1 (a int)
    insert into hf91e1c_babel_2020_update_t1 values (1), (2), (NULL)
    drop table if exists hf91e1c_babel_2020_update_t2
    create table hf91e1c_babel_2020_update_t2 (a int)
    insert into hf91e1c_babel_2020_update_t2 values (2), (3), (NULL)
end
go

-- single tables in FROM clause
exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x;
go

-- JOIN clause, and top value > than # matching rows
exec hf91e1c_babel_2020_update_ct;
update top(5) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x join hf91e1c_babel_2020_update_t2 y on 1 = 1;
go

exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x join hf91e1c_babel_2020_update_t2 y on y.a = 2;
go

-- subqueries
exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from (select * from hf91e1c_babel_2020_update_t1) x;
go

-- self join
exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x, (select * from hf91e1c_babel_2020_update_t1) y;
go

-- outer joins
exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x left outer join hf91e1c_babel_2020_update_t2 on hf91e1c_babel_2020_update_t2.a = x.a;
go

-- semi joins
exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x where x.a in (select a from hf91e1c_babel_2020_update_t1 where hf91e1c_babel_2020_update_t1.a = x.a);
go

exec hf91e1c_babel_2020_update_ct;
update top(1) hf91e1c_babel_2020_update_t1 set a = 100 from hf91e1c_babel_2020_update_t1 x where not exists (select a from hf91e1c_babel_2020_update_t1 y where y.a + 1 = x.a);
go

drop procedure if exists hf91e1c_babel_2020_update_ct;
drop table if exists hf91e1c_babel_2020_update_t1;
drop table if exists hf91e1c_babel_2020_update_t2;
go

CREATE TABLE hf91e1c_babel_update_tbl1(a INT, b VARCHAR(10));
CREATE TABLE hf91e1c_babel_update_tbl2(a INT, b VARCHAR(10));
CREATE TABLE hf91e1c_babel_update_tbl3 (a INT, c INT);
INSERT INTO hf91e1c_babel_update_tbl1 VALUES (1, 'left'), (2, 'inner');
INSERT INTO hf91e1c_babel_update_tbl2 VALUES (10, 'inner'), (30, 'right');
INSERT INTO hf91e1c_babel_update_tbl3 VALUES (1, 10), (3, 10);
go
CREATE VIEW babel_update_top_view AS SELECT * FROM hf91e1c_babel_update_tbl1 WHERE hf91e1c_babel_update_tbl1.a > 1;
go
CREATE SCHEMA hf91e1c_babel_update_schema
go
CREATE TABLE hf91e1c_babel_update_schema.hf91e1c_babel_update_tbl1(a INT);
INSERT INTO hf91e1c_babel_update_schema.hf91e1c_babel_update_tbl1 VALUES (1), (2);
go

-------------------------------------------------------------
-- UPDATE with alias as target
-- BABEL-2020 already covers test cases to use alias in FROM
-------------------------------------------------------------
-- alias + plain update
-- BABEL-2675
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = a + 1
FROM hf91e1c_babel_update_tbl1 AS hf91e1c_t1
ROLLBACK
GO

-- BABEL-3775
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET hf91e1c_t1.a = a + 1
FROM hf91e1c_babel_update_tbl1 hf91e1c_t1
ROLLBACK
GO

-- Should fail
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = hf91e1c_t1.a + 1
OUTPUT deleted.*
FROM non_existant_tbl hf91e1c_t1
ROLLBACK
GO

-- alias + subquery
-- BABEL-1875
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = hf91e1c_t1.a + 1
FROM hf91e1c_babel_update_tbl1 hf91e1c_t1
INNER JOIN (SELECT * FROM hf91e1c_babel_update_tbl1) hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
GO

-- alias + join
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = 10
FROM hf91e1c_babel_update_tbl2 hf91e1c_t2
JOIN hf91e1c_babel_update_tbl1 hf91e1c_t1
ON hf91e1c_t2.b = hf91e1c_t1.b
ROLLBACK
go

-- alias + self join
-- BABEL-1330
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET hf91e1c_t1.a = hf91e1c_t1.a + 1
FROM hf91e1c_babel_update_tbl1 hf91e1c_t1 
INNER JOIN hf91e1c_babel_update_tbl1 hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
go

BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET hf91e1c_t1.a = hf91e1c_t1.a + 1
OUTPUT inserted.*
FROM hf91e1c_babel_update_tbl1 hf91e1c_t1 
INNER JOIN hf91e1c_babel_update_tbl1 hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
go

-- alias + inner join
-- BABEL-3091
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET hf91e1c_t1.a = hf91e1c_t2.a
FROM hf91e1c_babel_update_tbl1 AS hf91e1c_t1 
INNER JOIN hf91e1c_babel_update_tbl2 AS hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
go

-- alias + non-ANSI inner join
-- BABEL-3685
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = 10
FROM hf91e1c_babel_update_tbl1 hf91e1c_t2, hf91e1c_babel_update_tbl3 hf91e1c_t1
WHERE c > 1
ROLLBACK
go

-- alias + outer join
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = 100
FROM hf91e1c_babel_update_tbl1 AS hf91e1c_t1 
LEFT OUTER JOIN hf91e1c_babel_update_tbl1 hf91e1c_t2
ON hf91e1c_t2.b = hf91e1c_t1.b
ROLLBACK
go

-- alias + semi join
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET a = 100
FROM hf91e1c_babel_update_tbl1 AS hf91e1c_t1
WHERE hf91e1c_t1.a IN
(
	SELECT a FROM hf91e1c_babel_update_tbl1
	WHERE hf91e1c_babel_update_tbl1.a = hf91e1c_t1.a
)
ROLLBACK
go

-- alias + updatable view
BEGIN TRAN
INSERT INTO hf91e1c_babel_update_tbl1 VALUES (3, 'extra')
UPDATE top(1) v1 SET a = 100
FROM babel_update_top_view v1
WHERE a = 2
ROLLBACK
go

-- alias + table ref with schema
BEGIN TRAN
UPDATE top(1) hf91e1c_t1 SET hf91e1c_t1.a = a + 1
FROM hf91e1c_babel_update_schema.hf91e1c_babel_update_tbl1 hf91e1c_t1
ROLLBACK
GO

DROP VIEW babel_update_top_view
go
DROP TABLE hf91e1c_babel_update_tbl1
DROP TABLE hf91e1c_babel_update_tbl2
DROP TABLE hf91e1c_babel_update_tbl3
DROP TABLE hf91e1c_babel_update_schema.hf91e1c_babel_update_tbl1
go
DROP SCHEMA hf91e1c_babel_update_schema
go

-------------------------------------------------------------
-- BABEL-2020: DELETE
-------------------------------------------------------------
drop procedure if exists hf91e1c_babel_2020_delete_ct;
go

create procedure hf91e1c_babel_2020_delete_ct as
begin
    drop table if exists hf91e1c_babel_2020_delete_t1
    create table hf91e1c_babel_2020_delete_t1 (a int)
    insert into hf91e1c_babel_2020_delete_t1 values (1), (2), (NULL)
    drop table if exists hf91e1c_babel_2020_delete_t2
    create table hf91e1c_babel_2020_delete_t2 (a int)
    insert into hf91e1c_babel_2020_delete_t2 values (2), (3), (NULL)
end
go

-- single tables in FROM clause
exec hf91e1c_babel_2020_delete_ct;
delete top(2) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x;
go

-- JOIN clause, and top value > than # matching rows
exec hf91e1c_babel_2020_delete_ct;
delete top(5) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x join hf91e1c_babel_2020_delete_t2 y on 1 = 1;
go

exec hf91e1c_babel_2020_delete_ct;
delete top(2) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x join hf91e1c_babel_2020_delete_t2 y on y.a = 2;
go

exec hf91e1c_babel_2020_delete_ct;
delete top(2) hf91e1c_babel_2020_delete_t1 output deleted.*
from hf91e1c_babel_2020_delete_t1 x join hf91e1c_babel_2020_delete_t2 y on y.a = 2;
go

-- subqueries
exec hf91e1c_babel_2020_delete_ct;
delete top(1) hf91e1c_babel_2020_delete_t1 from (select * from hf91e1c_babel_2020_delete_t1) x;
go

-- self join
exec hf91e1c_babel_2020_delete_ct;
delete top(1) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x, (select * from hf91e1c_babel_2020_delete_t1) y where x.a + 1 >= y.a;
go

-- outer joins
exec hf91e1c_babel_2020_delete_ct;
delete top(1) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x left outer join hf91e1c_babel_2020_delete_t2 on hf91e1c_babel_2020_delete_t2.a = x.a;
go

exec hf91e1c_babel_2020_delete_ct;
delete top(1) hf91e1c_babel_2020_delete_t1 output deleted.*
from hf91e1c_babel_2020_delete_t1 x left outer join hf91e1c_babel_2020_delete_t2 on hf91e1c_babel_2020_delete_t2.a = x.a;
go

-- semi joins
exec hf91e1c_babel_2020_delete_ct;
delete top(1) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x where x.a in (select a from hf91e1c_babel_2020_delete_t1 where hf91e1c_babel_2020_delete_t1.a = x.a);
go

exec hf91e1c_babel_2020_delete_ct;
delete top(1) hf91e1c_babel_2020_delete_t1 from hf91e1c_babel_2020_delete_t1 x where not exists (select a from hf91e1c_babel_2020_delete_t1 y where y.a + 1 = x.a);
go

drop procedure if exists hf91e1c_babel_2020_delete_ct;
drop table if exists hf91e1c_babel_2020_delete_t1;
drop table if exists hf91e1c_babel_2020_delete_t2;
go

-- DELETE with alias as target
CREATE TABLE hf91e1c_babel_delete_tbl1(a INT, b VARCHAR(10));
CREATE TABLE hf91e1c_babel_delete_tbl2(a INT, b VARCHAR(10));
CREATE TABLE hf91e1c_babel_delete_tbl3 (a INT, c INT);
INSERT INTO hf91e1c_babel_delete_tbl1 VALUES (1, 'left'), (2, 'inner');
INSERT INTO hf91e1c_babel_delete_tbl2 VALUES (10, 'inner'), (30, 'right');
INSERT INTO hf91e1c_babel_delete_tbl3 VALUES (1, 10), (3, 10);
go

CREATE VIEW babel_delete_top_view AS SELECT * FROM hf91e1c_babel_delete_tbl1 WHERE hf91e1c_babel_delete_tbl1.a > 1;
go
CREATE SCHEMA hf91e1c_babel_delete_schema
go
CREATE TABLE hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1(a INT);
INSERT INTO hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1 VALUES (1), (2);
go

-- alias + plain delete
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 AS hf91e1c_t1
ROLLBACK
GO

BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 hf91e1c_t1
ROLLBACK
GO

-- alias + subquery
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 hf91e1c_t1
INNER JOIN (SELECT * FROM hf91e1c_babel_delete_tbl1) hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
GO

-- alias + join
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl2 hf91e1c_t2
JOIN hf91e1c_babel_delete_tbl1 hf91e1c_t1
ON hf91e1c_t2.b = hf91e1c_t1.b
ROLLBACK
go

-- alias + self join
-- BABEL-1330
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 hf91e1c_t1 
INNER JOIN hf91e1c_babel_delete_tbl1 hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
go

-- alias + inner join
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 AS hf91e1c_t1 
INNER JOIN hf91e1c_babel_delete_tbl2 AS hf91e1c_t2
ON hf91e1c_t1.b = hf91e1c_t2.b
ROLLBACK
go

-- alias + non-ANSI inner join
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 hf91e1c_t2, hf91e1c_babel_delete_tbl3 hf91e1c_t1
WHERE c > 1
ROLLBACK
go

-- alias + outer join
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 AS hf91e1c_t1 
LEFT OUTER JOIN hf91e1c_babel_delete_tbl1 hf91e1c_t2
ON hf91e1c_t2.b = hf91e1c_t1.b
ROLLBACK
go

-- alias + semi join
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_tbl1 AS hf91e1c_t1
WHERE hf91e1c_t1.a IN
(
	SELECT a FROM hf91e1c_babel_delete_tbl1
	WHERE hf91e1c_babel_delete_tbl1.a = hf91e1c_t1.a
)
ROLLBACK
go

-- alias + updatable view
BEGIN TRAN
INSERT INTO hf91e1c_babel_delete_tbl1 VALUES (3, 'extra')
DELETE top(1) v1
FROM babel_delete_top_view v1
WHERE a = 2
ROLLBACK
go

-- alias + table ref with schema
BEGIN TRAN
DELETE top(1) hf91e1c_t1
FROM hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1 hf91e1c_t1
ROLLBACK
GO

-- target with schema
BEGIN TRAN
DELETE top(1) hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1
ROLLBACK
GO

-- should fail, same exposed names
DELETE top(1) hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1
FROM hf91e1c_babel_delete_tbl1
GO

-- should fail, same exposed names
DELETE top(1) hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1
FROM hf91e1c_babel_delete_tbl2 AS hf91e1c_babel_delete_tbl1
GO


DROP VIEW babel_delete_top_view
go
DROP TABLE hf91e1c_babel_delete_tbl1
DROP TABLE hf91e1c_babel_delete_tbl2
DROP TABLE hf91e1c_babel_delete_tbl3
DROP TABLE hf91e1c_babel_delete_schema.hf91e1c_babel_delete_tbl1
go
DROP SCHEMA hf91e1c_babel_delete_schema
go

-------------------------------------------------------------
-- UPDATE, INSERT w/ error
-------------------------------------------------------------
create table babel_update_error(a int primary key)
go

insert into babel_update_error values (1), (2), (3)
go

insert top(2) into babel_update_error values (4), (1), (2)
go

select * from babel_update_error order by a
go

update top(2) babel_update_error set a = 5 where babel_update_error.a < 3
go

select * from babel_update_error order by a
go

drop table babel_update_error
go

-------------------------------------------------------------
-- BABEL-1139: INSERT TOP INTO
-------------------------------------------------------------
CREATE TABLE babel_1139_t1(a INT);
CREATE TABLE babel_1139_t2(a INT);
GO

INSERT TOP(3) INTO babel_1139_t1 (a) values (1), (2), (3), (NULL)
GO

INSERT TOP(2) INTO babel_1139_t2 SELECT a FROM babel_1139_t1;
GO

INSERT TOP(1) INTO babel_1139_t1 DEFAULT VALUES;
GO

INSERT TOP(4) INTO babel_1139_t2 DEFAULT VALUES;
GO

TRUNCATE TABLE babel_1139_t1;
TRUNCATE TABLE babel_1139_t2;
GO

INSERT TOP(5) INTO babel_1139_t1 (a) OUTPUT inserted.* VALUES (1), (1), (1), (1), (1), (1);
GO

INSERT TOP(4) INTO babel_1139_t2 OUTPUT inserted.* SELECT a FROM babel_1139_t1;
GO

INSERT TOP(1) INTO babel_1139_t1 OUTPUT inserted.a DEFAULT VALUES;
GO

TRUNCATE TABLE babel_1139_t1;
TRUNCATE TABLE babel_1139_t2;
GO

INSERT TOP(5) INTO babel_1139_t1 (a) OUTPUT inserted.a INTO babel_1139_t2 (a) VALUES (1), (1), (1), (1), (1), (1);
GO

INSERT TOP(4) INTO babel_1139_t1 OUTPUT inserted.a INTO babel_1139_t2 (a) SELECT a FROM babel_1139_t1;
GO

INSERT TOP(1) INTO babel_1139_t1 OUTPUT inserted.a INTO babel_1139_t2 (a) DEFAULT VALUES;
GO

SELECT COUNT(*) FROM babel_1139_t1;
SELECT COUNT(*) FROM babel_1139_t2;
GO

TRUNCATE TABLE babel_1139_t1;
TRUNCATE TABLE babel_1139_t2;
GO

INSERT TOP(5) INTO babel_1139_t1 (a) OUTPUT inserted.a INTO babel_1139_t2 VALUES (1), (1), (1), (1), (1), (1);
GO

INSERT TOP(4) INTO babel_1139_t1 OUTPUT inserted.a INTO babel_1139_t2 SELECT a FROM babel_1139_t1;
GO

INSERT TOP(1) INTO babel_1139_t1 OUTPUT inserted.a INTO babel_1139_t2 DEFAULT VALUES;
GO

SELECT COUNT(*) FROM babel_1139_t1;
SELECT COUNT(*) FROM babel_1139_t2;
GO

DROP TABLE babel_1139_t1;
DROP TABLE babel_1139_t2;
GO

-- TOP with OUTPUT & OUTPUT INTO w/out JOIN
create table top_with_output_tbl(no_o_id int, no_w_id VARCHAR(20))
go

insert into top_with_output_tbl VALUES (-1, 'foo'), (2, 'foo');
go

select set_config('babelfishpg_tsql.explain_costs', 'off', false)
go

set babelfish_showplan_all on
go

UPDATE TOP (1) dbo.top_with_output_tbl SET no_o_id = 100
OUTPUT deleted.no_o_id, inserted.no_o_id
WHERE top_with_output_tbl.no_w_id = 'foo'
GO

DELETE TOP (1)
FROM top_with_output_tbl
OUTPUT deleted.no_o_id
WHERE top_with_output_tbl.no_w_id = 'foo'
GO

set babelfish_showplan_all off
go

select set_config('babelfishpg_tsql.explain_costs', 'on', false)
go

declare @t_out table (no_o_id int);

UPDATE TOP (1) dbo.top_with_output_tbl SET no_o_id = 10
OUTPUT deleted.no_o_id INTO @t_out
WHERE top_with_output_tbl.no_w_id = 'foo'

select * from @t_out;
GO

UPDATE TOP (1) dbo.top_with_output_tbl SET no_o_id = 100
OUTPUT deleted.no_o_id, inserted.no_o_id
WHERE top_with_output_tbl.no_w_id = 'foo'
GO

declare @t_out table (no_o_id int);

DELETE TOP (1)
FROM dbo.top_with_output_tbl
OUTPUT deleted.no_o_id INTO @t_out
WHERE top_with_output_tbl.no_w_id = 'foo'

select * from @t_out;
GO

DELETE TOP (1)
FROM dbo.top_with_output_tbl
OUTPUT deleted.no_o_id
WHERE top_with_output_tbl.no_w_id = 'foo'
GO

drop table top_with_output_tbl;
go

-- BABEL-2007
CREATE TABLE babel2007_t1(c1PK INT PRIMARY KEY, c2INT INT, c4COMMENT VARCHAR(100))
CREATE TABLE babel2007_t2(c1PK INT PRIMARY KEY, c2INT INT, c4COMMENT VARCHAR(100))
GO

INSERT INTO babel2007_t1 VALUES( 1, 10, 'insert' )
        , ( 2, 20, 'insert' )
        , ( 3, 30, 'insert' )
        , ( 4, 40, 'insert' )
GO

INSERT INTO babel2007_t2 VALUES( 1, 10, 'insert' )
        , ( 2, 20, 'insert' )
        , ( 3, 30, 'insert' )
        , ( 4, 40, 'insert' )
GO

UPDATE top(2) babel2007_t1 
SET c4COMMENT = 'updated: TOP (2), output to client'
OUTPUT INSERTED.*, DELETED.*
FROM babel2007_t1 INNER JOIN babel2007_t2 ON ( babel2007_t1.c2INT = babel2007_t2.c2INT )
WHERE babel2007_t2.c1PK <= 5
GO

DELETE top(2) babel2007_t1
OUTPUT DELETED.*
FROM babel2007_t1 INNER JOIN babel2007_t2 ON ( babel2007_t1.c2INT = babel2007_t2.c2INT )
WHERE babel2007_t2.c1PK <= 5
GO

DROP TABLE babel2007_t1
DROP TABLE babel2007_t2
GO

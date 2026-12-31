-- WITH clause and INSERT statement
CREATE TABLE h0d3a13_t1 ( a int, b int);
GO

CREATE PROC h0d3a13_p1 AS
WITH cte AS
(
SELECT 1, 2
)
INSERT INTO h0d3a13_t1 SELECT * from cte;
GO

EXEC h0d3a13_p1;
GO

SELECT * from h0d3a13_t1
GO

-- WITH clause and DELETE statement
create table h0d3a13_t5 ( a int, b int);
go
insert into h0d3a13_t5 values (1, 2);
go
select * from h0d3a13_t5;
go
create proc h0d3a13_p3 as
with cte as
(
select 1 as 'a', 10 as 'b'
)
delete from h0d3a13_t5 where h0d3a13_t5.a = (select cte.a from cte);
go

EXEC h0d3a13_p3
GO

SELECT * from h0d3a13_t5;
GO

-- WITH clause and SELECT INTO (implicit temp table creation)
create proc h0d3a13_p4 as
with cte as
(
select 1 as c1, 2 as c2
)
select * INTO #tt from cte
select * from #tt
GO

EXEC h0d3a13_p4
GO

-- WITH clause and SELECT assign
create proc h0d3a13_p5 as
declare @a int;
declare @b int;
with cte as
(
select 1 as c1, 2 as c2
)
select @a = c1 , @b = c2 from cte
select @a
select @b
go

EXEC h0d3a13_p5
GO

DROP TABLE h0d3a13_t1
DROP TABLE h0d3a13_t5
DROP PROCEDURE h0d3a13_p1
DROP PROCEDURE h0d3a13_p3
DROP PROCEDURE h0d3a13_p4
DROP PROCEDURE h0d3a13_p5
GO

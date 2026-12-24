-- BABEL-6812: ABS over a numeric takes the precision and scale of its argument.
-- These objects are created before an upgrade and used after it.
CREATE TABLE abs_typmod_t (a numeric(6,4), b numeric(6,3));
GO

INSERT INTO abs_typmod_t VALUES (4, 16), (10.1234, 10.123), (1.2, 6), (NULL, 101.123);
GO

CREATE VIEW abs_typmod_v1 AS
SELECT b, abs(a) AS abs_a, abs(a) * abs(b) AS abs_mul, abs(a) + abs(b) AS abs_add
FROM abs_typmod_t
GO

CREATE VIEW abs_typmod_v2 AS
SELECT b, case when 1=1 then abs(a) else 0 end AS abs_case
FROM abs_typmod_t
GO

CREATE VIEW abs_typmod_v3 AS
SELECT sum(case when 1=1 then abs(a) else 0 end) AS abs_sum
FROM abs_typmod_t
GO

CREATE PROCEDURE abs_typmod_p1 AS
SELECT case when 1=1 then abs(a) else 0 end AS abs_case FROM abs_typmod_t ORDER BY b
GO

CREATE PROCEDURE abs_typmod_p2 AS
SELECT sum(case when 1=1 then abs(a) else 0 end) AS abs_sum FROM abs_typmod_t
GO

CREATE FUNCTION abs_typmod_f1() RETURNS numeric(38,4) AS
BEGIN
    RETURN (SELECT sum(case when 1=1 then abs(a) else 0 end) FROM abs_typmod_t)
END
GO

-- ABS next to integer, arithmetic, floor, ISNULL and COALESCE results
CREATE TABLE abs_typmod_t2 (id int, a numeric(6,4), i int, bi bigint, d decimal(19,5));
GO

INSERT INTO abs_typmod_t2 VALUES (1, -1.2345, 2000000, -1234567890123, 123.7), (-1, 10.1234, 5, 11, 0.5);
GO

CREATE VIEW abs_typmod_v4 AS
SELECT id,
       case when id > 0 then abs(a) else i end AS c_int,
       case when id > 0 then abs(a) - bi else 0 end AS c_arith,
       case when id > 0 then abs(a) else floor(d) end AS c_floor,
       isnull(i, abs(a)) AS c_isnull,
       coalesce(abs(a), d) AS c_coalesce
FROM abs_typmod_t2
GO

-- A computed column keeps the type it had when it was created
CREATE TABLE abs_typmod_cc (id int, a numeric(6,4), i int, v AS (case when id > 0 then abs(a) else i end));
GO

INSERT INTO abs_typmod_cc (id, a, i) VALUES (1, -1.2345, 2000000), (-1, 10.1234, 5);
GO

-- Views created before the fix keep the column types saved at that time,
-- so recreate them to pick up the ABS typmod resolution.
DROP VIEW abs_typmod_v1
GO

DROP VIEW abs_typmod_v2
GO

DROP VIEW abs_typmod_v3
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

DROP VIEW abs_typmod_v4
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

DROP TABLE abs_typmod_cc
GO

CREATE TABLE abs_typmod_cc (id int, a numeric(6,4), i int, v AS (case when id > 0 then abs(a) else i end));
GO

INSERT INTO abs_typmod_cc (id, a, i) VALUES (1, -1.2345, 2000000), (-1, 10.1234, 5);
GO

SELECT abs_a, abs_mul, abs_add FROM abs_typmod_v1 ORDER BY b
GO

SELECT abs_case FROM abs_typmod_v2 ORDER BY b
GO

SELECT abs_sum FROM abs_typmod_v3
GO

EXEC abs_typmod_p1
GO

EXEC abs_typmod_p2
GO

SELECT dbo.abs_typmod_f1()
GO

SELECT c_int, c_arith, c_floor, c_isnull, c_coalesce FROM abs_typmod_v4 ORDER BY id
GO

SELECT name, precision, scale FROM sys.columns WHERE object_id = object_id('abs_typmod_v4') AND name LIKE 'c[_]%' ORDER BY name
GO

SELECT v FROM abs_typmod_cc ORDER BY id
GO

SELECT name, precision, scale FROM sys.columns WHERE object_id = object_id('abs_typmod_cc') AND name = 'v'
GO

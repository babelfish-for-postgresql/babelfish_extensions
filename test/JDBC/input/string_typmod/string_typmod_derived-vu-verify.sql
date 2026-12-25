USE string_typmod_derived_db
GO

-- declared length of a scalar UDF: T-SQL truncates a longer value to it
SELECT dbo.short_udf(v30) AS s5, dbo.nshort_udf(n15) AS n3 FROM dbo.t
GO

-- user functions named like built-ins return their whole value
SELECT dbo.[left](v10, 2) AS udf_left, [left](v10, 2) AS left_call, dbo.concat(v10, 'x') AS udf_concat, concat(v10, 'x') AS concat_call FROM dbo.t
GO

SELECT * FROM dbo.v
GO

EXEC dbo.p
GO

EXEC sp_executesql N'SELECT dbo.short_udf(@s) AS s5, v10 + @s AS c FROM dbo.t', N'@s VARCHAR(30)', 'xyzxyzxyz'
GO

WITH c AS (SELECT dbo.short_udf(v30) AS s FROM dbo.t) SELECT s FROM c
GO

-- inside another expression the UDF length does not bound the result
SELECT '|' + dbo.short_udf(t.v30) + '|' AS wrapped FROM dbo.t AS t
GO

-- TRIM(chars FROM s): the length comes from s
SELECT '|' + TRIM('0123456789' FROM t.v30) + '|' AS trimmed, TRIM('abc' FROM t.v10) AS trimmed2 FROM dbo.t AS t
GO

-- characters outside the BMP come back whole, never cut or empty
SELECT SUBSTRING(e.n, 4, 1) AS s1, LEFT(e.n, 5) AS l5, '|' + LEFT(e.c, 50) + '|' AS lc, '|' + CONCAT(RTRIM(e.c), N'ab🙂') + '|' AS cc FROM dbo.e AS e
GO

-- built-in functions on columns (dbo.[left] shadows LEFT in this database)
SELECT RIGHT(t.v30, 3) AS r, SUBSTRING(t.v30, 2, 4) AS s, t.v10 + t.v30 AS p, CONCAT(t.v10, NULL, t.v30) AS c, STUFF(t.v10, 2, 2, 'XYZ') AS st, REPLACE(t.v10, 'a', 'bb') AS rp, ISNULL(t.v10, t.v30) AS isn FROM dbo.t AS t
GO

-- explicit MAX
SELECT CAST(t.v10 AS VARCHAR(MAX)) + t.v30 AS cm, CAST(t.n15 AS NVARCHAR(MAX)) AS nm FROM dbo.t AS t
GO

USE master
GO

-- built-in functions and expressions return their whole value
SELECT LEFT('abcdefgh', 3) AS l, RIGHT('abcdefgh', 3) AS r, SUBSTRING('abcdefgh', 2, 4) AS s, 'abc' + 'defg' AS p, CONCAT('ab', 'cd') AS c, NULLIF('abc', 'x') AS n, STUFF('abcdef', 2, 2, 'XYZ') AS st, REPLACE('aaa', 'a', 'bb') AS rp
GO

SELECT CASE WHEN 1 = 1 THEN 'short' ELSE 'much longer' END AS cs, COALESCE(NULL, 'coalesced') AS co, DB_NAME() AS dbn
GO

SELECT 'a' AS u UNION SELECT 'abcdef' ORDER BY 1
GO

SELECT x FROM (SELECT 'abc' + 'defgh' AS x) s
GO

SELECT CAST('x' AS VARCHAR(MAX)) AS cmax, REPLICATE('x', 10) AS rep
GO

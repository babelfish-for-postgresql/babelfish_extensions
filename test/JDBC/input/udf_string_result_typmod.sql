-- A scalar UDF declared RETURNS varchar(n) / nvarchar(n) reports its declared
-- length in the result metadata, as in T-SQL, instead of varchar(max).
CREATE DATABASE udf_string_result_typmod_db
GO

USE udf_string_result_typmod_db
GO

CREATE TABLE dbo.t (id INT, v30 VARCHAR(30), n30 NVARCHAR(30))
GO

INSERT INTO dbo.t VALUES (1, 'abcdefghijklmnopqrstuvwxyz', N'abcdefghijklmnopqrstuvwxyz'), (2, 'abc', N'a🙂')
GO

CREATE FUNCTION dbo.v5 (@p VARCHAR(30)) RETURNS VARCHAR(5) AS BEGIN RETURN @p END
GO

CREATE FUNCTION dbo.n3 (@p NVARCHAR(30)) RETURNS NVARCHAR(3) AS BEGIN RETURN @p END
GO

CREATE FUNCTION dbo.vmax (@p VARCHAR(30)) RETURNS VARCHAR(MAX) AS BEGIN RETURN @p END
GO

CREATE FUNCTION dbo.nmax (@p NVARCHAR(30)) RETURNS NVARCHAR(MAX) AS BEGIN RETURN @p END
GO

CREATE FUNCTION dbo.v8000 () RETURNS VARCHAR(8000) AS BEGIN RETURN REPLICATE('x', 10) END
GO

CREATE FUNCTION dbo.vdef (@p VARCHAR(30), @q INT = 2) RETURNS VARCHAR(4) AS BEGIN RETURN LEFT(@p, @q) END
GO

-- user function named like a built-in: it is a UDF, its declared length applies
CREATE FUNCTION dbo.[left] (@p VARCHAR(30), @n INT) RETURNS VARCHAR(6) AS BEGIN RETURN @p END
GO

CREATE VIEW dbo.vw AS SELECT id, dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm FROM dbo.t
GO

CREATE PROCEDURE dbo.p AS SELECT dbo.v5(v30) AS v5, dbo.n3(n30) AS n3 FROM dbo.t ORDER BY id
GO

-- values are truncated to the declared length by the function itself
SELECT id, dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm, dbo.nmax(n30) AS nm FROM dbo.t ORDER BY id
GO

-- declared lengths in the result metadata
EXEC sp_describe_first_result_set N'SELECT dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm, dbo.nmax(n30) AS nm, dbo.v8000() AS v8000, dbo.vdef(v30, DEFAULT) AS vdef, dbo.[left](v30, 2) AS udf_left, REPLICATE(v30, 2) AS builtin FROM dbo.t'
GO

-- subquery, CTE, view, procedure
SELECT s.v5 FROM (SELECT dbo.v5(v30) AS v5 FROM dbo.t) AS s ORDER BY s.v5
GO

WITH c AS (SELECT dbo.n3(n30) AS n3 FROM dbo.t) SELECT n3 FROM c ORDER BY n3
GO

SELECT * FROM dbo.vw ORDER BY id
GO

EXEC dbo.p
GO

EXEC sp_describe_first_result_set N'SELECT v5, n3, vm FROM dbo.vw'
GO

-- SELECT INTO creates the columns with the declared length
SELECT dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm INTO dbo.t_into FROM dbo.t
GO

SELECT c.name, TYPE_NAME(c.system_type_id) AS type_name, c.max_length FROM sys.columns AS c WHERE c.object_id = OBJECT_ID('dbo.t_into') ORDER BY c.column_id
GO

-- GROUP BY / ORDER BY on the call still match the select list
SELECT dbo.v5(v30) AS v5, COUNT(*) AS cnt FROM dbo.t GROUP BY dbo.v5(v30) ORDER BY dbo.v5(v30)
GO

SELECT DISTINCT dbo.n3(n30) AS n3 FROM dbo.t ORDER BY 1
GO

-- the call has its length wherever it appears: CASE, COALESCE, ISNULL,
-- argument of another function, WHERE
EXEC sp_describe_first_result_set N'SELECT CASE WHEN id = 1 THEN dbo.v5(v30) ELSE dbo.v5(''x'') END AS cs, COALESCE(dbo.v5(v30), dbo.v5(''y'')) AS co, ISNULL(dbo.n3(n30), N''z'') AS isn, dbo.v5(dbo.n3(n30)) AS nested FROM dbo.t'
GO

SELECT id, CASE WHEN id = 1 THEN dbo.v5(v30) ELSE dbo.v5('x') END AS cs, ISNULL(dbo.n3(n30), N'z') AS isn, dbo.v5(dbo.n3(n30)) AS nested FROM dbo.t WHERE dbo.v5(v30) IN ('abcde', 'abc') ORDER BY id
GO

-- ISNULL takes the type of its first argument, so a longer second argument
-- is truncated to the declared length, as in T-SQL
SELECT ISNULL(dbo.v5(NULL), 'abcdefghij') AS isn_trunc, COALESCE(dbo.v5(NULL), 'abcdefghij') AS co_whole, CASE WHEN 1 = 0 THEN dbo.v5('a') ELSE 'abcdefghij' END AS cs_whole
GO

-- string concatenation does not derive a length yet: MAX
EXEC sp_describe_first_result_set N'SELECT dbo.v5(v30) + ''x'' AS c FROM dbo.t'
GO

-- EXEC on the scalar function
EXEC dbo.v5 'abcdefgh'
GO

DECLARE @r VARCHAR(30)
EXEC @r = dbo.v5 'abcdefgh'
SELECT @r AS r
GO

DECLARE @r NVARCHAR(30)
EXEC @r = dbo.n3 @p = N'a🙂'
SELECT @r AS r
GO

-- assignment to a variable and UNION
DECLARE @v VARCHAR(30)
SELECT @v = dbo.v5(v30) FROM dbo.t WHERE id = 1
SELECT @v AS v
GO

SELECT dbo.v5(v30) AS u FROM dbo.t UNION ALL SELECT 'abcdefghij' ORDER BY 1
GO

USE master
GO

DROP DATABASE udf_string_result_typmod_db
GO

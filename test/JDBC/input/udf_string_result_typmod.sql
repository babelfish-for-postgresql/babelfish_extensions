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

-- sp_describe_first_result_set returns type OIDs, which change across major
-- version upgrades; keep only the columns that matter here
CREATE PROCEDURE dbo.describe_result (@q NVARCHAR(MAX)) AS
BEGIN
    CREATE TABLE #d (
    is_hidden bit,
    column_ordinal integer,
    name nvarchar(128),
    is_nullable bit,
    system_type_id integer,
    system_type_name nvarchar(256),
    max_length smallint,
    precision tinyint,
    scale tinyint,
    collation_name nvarchar(128),
    user_type_id integer,
    user_type_database nvarchar(128),
    user_type_schema nvarchar(128),
    user_type_name nvarchar(128),
    assembly_qualified_type_name nvarchar(256),
    xml_collection_id integer,
    xml_collection_database nvarchar(128),
    xml_collection_schema nvarchar(128),
    xml_collection_name nvarchar(128),
    is_xml_document bit,
    is_case_sensitive bit,
    is_fixed_length_clr_type bit,
    source_server nvarchar(128),
    source_database nvarchar(128),
    source_schema nvarchar(128),
    source_table nvarchar(128),
    source_column nvarchar(128),
    is_identity_column bit,
    is_part_of_unique_key bit,
    is_updateable bit,
    is_computed_column bit,
    is_sparse_column_set bit,
    ordinal_in_order_by_list smallint,
    order_by_list_length smallint,
    order_by_is_descending smallint,
    tds_type_id integer,
    tds_length integer,
    tds_collation_id integer,
    ss_data_type tinyint)
    INSERT INTO #d EXEC sp_describe_first_result_set @q
    SELECT column_ordinal, name, system_type_name, max_length FROM #d ORDER BY column_ordinal
END
GO

CREATE PROCEDURE dbo.p AS SELECT dbo.v5(v30) AS v5, dbo.n3(n30) AS n3 FROM dbo.t ORDER BY id
GO

-- values are truncated to the declared length by the function itself
SELECT id, dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm, dbo.nmax(n30) AS nm FROM dbo.t ORDER BY id
GO

-- declared lengths in the result metadata
EXEC dbo.describe_result N'SELECT dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm, dbo.nmax(n30) AS nm, dbo.v8000() AS v8000, dbo.vdef(v30, DEFAULT) AS vdef, dbo.[left](v30, 2) AS udf_left, REPLICATE(v30, 2) AS builtin FROM dbo.t'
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

EXEC dbo.describe_result N'SELECT v5, n3, vm FROM dbo.vw'
GO

-- SELECT INTO creates the columns with the declared length
SELECT dbo.v5(v30) AS v5, dbo.n3(n30) AS n3, dbo.vmax(v30) AS vm INTO dbo.t_into FROM dbo.t
GO

EXEC dbo.describe_result N'SELECT * FROM dbo.t_into'
GO

-- GROUP BY / ORDER BY on the call still match the select list
SELECT dbo.v5(v30) AS v5, COUNT(*) AS cnt FROM dbo.t GROUP BY dbo.v5(v30) ORDER BY dbo.v5(v30)
GO

SELECT DISTINCT dbo.n3(n30) AS n3 FROM dbo.t ORDER BY 1
GO

-- the call has its length wherever it appears: CASE, COALESCE, ISNULL,
-- argument of another function, WHERE
EXEC dbo.describe_result N'SELECT CASE WHEN id = 1 THEN dbo.v5(v30) ELSE dbo.v5(''x'') END AS cs, COALESCE(dbo.v5(v30), dbo.v5(''y'')) AS co, ISNULL(dbo.n3(n30), N''z'') AS isn, dbo.v5(dbo.n3(n30)) AS nested FROM dbo.t'
GO

SELECT id, CASE WHEN id = 1 THEN dbo.v5(v30) ELSE dbo.v5('x') END AS cs, ISNULL(dbo.n3(n30), N'z') AS isn, dbo.v5(dbo.n3(n30)) AS nested FROM dbo.t WHERE dbo.v5(v30) IN ('abcde', 'abc') ORDER BY id
GO

-- ISNULL takes the type of its first argument, so a longer second argument
-- is truncated to the declared length, as in T-SQL
SELECT ISNULL(dbo.v5(NULL), 'abcdefghij') AS isn_trunc, COALESCE(dbo.v5(NULL), 'abcdefghij') AS co_whole, CASE WHEN 1 = 0 THEN dbo.v5('a') ELSE 'abcdefghij' END AS cs_whole
GO

-- string concatenation does not derive a length yet: MAX
EXEC dbo.describe_result N'SELECT dbo.v5(v30) + ''x'' AS c FROM dbo.t'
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

-- a declared length above the T-SQL limit (still accepted in CREATE FUNCTION,
-- or kept from an older version) is reported as varchar(max) / nvarchar(max):
-- it cannot be sent as a fixed-length type
CREATE FUNCTION dbo.n4001() RETURNS NVARCHAR(4001) AS BEGIN RETURN N'abc' END
GO

CREATE FUNCTION dbo.v8001() RETURNS VARCHAR(8001) AS BEGIN RETURN 'abc' END
GO

SELECT dbo.n4001() AS n4001, dbo.v8001() AS v8001
GO

EXEC dbo.describe_result N'SELECT dbo.n4001() AS n4001, dbo.v8001() AS v8001'
GO

DECLARE @r NVARCHAR(30)
EXEC @r = dbo.n4001
SELECT @r AS r
GO

-- omitted defaulted arguments: the result keeps its own length, not the
-- length of the last parameter
CREATE FUNCTION dbo.ndef (@a NVARCHAR(30), @b NVARCHAR(1) = N'x') RETURNS NVARCHAR(30) AS BEGIN RETURN @a + @b END
GO

SELECT dbo.ndef(N'hello') AS omitted, dbo.ndef(N'hello', DEFAULT) AS dflt, dbo.ndef(N'hello', N'y') AS given
GO

EXEC dbo.describe_result N'SELECT dbo.ndef(N''hello'') AS omitted, dbo.ndef(N''hello'', DEFAULT) AS dflt'
GO

DECLARE @r NVARCHAR(30)
EXEC @r = dbo.ndef @a = N'hello'
SELECT @r AS r
GO

-- with DISTINCT, an ORDER BY item must match the call in the select list
SELECT DISTINCT dbo.v5(v30) AS u FROM dbo.t ORDER BY dbo.v5(v30)
GO

-- inside a recursive CTE the call keeps no length, so that the recursive term
-- may use string built-ins that return none
WITH r (n, s) AS (SELECT 1, dbo.v5('ab') UNION ALL SELECT n + 1, UPPER(s) FROM r WHERE n < 3)
SELECT n, s FROM r ORDER BY n
GO

-- (LEFT is shadowed by dbo.[left] in this database)
WITH r (n, s) AS (SELECT 1, dbo.v5('ABC') UNION ALL SELECT n + 1, LOWER(s) FROM r WHERE n < 3)
SELECT n, s FROM r ORDER BY n
GO

WITH r (n, s) AS (SELECT 1, dbo.v5('abc') UNION ALL SELECT n + 1, SUBSTRING(s, 2, 5) FROM r WHERE n < 3)
SELECT n, s FROM r ORDER BY n
GO

-- a call outside the recursive CTE keeps its length
WITH r (n, s) AS (SELECT 1, dbo.v5('ab') UNION ALL SELECT n + 1, UPPER(s) FROM r WHERE n < 3)
SELECT s, dbo.v5(s) AS u INTO dbo.cte_result FROM r
GO

EXEC dbo.describe_result N'SELECT * FROM dbo.cte_result'
GO

-- a cast of the call gives the length of the cast
EXEC dbo.describe_result N'SELECT CAST(dbo.v5(v30) AS VARCHAR(MAX)) AS cmax, CAST(dbo.v5(v30) AS VARCHAR(20)) AS c20, CONVERT(VARCHAR(MAX), dbo.v5(v30)) AS vmax, CAST(dbo.n3(n30) AS NVARCHAR(MAX)) AS nmax FROM dbo.t'
GO

SELECT CAST(dbo.v5(v30) AS VARCHAR(MAX)) AS cmax FROM dbo.t ORDER BY id
GO

-- views: strong binding (the default) keeps the declared length
CREATE FUNCTION dbo.fview (@p VARCHAR(30)) RETURNS VARCHAR(5) AS BEGIN RETURN @p END
GO

CREATE FUNCTION dbo.fconv (@p VARCHAR(30)) RETURNS VARCHAR(5) AS BEGIN RETURN @p END
GO

CREATE VIEW dbo.vbase AS SELECT id, v30 FROM dbo.t
GO

CREATE VIEW dbo.vstrong AS SELECT id, dbo.fconv(v30) AS s FROM dbo.vbase
GO

EXEC sp_babelfish_configure 'babelfishpg_tsql.weak_view_binding', 'on'
GO

-- a weak view reports varchar(max), so that it still works after ALTER FUNCTION
CREATE VIEW dbo.vweak AS SELECT id, dbo.fview(v30) AS w FROM dbo.t
GO

-- only the view definition is affected
SELECT dbo.fview(v30) AS u INTO dbo.into_result FROM dbo.t
GO

EXEC dbo.describe_result N'SELECT s FROM dbo.vstrong'
GO

EXEC dbo.describe_result N'SELECT w FROM dbo.vweak'
GO

EXEC dbo.describe_result N'SELECT u FROM dbo.into_result'
GO

SELECT w FROM dbo.vweak ORDER BY id
GO

-- change only the body
ALTER FUNCTION dbo.fview (@p VARCHAR(30)) RETURNS VARCHAR(5) AS BEGIN RETURN UPPER(@p) END
GO

SELECT w FROM dbo.vweak ORDER BY id
GO

-- longer result
ALTER FUNCTION dbo.fview (@p VARCHAR(30)) RETURNS VARCHAR(20) AS BEGIN RETURN @p END
GO

SELECT w FROM dbo.vweak ORDER BY id
GO

-- ALTER VIEW converts the dependent strong view to weak: it keeps its length
ALTER VIEW dbo.vbase AS SELECT id, v30, n30 FROM dbo.t
GO

SELECT s FROM dbo.vstrong ORDER BY id
GO

EXEC dbo.describe_result N'SELECT s FROM dbo.vstrong'
GO

-- known limitation: the converted view cannot follow a change of the declared
-- length, because the repair cannot change the typmod of a view column
ALTER FUNCTION dbo.fconv (@p VARCHAR(30)) RETURNS VARCHAR(20) AS BEGIN RETURN @p END
GO

SELECT s FROM dbo.vstrong ORDER BY id
GO

-- altering the view again gives it the new definition
ALTER VIEW dbo.vstrong AS SELECT id, dbo.fconv(v30) AS s FROM dbo.vbase
GO

SELECT s FROM dbo.vstrong ORDER BY id
GO

EXEC sp_babelfish_configure 'babelfishpg_tsql.weak_view_binding', 'off'
GO

USE master
GO

DROP DATABASE udf_string_result_typmod_db
GO

-- FOR JSON writes binary, varbinary, image and rowversion values as base64
-- strings (BABEL-3928)
CREATE TYPE forjson_binary_alias FROM varbinary(10)
GO

CREATE TABLE forjson_binary_t (id int, b binary(4), vb varbinary(10), vbm varbinary(max), img image, ab forjson_binary_alias)
GO

INSERT forjson_binary_t VALUES (1, 0x01020304, 0x0a0b0c0d0e, 0x00, 0xff, 0x0102)
INSERT forjson_binary_t VALUES (2, 0x41, 0x, 0x, 0x, 0x)
INSERT forjson_binary_t VALUES (3, NULL, NULL, NULL, NULL, NULL)
GO

-- FOR JSON PATH, NULLs left out
SELECT id, b, vb, vbm, img, ab FROM forjson_binary_t ORDER BY id FOR JSON PATH
GO

-- FOR JSON PATH, NULLs kept
SELECT id, b, vb, vbm, img, ab FROM forjson_binary_t ORDER BY id FOR JSON PATH, INCLUDE_NULL_VALUES
GO

-- FOR JSON AUTO, NULLs left out and kept
SELECT id, b, vb FROM forjson_binary_t ORDER BY id FOR JSON AUTO
GO

SELECT id, img, ab FROM forjson_binary_t ORDER BY id FOR JSON AUTO, INCLUDE_NULL_VALUES
GO

-- FOR JSON AUTO with a join nests the second table
SELECT a.id, a.vb, c.b FROM forjson_binary_t a JOIN forjson_binary_t c ON a.id = c.id WHERE a.id = 1 FOR JSON AUTO
GO

-- Nested keys, ROOT and WITHOUT_ARRAY_WRAPPER
SELECT b AS [x.b], vb AS [x.y.vb] FROM forjson_binary_t WHERE id = 1 FOR JSON PATH, ROOT('r')
GO

SELECT vb FROM forjson_binary_t WHERE id = 1 FOR JSON PATH, WITHOUT_ARRAY_WRAPPER
GO

-- Expressions: casts, conversions from strings, function results and variables
SELECT CAST(0x4142 AS binary(3)) AS fixed, CONVERT(varbinary(max), 'hello') AS conv, CAST(N'hi' AS varbinary(10)) AS nconv FOR JSON PATH
GO

SELECT HASHBYTES('SHA2_256', 'abc') AS h, CAST(0x0102 AS pg_catalog.bytea) AS pg_bytea FOR JSON PATH
GO

DECLARE @v varbinary(12) = 0xdeadbeef
SELECT @v AS v, CAST(NULL AS varbinary(5)) AS n FOR JSON PATH, INCLUDE_NULL_VALUES
GO

-- Longer than 57 bytes, where base64 encoders that wrap lines would add a newline
SELECT CONVERT(varbinary(max), REPLICATE(CAST('xy' AS varchar(max)), 50)) AS long_value FOR JSON PATH
GO

-- The base64 text reads back with JSON_VALUE
SELECT JSON_VALUE((SELECT vb FROM forjson_binary_t WHERE id = 1 FOR JSON PATH, WITHOUT_ARRAY_WRAPPER), '$.vb') AS vb
GO

-- An alias type named json over varbinary is still written as base64
CREATE SCHEMA forjson_binary_s
GO

CREATE TYPE forjson_binary_s.json FROM varbinary(10)
GO

CREATE TABLE forjson_binary_s.t (id int, b forjson_binary_s.json)
GO

INSERT forjson_binary_s.t VALUES (1, 0x0c30c30c30c3), (2, NULL)
GO

SELECT id, b FROM forjson_binary_s.t ORDER BY id FOR JSON PATH, INCLUDE_NULL_VALUES
GO

SELECT id, b FROM forjson_binary_s.t ORDER BY id FOR JSON AUTO
GO

DROP TABLE forjson_binary_s.t
GO

DROP TYPE forjson_binary_s.json
GO

DROP SCHEMA forjson_binary_s
GO

-- Rowversion: the value changes from run to run, so check the base64 length
EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore'
GO

CREATE TABLE forjson_binary_rv (id int, rv rowversion)
GO

INSERT forjson_binary_rv (id) VALUES (1)
GO

SELECT LEN(JSON_VALUE((SELECT rv FROM forjson_binary_rv FOR JSON PATH, WITHOUT_ARRAY_WRAPPER), '$.rv')) AS rv_len
GO

DROP TABLE forjson_binary_rv
GO

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'strict'
GO

DROP TABLE forjson_binary_t
GO

DROP TYPE forjson_binary_alias
GO

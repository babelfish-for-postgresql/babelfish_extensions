-- ISNULL: result takes the length of the first argument, the other argument is truncated or padded
DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL, @n4 NCHAR(4) = NULL, @nv3 NVARCHAR(3) = NULL,
        @vmax VARCHAR(MAX) = NULL, @v10 VARCHAR(10) = NULL, @c3 CHAR(3) = 'ab', @v20 VARCHAR(20) = 'abcdefghijklmnop',
        @v2 VARCHAR(2) = NULL, @b2 VARBINARY(2) = NULL, @bin4 BINARY(4) = NULL
SELECT
  ISNULL(@c5, '') AS c1,
  ISNULL(@c5, 'abcdefgh') AS c2,
  ISNULL(@v3, 'Hello') AS c3,
  ISNULL(@n4, N'ΘЖऌฒxyz') AS c4,
  ISNULL(@nv3, N'abcdef') AS c5,
  ISNULL(@vmax, REPLICATE('x', 20)) AS c6,
  ISNULL(@v10, @v20) AS c7,
  ISNULL(@c3, 'xyz') AS c8,
  ISNULL(@v10, N'abcdefghijklmno') AS c9,
  ISNULL(@b2, 0x01020304) AS c10,
  ISNULL(@bin4, 0x01) AS c11,
  ISNULL(ISNULL(@v3, @c5), 'abcdefgh') AS c12,
  ISNULL(CAST(NULL AS VARCHAR(5)), 'abcdefgh') AS c13,
  ISNULL(NULL, @v3) AS c14
INTO babel7411_t1;
GO

-- ISNULL: numeric, integer and date/time types
DECLARE @d52 DECIMAL(5,2) = NULL, @d104 DECIMAL(10,4) = NULL, @i INT = NULL, @ti TINYINT = NULL,
        @m MONEY = NULL, @f FLOAT = NULL, @dt2 DATETIME2(2) = NULL, @t1 TIME(1) = NULL, @dt DATETIME = NULL, @dto DATETIMEOFFSET(0) = NULL
SELECT
  ISNULL(@d52, 123.456) AS c1,
  ISNULL(@d52, 5) AS c2,
  ISNULL(@d104, 1.5) AS c3,
  ISNULL(@i, 5.7) AS c4,
  ISNULL(@ti, 200) AS c5,
  ISNULL(@m, 1.23456) AS c6,
  ISNULL(@f, 1.5) AS c7,
  ISNULL(@dt2, CAST('2020-01-01 10:11:12.3456' AS DATETIME2(7))) AS c8,
  ISNULL(@t1, CAST('10:11:12.3456' AS TIME(7))) AS c9,
  ISNULL(@dt, '2020-01-01 10:11:12') AS c10,
  ISNULL(@dto, CAST('2020-01-01 10:11:12.789 +05:30' AS DATETIMEOFFSET(3))) AS c11,
  ISNULL(NULL, CAST(1.5 AS DECIMAL(10,4))) AS c12,
  ISNULL(CAST(NULL AS DECIMAL(5,2)), 1.239) AS c13
INTO babel7411_t2;
GO

-- ISNULL with typed NULL of MAX length
SELECT
  ISNULL(CAST(NULL AS VARCHAR(MAX)), 'abc') AS c1,
  ISNULL(CAST(NULL AS NVARCHAR(MAX)), N'abc') AS c2,
  ISNULL(CAST(NULL AS VARBINARY(MAX)), 0x01) AS c3
INTO babel7411_t3;
GO

-- table columns, user defined types, views, procedures, functions
CREATE TYPE babel7411_udt FROM CHAR(5);
GO

CREATE TABLE babel7411_src (id INT, c3 CHAR(3), v4 VARCHAR(4), n6 NCHAR(6), v10 VARCHAR(10), u babel7411_udt);
GO

INSERT INTO babel7411_src (id, c3, v4, n6, v10, u) VALUES
  (1, NULL, NULL, NULL, 'abcdefghij', NULL),
  (2, 'ab', 'wxyz', N'ΘЖऌ', NULL, 'ab');
GO

SELECT ISNULL(c3, v10) AS c1, ISNULL(u, 'xyz') AS c2, ISNULL(NULL, n6) AS c3
INTO babel7411_t6 FROM babel7411_src;
GO

CREATE VIEW babel7411_v1 AS
SELECT id, ISNULL(c3, v10) AS c1, ISNULL(v4, 'abcdefgh') AS c2, ISNULL(NULL, n6) AS c3, ISNULL(u, 'xyz') AS c4
FROM babel7411_src;
GO

SELECT * INTO babel7411_t7 FROM babel7411_v1;
GO

CREATE PROCEDURE babel7411_p1 @v VARCHAR(3), @n NCHAR(4)
AS
SELECT '[' + ISNULL(@v, 'Hello') + ']', '[' + ISNULL(@n, N'abcdefgh') + ']';
GO

CREATE FUNCTION babel7411_f1 (@v VARCHAR(3)) RETURNS VARCHAR(20)
AS
BEGIN
    RETURN '[' + ISNULL(@v, 'Hello') + ']'
END
GO

CREATE FUNCTION babel7411_f2 () RETURNS TABLE
AS
RETURN (SELECT ISNULL(c3, v10) AS c1, ISNULL(v4, v10) AS c2 FROM babel7411_src);
GO

-- additional objects
-- bare NULL in either position, nested calls and several calls in one select list
SELECT
  ISNULL(NULL, c3) AS c1,
  ISNULL(c3, NULL) AS c2,
  ISNULL(NULL, ISNULL(NULL, v4)) AS c3,
  ISNULL(ISNULL(v4, NULL), 'abcdefgh') AS c4,
  ISNULL(v4, 'abcdefgh') AS c5,
  ISNULL(NULL, n6) AS c6,
  ISNULL(v10, NULL) AS c7
INTO babel7411_t8 FROM babel7411_src;
GO

-- MAX against fixed length arguments
DECLARE @vmax VARCHAR(MAX) = NULL, @v5 VARCHAR(5) = NULL, @nvmax NVARCHAR(MAX) = NULL, @nv5 NVARCHAR(5) = NULL
SELECT
  ISNULL(@v5, @vmax) AS c1,
  ISNULL(@vmax, @v5) AS c2,
  ISNULL(@nv5, @nvmax) AS c3,
  ISNULL(@nvmax, @nv5) AS c4
INTO babel7411_t9;
GO

-- BINARY / VARBINARY
DECLARE @b4 BINARY(4) = NULL, @vb4 VARBINARY(4) = NULL, @vb2 VARBINARY(2) = NULL, @bmax VARBINARY(MAX) = NULL
SELECT
  ISNULL(@b4, 0x0102030405) AS c1,
  ISNULL(@vb4, 0x0102030405) AS c2,
  ISNULL(@vb2, @vb4) AS c3,
  ISNULL(@bmax, 0x0102030405) AS c4
INTO babel7411_t10;
GO

-- date and time types
DECLARE @dt2a DATETIME2(2) = NULL, @dt2b DATETIME2(5) = '2020-01-01 10:11:12.34567', @t1 TIME(1) = NULL, @t5 TIME(5) = '10:11:12.34567',
        @dto0 DATETIMEOFFSET(0) = NULL, @dto3 DATETIMEOFFSET(3) = '2020-01-01 10:11:12.789 +05:30'
SELECT
  ISNULL(@dt2a, @dt2b) AS c1,
  ISNULL(@t1, @t5) AS c2,
  ISNULL(@dto0, @dto3) AS c3
INTO babel7411_t11;
GO

-- views, procedures and a temp table over a mixed set of types
CREATE VIEW babel7411_v2 AS
SELECT
  ISNULL(CAST(NULL AS NCHAR(15)), N'abc') AS c1,
  ISNULL(NULL, CAST('abc' AS CHAR(10))) AS c2,
  ISNULL(v4, ISNULL(c3, 'abcdefgh')) AS c3,
  ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c4
FROM babel7411_src;
GO

CREATE PROCEDURE babel7411_p2
AS
SELECT ISNULL(NULL, CAST(N'abc' AS NCHAR(15))) AS c1, ISNULL(NULL, CAST('abc' AS VARCHAR(10))) AS c2,
       ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c3
FROM babel7411_src WHERE id = 2;
GO

-- arguments of different lengths
CREATE TABLE babel7411_len (n3 NCHAR(3), n5 NCHAR(5), n10 NCHAR(10), c3 CHAR(3), c5 CHAR(5), c10 CHAR(10),
                             v3 VARCHAR(3), v5 VARCHAR(5), v10 VARCHAR(10), nv5 NVARCHAR(5), nv10 NVARCHAR(10),
                             b3 BINARY(3), b5 BINARY(5), b10 BINARY(10), vb5 VARBINARY(5), vb10 VARBINARY(10), vmax VARCHAR(MAX));
GO

INSERT INTO babel7411_len VALUES (NULL, N'abc', N'abcdefghij', NULL, 'abc', 'abcdefghij', NULL, 'abc', 'abcdefghij', N'abc', N'abcdefghij',
                                   NULL, 0x0102030405, 0x01020304050607080910, 0x0102030405, 0x01020304050607080910, REPLICATE('x', 20));
GO

CREATE VIEW babel7411_v3 AS
SELECT ISNULL(n3, n10) AS c1, ISNULL(c3, c10) AS c2, ISNULL(v3, v10) AS c3, ISNULL(b3, b10) AS c4, ISNULL(n3, nv10) AS c5
FROM babel7411_len;
GO

SELECT * INTO babel7411_t13 FROM babel7411_v3;
GO

-- string literal arguments take their own length
DECLARE @v3 VARCHAR(3) = NULL
SELECT ISNULL(NULL, 'abc') AS c1, ISNULL('abc', CAST(NULL AS VARCHAR(MAX))) AS c2, ISNULL(@v3, 'Hello') AS c3,
       ISNULL(NULL, N'abc') AS c4
INTO babel7411_t14;
GO

-- ISNULL: result takes the length of the first argument
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t1') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + c4 + ']', '[' + c5 + ']', '[' + c6 + ']',
       '[' + c7 + ']', '[' + c8 + ']', '[' + c9 + ']', c10, c11, '[' + c12 + ']', '[' + c13 + ']',
       '[' + ISNULL(c14, 'NULL') + ']'
FROM babel7411_t1;
GO

-- ISNULL: same expressions returned directly to the client
DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL, @n4 NCHAR(4) = NULL, @b2 VARBINARY(2) = NULL
SELECT '[' + ISNULL(@c5, '') + ']', '[' + ISNULL(@v3, 'Hello') + ']', '[' + ISNULL(@n4, N'ΘЖऌฒxyz') + ']', ISNULL(@b2, 0x01020304);
SELECT ISNULL(@c5, ''), ISNULL(@v3, 'Hello'), ISNULL(@n4, N'ΘЖऌฒxyz');
GO

-- ISNULL: numeric, integer and date/time types
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t2') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t2;
GO

DECLARE @d52 DECIMAL(5,2) = NULL
SELECT ISNULL(@d52, 1234.5);
GO

DECLARE @ti TINYINT = NULL
SELECT ISNULL(@ti, 300);
GO

-- ISNULL with typed NULL of MAX length
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t3') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t3;
GO

-- table columns, user defined types, views, procedures, functions
SELECT id, '[' + ISNULL(c3, v10) + ']', '[' + ISNULL(v4, v10) + ']', '[' + ISNULL(n6, v10) + ']', '[' + ISNULL(u, 'xyz') + ']'
FROM babel7411_src ORDER BY id;
GO

SELECT id FROM babel7411_src WHERE ISNULL(c3, 'abcdef') = 'abc' ORDER BY id;
GO

SELECT id FROM babel7411_src WHERE ISNULL(v4, v10) = 'abcd' ORDER BY id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t6') ORDER BY c.column_id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_v1') ORDER BY c.column_id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t7') ORDER BY c.column_id;
GO

SELECT id, '[' + c1 + ']', '[' + c2 + ']', '[' + ISNULL(c3, 'NULL') + ']', '[' + c4 + ']'
FROM babel7411_v1 ORDER BY id;
GO

EXEC babel7411_p1 NULL, NULL;
GO

EXEC babel7411_p1 'ab', N'xy';
GO

SELECT dbo.babel7411_f1(NULL), dbo.babel7411_f1('ab');
GO

SELECT '[' + c1 + ']', '[' + c2 + ']' FROM babel7411_f2() ORDER BY c1;
GO

DECLARE @v3 VARCHAR(3) = NULL, @r VARCHAR(20)
SET @r = ISNULL(@v3, 'Hello')
SELECT '[' + @r + ']';
GO

SELECT ISNULL(c3, 'abcdef') FROM babel7411_src
UNION ALL
SELECT CAST('xyz' AS CHAR(3))
ORDER BY 1;
GO

-- bare NULL in either position, nested calls and several calls in one select list
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t8') ORDER BY c.column_id;
GO

SELECT id, '[' + ISNULL(c1,'NULL') + ']', '[' + ISNULL(c2,'NULL') + ']', '[' + ISNULL(c3,'NULL') + ']', '[' + c4 + ']', '[' + c5 + ']',
       '[' + ISNULL(c6,'NULL') + ']', '[' + ISNULL(c7,'NULL') + ']'
FROM (SELECT ROW_NUMBER() OVER (ORDER BY c4) AS id, * FROM babel7411_t8) x ORDER BY id;
GO

SELECT ISNULL(NULL, c3), ISNULL(v4, NULL), ISNULL(NULL, n6) FROM babel7411_src ORDER BY id;
GO

SELECT ISNULL(NULL, c3) + ISNULL(v4, NULL) + ISNULL(NULL, n6) FROM babel7411_src ORDER BY id;
GO

-- MAX against fixed length arguments
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t9') ORDER BY c.column_id;
GO


-- BINARY / VARBINARY
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t10') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t10;
GO

-- date and time types
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t11') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t11;
GO

-- views, procedures, aggregates, subqueries, CTEs and expressions around ISNULL
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_v2') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', c4 FROM babel7411_v2 ORDER BY c3;
GO

EXEC babel7411_p2;
GO

SELECT MAX(ISNULL(v4, 'abcdefgh')), MIN(ISNULL(c3, 'abcdef')) FROM babel7411_src;
GO

SELECT id FROM babel7411_src WHERE ISNULL(n6, 'abcdef') = 'abcdef' ORDER BY id;
GO

SELECT x.c1, LEN(x.c1), DATALENGTH(x.c1) FROM (SELECT ISNULL(v4, 'abcdefgh') AS c1 FROM babel7411_src) x ORDER BY x.c1;
GO

WITH cte AS (SELECT ISNULL(c3, 'abcdef') AS c1 FROM babel7411_src)
SELECT '[' + c1 + ']', LEN(c1), DATALENGTH(c1) FROM cte ORDER BY c1;
GO

SELECT CASE WHEN ISNULL(v4, 'abcdefgh') = 'abcd' THEN 'match' ELSE 'no match' END,
       UPPER(ISNULL(v4, 'abcdefgh')), LEN(ISNULL(c3, 'abcdef')), DATALENGTH(ISNULL(c3, 'abcdef'))
FROM babel7411_src ORDER BY id;
GO

SELECT id, ISNULL(v4, 'abcdefgh') AS c FROM babel7411_src ORDER BY ISNULL(v4, 'abcdefgh');
GO

SELECT ISNULL(v4, 'abcdefgh') AS c, COUNT(*) FROM babel7411_src GROUP BY ISNULL(v4, 'abcdefgh') ORDER BY 1;
GO

-- INSERT ... SELECT, temp tables and dynamic SQL
CREATE TABLE #babel7411_tmp (c1 VARCHAR(20), c2 CHAR(10));
GO

INSERT INTO #babel7411_tmp SELECT ISNULL(v4, 'abcdefgh'), ISNULL(c3, 'abcdef') FROM babel7411_src;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']' FROM #babel7411_tmp ORDER BY c1;
GO

DROP TABLE #babel7411_tmp;
GO

SELECT ISNULL(c3, v10) AS c1 INTO #babel7411_tmp2 FROM babel7411_src;
GO

DROP TABLE #babel7411_tmp2;
GO

EXEC sp_executesql N'SELECT ''['' + ISNULL(@p, ''abcdefgh'') + '']''', N'@p VARCHAR(3)', @p = 'xy';
GO

EXEC('SELECT ISNULL(CAST(NULL AS CHAR(4)), ''abcdefgh'')');
GO

-- ISNULL with a long literal
SELECT ISNULL(NULL, 'abcdefgh'), ISNULL(NULL, N'abcdefgh');
GO

-- all arguments NULL
SELECT ISNULL(NULL, NULL);
GO

-- arguments of different lengths, returned directly
SELECT ISNULL(n3, n10) FROM babel7411_len;
GO

SELECT ISNULL(c3, c10) FROM babel7411_len;
GO

SELECT ISNULL(v3, v10) FROM babel7411_len;
GO

SELECT ISNULL(b3, b10) FROM babel7411_len;
GO

SELECT ISNULL(n3, nv10) FROM babel7411_len;
GO

SELECT ISNULL(n3, n10) FROM babel7411_len UNION ALL SELECT ISNULL(n10, n5) FROM babel7411_len ORDER BY 1;
GO

SELECT * FROM babel7411_v3;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_v3') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t13;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t13') ORDER BY c.column_id;
GO

-- string literal arguments take their own length
SELECT * FROM babel7411_t14;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t14') ORDER BY c.column_id;
GO

DECLARE @v3 VARCHAR(3) = NULL
SELECT ISNULL(NULL, 'abc'), ISNULL(@v3, 'Hello');
GO

-- ISNULL with a DECIMAL first argument and integer second argument
CREATE TABLE babel7411_int_src (d DECIMAL(5,2), i INT, b BIGINT, s SMALLINT, t TINYINT);
GO
INSERT INTO babel7411_int_src VALUES (NULL, 1000000, 9000000000000000000, 30000, 200);
GO

-- ISNULL keeps the type of its first argument, so the value does not fit
SELECT ISNULL(d, i) FROM babel7411_int_src;
GO

DROP TABLE babel7411_int_src;
GO

-- ISNULL keeps the type and length of its first argument for the same kinds of arguments:
-- VARBINARY, a constant first argument, integer and DECIMAL
DECLARE @c15 CHAR(15) = NULL, @n10 NCHAR(10) = NULL, @vb20 VARBINARY(20) = 0x41,
        @v VARCHAR(10) = NULL, @i INT = NULL, @d DECIMAL(5,2) = 1.25, @s SMALLINT = 7
SELECT ISNULL(@c15, @vb20) AS i1, ISNULL(@n10, @vb20) AS i2, ISNULL('a', @v) AS i3,
       ISNULL(CAST('x' AS CHAR(20)), @vb20) AS i4, ISNULL(NULL, 'abc') AS i5,
       ISNULL(@i, @d) AS i6, ISNULL(@d, @s) AS i7
INTO babel7411_isnull_kinds;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_isnull_kinds') ORDER BY c.column_id;
GO

SELECT '[' + i1 + ']', '[' + i2 + ']', '[' + i3 + ']', '[' + i4 + ']', '[' + i5 + ']', i6, i7
FROM babel7411_isnull_kinds;
GO

DROP TABLE babel7411_isnull_kinds;
GO

-- an empty string literal has length 1, and ISNULL keeps a DECIMAL first argument
DECLARE @v10 VARCHAR(10) = NULL, @d52 DECIMAL(5,2) = 1.25, @real REAL = 2.5
SELECT ISNULL('', NULL) AS e1, ISNULL('', @v10) AS e2, ISNULL(@d52, @real) AS e3
INTO babel7411_review;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_review') ORDER BY c.column_id;
GO

SELECT '[' + e1 + ']', '[' + e2 + ']', e3 FROM babel7411_review;
GO

DROP TABLE babel7411_review;
GO

-- ISNULL views over CHAR and NCHAR columns with a literal or shorter second argument:
-- read directly, the columns keep the length of the first argument and the second
-- argument is padded or cut to it
CREATE TABLE babel7411_cv_t (id INT, c5 CHAR(5), n5 NCHAR(5), v5 VARCHAR(5), v8 VARCHAR(8));
GO

INSERT INTO babel7411_cv_t VALUES (1, 'abcde', N'abcde', 'abcde', 'abcdefgh'), (2, NULL, NULL, 'xy', 'abcdefgh');
GO

CREATE VIEW babel7411_cv_v AS
SELECT id, ISNULL(c5, '') AS i1, ISNULL(n5, N'') AS i2, ISNULL(c5, v5) AS i3, ISNULL(n5, 'x') AS i4,
       ISNULL(c5, v8) AS i5
FROM babel7411_cv_t;
GO

SELECT i1, i2, i3, i4, i5 FROM babel7411_cv_v ORDER BY id;
GO

SELECT id, '[' + i1 + ']', '[' + i2 + ']', '[' + i3 + ']', '[' + i4 + ']', '[' + i5 + ']' FROM babel7411_cv_v ORDER BY id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_cv_v') AND c.name <> 'id' ORDER BY c.column_id;
GO

DROP VIEW babel7411_cv_v;
GO

DROP TABLE babel7411_cv_t;
GO

-- ISNULL with DATETIME2 arguments with and without the default precision
CREATE TABLE babel7411_dt_src (dt7 DATETIME2(7), dt2 DATETIME2(2), tm7 TIME(7), tm2 TIME(2));
GO
INSERT INTO babel7411_dt_src VALUES (NULL, '2020-01-01 10:11:12.34', NULL, '10:11:12.34');
GO

SELECT ISNULL(dt7, dt2) AS c1, ISNULL(dt2, dt7) AS c2, ISNULL(tm7, tm2) AS c3
FROM babel7411_dt_src;
GO

DROP TABLE babel7411_dt_src;
GO

-- a literal second argument longer than the largest length of the type gives MAX
DECLARE @s NVARCHAR(MAX) =
    N'SELECT ISNULL(NULL, ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8001) + N''') AS c1, '
  + N'ISNULL(NULL, ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8000) + N''') AS c2, '
  + N'ISNULL(NULL, N''' + REPLICATE(CAST(N'b' AS NVARCHAR(MAX)), 4001) + N''') AS c3, '
  + N'ISNULL(NULL, N''' + REPLICATE(CAST(N'b' AS NVARCHAR(MAX)), 4000) + N''') AS c4, '
  + N'ISNULL(CAST(NULL AS VARCHAR(10)), ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8001) + N''') AS c5 '
  + N'INTO babel7411_long';
EXEC(@s);
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_long') ORDER BY c.column_id;
GO

SELECT LEN(c1), DATALENGTH(c1), LEN(c2), DATALENGTH(c2), LEN(c3), DATALENGTH(c3), LEN(c4), DATALENGTH(c4),
       c5, DATALENGTH(c5)
FROM babel7411_long;
GO

DROP TABLE babel7411_long;
GO

-- CASE and UNION with a literal longer than the largest VARCHAR also give MAX
CREATE TABLE babel7411_long_src (i INT, v VARCHAR(10), c CHAR(5), nv NVARCHAR(10));
GO
INSERT INTO babel7411_long_src VALUES (1, NULL, 'ab', NULL);
GO

DECLARE @s NVARCHAR(MAX) =
    N'SELECT CASE WHEN i = 1 THEN ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8001) + N''' ELSE v END AS k1, '
  + N'CASE WHEN i = 1 THEN ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8000) + N''' ELSE v END AS k2, '
  + N'CASE WHEN i = 1 THEN c ELSE ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8001) + N''' END AS k3, '
  + N'CASE WHEN i = 1 THEN nv ELSE ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8001) + N''' END AS k4 '
  + N'INTO babel7411_long_case FROM babel7411_long_src; '
  + N'SELECT x AS u1 INTO babel7411_long_union FROM (SELECT ''' + REPLICATE(CAST('a' AS VARCHAR(MAX)), 8001)
  + N''' AS x UNION ALL SELECT v FROM babel7411_long_src) t;';
EXEC(@s);
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id IN (OBJECT_ID('babel7411_long_case'), OBJECT_ID('babel7411_long_union'))
ORDER BY c.object_id, c.column_id;
GO

SELECT LEN(k1), LEN(k2), LEN(k3), LEN(k4) FROM babel7411_long_case;
GO

SELECT LEN(u1) FROM babel7411_long_union ORDER BY 1;
GO

DROP TABLE babel7411_long_union;
GO

DROP TABLE babel7411_long_case;
GO

DROP TABLE babel7411_long_src;
GO

-- a value of another type is converted to a string first argument with one cast, as CAST does
DECLARE @v3 VARCHAR(3) = NULL, @c3 CHAR(3) = NULL, @n3 NVARCHAR(3) = NULL, @i INT = 12, @d DECIMAL(3,1) = 1.5,
        @f FLOAT = 1.5, @dt DATETIME = '2020-01-01', @dd DATE = '2020-01-01', @bit BIT = 1, @vb VARBINARY(5) = 0x4142434445
SELECT '[' + ISNULL(@v3, @i) + ']', '[' + ISNULL(@c3, @i) + ']', '[' + ISNULL(@n3, @i) + ']', '[' + ISNULL(@v3, @d) + ']',
       '[' + ISNULL(@v3, @f) + ']', '[' + ISNULL(@v3, @dt) + ']', '[' + ISNULL(@n3, @dt) + ']', '[' + ISNULL(@v3, @dd) + ']',
       '[' + ISNULL(@v3, @bit) + ']', '[' + ISNULL(@v3, @vb) + ']';
GO

-- a value that does not fit raises an error instead of being cut
DECLARE @v3 VARCHAR(3) = NULL, @f FLOAT = 12345.6
SELECT ISNULL(@v3, @f);
GO

DECLARE @v3 VARCHAR(3) = NULL, @m MONEY = 12345.67
SELECT ISNULL(@v3, @m);
GO

DECLARE @c3 CHAR(3) = NULL, @m MONEY = 1
SELECT ISNULL(@c3, @m);
GO

-- COALESCE keeps its existing behavior: string literals, empty and white space
-- literals, BINARY and user defined types keep the types and lengths they had before
CREATE TYPE babel7411_cudt FROM CHAR(5);
GO
CREATE TYPE babel7411_vudt FROM VARCHAR(5);
GO
CREATE TABLE babel7411_co_src (u1 babel7411_cudt, u2 babel7411_cudt, w1 babel7411_vudt, w2 babel7411_vudt, v5 VARCHAR(5),
                                b5a BINARY(5), b5b BINARY(5));
GO
INSERT INTO babel7411_co_src VALUES (NULL, 'ab', NULL, 'xy', NULL, NULL, 0x0102);
GO

DECLARE @i INT = NULL, @dt DATETIME = NULL, @v VARCHAR(5) = NULL, @m MONEY = NULL
SELECT COALESCE(@i, '') AS l1, COALESCE(@i, '   ') AS l2, COALESCE(@i, '5') AS l3, COALESCE(@dt, '') AS l4,
       COALESCE(@v, '') AS l5, COALESCE(@v, 'abc') AS l6, COALESCE(@m, '') AS l7;
GO

SELECT COALESCE(u1, u2) AS d1, COALESCE(w1, w2) AS d2, COALESCE(w1, 'abc') AS d3, COALESCE(v5, w2) AS d4,
       COALESCE(b5a, b5b) AS d5
INTO babel7411_co FROM babel7411_co_src;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_co') ORDER BY c.column_id;
GO

SELECT '[' + d1 + ']', '[' + d2 + ']', '[' + d3 + ']', '[' + d4 + ']', d5, DATALENGTH(d5) FROM babel7411_co;
GO

SELECT COALESCE(b5a, b5b), DATALENGTH(COALESCE(b5a, b5b)) FROM babel7411_co_src;
GO

DROP TABLE babel7411_co;
GO

DROP TABLE babel7411_co_src;
GO

DROP TYPE babel7411_vudt;
GO

DROP TYPE babel7411_cudt;
GO

DROP TABLE babel7411_t14;
GO

DROP TABLE babel7411_t13;
GO

DROP VIEW babel7411_v3;
GO

DROP TABLE babel7411_len;
GO

DROP PROCEDURE babel7411_p2;
GO

DROP VIEW babel7411_v2;
GO

DROP TABLE babel7411_t11;
GO

DROP TABLE babel7411_t10;
GO

DROP TABLE babel7411_t9;
GO

DROP TABLE babel7411_t8;
GO

DROP FUNCTION babel7411_f2;
GO

DROP FUNCTION babel7411_f1;
GO

DROP PROCEDURE babel7411_p1;
GO

DROP TABLE babel7411_t7;
GO

DROP VIEW babel7411_v1;
GO

DROP TABLE babel7411_t6;
GO

DROP TABLE babel7411_src;
GO

DROP TYPE babel7411_udt;
GO

DROP TABLE babel7411_t3;
GO

DROP TABLE babel7411_t2;
GO

DROP TABLE babel7411_t1;
GO

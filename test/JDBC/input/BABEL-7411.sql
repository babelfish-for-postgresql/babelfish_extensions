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

-- ISNULL / COALESCE with typed NULL of MAX length
SELECT
  ISNULL(CAST(NULL AS VARCHAR(MAX)), 'abc') AS c1,
  COALESCE(CAST(NULL AS VARCHAR(MAX)), 'abc') AS c2,
  ISNULL(CAST(NULL AS NVARCHAR(MAX)), N'abc') AS c3,
  COALESCE(CAST(NULL AS NVARCHAR(MAX)), N'abc') AS c4,
  ISNULL(CAST(NULL AS VARBINARY(MAX)), 0x01) AS c5
INTO babel7411_t3;
GO

-- COALESCE: result takes the longest length, values are never truncated
DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL, @v10 VARCHAR(10) = 'abcdefgh', @n4 NCHAR(4) = NULL,
        @nv10 NVARCHAR(10) = N'abcdefghij', @c3 CHAR(3) = 'ab', @b2 VARBINARY(2) = NULL, @d52 DECIMAL(5,2) = NULL,
        @v8 VARCHAR(8) = 'abcdefgh', @v5 VARCHAR(5) = 'Hello', @vx VARCHAR(3) = 'xyz', @v3a VARCHAR(3) = 'abc',
        @vb4 VARBINARY(4) = 0x01020304, @v2 VARCHAR(2) = 'ab'
SELECT
  COALESCE(@c5, @v8) AS c1,
  COALESCE(@v3, @v10) AS c2,
  COALESCE(@v3, @v5) AS c3,
  COALESCE(NULL, @c5) AS c4,
  COALESCE(NULL, NULL, @v3a) AS c5,
  COALESCE(@n4, @nv10) AS c6,
  COALESCE(@c3, @vx) AS c7,
  COALESCE(@c3, @c5) AS c8,
  COALESCE(@v3, @c5, @v10) AS c9,
  COALESCE(@b2, @vb4) AS c10,
  COALESCE(@d52, 123.456) AS c11,
  COALESCE(NULL, CAST(N'abc' AS NCHAR(15))) AS c12,
  COALESCE(CAST(NULL AS VARCHAR(3)), CAST(NULL AS NVARCHAR(10)), @vx) AS c13,
  COALESCE(@v2, @v3a) AS c14
INTO babel7411_t4;
GO

-- CASE is not changed
DECLARE @v3 VARCHAR(3) = NULL
SELECT CASE WHEN @v3 IS NULL THEN 'Hello' ELSE @v3 END AS c1 INTO babel7411_t5;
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

SELECT ISNULL(c3, v10) AS c1, ISNULL(u, 'xyz') AS c2, COALESCE(v4, v10) AS c3, ISNULL(NULL, n6) AS c4, COALESCE(NULL, n6) AS c5
INTO babel7411_t6 FROM babel7411_src;
GO

CREATE VIEW babel7411_v1 AS
SELECT id, ISNULL(c3, v10) AS c1, ISNULL(v4, 'abcdefgh') AS c2, COALESCE(c3, v10) AS c3,
       ISNULL(NULL, n6) AS c4, COALESCE(NULL, n6) AS c5, ISNULL(u, 'xyz') AS c6
FROM babel7411_src;
GO

SELECT * INTO babel7411_t7 FROM babel7411_v1;
GO

CREATE PROCEDURE babel7411_p1 @v VARCHAR(3), @n NCHAR(4)
AS
SELECT '[' + ISNULL(@v, 'Hello') + ']', '[' + ISNULL(@n, N'abcdefgh') + ']', '[' + COALESCE(@v, 'Hello') + ']';
GO

CREATE FUNCTION babel7411_f1 (@v VARCHAR(3)) RETURNS VARCHAR(20)
AS
BEGIN
    RETURN '[' + ISNULL(@v, 'Hello') + ']'
END
GO

CREATE FUNCTION babel7411_f2 () RETURNS TABLE
AS
RETURN (SELECT ISNULL(c3, v10) AS c1, COALESCE(c3, v10) AS c2 FROM babel7411_src);
GO

-- additional objects
-- bare NULL in either position, nested calls and several calls in one select list
SELECT
  ISNULL(NULL, c3) AS c1,
  ISNULL(c3, NULL) AS c2,
  ISNULL(NULL, ISNULL(NULL, v4)) AS c3,
  ISNULL(ISNULL(v4, NULL), 'abcdefgh') AS c4,
  COALESCE(NULL, COALESCE(NULL, v4), v10) AS c5,
  ISNULL(v4, 'abcdefgh') AS c6,
  ISNULL(NULL, n6) AS c7,
  ISNULL(v10, NULL) AS c8
INTO babel7411_t8 FROM babel7411_src;
GO

-- MAX against fixed length arguments
DECLARE @vmax VARCHAR(MAX) = NULL, @v5 VARCHAR(5) = NULL, @nvmax NVARCHAR(MAX) = NULL, @nv5 NVARCHAR(5) = NULL
SELECT
  ISNULL(@v5, @vmax) AS c1,
  ISNULL(@vmax, @v5) AS c2,
  ISNULL(@nv5, @nvmax) AS c3,
  ISNULL(@nvmax, @nv5) AS c4,
  COALESCE(@v5, @vmax) AS c5,
  COALESCE(@vmax, @v5) AS c6,
  COALESCE(@nv5, @nvmax) AS c7,
  COALESCE(@nvmax, @nv5) AS c8
INTO babel7411_t9;
GO

-- BINARY / VARBINARY
DECLARE @b4 BINARY(4) = NULL, @vb4 VARBINARY(4) = NULL, @vb2 VARBINARY(2) = NULL, @bmax VARBINARY(MAX) = NULL,
        @vb4v VARBINARY(4) = 0x01020304
SELECT
  ISNULL(@b4, 0x0102030405) AS c1,
  ISNULL(@vb4, 0x0102030405) AS c2,
  ISNULL(@vb2, @vb4) AS c3,
  ISNULL(@bmax, 0x0102030405) AS c4,
  COALESCE(@vb2, @vb4v) AS c5,
  COALESCE(@vb2, @bmax) AS c6
INTO babel7411_t10;
GO

-- date and time types
DECLARE @dt2a DATETIME2(2) = NULL, @dt2b DATETIME2(5) = '2020-01-01 10:11:12.34567', @t1 TIME(1) = NULL, @t5 TIME(5) = '10:11:12.34567',
        @dto0 DATETIMEOFFSET(0) = NULL, @dto3 DATETIMEOFFSET(3) = '2020-01-01 10:11:12.789 +05:30'
SELECT
  COALESCE(@dt2a, @dt2b) AS c1,
  COALESCE(@t1, @t5) AS c2,
  COALESCE(@dto0, @dto3) AS c3,
  ISNULL(@dt2a, @dt2b) AS c4,
  ISNULL(@t1, @t5) AS c5,
  ISNULL(@dto0, @dto3) AS c6
INTO babel7411_t11;
GO

-- numeric COALESCE
DECLARE @d52 DECIMAL(5,2) = NULL, @d104 DECIMAL(10,4) = NULL, @i INT = NULL, @bi BIGINT = NULL, @f FLOAT = NULL
SELECT
  COALESCE(@d52, @d104) AS c1,
  COALESCE(@d52, 1.5) AS c2,
  COALESCE(@i, @d52) AS c3,
  COALESCE(@i, @bi, 5) AS c4,
  COALESCE(@f, @i, 1) AS c5,
  COALESCE(@d104, @d52, 1234.56789) AS c6
INTO babel7411_t12;
GO

-- views, procedures and a temp table over a mixed set of types
CREATE VIEW babel7411_v2 AS
SELECT
  ISNULL(CAST(NULL AS NCHAR(15)), N'abc') AS c1,
  ISNULL(NULL, CAST('abc' AS CHAR(10))) AS c2,
  COALESCE(c3, v10) AS c3,
  ISNULL(v4, ISNULL(c3, 'abcdefgh')) AS c4,
  ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c5
FROM babel7411_src;
GO

CREATE PROCEDURE babel7411_p2
AS
SELECT ISNULL(NULL, CAST(N'abc' AS NCHAR(15))) AS c1, ISNULL(NULL, CAST('abc' AS VARCHAR(10))) AS c2,
       ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c3, COALESCE(NULL, c3, 'abcdefgh') AS c4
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
SELECT COALESCE(n5, n10) AS c1, COALESCE(c5, c10) AS c2, COALESCE(b5, b10) AS c3, COALESCE(b5, vb10) AS c4, COALESCE(vb5, vb10) AS c5,
       ISNULL(n3, n10) AS c6, ISNULL(c3, c10) AS c7, ISNULL(v3, v10) AS c8, ISNULL(b3, b10) AS c9, ISNULL(n3, nv10) AS c10
FROM babel7411_len;
GO

SELECT * INTO babel7411_t13 FROM babel7411_v3;
GO

-- string literal arguments take their own length
DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL, @c3 CHAR(3) = 'ab', @vmax VARCHAR(MAX) = NULL
SELECT ISNULL(NULL, 'abc') AS c1, COALESCE(NULL, 'abc') AS c2, COALESCE(NULL, NULL, 'abc') AS c3, COALESCE(@c5, 'abcdefgh') AS c4,
       COALESCE(@v3, 'Hello') AS c5, COALESCE(@c3, 'xyz') AS c6, ISNULL('abc', CAST(NULL AS VARCHAR(MAX))) AS c7,
       COALESCE('abc', @vmax) AS c8, ISNULL(@v3, 'Hello') AS c9, COALESCE(NULL, N'abc') AS c10, ISNULL(NULL, N'abc') AS c11,
       COALESCE(@v3, 'ab', 'abcdef') AS c12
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

-- ISNULL / COALESCE with typed NULL of MAX length
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t3') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t3;
GO

-- COALESCE: result takes the longest length, values are never truncated
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t4') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + ISNULL(c4, 'NULL') + ']', '[' + c5 + ']', '[' + c6 + ']',
       '[' + c7 + ']', '[' + c8 + ']', '[' + c9 + ']', c10, c11, '[' + c12 + ']', '[' + c13 + ']', '[' + c14 + ']'
FROM babel7411_t4;
GO

-- COALESCE mixing fixed and variable length strings
DECLARE @v4 VARCHAR(4) = 'wxyz', @n6 NCHAR(6) = NULL, @c3 CHAR(3) = NULL, @v2 VARCHAR(2) = 'ab', @c5 CHAR(5) = NULL
SELECT '[' + COALESCE(@v4, @n6) + ']', '[' + COALESCE(@n6, @v4) + ']', '[' + COALESCE(@v2, @c3) + ']',
       '[' + COALESCE(@c3, @v2) + ']', '[' + COALESCE(@c3, @c5, 'ab') + ']', '[' + COALESCE(@c3, CAST('ab' AS CHAR(2))) + ']';
GO

-- CASE is not changed
SELECT c.name, c.max_length FROM sys.columns c WHERE c.object_id = OBJECT_ID('babel7411_t5');
GO

SELECT * FROM babel7411_t5;
GO

-- table columns, user defined types, views, procedures, functions
SELECT id, '[' + ISNULL(c3, v10) + ']', '[' + ISNULL(v4, v10) + ']', '[' + ISNULL(n6, v10) + ']', '[' + ISNULL(u, 'xyz') + ']',
       '[' + COALESCE(c3, v10) + ']', '[' + COALESCE(v4, n6) + ']'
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

SELECT id, '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + ISNULL(c4, 'NULL') + ']', '[' + ISNULL(c5, 'NULL') + ']', '[' + c6 + ']'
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

SELECT ISNULL(NULL, n6) FROM babel7411_src
UNION ALL
SELECT COALESCE(NULL, n6) FROM babel7411_src
ORDER BY 1;
GO

-- bare NULL in either position, nested calls and several calls in one select list
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t8') ORDER BY c.column_id;
GO

SELECT id, '[' + ISNULL(c1,'NULL') + ']', '[' + ISNULL(c2,'NULL') + ']', '[' + ISNULL(c3,'NULL') + ']', '[' + c4 + ']', '[' + c5 + ']',
       '[' + c6 + ']', '[' + ISNULL(c7,'NULL') + ']', '[' + ISNULL(c8,'NULL') + ']'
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

-- numeric COALESCE
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_t12') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_t12;
GO

-- views, procedures, aggregates, subqueries, CTEs and expressions around ISNULL / COALESCE
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_v2') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + c4 + ']', c5 FROM babel7411_v2 ORDER BY c3;
GO

EXEC babel7411_p2;
GO

SELECT MAX(ISNULL(v4, 'abcdefgh')), MAX(COALESCE(c3, v10)), MIN(ISNULL(c3, 'abcdef')) FROM babel7411_src;
GO

SELECT id FROM babel7411_src WHERE COALESCE(c3, v4) = 'abcd' OR ISNULL(n6, 'abcdef') = 'abcdef' ORDER BY id;
GO

SELECT x.c1, LEN(x.c1), DATALENGTH(x.c1) FROM (SELECT ISNULL(v4, 'abcdefgh') AS c1 FROM babel7411_src) x ORDER BY x.c1;
GO

WITH cte AS (SELECT ISNULL(c3, 'abcdef') AS c1, COALESCE(v10, 'abcdefgh') AS c2 FROM babel7411_src)
SELECT '[' + c1 + ']', '[' + c2 + ']', LEN(c1), DATALENGTH(c1), DATALENGTH(c2) FROM cte ORDER BY c1;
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

SELECT ISNULL(c3, v10) AS c1, COALESCE(v4, n6) AS c2 INTO #babel7411_tmp2 FROM babel7411_src;
GO

DROP TABLE #babel7411_tmp2;
GO

EXEC sp_executesql N'SELECT ''['' + ISNULL(@p, ''abcdefgh'') + '']''', N'@p VARCHAR(3)', @p = 'xy';
GO

EXEC('SELECT ISNULL(CAST(NULL AS CHAR(4)), ''abcdefgh''), COALESCE(CAST(NULL AS CHAR(4)), ''abcdefgh'')');
GO

-- ISNULL and COALESCE with a long literal
SELECT ISNULL(NULL, 'abcdefgh'), COALESCE(NULL, 'abcdefgh'), ISNULL(NULL, N'abcdefgh'), COALESCE(NULL, N'abcdefgh');
GO

-- all arguments NULL
SELECT ISNULL(NULL, NULL), COALESCE(NULL, NULL, 'abc');
GO

-- more than two arguments to COALESCE with mixed length and NULL
DECLARE @v2 VARCHAR(2) = NULL, @v6 VARCHAR(6) = NULL, @v4 VARCHAR(4) = NULL
SELECT '[' + COALESCE(@v2, @v6, @v4, 'abcdefghij') + ']', '[' + COALESCE(@v2, @v6, @v4, 'ab') + ']',
       '[' + ISNULL(COALESCE(@v6, @v4), 'abcdefghij') + ']', '[' + COALESCE(@v2, ISNULL(@v4, 'abcdefghij')) + ']';
GO

-- arguments of different lengths, returned as they are
SELECT COALESCE(n5, n10) FROM babel7411_len;
GO

SELECT COALESCE(c5, c10) FROM babel7411_len;
GO

SELECT COALESCE(b5, b10) FROM babel7411_len;
GO

SELECT COALESCE(b5, vb10) FROM babel7411_len;
GO

SELECT COALESCE(vb5, vb10) FROM babel7411_len;
GO

SELECT COALESCE(v5, v10), COALESCE(nv5, nv10), COALESCE(v5, vmax) FROM babel7411_len;
GO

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

SELECT COALESCE(n5, n10) FROM babel7411_len UNION ALL SELECT COALESCE(n10, n5) FROM babel7411_len ORDER BY 1;
GO

SELECT COALESCE(b5, b10) FROM babel7411_len UNION ALL SELECT ISNULL(b3, b10) FROM babel7411_len ORDER BY 1;
GO

SELECT ISNULL(v3, v10) FROM babel7411_len UNION ALL SELECT COALESCE(v5, v10) FROM babel7411_len ORDER BY 1;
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

DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL
SELECT ISNULL(NULL, 'abc'), COALESCE(@c5, 'abcdefgh'), COALESCE(@v3, 'Hello'), ISNULL(@v3, 'Hello');
GO

-- NCHAR mixed with VARCHAR or a string literal gives NVARCHAR, in COALESCE and UNION
CREATE TABLE babel7411_mix (n6 NCHAR(6), c3 CHAR(3), v4 VARCHAR(4), v2 VARCHAR(2), nv4 NVARCHAR(4));
GO

INSERT INTO babel7411_mix VALUES (NULL, NULL, 'wxyz', 'ab', N'wxyz');
GO

SELECT COALESCE(n6, v4) FROM babel7411_mix;
GO

SELECT COALESCE(v4, n6) FROM babel7411_mix;
GO

SELECT COALESCE(n6, 'abc') FROM babel7411_mix;
GO

SELECT n6 FROM babel7411_mix UNION ALL SELECT v4 FROM babel7411_mix ORDER BY 1;
GO

SELECT COALESCE(c3, v2), COALESCE(n6, nv4), COALESCE(c3, nv4) FROM babel7411_mix;
GO

SELECT COALESCE(n6, v4) AS m1, COALESCE(v4, n6) AS m2, COALESCE(n6, 'abc') AS m3,
       COALESCE(c3, v2) AS m5, COALESCE(n6, nv4) AS m6
INTO babel7411_mix_t FROM babel7411_mix;
GO

SELECT n6 AS u1 INTO babel7411_mix_u FROM babel7411_mix UNION ALL SELECT v4 FROM babel7411_mix;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id IN (OBJECT_ID('babel7411_mix_t'), OBJECT_ID('babel7411_mix_u'))
ORDER BY c.object_id, c.column_id;
GO

SELECT '[' + m1 + ']', '[' + m2 + ']', '[' + m3 + ']', '[' + m5 + ']', '[' + m6 + ']' FROM babel7411_mix_t;
GO

DROP TABLE babel7411_mix_u;
GO

DROP TABLE babel7411_mix_t;
GO

DROP TABLE babel7411_mix;
GO

-- DATETIME2, DATETIMEOFFSET and TIME take the largest precision in COALESCE, CASE, UNION and VALUES
DECLARE @a DATETIME2(2) = '2020-01-01 10:11:12.34', @b DATETIME2(5) = '2020-01-01 10:11:12.34567',
        @t1 TIME(1) = '10:11:12.3', @t5 TIME(5) = '10:11:12.34567',
        @o0 DATETIMEOFFSET(0) = '2020-01-01 10:11:12 +05:30', @o3 DATETIMEOFFSET(3) = '2020-01-01 10:11:12.789 +05:30'
SELECT CASE WHEN 1 = 0 THEN @a ELSE @b END AS c1, CASE WHEN 1 = 0 THEN @t1 ELSE @t5 END AS c2,
       CASE WHEN 1 = 0 THEN @o0 ELSE @o3 END AS c3, COALESCE(@a, @b) AS c4, COALESCE(NULL, @t1, @t5) AS c5
INTO babel7411_prec_c;
SELECT @a AS u1, @t1 AS u2, @o0 AS u3 INTO babel7411_prec_u UNION ALL SELECT @b, @t5, @o3;
GO

SELECT * INTO babel7411_prec_v FROM (VALUES (CAST('2020-01-01 10:11:12.34' AS DATETIME2(2))), (CAST('2020-01-01 10:11:12.34567' AS DATETIME2(5)))) AS t(x);
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id IN (OBJECT_ID('babel7411_prec_c'), OBJECT_ID('babel7411_prec_u'), OBJECT_ID('babel7411_prec_v'))
ORDER BY c.object_id, c.column_id;
GO

SELECT * FROM babel7411_prec_c;
GO

SELECT * FROM babel7411_prec_u ORDER BY 1;
GO

SELECT * FROM babel7411_prec_v ORDER BY 1;
GO

DROP TABLE babel7411_prec_v;
GO

DROP TABLE babel7411_prec_u;
GO

DROP TABLE babel7411_prec_c;
GO

-- numeric COALESCE, CASE and UNION take the precision and scale that fit every argument
DECLARE @d52 DECIMAL(5,2) = NULL, @d104 DECIMAL(10,4) = 1.2345, @i INT = NULL
SELECT COALESCE(@d52, @d104) AS c1, COALESCE(@i, @d52, 1.5) AS c2, CASE WHEN 1 = 0 THEN @d52 ELSE @d104 END AS c3
INTO babel7411_num;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_num') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_num;
GO

DROP TABLE babel7411_num;
GO

-- integer arguments count with the precision of their type in a DECIMAL result
CREATE TABLE babel7411_int_src (d DECIMAL(5,2), i INT, b BIGINT, s SMALLINT, t TINYINT);
GO
INSERT INTO babel7411_int_src VALUES (NULL, 1000000, 9000000000000000000, 30000, 200);
GO

SELECT COALESCE(d, i) AS c1, COALESCE(d, b) AS c2, COALESCE(d, s) AS c3, COALESCE(d, t) AS c4,
       COALESCE(i, d) AS c5, CASE WHEN d IS NULL THEN i ELSE d END AS c6
INTO babel7411_int
FROM babel7411_int_src;
GO

SELECT c.name, t.name AS type, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_int') ORDER BY c.column_id;
GO

SELECT * FROM babel7411_int;
GO

-- ISNULL keeps the type of its first argument, so the value does not fit
SELECT ISNULL(d, i) FROM babel7411_int_src;
GO

DROP TABLE babel7411_int;
GO

DROP TABLE babel7411_int_src;
GO

-- CHAR or NCHAR mixed with VARBINARY gives VARCHAR or NVARCHAR, mixed with BINARY keeps the fixed length type
DECLARE @c15 CHAR(15) = 'b', @n10 NCHAR(10) = N'n', @vb20 VARBINARY(20) = 0x41, @vb5 VARBINARY(5) = 0x41,
        @vbmax VARBINARY(MAX) = 0x41, @bin4 BINARY(4) = 0x41
SELECT COALESCE(@c15, @vb20) AS c1, COALESCE(@c15, @vb5) AS c2, COALESCE(@n10, @vb20) AS c3,
       COALESCE(@n10, @vb5) AS c4, COALESCE(@c15, @vbmax) AS c5, COALESCE(@c15, @bin4) AS c6
INTO babel7411_bin;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_bin') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + c4 + ']', '[' + c5 + ']', '[' + c6 + ']'
FROM babel7411_bin;
GO

DROP TABLE babel7411_bin;
GO

-- a COALESCE whose first argument is a string or binary constant keeps the type and length of the constant
-- when the result is a variable length type of the same family
CREATE TABLE babel7411_const_src (v VARCHAR(10), nv NVARCHAR(10), n NCHAR(5), c CHAR(5), vb VARBINARY(10),
                                  b BINARY(5), vm VARCHAR(MAX));
GO
INSERT INTO babel7411_const_src (v) VALUES (NULL);
GO

SELECT COALESCE('a', v) AS c1,
       COALESCE('a', 'abcdef') AS c2,
       COALESCE(NULL, NULL, 'a', v) AS c3,
       COALESCE('a', c) AS c4,
       COALESCE(CAST('a' AS VARCHAR(3)), v) AS c5,
       COALESCE(N'a', v) AS c6,
       COALESCE(CAST('a' AS CHAR(2)), v) AS c7,
       COALESCE(CAST('x' AS CHAR(20)), b, vb) AS c8,
       COALESCE(CAST(N'x' AS NCHAR(4)), nv) AS c9,
       COALESCE(CAST(0x41 AS BINARY(2)), vb) AS c10,
       COALESCE(CAST('a' AS CHAR(2)), c) AS c11,
       COALESCE('a', n) AS c12,
       COALESCE('a', nv) AS c13,
       COALESCE('a', vm) AS c14,
       COALESCE(CAST(NULL AS VARCHAR(5)), 'abcdef') AS c15,
       COALESCE(v, 'abcdef') AS c16
INTO babel7411_const
FROM babel7411_const_src;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_const') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + c4 + ']', '[' + c5 + ']', '[' + c6 + ']',
       '[' + c7 + ']', '[' + c8 + ']', '[' + c9 + ']', c10, '[' + c11 + ']', '[' + c12 + ']', '[' + c13 + ']',
       '[' + c14 + ']', '[' + c15 + ']', c16
FROM babel7411_const;
GO

DROP TABLE babel7411_const;
GO

DROP TABLE babel7411_const_src;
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

-- an empty string literal has length 1, REAL and FLOAT outrank DECIMAL in COALESCE,
-- and a constant first argument is measured in characters
DECLARE @v10 VARCHAR(10) = NULL, @d52 DECIMAL(5,2) = 1.25, @real REAL = 2.5, @float FLOAT = 3.5
SELECT ISNULL('', NULL) AS e1, ISNULL('', @v10) AS e2, COALESCE('', @v10) AS e3, COALESCE(@d52, @real) AS e4,
       COALESCE(@d52, @float) AS e5, COALESCE(@real, @d52) AS e6, ISNULL(@d52, @real) AS e7,
       COALESCE('日本語', @v10) AS e8
INTO babel7411_review;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel7411_review') ORDER BY c.column_id;
GO

SELECT '[' + e1 + ']', '[' + e2 + ']', '[' + e3 + ']', e4, e5, e6, e7 FROM babel7411_review;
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

-- DATETIME2 and TIME arguments with the default precision give the default precision
CREATE TABLE babel7411_dt_src (dt7 DATETIME2(7), dt2 DATETIME2(2), tm7 TIME(7), tm2 TIME(2));
GO
INSERT INTO babel7411_dt_src VALUES (NULL, '2020-01-01 10:11:12.34', NULL, '10:11:12.34');
GO

SELECT COALESCE(dt7, dt2) AS c1, COALESCE(dt2, dt7) AS c2, ISNULL(dt7, dt2) AS c3, ISNULL(dt2, dt7) AS c4,
       COALESCE(tm7, tm2) AS c5
FROM babel7411_dt_src;
GO

DROP TABLE babel7411_dt_src;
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

DROP TABLE babel7411_t12;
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

DROP TABLE babel7411_t5;
GO

DROP TABLE babel7411_t4;
GO

DROP TABLE babel7411_t3;
GO

DROP TABLE babel7411_t2;
GO

DROP TABLE babel7411_t1;
GO

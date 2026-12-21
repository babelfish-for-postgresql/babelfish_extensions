-- In upgrade tests these objects are created on the version before the
-- upgrade. Row counts are not reported, since versions before 17.12 and 18.7
-- do not report them for SELECT INTO.
SET NOCOUNT ON;
GO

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
INTO babel_7411_t1;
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
INTO babel_7411_t2;
GO

-- ISNULL / COALESCE with typed NULL of MAX length
SELECT
  ISNULL(CAST(NULL AS VARCHAR(MAX)), 'abc') AS c1,
  COALESCE(CAST(NULL AS VARCHAR(MAX)), 'abc') AS c2,
  ISNULL(CAST(NULL AS NVARCHAR(MAX)), N'abc') AS c3,
  COALESCE(CAST(NULL AS NVARCHAR(MAX)), N'abc') AS c4,
  ISNULL(CAST(NULL AS VARBINARY(MAX)), 0x01) AS c5
INTO babel_7411_t3;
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
INTO babel_7411_t4;
GO

-- CASE is not changed
DECLARE @v3 VARCHAR(3) = NULL
SELECT CASE WHEN @v3 IS NULL THEN 'Hello' ELSE @v3 END AS c1 INTO babel_7411_t5;
GO

-- table columns, user defined types, views, procedures, functions
CREATE TYPE babel_7411_udt FROM CHAR(5);
GO

CREATE TABLE babel_7411_src (id INT, c3 CHAR(3), v4 VARCHAR(4), n6 NCHAR(6), v10 VARCHAR(10), u babel_7411_udt);
GO

INSERT INTO babel_7411_src (id, c3, v4, n6, v10, u) VALUES
  (1, NULL, NULL, NULL, 'abcdefghij', NULL),
  (2, 'ab', 'wxyz', N'ΘЖऌ', NULL, 'ab');
GO

SELECT ISNULL(c3, v10) AS c1, ISNULL(u, 'xyz') AS c2, COALESCE(v4, v10) AS c3, ISNULL(NULL, n6) AS c4, COALESCE(NULL, n6) AS c5
INTO babel_7411_t6 FROM babel_7411_src;
GO

CREATE VIEW babel_7411_v1 AS
SELECT id, ISNULL(c3, v10) AS c1, ISNULL(v4, 'abcdefgh') AS c2, COALESCE(c3, v10) AS c3,
       ISNULL(NULL, n6) AS c4, COALESCE(NULL, n6) AS c5, ISNULL(u, 'xyz') AS c6
FROM babel_7411_src;
GO

SELECT * INTO babel_7411_t7 FROM babel_7411_v1;
GO

CREATE PROCEDURE babel_7411_p1 @v VARCHAR(3), @n NCHAR(4)
AS
SELECT '[' + ISNULL(@v, 'Hello') + ']', '[' + ISNULL(@n, N'abcdefgh') + ']', '[' + COALESCE(@v, 'Hello') + ']';
GO

CREATE FUNCTION babel_7411_f1 (@v VARCHAR(3)) RETURNS VARCHAR(20)
AS
BEGIN
    RETURN '[' + ISNULL(@v, 'Hello') + ']'
END
GO

CREATE FUNCTION babel_7411_f2 () RETURNS TABLE
AS
RETURN (SELECT ISNULL(c3, v10) AS c1, COALESCE(c3, v10) AS c2 FROM babel_7411_src);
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
INTO babel_7411_t8 FROM babel_7411_src;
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
INTO babel_7411_t9;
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
INTO babel_7411_t10;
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
INTO babel_7411_t11;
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
INTO babel_7411_t12;
GO

-- views, procedures and a temp table over a mixed set of types
CREATE VIEW babel_7411_v2 AS
SELECT
  ISNULL(CAST(NULL AS NCHAR(15)), N'abc') AS c1,
  ISNULL(NULL, CAST('abc' AS CHAR(10))) AS c2,
  COALESCE(c3, v10) AS c3,
  ISNULL(v4, ISNULL(c3, 'abcdefgh')) AS c4,
  ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c5
FROM babel_7411_src;
GO

CREATE PROCEDURE babel_7411_p2
AS
SELECT ISNULL(NULL, CAST(N'abc' AS NCHAR(15))) AS c1, ISNULL(NULL, CAST('abc' AS VARCHAR(10))) AS c2,
       ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c3, COALESCE(NULL, c3, 'abcdefgh') AS c4
FROM babel_7411_src WHERE id = 2;
GO

-- arguments of different lengths
CREATE TABLE babel_7411_len (n3 NCHAR(3), n5 NCHAR(5), n10 NCHAR(10), c3 CHAR(3), c5 CHAR(5), c10 CHAR(10),
                             v3 VARCHAR(3), v5 VARCHAR(5), v10 VARCHAR(10), nv5 NVARCHAR(5), nv10 NVARCHAR(10),
                             b3 BINARY(3), b5 BINARY(5), b10 BINARY(10), vb5 VARBINARY(5), vb10 VARBINARY(10), vmax VARCHAR(MAX));
GO

INSERT INTO babel_7411_len VALUES (NULL, N'abc', N'abcdefghij', NULL, 'abc', 'abcdefghij', NULL, 'abc', 'abcdefghij', N'abc', N'abcdefghij',
                                   NULL, 0x0102030405, 0x01020304050607080910, 0x0102030405, 0x01020304050607080910, REPLICATE('x', 20));
GO

CREATE VIEW babel_7411_v3 AS
SELECT COALESCE(n5, n10) AS c1, COALESCE(c5, c10) AS c2, COALESCE(b5, b10) AS c3, COALESCE(b5, vb10) AS c4, COALESCE(vb5, vb10) AS c5,
       ISNULL(n3, n10) AS c6, ISNULL(c3, c10) AS c7, ISNULL(v3, v10) AS c8, ISNULL(b3, b10) AS c9, ISNULL(n3, nv10) AS c10
FROM babel_7411_len;
GO

SELECT * INTO babel_7411_t13 FROM babel_7411_v3;
GO

-- string literal arguments take their own length
DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL, @c3 CHAR(3) = 'ab', @vmax VARCHAR(MAX) = NULL
SELECT ISNULL(NULL, 'abc') AS c1, COALESCE(NULL, 'abc') AS c2, COALESCE(NULL, NULL, 'abc') AS c3, COALESCE(@c5, 'abcdefgh') AS c4,
       COALESCE(@v3, 'Hello') AS c5, COALESCE(@c3, 'xyz') AS c6, ISNULL('abc', CAST(NULL AS VARCHAR(MAX))) AS c7,
       COALESCE('abc', @vmax) AS c8, ISNULL(@v3, 'Hello') AS c9, COALESCE(NULL, N'abc') AS c10, ISNULL(NULL, N'abc') AS c11,
       COALESCE(@v3, 'ab', 'abcdef') AS c12
INTO babel_7411_t14;
GO

-- ISNULL over CHAR and NCHAR columns in a view. The first argument has its
-- full length, so every version stores a view that returns the same value.
CREATE TABLE babel_7411_full (c5 CHAR(5), n5 NCHAR(5), v5 VARCHAR(5));
GO

INSERT INTO babel_7411_full VALUES ('abcde', N'abcde', 'abcde');
GO

CREATE VIEW babel_7411_v4 AS
SELECT ISNULL(c5, '') AS i1, ISNULL(n5, N'') AS i2, ISNULL(c5, v5) AS i3, ISNULL(n5, 'x') AS i4
FROM babel_7411_full;
GO

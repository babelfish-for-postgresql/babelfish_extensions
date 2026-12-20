-- ISNULL: result takes the length of the first argument
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t1') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + c4 + ']', '[' + c5 + ']', '[' + c6 + ']',
       '[' + c7 + ']', '[' + c8 + ']', '[' + c9 + ']', c10, c11, '[' + c12 + ']', '[' + c13 + ']',
       '[' + ISNULL(c14, 'NULL') + ']'
FROM babel_7411_t1;
GO

-- ISNULL: same expressions returned directly to the client
DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL, @n4 NCHAR(4) = NULL, @b2 VARBINARY(2) = NULL
SELECT '[' + ISNULL(@c5, '') + ']', '[' + ISNULL(@v3, 'Hello') + ']', '[' + ISNULL(@n4, N'ΘЖऌฒxyz') + ']', ISNULL(@b2, 0x01020304);
SELECT ISNULL(@c5, ''), ISNULL(@v3, 'Hello'), ISNULL(@n4, N'ΘЖऌฒxyz');
GO

-- ISNULL: numeric, integer and date/time types
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t2') ORDER BY c.column_id;
GO

SELECT * FROM babel_7411_t2;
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
WHERE c.object_id = OBJECT_ID('babel_7411_t3') ORDER BY c.column_id;
GO

SELECT * FROM babel_7411_t3;
GO

-- COALESCE: result takes the longest length, values are never truncated
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t4') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + ISNULL(c4, 'NULL') + ']', '[' + c5 + ']', '[' + c6 + ']',
       '[' + c7 + ']', '[' + c8 + ']', '[' + c9 + ']', c10, c11, '[' + c12 + ']', '[' + c13 + ']', '[' + c14 + ']'
FROM babel_7411_t4;
GO

-- COALESCE mixing fixed and variable length strings
DECLARE @v4 VARCHAR(4) = 'wxyz', @n6 NCHAR(6) = NULL, @c3 CHAR(3) = NULL, @v2 VARCHAR(2) = 'ab', @c5 CHAR(5) = NULL
SELECT '[' + COALESCE(@v4, @n6) + ']', '[' + COALESCE(@n6, @v4) + ']', '[' + COALESCE(@v2, @c3) + ']',
       '[' + COALESCE(@c3, @v2) + ']', '[' + COALESCE(@c3, @c5, 'ab') + ']', '[' + COALESCE(@c3, CAST('ab' AS CHAR(2))) + ']';
GO

-- CASE is not changed
SELECT c.name, c.max_length FROM sys.columns c WHERE c.object_id = OBJECT_ID('babel_7411_t5');
GO

SELECT * FROM babel_7411_t5;
GO

-- table columns, user defined types, views, procedures, functions
SELECT id, '[' + ISNULL(c3, v10) + ']', '[' + ISNULL(v4, v10) + ']', '[' + ISNULL(n6, v10) + ']', '[' + ISNULL(u, 'xyz') + ']',
       '[' + COALESCE(c3, v10) + ']', '[' + COALESCE(v4, n6) + ']'
FROM babel_7411_src ORDER BY id;
GO

SELECT id FROM babel_7411_src WHERE ISNULL(c3, 'abcdef') = 'abc' ORDER BY id;
GO

SELECT id FROM babel_7411_src WHERE ISNULL(v4, v10) = 'abcd' ORDER BY id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t6') ORDER BY c.column_id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_v1') ORDER BY c.column_id;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t7') ORDER BY c.column_id;
GO

SELECT id, '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + ISNULL(c4, 'NULL') + ']', '[' + ISNULL(c5, 'NULL') + ']', '[' + c6 + ']'
FROM babel_7411_v1 ORDER BY id;
GO

EXEC babel_7411_p1 NULL, NULL;
GO

EXEC babel_7411_p1 'ab', N'xy';
GO

SELECT dbo.babel_7411_f1(NULL), dbo.babel_7411_f1('ab');
GO

SELECT '[' + c1 + ']', '[' + c2 + ']' FROM babel_7411_f2() ORDER BY c1;
GO

DECLARE @v3 VARCHAR(3) = NULL, @r VARCHAR(20)
SET @r = ISNULL(@v3, 'Hello')
SELECT '[' + @r + ']';
GO

SELECT ISNULL(c3, 'abcdef') FROM babel_7411_src
UNION ALL
SELECT CAST('xyz' AS CHAR(3))
ORDER BY 1;
GO

SELECT ISNULL(NULL, n6) FROM babel_7411_src
UNION ALL
SELECT COALESCE(NULL, n6) FROM babel_7411_src
ORDER BY 1;
GO

-- bare NULL in either position, nested calls and several calls in one select list
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t8') ORDER BY c.column_id;
GO

SELECT id, '[' + ISNULL(c1,'NULL') + ']', '[' + ISNULL(c2,'NULL') + ']', '[' + ISNULL(c3,'NULL') + ']', '[' + c4 + ']', '[' + c5 + ']',
       '[' + c6 + ']', '[' + ISNULL(c7,'NULL') + ']', '[' + ISNULL(c8,'NULL') + ']'
FROM (SELECT ROW_NUMBER() OVER (ORDER BY c4) AS id, * FROM babel_7411_t8) x ORDER BY id;
GO

SELECT ISNULL(NULL, c3), ISNULL(v4, NULL), ISNULL(NULL, n6) FROM babel_7411_src ORDER BY id;
GO

SELECT ISNULL(NULL, c3) + ISNULL(v4, NULL) + ISNULL(NULL, n6) FROM babel_7411_src ORDER BY id;
GO

-- MAX against fixed length arguments
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t9') ORDER BY c.column_id;
GO


-- BINARY / VARBINARY
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t10') ORDER BY c.column_id;
GO

SELECT * FROM babel_7411_t10;
GO

-- date and time types
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t11') ORDER BY c.column_id;
GO

SELECT * FROM babel_7411_t11;
GO

-- numeric COALESCE
SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t12') ORDER BY c.column_id;
GO

SELECT * FROM babel_7411_t12;
GO

-- views, procedures, aggregates, subqueries, CTEs and expressions around ISNULL / COALESCE
SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_v2') ORDER BY c.column_id;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']', '[' + c3 + ']', '[' + c4 + ']', c5 FROM babel_7411_v2 ORDER BY c3;
GO

EXEC babel_7411_p2;
GO

SELECT MAX(ISNULL(v4, 'abcdefgh')), MAX(COALESCE(c3, v10)), MIN(ISNULL(c3, 'abcdef')) FROM babel_7411_src;
GO

SELECT id FROM babel_7411_src WHERE COALESCE(c3, v4) = 'abcd' OR ISNULL(n6, 'abcdef') = 'abcdef' ORDER BY id;
GO

SELECT x.c1, LEN(x.c1), DATALENGTH(x.c1) FROM (SELECT ISNULL(v4, 'abcdefgh') AS c1 FROM babel_7411_src) x ORDER BY x.c1;
GO

WITH cte AS (SELECT ISNULL(c3, 'abcdef') AS c1, COALESCE(v10, 'abcdefgh') AS c2 FROM babel_7411_src)
SELECT '[' + c1 + ']', '[' + c2 + ']', LEN(c1), DATALENGTH(c1), DATALENGTH(c2) FROM cte ORDER BY c1;
GO

SELECT CASE WHEN ISNULL(v4, 'abcdefgh') = 'abcd' THEN 'match' ELSE 'no match' END,
       UPPER(ISNULL(v4, 'abcdefgh')), LEN(ISNULL(c3, 'abcdef')), DATALENGTH(ISNULL(c3, 'abcdef'))
FROM babel_7411_src ORDER BY id;
GO

SELECT id, ISNULL(v4, 'abcdefgh') AS c FROM babel_7411_src ORDER BY ISNULL(v4, 'abcdefgh');
GO

SELECT ISNULL(v4, 'abcdefgh') AS c, COUNT(*) FROM babel_7411_src GROUP BY ISNULL(v4, 'abcdefgh') ORDER BY 1;
GO

-- INSERT ... SELECT, temp tables and dynamic SQL
CREATE TABLE #babel_7411_tmp (c1 VARCHAR(20), c2 CHAR(10));
GO

INSERT INTO #babel_7411_tmp SELECT ISNULL(v4, 'abcdefgh'), ISNULL(c3, 'abcdef') FROM babel_7411_src;
GO

SELECT '[' + c1 + ']', '[' + c2 + ']' FROM #babel_7411_tmp ORDER BY c1;
GO

DROP TABLE #babel_7411_tmp;
GO

SELECT ISNULL(c3, v10) AS c1, COALESCE(v4, n6) AS c2 INTO #babel_7411_tmp2 FROM babel_7411_src;
GO

DROP TABLE #babel_7411_tmp2;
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
SELECT COALESCE(n5, n10) FROM babel_7411_len;
GO

SELECT COALESCE(c5, c10) FROM babel_7411_len;
GO

SELECT COALESCE(b5, b10) FROM babel_7411_len;
GO

SELECT COALESCE(b5, vb10) FROM babel_7411_len;
GO

SELECT COALESCE(vb5, vb10) FROM babel_7411_len;
GO

SELECT COALESCE(v5, v10), COALESCE(nv5, nv10), COALESCE(v5, vmax) FROM babel_7411_len;
GO

SELECT ISNULL(n3, n10) FROM babel_7411_len;
GO

SELECT ISNULL(c3, c10) FROM babel_7411_len;
GO

SELECT ISNULL(v3, v10) FROM babel_7411_len;
GO

SELECT ISNULL(b3, b10) FROM babel_7411_len;
GO

SELECT ISNULL(n3, nv10) FROM babel_7411_len;
GO

SELECT ISNULL(n3, n10) FROM babel_7411_len UNION ALL SELECT ISNULL(n10, n5) FROM babel_7411_len ORDER BY 1;
GO

SELECT COALESCE(n5, n10) FROM babel_7411_len UNION ALL SELECT COALESCE(n10, n5) FROM babel_7411_len ORDER BY 1;
GO

SELECT COALESCE(b5, b10) FROM babel_7411_len UNION ALL SELECT ISNULL(b3, b10) FROM babel_7411_len ORDER BY 1;
GO

SELECT ISNULL(v3, v10) FROM babel_7411_len UNION ALL SELECT COALESCE(v5, v10) FROM babel_7411_len ORDER BY 1;
GO

SELECT * FROM babel_7411_v3;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_v3') ORDER BY c.column_id;
GO

SELECT * FROM babel_7411_t13;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t13') ORDER BY c.column_id;
GO

-- string literal arguments take their own length
SELECT * FROM babel_7411_t14;
GO

SELECT c.name, t.name AS type, c.max_length
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t14') ORDER BY c.column_id;
GO

DECLARE @c5 CHAR(5) = NULL, @v3 VARCHAR(3) = NULL
SELECT ISNULL(NULL, 'abc'), COALESCE(@c5, 'abcdefgh'), COALESCE(@v3, 'Hello'), ISNULL(@v3, 'Hello');
GO

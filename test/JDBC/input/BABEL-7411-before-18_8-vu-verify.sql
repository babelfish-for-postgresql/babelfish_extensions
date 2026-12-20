-- Objects in this test were created on the version before the upgrade. Their
-- values are read through a MAX cast, because a stored value longer than the
-- declared length of its column breaks the TDS stream when it is returned as is.

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t1') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len, CAST(c9 AS NVARCHAR(MAX)) AS c9, DATALENGTH(c9) AS c9_len,
       CAST(c10 AS VARBINARY(MAX)) AS c10, DATALENGTH(c10) AS c10_len, CAST(c11 AS VARBINARY(MAX)) AS c11,
       DATALENGTH(c11) AS c11_len, CAST(c12 AS NVARCHAR(MAX)) AS c12, DATALENGTH(c12) AS c12_len,
       CAST(c13 AS NVARCHAR(MAX)) AS c13, DATALENGTH(c13) AS c13_len, CAST(c14 AS NVARCHAR(MAX)) AS c14,
       DATALENGTH(c14) AS c14_len
FROM babel_7411_t1 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t2') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, CAST(c2 AS NVARCHAR(MAX)) AS c2, CAST(c3 AS NVARCHAR(MAX)) AS c3, c4,
       c5, CAST(c6 AS NVARCHAR(MAX)) AS c6, CAST(c7 AS NVARCHAR(MAX)) AS c7, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       CAST(c9 AS NVARCHAR(MAX)) AS c9, CAST(c10 AS NVARCHAR(MAX)) AS c10, CAST(c11 AS NVARCHAR(MAX)) AS c11,
       CAST(c12 AS NVARCHAR(MAX)) AS c12, CAST(c13 AS NVARCHAR(MAX)) AS c13
FROM babel_7411_t2 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t3') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS VARBINARY(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len
FROM babel_7411_t3 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t4') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len, CAST(c9 AS NVARCHAR(MAX)) AS c9, DATALENGTH(c9) AS c9_len,
       CAST(c10 AS VARBINARY(MAX)) AS c10, DATALENGTH(c10) AS c10_len, CAST(c11 AS NVARCHAR(MAX)) AS c11,
       CAST(c12 AS NVARCHAR(MAX)) AS c12, DATALENGTH(c12) AS c12_len, CAST(c13 AS NVARCHAR(MAX)) AS c13,
       DATALENGTH(c13) AS c13_len, CAST(c14 AS NVARCHAR(MAX)) AS c14, DATALENGTH(c14) AS c14_len
FROM babel_7411_t4 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t5') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len
FROM babel_7411_t5 ORDER BY 1, 2;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t6') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len
FROM babel_7411_t6 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t7') ORDER BY c.column_id;
GO

SELECT id, CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len
FROM babel_7411_t7 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t8') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len
FROM babel_7411_t8 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t9') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len
FROM babel_7411_t9 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t10') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS VARBINARY(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS VARBINARY(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS VARBINARY(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS VARBINARY(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS VARBINARY(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS VARBINARY(MAX)) AS c6, DATALENGTH(c6) AS c6_len
FROM babel_7411_t10 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t11') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, CAST(c2 AS NVARCHAR(MAX)) AS c2, CAST(c3 AS NVARCHAR(MAX)) AS c3,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, CAST(c5 AS NVARCHAR(MAX)) AS c5, CAST(c6 AS NVARCHAR(MAX)) AS c6
FROM babel_7411_t11 ORDER BY 1, 2, 3, 4, 5, 6;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t12') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, CAST(c2 AS NVARCHAR(MAX)) AS c2, CAST(c3 AS NVARCHAR(MAX)) AS c3, c4,
       CAST(c5 AS NVARCHAR(MAX)) AS c5, CAST(c6 AS NVARCHAR(MAX)) AS c6
FROM babel_7411_t12 ORDER BY 1, 2, 3, 4, 5, 6;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t13') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS VARBINARY(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS VARBINARY(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS VARBINARY(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len, CAST(c9 AS VARBINARY(MAX)) AS c9, DATALENGTH(c9) AS c9_len,
       CAST(c10 AS NVARCHAR(MAX)) AS c10, DATALENGTH(c10) AS c10_len
FROM babel_7411_t13 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_t14') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len, CAST(c9 AS NVARCHAR(MAX)) AS c9, DATALENGTH(c9) AS c9_len,
       CAST(c10 AS NVARCHAR(MAX)) AS c10, DATALENGTH(c10) AS c10_len, CAST(c11 AS NVARCHAR(MAX)) AS c11,
       DATALENGTH(c11) AS c11_len, CAST(c12 AS NVARCHAR(MAX)) AS c12, DATALENGTH(c12) AS c12_len
FROM babel_7411_t14 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_len') ORDER BY c.column_id;
GO

SELECT CAST(n3 AS NVARCHAR(MAX)) AS n3, DATALENGTH(n3) AS n3_len, CAST(n5 AS NVARCHAR(MAX)) AS n5,
       DATALENGTH(n5) AS n5_len, CAST(n10 AS NVARCHAR(MAX)) AS n10, DATALENGTH(n10) AS n10_len,
       CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c10 AS NVARCHAR(MAX)) AS c10, DATALENGTH(c10) AS c10_len,
       CAST(v3 AS NVARCHAR(MAX)) AS v3, DATALENGTH(v3) AS v3_len, CAST(v5 AS NVARCHAR(MAX)) AS v5,
       DATALENGTH(v5) AS v5_len, CAST(v10 AS NVARCHAR(MAX)) AS v10, DATALENGTH(v10) AS v10_len,
       CAST(nv5 AS NVARCHAR(MAX)) AS nv5, DATALENGTH(nv5) AS nv5_len, CAST(nv10 AS NVARCHAR(MAX)) AS nv10,
       DATALENGTH(nv10) AS nv10_len, CAST(b3 AS VARBINARY(MAX)) AS b3, DATALENGTH(b3) AS b3_len,
       CAST(b5 AS VARBINARY(MAX)) AS b5, DATALENGTH(b5) AS b5_len, CAST(b10 AS VARBINARY(MAX)) AS b10,
       DATALENGTH(b10) AS b10_len, CAST(vb5 AS VARBINARY(MAX)) AS vb5, DATALENGTH(vb5) AS vb5_len,
       CAST(vb10 AS VARBINARY(MAX)) AS vb10, DATALENGTH(vb10) AS vb10_len,
       CAST(vmax AS NVARCHAR(MAX)) AS vmax, DATALENGTH(vmax) AS vmax_len
FROM babel_7411_len ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_src') ORDER BY c.column_id;
GO

SELECT id, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len, CAST(v4 AS NVARCHAR(MAX)) AS v4,
       DATALENGTH(v4) AS v4_len, CAST(n6 AS NVARCHAR(MAX)) AS n6, DATALENGTH(n6) AS n6_len,
       CAST(v10 AS NVARCHAR(MAX)) AS v10, DATALENGTH(v10) AS v10_len, CAST(u AS NVARCHAR(MAX)) AS u,
       DATALENGTH(u) AS u_len
FROM babel_7411_src ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_v1') ORDER BY c.column_id;
GO

SELECT id, CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS NVARCHAR(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len
FROM babel_7411_v1 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_v2') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS NVARCHAR(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS NVARCHAR(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS VARBINARY(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len
FROM babel_7411_v2 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10;
GO

SELECT c.name, t.name AS type, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON c.user_type_id = t.user_type_id
WHERE c.object_id = OBJECT_ID('babel_7411_v3') ORDER BY c.column_id;
GO

SELECT CAST(c1 AS NVARCHAR(MAX)) AS c1, DATALENGTH(c1) AS c1_len, CAST(c2 AS NVARCHAR(MAX)) AS c2,
       DATALENGTH(c2) AS c2_len, CAST(c3 AS VARBINARY(MAX)) AS c3, DATALENGTH(c3) AS c3_len,
       CAST(c4 AS VARBINARY(MAX)) AS c4, DATALENGTH(c4) AS c4_len, CAST(c5 AS VARBINARY(MAX)) AS c5,
       DATALENGTH(c5) AS c5_len, CAST(c6 AS NVARCHAR(MAX)) AS c6, DATALENGTH(c6) AS c6_len,
       CAST(c7 AS NVARCHAR(MAX)) AS c7, DATALENGTH(c7) AS c7_len, CAST(c8 AS NVARCHAR(MAX)) AS c8,
       DATALENGTH(c8) AS c8_len, CAST(c9 AS VARBINARY(MAX)) AS c9, DATALENGTH(c9) AS c9_len,
       CAST(c10 AS NVARCHAR(MAX)) AS c10, DATALENGTH(c10) AS c10_len
FROM babel_7411_v3 ORDER BY 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20;
GO

-- procedures and functions created before the upgrade use the new behavior
EXEC babel_7411_p1 NULL, NULL;
GO

EXEC babel_7411_p1 'ab', N'xy';
GO

SELECT dbo.babel_7411_f1(NULL), dbo.babel_7411_f1('ab');
GO

SELECT '[' + c1 + ']', '[' + c2 + ']' FROM babel_7411_f2() ORDER BY c1;
GO

EXEC babel_7411_p2;
GO

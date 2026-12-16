-- char(n): a shorter replacement is padded to n
DECLARE @c char(5) = NULL;
SELECT ISNULL(@c, '') AS r, '[' + ISNULL(@c, '') + ']' AS shown, DATALENGTH(ISNULL(@c, '')) AS len;
GO

-- varchar(n): a longer replacement is truncated to n
DECLARE @v varchar(3) = NULL;
SELECT ISNULL(@v, 'Hello') AS r, DATALENGTH(ISNULL(@v, 'Hello')) AS len;
GO

-- nchar(n) pads and nvarchar(n) truncates by characters, not bytes
DECLARE @nc nchar(5) = NULL, @nv nvarchar(3) = NULL;
SELECT '[' + ISNULL(@nc, N'ΘЖ') + ']' AS nc, '[' + ISNULL(@nv, N'ΘЖऌฒ') + ']' AS nv;
GO

-- binary(n) pads and truncates, varbinary(n) truncates
DECLARE @b binary(2) = NULL, @vb varbinary(2) = NULL;
SELECT ISNULL(@b, 0x12) AS b_pad, ISNULL(@b, 0x123456) AS b_trunc, ISNULL(@vb, 0x123456) AS vb_trunc,
       DATALENGTH(ISNULL(@b, 0x12)) AS b_pad_len;
GO

-- time(n), datetime2(n), datetimeoffset(n): the replacement is rounded to n fractional digits
DECLARE @t time(0) = NULL, @d datetime2(3) = NULL, @o datetimeoffset(3) = NULL;
SELECT ISNULL(@t, '12:34:56.765432') AS t,
       DATEPART(nanosecond, ISNULL(@d, '2024-01-02 03:04:05.123456')) AS d_ns,
       DATEPART(nanosecond, ISNULL(@o, '2024-01-02 03:04:05.123456 +05:30')) AS o_ns;
GO

-- (max) types keep the whole replacement
DECLARE @vm varchar(max) = NULL, @nm nvarchar(max) = NULL, @bm varbinary(max) = NULL;
SELECT ISNULL(@vm, 'Hello World') AS vm, ISNULL(@nm, N'ΘЖऌฒabcd') AS nm, ISNULL(@bm, 0x12345678) AS bm;
GO

-- a non-NULL first argument is returned as is
DECLARE @c char(5) = 'ab', @v varchar(3) = 'xy';
SELECT '[' + ISNULL(@c, 'Hello World') + ']' AS c, ISNULL(@v, 'Hello') AS v;
GO

-- column arguments
SELECT id, '[' + ISNULL(c5, 'x') + ']' AS c5, ISNULL(v3, 'Hello') AS v3, ISNULL(nv3, N'ΘЖऌฒ') AS nv3,
       ISNULL(vb2, 0x123456) AS vb2
FROM babel_1001_t ORDER BY id;
GO

-- a replacement computed from another column, as in GitHub issue 5115
SELECT id, ISNULL(v10, v30 + 'abcdefghijkl') AS r, DATALENGTH(ISNULL(v10, v30 + 'abcdefghijkl')) AS len
FROM babel_1001_t ORDER BY id;
GO

-- the comparison sees the truncated value
DECLARE @v varchar(3) = NULL;
SELECT CASE WHEN ISNULL(@v, 'Hello') = 'Hel' THEN 'match' ELSE 'no match' END AS r;
GO

SELECT id, '[' + c5 + ']' AS c5, v3, nv3, vb2, v10 FROM babel_1001_v ORDER BY id;
GO

SELECT CAST(c.name AS varchar(10)) AS name, CAST(t.name AS varchar(10)) AS type_name, c.max_length
FROM sys.columns c JOIN sys.types t ON t.user_type_id = c.user_type_id
WHERE c.object_id = OBJECT_ID('babel_1001_v') ORDER BY c.column_id;
GO

-- SELECT INTO stores the coerced value in a column of the first argument's type;
-- decimal(p,s) keeps its precision and scale
DECLARE @c char(5) = NULL, @v varchar(3) = NULL, @dec decimal(5,2) = NULL;
SELECT ISNULL(@c, '') AS c, ISNULL(@v, 'Hello') AS v, ISNULL(@dec, 1.5) AS dec INTO babel_1001_into;
SELECT '[' + c + ']' AS c, v, DATALENGTH(v) AS v_len FROM babel_1001_into;
SELECT CAST(c.name AS varchar(10)) AS name, CAST(t.name AS varchar(10)) AS type_name, c.max_length, c.precision, c.scale
FROM sys.columns c JOIN sys.types t ON t.user_type_id = c.user_type_id
WHERE c.object_id = OBJECT_ID('babel_1001_into') ORDER BY c.column_id;
DROP TABLE babel_1001_into;
GO

EXEC babel_1001_p;
GO

-- COALESCE takes the longest type, so nothing is truncated
DECLARE @v varchar(3) = NULL;
SELECT COALESCE(@v, 'Hello') AS r, DATALENGTH(COALESCE(@v, 'Hello')) AS len;
GO

-- an untyped NULL first argument takes the replacement's type; a typed NULL keeps its own
SELECT ISNULL(NULL, 'Hello') AS untyped, ISNULL(CAST(NULL AS varchar(3)), 'Hello') AS typed;
GO

-- result type
SELECT sql_variant_property(uuidv7(), 'BaseType')
GO

SELECT sql_variant_property(sys.uuidv7(), 'BaseType')
GO

SELECT CASE WHEN uuidv7() IS NULL THEN 'null' ELSE 'not null' END
GO

-- version nibble is 7 and variant nibble is one of 8, 9, A, B
SELECT substring(CAST(uuidv7() AS VARCHAR(36)), 15, 1)
GO

SELECT CASE WHEN substring(CAST(uuidv7() AS VARCHAR(36)), 20, 1) IN ('8', '9', 'A', 'B') THEN 'ok' ELSE 'bad' END
GO

SELECT datalength(uuidv7())
GO

-- consecutive calls are ordered
DECLARE @a UNIQUEIDENTIFIER = uuidv7(), @b UNIQUEIDENTIFIER = uuidv7()
SELECT CASE WHEN @a < @b THEN 'ordered' ELSE 'not ordered' END
GO

-- the embedded timestamp is close to the current time
DECLARE @h VARCHAR(36) = CAST(uuidv7() AS VARCHAR(36))
DECLARE @ms BIGINT = CONVERT(BIGINT, CONVERT(VARBINARY(8), '0x0000' + substring(@h, 1, 8) + substring(@h, 10, 4), 1))
SELECT CASE WHEN abs(@ms - datediff_big(ms, '1970-01-01', sysutcdatetime())) < 60000 THEN 'ok' ELSE 'bad' END
GO

-- casts round trip
DECLARE @a UNIQUEIDENTIFIER = uuidv7()
SELECT CASE WHEN CAST(CAST(@a AS VARCHAR(36)) AS UNIQUEIDENTIFIER) = @a THEN 'ok' ELSE 'bad' END,
       CASE WHEN CAST(CAST(@a AS VARBINARY(16)) AS UNIQUEIDENTIFIER) = @a THEN 'ok' ELSE 'bad' END
GO

-- rows inserted through the default are distinct and sort in insertion order
SELECT count(*), count(DISTINCT u) FROM uuidv7_vu_prepare_t1
GO

-- a new value is generated for every row of one statement
WITH n AS (SELECT 1 AS i UNION ALL SELECT i + 1 FROM n WHERE i < 50)
SELECT count(*), count(DISTINCT uuidv7()) FROM n
GO

SELECT count(*) FROM (SELECT id, row_number() OVER (ORDER BY u) AS rn FROM uuidv7_vu_prepare_t1) x WHERE id <> rn
GO

SELECT TOP 3 id FROM uuidv7_vu_prepare_t1 ORDER BY u DESC
GO

-- new rows can still be inserted
INSERT INTO uuidv7_vu_prepare_t1 DEFAULT VALUES
GO

SELECT count(*) FROM uuidv7_vu_prepare_t1
GO

-- procedure, function, view, SELECT INTO
EXEC uuidv7_vu_prepare_p1
GO

SELECT CASE WHEN dbo.uuidv7_vu_prepare_f1() IS NOT NULL THEN 'ok' END
GO

SELECT CASE WHEN u IS NOT NULL THEN 'ok' END FROM uuidv7_vu_prepare_v1
GO

SELECT sql_variant_property(u, 'BaseType') FROM uuidv7_vu_prepare_t2
GO

-- the function takes no arguments
SELECT uuidv7(1)
GO

-- a user-defined dbo.uuidv7 is called by an unqualified call, sys.uuidv7() still reaches the built-in one
CREATE FUNCTION dbo.uuidv7() RETURNS INT AS BEGIN RETURN 42 END
GO

SELECT uuidv7()
GO

SELECT dbo.uuidv7()
GO

SELECT sql_variant_property(sys.uuidv7(), 'BaseType')
GO

DROP FUNCTION dbo.uuidv7
GO

SELECT sql_variant_property(uuidv7(), 'BaseType')
GO

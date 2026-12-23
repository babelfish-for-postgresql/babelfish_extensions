-- The session's date order decides how CAST and CONVERT without a style read
-- date strings
SET DATEFORMAT dmy
GO

SELECT * FROM set_dateformat_v ORDER BY id
GO

SET DATEFORMAT mdy
GO

SELECT * FROM set_dateformat_v ORDER BY id
GO

SET DATEFORMAT ymd
GO

SELECT CAST('2026/01/02' AS DATE), CONVERT(DATETIME, '2026-01-02'), CAST('26/01/02' AS DATE)
GO

-- Under ymd, CONVERT without a style reads a year at the end of the string as
-- month, day, year, for every type and separator
SELECT CONVERT(DATE, '01/02/2026'), CONVERT(DATETIME2, '01/02/2026'), CONVERT(DATETIMEOFFSET, '01/02/2026'),
	CONVERT(TIME, '01/02/2026'), CONVERT(DATETIME, '01/02/2026'), CONVERT(SMALLDATETIME, '01/02/2026')
GO

SELECT CONVERT(DATE, '01-02-2026'), CONVERT(DATETIME2, '01.02.2026'), CONVERT(DATETIMEOFFSET, '01-02-2026'),
	CONVERT(TIME, '01.02.2026'), CONVERT(DATETIME, '01-02-2026'), CONVERT(SMALLDATETIME, '01.02.2026')
GO

SELECT CONVERT(DATE, '01/02/2026 10:30:15'), CONVERT(DATETIME2, '01/02/2026 10:30:15'),
	CONVERT(DATETIMEOFFSET, '01/02/2026 10:30:15 +01:00'), CONVERT(TIME, '01/02/2026 10:30:15'),
	CONVERT(DATETIME, '01/02/2026 10:30:15'), CONVERT(SMALLDATETIME, '01/02/2026 10:30:15')
GO

SELECT CONVERT(DATE, '12/31/2026'), CONVERT(DATETIME2, '12-31-2026'), CONVERT(DATETIMEOFFSET, '12.31.2026')
GO

DECLARE @s VARCHAR(30) = '03/04/2026'
SELECT CONVERT(DATE, @s), CONVERT(DATETIME2, @s), CONVERT(DATETIMEOFFSET, @s), CONVERT(TIME, @s)
GO

-- A year at the start of the string, or a style, is not affected
SELECT CONVERT(DATE, '2026/01/02'), CONVERT(DATETIME2, '26/01/02'), CONVERT(DATE, '01/02/2026', 103),
	CONVERT(DATETIME2, '01.02.2026', 104)
GO

-- CAST, implicit conversions, TRY_CAST and ISDATE read it the same way
SELECT CAST('01/02/2026' AS DATE), CAST('01/02/2026' AS DATETIME), CAST('01/02/2026' AS DATETIME2),
	CAST('01/02/2026' AS SMALLDATETIME), CAST('01/02/2026' AS DATETIMEOFFSET), CAST('01/02/2026 10:30' AS TIME)
GO

SELECT TRY_CAST('01/02/2026' AS DATE), TRY_CAST('01/02/2026' AS DATETIME), ISDATE('01/02/2026'), DATEPART(month, '01/02/2026')
GO

DECLARE @d DATE = '01/02/2026', @s VARCHAR(30) = '01-02-2026', @n NVARCHAR(30) = N'01.02.2026', @c CHAR(20) = '01/02/2026'
SELECT @d, CAST(@s AS DATE), CAST(@n AS DATETIME2), CAST(@c AS DATE)
GO

-- A year with two digits is still read first
SELECT CAST('26/01/02' AS DATE), CAST('26/01/02' AS DATETIME), CAST('26-1-2' AS DATETIME2),
	CAST('26.01.02' AS SMALLDATETIME), CAST('26/01/02' AS DATETIMEOFFSET), CAST('26/01/02 10:30' AS TIME)
GO

SELECT TRY_CAST('26/01/02' AS DATE), TRY_CAST('26/13/02' AS DATE), TRY_CAST('26/01/02' AS DATETIME),
	ISDATE('26/01/02'), ISDATE('26/13/02'), ISDATE(''), DATENAME(month, '26/01/02')
GO

DECLARE @d DATE = '01/02/03', @s VARCHAR(30) = '01/02/03 10:30', @n NVARCHAR(30) = N'01/02/03'
SELECT @d, CAST(@s AS DATE), CAST(@s AS DATETIME2), CAST(@n AS DATETIME)
GO

-- CHAR and NCHAR, which PG converts with its own input functions otherwise
DECLARE @c CHAR(20) = '26/01/02 10:30', @n NCHAR(20) = N'26/01/02 10:30', @d DATE
SET @d = @c
SELECT @d, CAST(@c AS DATE), CAST(@n AS DATE), TRY_CAST(@c AS DATE), CAST(@n AS TIME), CAST(@c AS DATETIME)
GO

-- A month name, or no separators, doesn't depend on the order
SELECT CAST('Jan 2 2026' AS DATE), CAST('2 Jan 26' AS DATETIME), CAST('20260102' AS DATE), CAST('260102' AS DATETIME)
GO

-- Partition boundaries are read the same way
CREATE PARTITION FUNCTION set_dateformat_pf (DATE) AS RANGE RIGHT FOR VALUES ('01/02/2026', '26/06/01')
GO

SELECT v.boundary_id, CAST(v.value AS DATE) AS boundary
FROM sys.partition_range_values v JOIN sys.partition_functions f ON f.function_id = v.function_id
WHERE f.name = 'set_dateformat_pf' ORDER BY v.boundary_id
GO

DROP PARTITION FUNCTION set_dateformat_pf
GO

-- Every date and time type follows it
SET DATEFORMAT dmy
GO

SELECT CAST('01/02/2026' AS DATE), CAST('01/02/2026' AS DATETIME), CAST('01/02/2026' AS DATETIME2),
	CAST('01/02/2026' AS SMALLDATETIME), CAST('01/02/2026 10:00 +01:00' AS DATETIMEOFFSET)
GO

-- So do implicit conversions and functions taking a date string
SELECT DATEPART(month, '01/02/2026'), ISDATE('13/02/2026'), ISDATE('02/13/2026')
GO

DECLARE @d DATE = '13/02/2026'
SELECT @d
GO

-- Unseparated dates are always ymd
SELECT CAST('20260102' AS DATE)
GO

-- Objects created before the SET follow it too
SELECT dbo.set_dateformat_f('01/02/2026')
GO

EXEC set_dateformat_p '01/02/2026'
GO

SET DATEFORMAT mdy
GO

-- The value can be upper case, quoted or a variable
SET DATEFORMAT DMY
GO

SELECT CAST('01/02/2026' AS DATE)
GO

SET DATEFORMAT 'ymd'
GO

SELECT CAST('2026/01/02' AS DATE)
GO

DECLARE @f VARCHAR(10) = 'dmy'
SET DATEFORMAT @f
SELECT CAST('01/02/2026' AS DATE)
GO

SET DATEFORMAT mdy
GO

-- A SET inside a procedure or EXEC() is reverted when it returns
EXEC set_dateformat_p_dmy '01/02/2026'
SELECT CAST('01/02/2026' AS DATE) AS after_proc
GO

EXEC('SET DATEFORMAT dmy; SELECT CAST(''01/02/2026'' AS DATE) AS inside_exec')
SELECT CAST('01/02/2026' AS DATE) AS after_exec
GO

EXEC sp_executesql N'SELECT CAST(@s AS DATE) AS sp_executesql_dmy', N'@s VARCHAR(30)', '01/02/2026'
GO

-- It is not undone by ROLLBACK
BEGIN TRAN
SET DATEFORMAT dmy
ROLLBACK
SELECT CAST('01/02/2026' AS DATE) AS after_rollback
GO

SET DATEFORMAT mdy
GO

-- A cached plan is parsed again when the date order changes
EXEC set_dateformat_p_literal
GO

SET DATEFORMAT dmy
GO

EXEC set_dateformat_p_literal
GO

-- So is a statement in a loop, including when the order goes back to one it
-- had before
DECLARE @i INT = 0, @f VARCHAR(3);
WHILE @i < 5
BEGIN
	SET @f = CASE @i WHEN 0 THEN 'mdy' WHEN 1 THEN 'dmy' WHEN 2 THEN 'ymd' WHEN 3 THEN 'dmy' ELSE 'mdy' END;
	SET DATEFORMAT @f;
	SELECT @f AS dateformat, CAST('01/02/03' AS DATE) AS cast_date, CONVERT(DATE, '01/02/03') AS convert_date;
	SET @i += 1;
END
GO

-- A literal that is not valid in the new order raises its error each time the
-- procedure runs with that order, and the procedure works again with an order
-- it is valid in
SET DATEFORMAT dmy
EXEC set_dateformat_p_reparse
GO

SET DATEFORMAT mdy
EXEC set_dateformat_p_reparse
GO

SET DATEFORMAT ymd
EXEC set_dateformat_p_reparse
GO

SET DATEFORMAT mdy
EXEC set_dateformat_p_reparse
GO

EXEC set_dateformat_p_reparse
GO

SET DATEFORMAT dmy
EXEC set_dateformat_p_reparse
GO

SET DATEFORMAT mdy
GO

-- A procedure that is parsed again for another reason, such as ALTER TABLE,
-- is parsed with the date order at that time
EXEC set_dateformat_p_ddl
GO

SET DATEFORMAT dmy
GO

ALTER TABLE set_dateformat_t_ddl ADD b INT
GO

EXEC set_dateformat_p_ddl
GO

SET DATEFORMAT mdy
EXEC set_dateformat_p_ddl
GO

SET DATEFORMAT ymd
GO

ALTER TABLE set_dateformat_t_ddl DROP COLUMN b
GO

EXEC set_dateformat_p_ddl
GO

SET DATEFORMAT dmy
EXEC set_dateformat_p_ddl
GO

SET DATEFORMAT mdy
EXEC set_dateformat_p_ddl
GO

-- The order set inside a procedure does not reach the statements around the
-- call, whether they were parsed before or after it
DECLARE @i INT = 0
WHILE @i < 3
BEGIN
	SELECT 'before' AS who, CAST('01/02/2026' AS DATE) AS cast_date, CONVERT(DATETIME, '01/02/2026') AS convert_datetime
	EXEC set_dateformat_p_scope
	SELECT 'after' AS who, CAST('01/02/2026' AS DATE) AS cast_date, CONVERT(DATETIME, '01/02/2026') AS convert_datetime
	SET @i += 1
END
GO

SET DATEFORMAT ymd
GO

SELECT 'before' AS who, CAST('2026/01/02' AS DATE) AS cast_date, CONVERT(DATE, '01/02/03') AS convert_date
EXEC set_dateformat_p_scope
SELECT 'after' AS who, CAST('2026/01/02' AS DATE) AS cast_date, CONVERT(DATE, '01/02/03') AS convert_date
GO

SET DATEFORMAT mdy
GO

-- Invalid values raise error 2741, which ends only the statement
SET DATEFORMAT abc
GO

SET DATEFORMAT 'xyz'
GO

DECLARE @f VARCHAR(10) = 'Nope'
SET DATEFORMAT @f
SELECT CAST('01/02/2026' AS DATE) AS after_error
GO

BEGIN TRY
	SET DATEFORMAT dmyx
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER(), ERROR_MESSAGE()
END CATCH
GO

-- So does a NULL variable, caught or not, and the date order stays as it was
SET DATEFORMAT dmy
GO

DECLARE @f VARCHAR(10) = NULL
BEGIN TRY
	SET DATEFORMAT @f
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER(), ERROR_MESSAGE()
END CATCH
SELECT CAST('01/02/2026' AS DATE) AS after_caught
GO

DECLARE @f VARCHAR(10) = NULL
SET DATEFORMAT @f
SELECT 'same batch' AS batch, CAST('01/02/2026' AS DATE) AS after_uncaught
GO

SELECT 'next batch' AS batch, CAST('01/02/2026' AS DATE) AS after_uncaught
GO

SET DATEFORMAT mdy
GO

-- While escape_hatch_session_settings is ignore, ydm, myd and dym leave the
-- order as it was, for CAST and CONVERT
SET DATEFORMAT ydm
GO

SELECT CAST('01/02/2026' AS DATETIME), CONVERT(DATETIME, '01/02/2026'), CONVERT(DATE, '01/02/2026')
GO

SET DATEFORMAT dmy
GO

SET DATEFORMAT myd
GO

SELECT CAST('01/02/2026' AS DATETIME), CONVERT(DATETIME, '01/02/2026'), CONVERT(DATE, '01/02/2026')
GO

SET DATEFORMAT dym
GO

SELECT CAST('01/02/2026' AS DATETIME), CONVERT(DATETIME, '01/02/2026'), CONVERT(DATE, '01/02/2026')
GO

SET DATEFORMAT mdy
GO

-- With the escape hatch set to strict they raise an error instead, and the
-- date order stays as it was
EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_session_settings', 'strict'
GO

SET DATEFORMAT ydm
GO

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_session_settings', 'ignore'
GO

SELECT CAST('01/02/2026' AS DATE)
GO

-- Styles fix the order, so PERSISTED computed columns and filtered indexes that
-- use them give the same result under every DATEFORMAT
CREATE TABLE set_dateformat_t_style (id INT, s103 VARCHAR(30), s121 VARCHAR(30), d DATE,
	c103 AS CONVERT(DATE, s103, 103) PERSISTED, c121 AS CONVERT(DATETIME, s121, 121) PERSISTED)
GO

-- Only the rows from 1 February on are in the index and have to be unique
CREATE UNIQUE INDEX set_dateformat_i_style ON set_dateformat_t_style (id) WHERE d >= CONVERT(DATE, '01/02/2026', 103)
GO

SET DATEFORMAT mdy
INSERT INTO set_dateformat_t_style (id, s103, s121, d)
VALUES (1, '01/02/2026', '2026-01-02 10:30:15.123', '2026-01-15'), (1, '31/12/2026', '2026-12-31 23:59:59.997', '2026-02-15')
GO

SET DATEFORMAT dmy
INSERT INTO set_dateformat_t_style (id, s103, s121, d)
VALUES (2, '01/02/2026', '2026-01-02 10:30:15.123', '2026-01-15'), (2, '31/12/2026', '2026-12-31 23:59:59.997', '2026-02-15')
GO

-- A second row from 1 February on is a duplicate, under either order
BEGIN TRY
	INSERT INTO set_dateformat_t_style (id, s103, s121, d) VALUES (2, '02/03/2026', '2026-03-02 00:00:00.000', '2026-03-01')
END TRY
BEGIN CATCH
	SELECT CASE WHEN ERROR_NUMBER() IN (2601, 2627) THEN 'duplicate key' ELSE 'error ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) END AS dmy
END CATCH
GO

SET DATEFORMAT mdy
BEGIN TRY
	INSERT INTO set_dateformat_t_style (id, s103, s121, d) VALUES (1, '02/03/2026', '2026-03-02 00:00:00.000', '2026-03-01')
END TRY
BEGIN CATCH
	SELECT CASE WHEN ERROR_NUMBER() IN (2601, 2627) THEN 'duplicate key' ELSE 'error ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) END AS mdy
END CATCH
GO

-- The values are the same under dmy and mdy
SET DATEFORMAT dmy
SELECT id, c103, c121 FROM set_dateformat_t_style ORDER BY id, d
SELECT id, d FROM set_dateformat_t_style WHERE d >= CONVERT(DATE, '01/02/2026', 103) ORDER BY id
GO

SET DATEFORMAT mdy
SELECT id, c103, c121 FROM set_dateformat_t_style ORDER BY id, d
SELECT id, d FROM set_dateformat_t_style WHERE d >= CONVERT(DATE, '01/02/2026', 103) ORDER BY id
GO

DROP TABLE set_dateformat_t_style
GO

-- Without a style, a filtered index keeps the order it was created with.  One
-- from before an upgrade gets the order Babelfish used then, mdy, so the row
-- from 15 January that the prepare file added is in both indexes, and a second
-- one is a duplicate under either order.
SET DATEFORMAT dmy
BEGIN TRY
	INSERT INTO set_dateformat_t_filter VALUES (1, 2, '2026-01-20')
END TRY
BEGIN CATCH
	SELECT CASE WHEN ERROR_NUMBER() IN (2601, 2627) THEN 'duplicate key' ELSE 'error ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) END AS cast_dmy
END CATCH
GO

BEGIN TRY
	INSERT INTO set_dateformat_t_filter VALUES (2, 1, '2026-01-20')
END TRY
BEGIN CATCH
	SELECT CASE WHEN ERROR_NUMBER() IN (2601, 2627) THEN 'duplicate key' ELSE 'error ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) END AS convert_dmy
END CATCH
GO

INSERT INTO set_dateformat_t_filter VALUES (3, 3, '2026-01-20')
GO

SET DATEFORMAT mdy
BEGIN TRY
	INSERT INTO set_dateformat_t_filter VALUES (3, 4, '2026-01-25')
END TRY
BEGIN CATCH
	SELECT CASE WHEN ERROR_NUMBER() IN (2601, 2627) THEN 'duplicate key' ELSE 'error ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) END AS cast_mdy
END CATCH
GO

SELECT id, d FROM set_dateformat_t_filter WHERE d >= N'01/02/2026' ORDER BY id
SELECT id, d FROM set_dateformat_t_filter WHERE d >= CONVERT(DATE, '01/02/2026') ORDER BY id
GO

SET DATEFORMAT dmy
SELECT id, d FROM set_dateformat_t_filter WHERE d >= N'01/02/2026' ORDER BY id
SELECT id, d FROM set_dateformat_t_filter WHERE d >= CONVERT(DATE, '01/02/2026') ORDER BY id
GO

-- A date string in a DEFAULT, a CHECK constraint or the default of a parameter
-- is read with the date order of the session that uses it
CREATE TABLE set_dateformat_t_stored (id INT, d DATE DEFAULT '01/02/2026', dt DATETIME DEFAULT '01/02/2026 10:30',
	dt2 DATETIME2(3) DEFAULT CAST('01/02/2026' AS DATETIME2(3)), iso DATE DEFAULT '2026-02-01',
	CONSTRAINT set_dateformat_ck CHECK (d <> '02/01/2026'))
GO

CREATE PROCEDURE set_dateformat_p_default @d DATE = '01/02/2026', @s VARCHAR(20) = '01/02/2026' AS SELECT @d AS d, @s AS s
GO

CREATE FUNCTION set_dateformat_f_default (@d DATE = '01/02/2026') RETURNS DATE AS BEGIN RETURN @d END
GO

INSERT INTO set_dateformat_t_stored (id) VALUES (1)
EXEC set_dateformat_p_default
SELECT dbo.set_dateformat_f_default(DEFAULT) AS f
GO

SET DATEFORMAT mdy
GO

INSERT INTO set_dateformat_t_stored (id) VALUES (2)
EXEC set_dateformat_p_default
SELECT dbo.set_dateformat_f_default(DEFAULT) AS f
GO

SELECT * FROM set_dateformat_t_stored ORDER BY id
GO

-- The CHECK constraint rejects 1 February under mdy, and 2 January under dmy
BEGIN TRY
	INSERT INTO set_dateformat_t_stored (id, d) VALUES (3, '2026-02-01')
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER() AS mdy
END CATCH
GO

SET DATEFORMAT dmy
BEGIN TRY
	INSERT INTO set_dateformat_t_stored (id, d) VALUES (3, '2026-01-02')
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER() AS dmy
END CATCH
GO

-- Only a string that depends on the date order is kept as a string
SELECT c.name, d.definition FROM sys.default_constraints d
JOIN sys.columns c ON c.object_id = d.parent_object_id AND c.column_id = d.parent_column_id
WHERE d.parent_object_id = OBJECT_ID('set_dateformat_t_stored') ORDER BY c.column_id
GO

DROP FUNCTION set_dateformat_f_default
DROP PROCEDURE set_dateformat_p_default
DROP TABLE set_dateformat_t_stored
GO

-- A prepared statement follows the date order of each execution, for a literal
-- in the statement as well as for a parameter
SET DATEFORMAT mdy
GO

prepst#!#SELECT CAST('01/02/2026' AS DATE) AS literal, CONVERT(DATE, ?) AS param#!#VARCHAR|-|s|-|01/02/2026
GO

SET DATEFORMAT dmy
GO

prepst#!#exec#!#VARCHAR|-|s|-|01/02/2026
GO

SET DATEFORMAT mdy
GO

prepst#!#exec#!#VARCHAR|-|s|-|01/02/2026
GO

-- ydm is ignored, so the order stays ymd
SET DATEFORMAT ymd
GO

prepst#!#SELECT CAST('2026/01/02' AS DATETIME) AS literal, CONVERT(DATETIME, ?) AS param#!#VARCHAR|-|s|-|2026/01/02
GO

SET DATEFORMAT ydm
GO

prepst#!#exec#!#VARCHAR|-|s|-|2026/01/02
GO

SET DATEFORMAT mdy
GO

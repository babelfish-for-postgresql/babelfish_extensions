-- DIFFERENT CASES TO CHECK DATATYPES
-- Exact Numerics
SELECT * FROM hb77a82_forjson_datatypes_vu_v_numerics
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_bit
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_money
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_smallmoney
GO

-- Approximate numerics
SELECT * FROM hb77a82_forjson_datatypes_vu_v_approx_numerics
GO

-- Date and time
SELECT * FROM hb77a82_forjson_datatypes_vu_v_time_date
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_smalldatetime
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_datetime
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_datetime2
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_datetimeoffset
GO

-- Character strings
SELECT * FROM hb77a82_forjson_datatypes_vu_v_strings
GO

-- Unicode character strings
SELECT * FROM hb77a82_forjson_datatypes_vu_v_unicode_strings
GO

-- NULL datetime and datetimeoffset

SELECT * FROM hb77a82_forjson_datatypes_vu_v_nulldatetime
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_nullsmalldatetime
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_nulldatetime2
GO

SELECT * FROM hb77a82_forjson_datatypes_vu_v_nulldatetimeoffset
GO

-- NULL money and smallmoney with INCLUDE_NULL_VALUES
CREATE TABLE #forjson_datatypes_null_money (id int, amoney money, asmallmoney smallmoney)
INSERT INTO #forjson_datatypes_null_money VALUES (1, NULL, NULL), (2, 1.50, 2.75)
GO

SELECT * FROM #forjson_datatypes_null_money ORDER BY id FOR JSON PATH, INCLUDE_NULL_VALUES
GO

SELECT * FROM #forjson_datatypes_null_money ORDER BY id FOR JSON AUTO, INCLUDE_NULL_VALUES
GO

SELECT (SELECT CAST(NULL AS smallmoney) AS asmallmoney FOR JSON PATH, INCLUDE_NULL_VALUES) AS c1
GO

DROP TABLE #forjson_datatypes_null_money
GO

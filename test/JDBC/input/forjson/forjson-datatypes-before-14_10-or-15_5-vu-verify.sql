-- DIFFERENT CASES TO CHECK DATATYPES
-- Exact Numerics
SELECT * FROM hb4db53_forjson_datatypes_vu_v_numerics
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_bit
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_money
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_smallmoney
GO

-- Approximate numerics
SELECT * FROM hb4db53_forjson_datatypes_vu_v_approx_numerics
GO

-- Date and time
SELECT * FROM hb4db53_forjson_datatypes_vu_v_time_date
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_smalldatetime
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_datetime
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_datetime2
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_datetimeoffset
GO

-- Character strings
SELECT * FROM hb4db53_forjson_datatypes_vu_v_strings
GO

-- Unicode character strings
SELECT * FROM hb4db53_forjson_datatypes_vu_v_unicode_strings
GO

-- NULL datetime and datetimeoffset

SELECT * FROM hb4db53_forjson_datatypes_vu_v_nulldatetime
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_nullsmalldatetime
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_nulldatetime2
GO

SELECT * FROM hb4db53_forjson_datatypes_vu_v_nulldatetimeoffset
GO
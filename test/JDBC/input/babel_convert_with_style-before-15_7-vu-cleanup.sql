DROP TABLE h5ab805_money_style_conversion_test;
GO

DROP TABLE h5ab805_smallmoney_style_conversion_test;
GO

DROP VIEW h5ab805_money_style_test_v1;
GO

DROP VIEW h5ab805_money_style_test_v2;
GO

DROP VIEW h5ab805_money_style_test_v3;
GO

DROP VIEW h5ab805_money_style_test_v4;
GO

DROP VIEW h5ab805_money_style_test_v5;
GO

DROP VIEW h5ab805_smallmoney_style_test_v1;
GO

DROP VIEW h5ab805_smallmoney_style_test_v2;
GO

DROP VIEW h5ab805_smallmoney_style_test_v3;
GO

DROP VIEW h5ab805_smallmoney_style_test_v4;
GO

DROP VIEW h5ab805_smallmoney_style_test_v5;
GO

DROP PROCEDURE h5ab805_money_style_test_p1;
GO

DROP PROCEDURE h5ab805_money_style_test_p2;
GO

DROP PROCEDURE h5ab805_money_style_test_p3;
GO

DROP PROCEDURE h5ab805_money_style_test_p4;
GO

DROP PROCEDURE h5ab805_money_style_test_p5;
GO

DROP PROCEDURE h5ab805_smallmoney_style_test_p1;
GO

DROP PROCEDURE h5ab805_smallmoney_style_test_p2;
GO

DROP PROCEDURE h5ab805_smallmoney_style_test_p3;
GO

DROP PROCEDURE h5ab805_smallmoney_style_test_p4;
GO

DROP PROCEDURE h5ab805_smallmoney_style_test_p5;
GO

--datetime, date, time style conversion test cleanup
DROP TABLE h5ab805_datetime_style_conversion_test;
GO

DROP TABLE h5ab805_date_style_conversion_test;
GO

DROP TABLE h5ab805_time_style_conversion_test;
GO

DROP VIEW h5ab805_datetime_style_test_v1;
GO

DROP VIEW h5ab805_datetime_style_test_v2;
GO

DROP VIEW h5ab805_datetime_style_test_v3;
GO

DROP VIEW h5ab805_date_style_test_v1;
GO

DROP VIEW h5ab805_date_style_test_v2;
GO

DROP VIEW h5ab805_time_style_test_v1;
GO

DROP PROCEDURE h5ab805_datetime_style_test_p1;
GO

DROP PROCEDURE h5ab805_date_style_test_p1;
GO

DROP PROCEDURE h5ab805_time_style_test_p1;
GO

DROP PROCEDURE h5ab805_convert_money_range;
GO

DROP PROCEDURE h5ab805_convert_datetime_range;
GO

DROP PROCEDURE h5ab805_test_convert_with_style_all_types;
GO

-- Drop views
DROP VIEW h5ab805_money_smallmoney_conversions;
GO

DROP VIEW h5ab805_datetime_date_time_conversions;
GO

DROP VIEW h5ab805_string_conversions;
GO

-- Drop tables
DROP TABLE h5ab805_money_smallmoney_table;
GO

DROP TABLE h5ab805_datetime_date_time_data;
GO

DROP TABLE h5ab805_negative_decimal_style_test;
GO

DROP TABLE h5ab805_edge_style_test;
GO

DROP TABLE h5ab805_combined_conversion_test;
GO

DROP TABLE h5ab805_null_overflow_test;
GO

DROP TABLE h5ab805_char_conversion_test;
GO

-- Drop user-defined types
DROP TYPE h5ab805_MoneyRange;
GO

DROP TYPE h5ab805_DateTimeRange;
GO

DROP PROCEDURE h5ab805_test_all_conversions;
GO
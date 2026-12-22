DROP TABLE h66f16d_money_style_conversion_test;
GO

DROP TABLE h66f16d_smallmoney_style_conversion_test;
GO

DROP VIEW h66f16d_money_style_test_v1;
GO

DROP VIEW h66f16d_money_style_test_v2;
GO

DROP VIEW h66f16d_money_style_test_v3;
GO

DROP VIEW h66f16d_money_style_test_v4;
GO

DROP VIEW h66f16d_money_style_test_v5;
GO

DROP VIEW h66f16d_smallmoney_style_test_v1;
GO

DROP VIEW h66f16d_smallmoney_style_test_v2;
GO

DROP VIEW h66f16d_smallmoney_style_test_v3;
GO

DROP VIEW h66f16d_smallmoney_style_test_v4;
GO

DROP VIEW h66f16d_smallmoney_style_test_v5;
GO

DROP PROCEDURE h66f16d_money_style_test_p1;
GO

DROP PROCEDURE h66f16d_money_style_test_p2;
GO

DROP PROCEDURE h66f16d_money_style_test_p3;
GO

DROP PROCEDURE h66f16d_money_style_test_p4;
GO

DROP PROCEDURE h66f16d_money_style_test_p5;
GO

DROP PROCEDURE h66f16d_smallmoney_style_test_p1;
GO

DROP PROCEDURE h66f16d_smallmoney_style_test_p2;
GO

DROP PROCEDURE h66f16d_smallmoney_style_test_p3;
GO

DROP PROCEDURE h66f16d_smallmoney_style_test_p4;
GO

DROP PROCEDURE h66f16d_smallmoney_style_test_p5;
GO

--datetime, date, time style conversion test cleanup
DROP TABLE h66f16d_datetime_style_conversion_test;
GO

DROP TABLE h66f16d_date_style_conversion_test;
GO

DROP TABLE h66f16d_time_style_conversion_test;
GO

DROP VIEW h66f16d_datetime_style_test_v1;
GO

DROP VIEW h66f16d_datetime_style_test_v2;
GO

DROP VIEW h66f16d_datetime_style_test_v3;
GO

DROP VIEW h66f16d_date_style_test_v1;
GO

DROP VIEW h66f16d_date_style_test_v2;
GO

DROP VIEW h66f16d_time_style_test_v1;
GO

DROP PROCEDURE h66f16d_datetime_style_test_p1;
GO

DROP PROCEDURE h66f16d_date_style_test_p1;
GO

DROP PROCEDURE h66f16d_time_style_test_p1;
GO

DROP PROCEDURE h66f16d_convert_money_range;
GO

DROP PROCEDURE h66f16d_convert_datetime_range;
GO

DROP PROCEDURE h66f16d_test_convert_with_style_all_types;
GO

-- Drop views
DROP VIEW h66f16d_money_smallmoney_conversions;
GO

DROP VIEW h66f16d_datetime_date_time_conversions;
GO

DROP VIEW h66f16d_string_conversions;
GO

-- Drop tables
DROP TABLE h66f16d_money_smallmoney_table;
GO

DROP TABLE h66f16d_datetime_date_time_data;
GO

DROP TABLE h66f16d_negative_decimal_style_test;
GO

DROP TABLE h66f16d_edge_style_test;
GO

DROP TABLE h66f16d_combined_conversion_test;
GO

DROP TABLE h66f16d_null_overflow_test;
GO

DROP TABLE h66f16d_char_conversion_test;
GO

-- Drop user-defined types
DROP TYPE h66f16d_MoneyRange;
GO

DROP TYPE h66f16d_DateTimeRange;
GO

DROP PROCEDURE h66f16d_test_all_conversions;
GO
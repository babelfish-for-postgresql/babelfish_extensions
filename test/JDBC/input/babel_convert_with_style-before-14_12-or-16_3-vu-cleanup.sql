DROP TABLE hfe5014_money_style_conversion_test;
GO

DROP TABLE hfe5014_smallmoney_style_conversion_test;
GO

DROP VIEW hfe5014_money_style_test_v1;
GO

DROP VIEW hfe5014_money_style_test_v2;
GO

DROP VIEW hfe5014_money_style_test_v3;
GO

DROP VIEW hfe5014_money_style_test_v4;
GO

DROP VIEW hfe5014_money_style_test_v5;
GO

DROP VIEW hfe5014_smallmoney_style_test_v1;
GO

DROP VIEW hfe5014_smallmoney_style_test_v2;
GO

DROP VIEW hfe5014_smallmoney_style_test_v3;
GO

DROP VIEW hfe5014_smallmoney_style_test_v4;
GO

DROP VIEW hfe5014_smallmoney_style_test_v5;
GO

DROP PROCEDURE hfe5014_money_style_test_p1;
GO

DROP PROCEDURE hfe5014_money_style_test_p2;
GO

DROP PROCEDURE hfe5014_money_style_test_p3;
GO

DROP PROCEDURE hfe5014_money_style_test_p4;
GO

DROP PROCEDURE hfe5014_money_style_test_p5;
GO

DROP PROCEDURE hfe5014_smallmoney_style_test_p1;
GO

DROP PROCEDURE hfe5014_smallmoney_style_test_p2;
GO

DROP PROCEDURE hfe5014_smallmoney_style_test_p3;
GO

DROP PROCEDURE hfe5014_smallmoney_style_test_p4;
GO

DROP PROCEDURE hfe5014_smallmoney_style_test_p5;
GO

--datetime, date, time style conversion test cleanup
DROP TABLE hfe5014_datetime_style_conversion_test;
GO

DROP TABLE hfe5014_date_style_conversion_test;
GO

DROP TABLE hfe5014_time_style_conversion_test;
GO

DROP VIEW hfe5014_datetime_style_test_v1;
GO

DROP VIEW hfe5014_datetime_style_test_v2;
GO

DROP VIEW hfe5014_datetime_style_test_v3;
GO

DROP VIEW hfe5014_date_style_test_v1;
GO

DROP VIEW hfe5014_date_style_test_v2;
GO

DROP VIEW hfe5014_time_style_test_v1;
GO

DROP PROCEDURE hfe5014_datetime_style_test_p1;
GO

DROP PROCEDURE hfe5014_date_style_test_p1;
GO

DROP PROCEDURE hfe5014_time_style_test_p1;
GO

DROP PROCEDURE hfe5014_convert_money_range;
GO

DROP PROCEDURE hfe5014_convert_datetime_range;
GO

DROP PROCEDURE hfe5014_test_convert_with_style_all_types;
GO

-- Drop views
DROP VIEW hfe5014_money_smallmoney_conversions;
GO

DROP VIEW hfe5014_datetime_date_time_conversions;
GO

DROP VIEW hfe5014_string_conversions;
GO

-- Drop tables
DROP TABLE hfe5014_money_smallmoney_table;
GO

DROP TABLE hfe5014_datetime_date_time_data;
GO

DROP TABLE hfe5014_negative_decimal_style_test;
GO

DROP TABLE hfe5014_edge_style_test;
GO

DROP TABLE hfe5014_combined_conversion_test;
GO

DROP TABLE hfe5014_null_overflow_test;
GO

DROP TABLE hfe5014_char_conversion_test;
GO

-- Drop user-defined types
DROP TYPE hfe5014_MoneyRange;
GO

DROP TYPE hfe5014_DateTimeRange;
GO

DROP PROCEDURE hfe5014_test_all_conversions;
GO
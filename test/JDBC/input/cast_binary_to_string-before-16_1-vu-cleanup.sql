-- Drop views
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_cast', 'V') IS NOT NULL DROP VIEW hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_cast;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_try_cast', 'V') IS NOT NULL DROP VIEW hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_try_cast;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_convert', 'V') IS NOT NULL DROP VIEW hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_convert;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_try_convert', 'V') IS NOT NULL DROP VIEW hfe1a44_test_bin_str_conversion.hfe1a44_v_utf8_try_convert;
GO

-- Drop procedures
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_cast', 'P') IS NOT NULL DROP PROCEDURE hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_cast;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_try_cast', 'P') IS NOT NULL DROP PROCEDURE hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_try_cast;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_convert', 'P') IS NOT NULL DROP PROCEDURE hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_convert;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_try_convert', 'P') IS NOT NULL DROP PROCEDURE hfe1a44_test_bin_str_conversion.hfe1a44_p_utf16_try_convert;
GO

-- Drop functions
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_case_char6', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_case_char6;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_case_varchar6', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_case_varchar6;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_truncation_char2', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_truncation_char2;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_ascii_char5', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_ascii_char5;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_mixed_char5', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_mixed_char5;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_empty_char3', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_edge_empty_char3;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_f_perf_large_char10', 'IF') IS NOT NULL DROP FUNCTION hfe1a44_test_bin_str_conversion.hfe1a44_f_perf_large_char10;
GO

-- Drop tables
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_varbinary_crash_test_utf8', 'U') IS NOT NULL DROP TABLE hfe1a44_test_bin_str_conversion.hfe1a44_varbinary_crash_test_utf8;
GO
IF OBJECT_ID('hfe1a44_test_bin_str_conversion.hfe1a44_varbinary_crash_test_utf16le', 'U') IS NOT NULL DROP TABLE hfe1a44_test_bin_str_conversion.hfe1a44_varbinary_crash_test_utf16le;
GO

-- (Optional) Drop schema if empty
IF NOT EXISTS (SELECT 1 FROM sys.objects WHERE schema_id = SCHEMA_ID('hfe1a44_test_bin_str_conversion'))
BEGIN
    EXEC('DROP SCHEMA hfe1a44_test_bin_str_conversion');
END
GO
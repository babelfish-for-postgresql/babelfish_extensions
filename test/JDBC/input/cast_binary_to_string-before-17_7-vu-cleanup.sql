-- Drop views
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_v_utf8_cast', 'V') IS NOT NULL DROP VIEW h30429a_test_bin_str_conversion.h30429a_v_utf8_cast;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_v_utf8_try_cast', 'V') IS NOT NULL DROP VIEW h30429a_test_bin_str_conversion.h30429a_v_utf8_try_cast;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_v_utf8_convert', 'V') IS NOT NULL DROP VIEW h30429a_test_bin_str_conversion.h30429a_v_utf8_convert;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_v_utf8_try_convert', 'V') IS NOT NULL DROP VIEW h30429a_test_bin_str_conversion.h30429a_v_utf8_try_convert;
GO

-- Drop procedures
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_p_utf16_cast', 'P') IS NOT NULL DROP PROCEDURE h30429a_test_bin_str_conversion.h30429a_p_utf16_cast;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_p_utf16_try_cast', 'P') IS NOT NULL DROP PROCEDURE h30429a_test_bin_str_conversion.h30429a_p_utf16_try_cast;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_p_utf16_convert', 'P') IS NOT NULL DROP PROCEDURE h30429a_test_bin_str_conversion.h30429a_p_utf16_convert;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_p_utf16_try_convert', 'P') IS NOT NULL DROP PROCEDURE h30429a_test_bin_str_conversion.h30429a_p_utf16_try_convert;
GO

-- Drop functions
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_case_char6', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_case_char6;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_case_varchar6', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_case_varchar6;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_edge_truncation_char2', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_edge_truncation_char2;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_edge_ascii_char5', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_edge_ascii_char5;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_edge_mixed_char5', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_edge_mixed_char5;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_edge_empty_char3', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_edge_empty_char3;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_f_perf_large_char10', 'IF') IS NOT NULL DROP FUNCTION h30429a_test_bin_str_conversion.h30429a_f_perf_large_char10;
GO

-- Drop tables
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_varbinary_crash_test_utf8', 'U') IS NOT NULL DROP TABLE h30429a_test_bin_str_conversion.h30429a_varbinary_crash_test_utf8;
GO
IF OBJECT_ID('h30429a_test_bin_str_conversion.h30429a_varbinary_crash_test_utf16le', 'U') IS NOT NULL DROP TABLE h30429a_test_bin_str_conversion.h30429a_varbinary_crash_test_utf16le;
GO

-- (Optional) Drop schema if empty
IF NOT EXISTS (SELECT 1 FROM sys.objects WHERE schema_id = SCHEMA_ID('h30429a_test_bin_str_conversion'))
BEGIN
    EXEC('DROP SCHEMA h30429a_test_bin_str_conversion');
END
GO
SELECT * FROM h30429a_test_bin_str_conversion.h30429a_v_utf8_cast ORDER BY id;
GO

EXEC h30429a_test_bin_str_conversion.h30429a_p_utf16_cast;
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_v_utf8_try_cast ORDER BY id;
GO

EXEC h30429a_test_bin_str_conversion.h30429a_p_utf16_try_cast;
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_v_utf8_convert ORDER BY id;
GO

EXEC h30429a_test_bin_str_conversion.h30429a_p_utf16_convert;
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_v_utf8_try_convert ORDER BY id;
GO

EXEC h30429a_test_bin_str_conversion.h30429a_p_utf16_try_convert;
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_case_char6();
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_case_varchar6();
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_edge_truncation_char2();
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_edge_ascii_char5();
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_edge_mixed_char5();
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_edge_empty_char3();
GO

SELECT * FROM h30429a_test_bin_str_conversion.h30429a_f_perf_large_char10();
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_v_varbinary_cast ORDER BY id;
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_v_binary_cast ORDER BY id;
GO

EXEC hd535a1_test_str_bin_conversion.hd535a1_p_varbinary_try_cast;
GO

EXEC hd535a1_test_str_bin_conversion.hd535a1_p_binary_try_cast;
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_v_varbinary_convert ORDER BY id;
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_v_binary_convert ORDER BY id;
GO

EXEC hd535a1_test_str_bin_conversion.hd535a1_p_varbinary_try_convert;
GO

EXEC hd535a1_test_str_bin_conversion.hd535a1_p_binary_try_convert;
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_f_s2vb_nvarchar_emoji();
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_f_s2vb_char13_spaces();
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_f_s2bin_nchar13_bin32();
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_f_s2bin_varchar_overflow8();
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_f_s2bin_nvarchar_overflow3();
GO

SELECT * FROM hd535a1_test_str_bin_conversion.hd535a1_f_s2bin_try_compare();
GO

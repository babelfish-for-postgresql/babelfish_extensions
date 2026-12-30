SELECT * FROM h271521_cast_text_to_varbinary_1;
GO
SELECT * FROM h271521_conv_text_to_varbinary_1;
GO
SELECT * FROM h271521_cast_text_to_varbinary_2;
GO
SELECT * FROM h271521_conv_text_to_varbinary_2;
GO

SELECT * FROM h271521_cast_text_to_binary_1;
GO
SELECT * FROM h271521_conv_text_to_binary_1;
GO
SELECT * FROM h271521_cast_text_to_binary_2;
GO
SELECT * FROM h271521_conv_text_to_binary_2;
GO

EXEC h271521_p_text_to_varbinary_reg;
GO
EXEC h271521_p_text_to_varbinary_uni;
GO
EXEC h271521_p_text_to_binary_reg;
GO
EXEC h271521_p_text_to_binary_uni;
GO

SELECT * FROM h271521_f_text_to_varbinary_reg();
GO
SELECT * FROM h271521_f_text_to_varbinary_uni();
GO
SELECT * FROM h271521_f_text_to_binary_reg();
GO
SELECT * FROM h271521_f_text_to_binary_uni();
GO

SELECT * FROM h271521_cast_text_to_varbinary_hw_1;
GO
SELECT * FROM h271521_conv_text_to_varbinary_hw_1;
GO
SELECT * FROM h271521_cast_text_to_varbinary_hw_2;
GO
SELECT * FROM h271521_conv_text_to_varbinary_hw_2;
GO
SELECT * FROM h271521_cast_text_to_binary_hw_1;
GO
SELECT * FROM h271521_conv_text_to_binary_hw_1;
GO
SELECT * FROM h271521_cast_text_to_binary_hw_2;
GO
SELECT * FROM h271521_conv_text_to_binary_hw_2;
GO

EXEC h271521_p_text_to_varbinary_reg_hw;
GO
EXEC h271521_p_text_to_varbinary_uni_hw;
GO
EXEC h271521_p_text_to_binary_reg_hw;
GO
EXEC h271521_p_text_to_binary_uni_hw;
GO

SELECT * FROM h271521_f_text_to_varbinary_reg_hw();
GO
SELECT * FROM h271521_f_text_to_varbinary_uni_hw();
GO
SELECT * FROM h271521_f_text_to_binary_reg_hw();
GO
SELECT * FROM h271521_f_text_to_binary_uni_hw();
GO

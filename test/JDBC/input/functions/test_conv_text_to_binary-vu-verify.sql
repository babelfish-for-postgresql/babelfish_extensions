SELECT * FROM he91667_cast_text_to_varbinary_1;
GO
SELECT * FROM he91667_conv_text_to_varbinary_1;
GO
SELECT * FROM he91667_cast_text_to_varbinary_2;
GO
SELECT * FROM he91667_conv_text_to_varbinary_2;
GO

SELECT * FROM he91667_cast_text_to_binary_1;
GO
SELECT * FROM he91667_conv_text_to_binary_1;
GO
SELECT * FROM he91667_cast_text_to_binary_2;
GO
SELECT * FROM he91667_conv_text_to_binary_2;
GO

EXEC he91667_p_text_to_varbinary_reg;
GO
EXEC he91667_p_text_to_varbinary_uni;
GO
EXEC he91667_p_text_to_binary_reg;
GO
EXEC he91667_p_text_to_binary_uni;
GO

SELECT * FROM he91667_f_text_to_varbinary_reg();
GO
SELECT * FROM he91667_f_text_to_varbinary_uni();
GO
SELECT * FROM he91667_f_text_to_binary_reg();
GO
SELECT * FROM he91667_f_text_to_binary_uni();
GO

SELECT * FROM he91667_cast_text_to_varbinary_hw_1;
GO
SELECT * FROM he91667_conv_text_to_varbinary_hw_1;
GO
SELECT * FROM he91667_cast_text_to_varbinary_hw_2;
GO
SELECT * FROM he91667_conv_text_to_varbinary_hw_2;
GO
SELECT * FROM he91667_cast_text_to_binary_hw_1;
GO
SELECT * FROM he91667_conv_text_to_binary_hw_1;
GO
SELECT * FROM he91667_cast_text_to_binary_hw_2;
GO
SELECT * FROM he91667_conv_text_to_binary_hw_2;
GO

EXEC he91667_p_text_to_varbinary_reg_hw;
GO
EXEC he91667_p_text_to_varbinary_uni_hw;
GO
EXEC he91667_p_text_to_binary_reg_hw;
GO
EXEC he91667_p_text_to_binary_uni_hw;
GO

SELECT * FROM he91667_f_text_to_varbinary_reg_hw();
GO
SELECT * FROM he91667_f_text_to_varbinary_uni_hw();
GO
SELECT * FROM he91667_f_text_to_binary_reg_hw();
GO
SELECT * FROM he91667_f_text_to_binary_uni_hw();
GO

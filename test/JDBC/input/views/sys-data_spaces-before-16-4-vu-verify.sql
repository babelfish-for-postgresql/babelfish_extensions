SELECT * FROM sys.data_spaces
GO

SELECT * FROM h0b5311_sys_data_spaces_vu_prepare_view
GO

EXEC h0b5311_sys_data_spaces_vu_prepare_proc
GO

SELECT dbo.h0b5311_sys_data_spaces_vu_prepare_func()
GO
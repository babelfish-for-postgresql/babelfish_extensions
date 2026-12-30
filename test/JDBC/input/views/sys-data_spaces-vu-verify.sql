SELECT * FROM sys.data_spaces
GO

SELECT * FROM hd867ba_sys_data_spaces_vu_prepare_view
GO

EXEC hd867ba_sys_data_spaces_vu_prepare_proc
GO

SELECT dbo.hd867ba_sys_data_spaces_vu_prepare_func()
GO
USE master
GO

SELECT * FROM sys.filegroups
GO

SELECT * FROM h6ba800_sys_filegroups_vu_prepare_view
GO

EXEC h6ba800_sys_filegroups_vu_prepare_proc
GO

SELECT dbo.h6ba800_sys_filegroups_vu_prepare_func()
GO

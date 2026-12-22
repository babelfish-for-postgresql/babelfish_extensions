USE master
GO

SELECT * FROM sys.filegroups
GO

SELECT * FROM h80491a_sys_filegroups_vu_prepare_view
GO

EXEC h80491a_sys_filegroups_vu_prepare_proc
GO

SELECT dbo.h80491a_sys_filegroups_vu_prepare_func()
GO

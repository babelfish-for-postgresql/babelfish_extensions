USE master
GO

CREATE VIEW h80491a_sys_filegroups_vu_prepare_view AS
SELECT * FROM sys.filegroups
GO

CREATE PROC h80491a_sys_filegroups_vu_prepare_proc AS
SELECT * FROM sys.filegroups
GO

CREATE FUNCTION dbo.h80491a_sys_filegroups_vu_prepare_func()
RETURNS INT
AS
BEGIN
RETURN (SELECT COUNT(*) FROM sys.filegroups)
END
GO
CREATE DATABASE he726d9_sys_sysdatabases_vu_prepare_db
GO

CREATE VIEW he726d9_sys_sysdatabases_vu_prepare_view
AS
SELECT name, cmptlevel 
FROM sys.sysdatabases 
WHERE name LIKE 'he726d9_sys_sysdatabases_vu_prepare_db%'
ORDER BY name
GO

CREATE PROC he726d9_sys_sysdatabases_vu_prepare_proc
AS
SELECT name, cmptlevel 
FROM sys.sysdatabases 
WHERE name LIKE 'he726d9_sys_sysdatabases_vu_prepare_db%'
ORDER BY name
GO

CREATE FUNCTION he726d9_sys_sysdatabases_vu_prepare_func()
RETURNS INT
AS
BEGIN
RETURN (SELECT COUNT(*) FROM sys.sysdatabases WHERE name LIKE 'he726d9_sys_sysdatabases_vu_prepare_db%')
END
GO

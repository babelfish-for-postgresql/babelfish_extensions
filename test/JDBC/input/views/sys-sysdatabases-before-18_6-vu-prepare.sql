CREATE DATABASE hd9db7b_sys_sysdatabases_vu_prepare_db
GO

CREATE VIEW hd9db7b_sys_sysdatabases_vu_prepare_view
AS
SELECT name, cmptlevel 
FROM sys.sysdatabases 
WHERE name LIKE 'hd9db7b_sys_sysdatabases_vu_prepare_db%'
ORDER BY name
GO

CREATE PROC hd9db7b_sys_sysdatabases_vu_prepare_proc
AS
SELECT name, cmptlevel 
FROM sys.sysdatabases 
WHERE name LIKE 'hd9db7b_sys_sysdatabases_vu_prepare_db%'
ORDER BY name
GO

CREATE FUNCTION hd9db7b_sys_sysdatabases_vu_prepare_func()
RETURNS INT
AS
BEGIN
RETURN (SELECT COUNT(*) FROM sys.sysdatabases WHERE name LIKE 'hd9db7b_sys_sysdatabases_vu_prepare_db%')
END
GO

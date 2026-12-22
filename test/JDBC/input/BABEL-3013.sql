CREATE DATABASE h9db035_db1
GO
USE h9db035_db1
GO
CREATE LOGIN h9db035_johndoe with password='Babel123'
GO
CREATE USER h9db035_johndoe
GO
CREATE TABLE t(a int, b int)
GO

-- Grant select and check table
GRANT SELECT(a) on t to h9db035_johndoe
GO

-- test sp_column_privileges
EXEC sp_column_privileges 't'
GO
-- test sp_table_privileges
EXEC sp_table_privileges 't'
GO

-- cleanup
DROP TABLE t
GO
USE master
GO
DROP DATABASE h9db035_db1
GO
DROP LOGIN h9db035_johndoe
GO

-- Tests for db level collation
CREATE DATABASE h9db035_db1 COLLATE BBF_Unicode_CP1_CI_AI
GO
USE h9db035_db1
GO
CREATE LOGIN h9db035_johndoe with password='Babel123'
GO
CREATE USER h9db035_johndoe
GO
CREATE TABLE t(a int, b int)
GO

-- Grant select and check table
GRANT SELECT(a) on t to h9db035_johndoe
GO

-- test sp_column_privileges
EXEC sp_column_privileges 't'
GO
-- test sp_table_privileges
EXEC sp_table_privileges 't'
GO

-- cleanup
DROP TABLE t
GO
USE master
GO
DROP DATABASE h9db035_db1
GO
DROP LOGIN h9db035_johndoe
GO

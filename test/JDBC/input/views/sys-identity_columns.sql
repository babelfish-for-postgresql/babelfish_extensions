DROP TABLE IF EXISTS sys_identity_columns
go

CREATE TABLE sys_identity_columns (c1 int, c2 int IDENTITY(1,1))
go

SELECT seed_value, increment_value, last_value FROM sys.identity_columns WHERE object_id = object_id('sys_identity_columns');
go

SELECT COUNT(*) FROM sys.identity_columns WHERE object_id = object_id('sys_identity_columns');
go

CREATE DATABASE h8cc53c_db1
go

USE h8cc53c_db1
go

-- should not be visible here
SELECT COUNT(*) FROM sys.identity_columns WHERE object_id = object_id('sys_identity_columns');
go

USE master
go

DROP TABLE IF EXISTS sys_identity_columns
go

DROP DATABASE h8cc53c_db1
go

CREATE DATABASE h8cc53c_db1 COLLATE BBF_Unicode_CP1_CI_AI
go

USE h8cc53c_db1
go

-- should not be visible here
SELECT COUNT(*) FROM sys.identity_columns WHERE object_id = object_id('sys_identity_columns');
go

USE master
go

DROP TABLE IF EXISTS sys_identity_columns
go

DROP DATABASE h8cc53c_db1
go


CREATE DATABASE h19227b_db1;
GO

USE h19227b_db1;
GO

CREATE LOGIN h19227b_login1 WITH PASSWORD = '123';
GO

ALTER LOGIN h19227b_login1 disable;
GO

SELECT is_disabled FROM sys.server_principals WHERE name = 'h19227b_login1';
GO

ALTER LOGIN h19227b_login1 enable;
GO

USE MASTER;
GO

DROP DATABASE h19227b_db1;
GO

DROP LOGIN h19227b_login1;
GO

-- Tests for db level collation
CREATE DATABASE h19227b_db1 COLLATE BBF_Unicode_CP1_CI_AI;
GO

USE h19227b_db1;
GO

CREATE LOGIN h19227b_login1 WITH PASSWORD = '123';
GO

ALTER LOGIN h19227b_login1 disable;
GO

SELECT is_disabled FROM sys.server_principals WHERE name = 'h19227b_login1';
GO

ALTER LOGIN h19227b_login1 enable;
GO

USE MASTER;
GO

DROP DATABASE h19227b_db1;
GO

DROP LOGIN h19227b_login1;
GO

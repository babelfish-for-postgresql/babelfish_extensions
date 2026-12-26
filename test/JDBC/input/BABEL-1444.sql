-- parallel_query_expected
-- single_db_mode_expected
USE MASTER;
GO

DECLARE @usr CHAR(30)
DECLARE @cur_usr CHAR(30)
SET @usr = user
SET @cur_usr = current_user
SELECT 'user: '+ @usr
SELECT 'current_user: '+ @cur_usr
GO

CREATE TABLE dbo.h85b329_t1
(id INT IDENTITY(100, 1) NOT NULL,
 description VARCHAR(30) NOT NULL,
 usr VARCHAR(30) NOT NULL DEFAULT USER,
 cur_usr VARCHAR(30) NOT NULL DEFAULT CURRENT_USER);
GO

INSERT INTO dbo.h85b329_t1 (description) VALUES ('Orange');
INSERT INTO dbo.h85b329_t1 (description) VALUES ('Blue');
INSERT INTO dbo.h85b329_t1 (description, usr) VALUES ('Green', 'Bob');
INSERT INTO dbo.h85b329_t1 (description, cur_usr) VALUES ('Purple', 'Alice');
INSERT INTO dbo.h85b329_t1 (description, usr, cur_usr) VALUES ('Red', 'Mike', 'Dave');
GO

SELECT * FROM dbo.h85b329_t1 ORDER BY id;  
GO

DROP TABLE dbo.h85b329_t1;
GO

-- Test properties after USE
CREATE DATABASE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

USE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Error: Test DROP
DROP DATABASE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Test DROP when using another database
USE MASTER;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

DROP DATABASE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Test CREATE
CREATE DATABASE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Clean up
DROP DATABASE h85b329_db1;
GO

-- Tests for db level collation
-- Test properties after USE
CREATE DATABASE h85b329_db1 COLLATE BBF_Unicode_CP1_CI_AI;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

USE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Error: Test DROP
DROP DATABASE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Test DROP when using another database
USE MASTER;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

DROP DATABASE h85b329_db1;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Test CREATE
CREATE DATABASE h85b329_db1 COLLATE BBF_Unicode_CP1_CI_AI;
GO

SELECT current_setting('role');
GO
SELECT current_setting('search_path');
GO
SELECT session_user, current_user, user;
GO
SELECT user_name();
GO

-- Clean up
DROP DATABASE h85b329_db1;
GO

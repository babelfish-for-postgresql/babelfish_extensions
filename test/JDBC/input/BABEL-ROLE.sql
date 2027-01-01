SELECT DB_NAME()
GO

-- Test CREATE ROLE
CREATE ROLE he1a798_test1
GO

SELECT rolname, type, orig_username, database_name
FROM sys.babelfish_authid_user_ext
WHERE orig_username = 'he1a798_test1'
GO

SELECT name, type_desc
FROM sys.database_principals
WHERE name = 'he1a798_test1'
GO

-- Test database principal uniqueness
-- should fail
CREATE ROLE he1a798_test1
GO

CREATE LOGIN he1a798_test1 WITH PASSWORD = 'abc';
GO

-- should fail
CREATE USER he1a798_test1
GO

CREATE LOGIN he1a798_test2 WITH PASSWORD = 'abc';
GO

CREATE USER he1a798_test2
GO

-- should fail
CREATE ROLE he1a798_test2
GO

-- Test database principal uniqueness in a new database
CREATE DATABASE he1a798_db1
GO

USE he1a798_db1
GO

SELECT DB_NAME()
GO

CREATE ROLE he1a798_test1
GO

CREATE ROLE he1a798_test2
GO

CREATE PROC babel_user_ext AS
BEGIN
	SELECT rolname, type, orig_username, database_name
	FROM sys.babelfish_authid_user_ext
	WHERE orig_username LIKE 'he1a798_test%'
	ORDER BY rolname, orig_username
END
GO

CREATE PROC babel_db_principal AS
BEGIN
	SELECT name, type_desc
	FROM sys.database_principals
	WHERE name LIKE 'he1a798_test%'
	ORDER BY name
END
GO

CREATE PROC babel_role_members AS
BEGIN
	SELECT dp1.name AS RoleName, dp1.type AS RoleType,
		   dp2.name AS MemberName, dp2.type AS MemberType
	FROM sys.database_role_members AS drm
	INNER JOIN sys.database_principals AS dp1
	ON drm.role_principal_id = dp1.principal_id
	INNER JOIN sys.database_principals AS dp2
	ON drm.member_principal_id = dp2.principal_id
	ORDER BY dp1.name, dp2.name
END
GO

-- Expect to see roles master_test1, db1_test1, db1_test2
-- and user master_test2
EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

-- Test ALTER ROLE
-- Add role as member
ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test2
GO

-- Add user as member
CREATE LOGIN he1a798_test3 WITH PASSWORD = 'abc'
GO

CREATE USER he1a798_test3
GO

ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test3
GO

CREATE LOGIN he1a798_test4 WITH PASSWORD = 'abc'
GO

-- Add login as member, should fail
ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test4
GO

-- Add itself as member, should fail
ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test1
GO

-- Cross member, should fail
ALTER ROLE he1a798_test2 ADD MEMBER he1a798_test1
GO

-- Add special principals as member, should fail
ALTER ROLE he1a798_test1 ADD MEMBER dbo
GO

ALTER ROLE he1a798_test1 ADD MEMBER db_owner
GO

-- Add/drop member to db_owner, should fail before full support
ALTER ROLE db_owner ADD MEMBER he1a798_test1
GO

ALTER ROLE db_owner DROP MEMBER he1a798_test1
GO

CREATE USER he1a798_test4
GO

ALTER ROLE he1a798_test2 ADD MEMBER he1a798_test4
GO

-- Expect to see roles master_test1, db1_test1, db1_test2
-- and users master_test2, db1_test3, db1_test4
EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

EXEC babel_role_members
GO

-- Role renaming
ALTER ROLE he1a798_test1 WITH NAME = he1a798_test1_new
GO

EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

EXEC babel_role_members
GO

-- Drop role from member
ALTER ROLE he1a798_test1_new DROP MEMBER he1a798_test2
GO

-- Drop user from member
ALTER ROLE he1a798_test1_new DROP MEMBER he1a798_test3
GO

-- Expect to see roles master_test1, db1_test1_new, db1_test2
-- and users master_test2, db1_test3
EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

EXEC babel_role_members
GO

-- Test DROP ROLE
DROP USER he1a798_test3
GO

DROP USER he1a798_test4
GO

DROP ROLE he1a798_test2
GO

DROP ROLE he1a798_test1_new
GO

DROP PROC babel_user_ext
GO

DROP PROC babel_db_principal
GO

DROP PROC babel_role_members
GO

USE master
GO

DROP USER he1a798_test2
GO

DROP ROLE he1a798_test1
GO

DROP LOGIN he1a798_test1
GO

DROP LOGIN he1a798_test2
GO

DROP LOGIN he1a798_test3
GO

DROP LOGIN he1a798_test4
GO

DROP DATABASE he1a798_db1
GO

-- Check if catalog is cleaned up
SELECT rolname, type, orig_username, database_name
FROM sys.babelfish_authid_user_ext
WHERE orig_username LIKE 'he1a798_test%'
GO

SELECT rolname, type 
FROM sys.babelfish_authid_login_ext
WHERE rolname LIKE 'he1a798_test%'
GO

SELECT DB_NAME()
GO

-- Test CREATE ROLE
CREATE ROLE he1a798_test1
GO

SELECT rolname, type, orig_username, database_name
FROM sys.babelfish_authid_user_ext
WHERE orig_username = 'he1a798_test1'
GO

SELECT name, type_desc
FROM sys.database_principals
WHERE name = 'he1a798_test1'
GO

-- Test database principal uniqueness
-- should fail
CREATE ROLE he1a798_test1
GO

CREATE LOGIN he1a798_test1 WITH PASSWORD = 'abc';
GO

-- should fail
CREATE USER he1a798_test1
GO

CREATE LOGIN he1a798_test2 WITH PASSWORD = 'abc';
GO

CREATE USER he1a798_test2
GO

-- should fail
CREATE ROLE he1a798_test2
GO

-- Test database principal uniqueness in a new database
CREATE DATABASE he1a798_db1 COLLATE bbf_unicode_cp1_ci_ai;
GO

USE he1a798_db1
GO

SELECT DB_NAME()
GO

CREATE ROLE he1a798_test1
GO

CREATE ROLE he1a798_test2
GO

CREATE PROC babel_user_ext AS
BEGIN
	SELECT rolname, type, orig_username, database_name
	FROM sys.babelfish_authid_user_ext
	WHERE orig_username LIKE 'he1a798_test%'
	ORDER BY rolname, orig_username
END
GO

CREATE PROC babel_db_principal AS
BEGIN
	SELECT name, type_desc
	FROM sys.database_principals
	WHERE name LIKE 'he1a798_test%'
	ORDER BY name
END
GO

CREATE PROC babel_role_members AS
BEGIN
	SELECT dp1.name AS RoleName, dp1.type AS RoleType,
		   dp2.name AS MemberName, dp2.type AS MemberType
	FROM sys.database_role_members AS drm
	INNER JOIN sys.database_principals AS dp1
	ON drm.role_principal_id = dp1.principal_id
	INNER JOIN sys.database_principals AS dp2
	ON drm.member_principal_id = dp2.principal_id
	ORDER BY dp1.name, dp2.name
END
GO

-- Expect to see roles master_test1, db1_test1, db1_test2
-- and user master_test2
EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

-- Test ALTER ROLE
-- Add role as member
ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test2
GO

-- Add user as member
CREATE LOGIN he1a798_test3 WITH PASSWORD = 'abc'
GO

CREATE USER he1a798_test3
GO

ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test3
GO

CREATE LOGIN he1a798_test4 WITH PASSWORD = 'abc'
GO

-- Add login as member, should fail
ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test4
GO

-- Add itself as member, should fail
ALTER ROLE he1a798_test1 ADD MEMBER he1a798_test1
GO

-- Cross member, should fail
ALTER ROLE he1a798_test2 ADD MEMBER he1a798_test1
GO

-- Add special principals as member, should fail
ALTER ROLE he1a798_test1 ADD MEMBER dbo
GO

ALTER ROLE he1a798_test1 ADD MEMBER db_owner
GO

-- Add/drop member to db_owner, should fail before full support
ALTER ROLE db_owner ADD MEMBER he1a798_test1
GO

ALTER ROLE db_owner DROP MEMBER he1a798_test1
GO

CREATE USER he1a798_test4
GO

ALTER ROLE he1a798_test2 ADD MEMBER he1a798_test4
GO

-- Expect to see roles master_test1, db1_test1, db1_test2
-- and users master_test2, db1_test3, db1_test4
EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

EXEC babel_role_members
GO

-- Role renaming
ALTER ROLE he1a798_test1 WITH NAME = he1a798_test1_new
GO

EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

EXEC babel_role_members
GO

-- Drop role from member
ALTER ROLE he1a798_test1_new DROP MEMBER he1a798_test2
GO

-- Drop user from member
ALTER ROLE he1a798_test1_new DROP MEMBER he1a798_test3
GO

-- Expect to see roles master_test1, db1_test1_new, db1_test2
-- and users master_test2, db1_test3
EXEC babel_user_ext
GO

EXEC babel_db_principal
GO

EXEC babel_role_members
GO

-- Test DROP ROLE
DROP USER he1a798_test3
GO

DROP USER he1a798_test4
GO

DROP ROLE he1a798_test2
GO

DROP ROLE he1a798_test1_new
GO

DROP PROC babel_user_ext
GO

DROP PROC babel_db_principal
GO

DROP PROC babel_role_members
GO

USE master
GO

DROP USER he1a798_test2
GO

DROP ROLE he1a798_test1
GO

DROP LOGIN he1a798_test1
GO

DROP LOGIN he1a798_test2
GO

DROP LOGIN he1a798_test3
GO

DROP LOGIN he1a798_test4
GO

DROP DATABASE he1a798_db1
GO

--Drop user when user has some permissions
create database he1a798_mydb
go
use he1a798_mydb
go
create login babel_role_login with password = '123'
go
create user babel_role_user for login babel_role_login
go
create table t_role(a int)
go
grant select on t_role to babel_role_user
go
drop user babel_role_user
go
drop login babel_role_login
go
drop table t_role
go
use master
GO
drop database he1a798_mydb
GO
-- Case: when user is granted with some permissions over schema
create schema role_sch1
go
create login babel_role_login with password = '123'
go
create user babel_role_user for login babel_role_login
go
grant select on schema::sch1 to babel_role_user
go
drop user babel_role_user
go
drop login babel_role_login
go
drop schema role_sch1
go
-- Check if catalog is cleaned up
SELECT rolname, type, orig_username, database_name
FROM sys.babelfish_authid_user_ext
WHERE orig_username LIKE 'he1a798_test%'
GO

SELECT rolname, type 
FROM sys.babelfish_authid_login_ext
WHERE rolname LIKE 'he1a798_test%'
GO

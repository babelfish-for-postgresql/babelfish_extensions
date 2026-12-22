-- single_db_mode_expected
SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'db_owner');
GO

CREATE DATABASE h11fdc4_db1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'db_owner');
GO

CREATE LOGIN h11fdc4_login1 WITH PASSWORD = '123';
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_login1');
GO

CREATE LOGIN login2 WITH PASSWORD = 'abc';
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'login2');
GO

DROP LOGIN h11fdc4_login1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_login1');
GO

DROP LOGIN login2;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'login2');
GO

DROP DATABASE h11fdc4_db1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'db_owner');
GO

-- test multi-db mode
CREATE DATABASE h11fdc4_db1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_db_owner');
GO

CREATE DATABASE h11fdc4_db2;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_db_owner');
GO

DROP DATABASE h11fdc4_db1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_db_owner');
GO

DROP DATABASE h11fdc4_db2;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_db_owner');
GO
CREATE DATABASE h11fdc4_db1 COLLATE BBF_Unicode_CP1_CI_AI;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'db_owner');
GO

CREATE LOGIN h11fdc4_login1 WITH PASSWORD = '123';
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_login1');
GO

CREATE LOGIN login2 WITH PASSWORD = 'abc';
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'login2');
GO

DROP LOGIN h11fdc4_login1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_login1');
GO

DROP LOGIN login2;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'login2');
GO

DROP DATABASE h11fdc4_db1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'db_owner');
GO

-- test multi-db mode
CREATE DATABASE h11fdc4_db1 COLLATE BBF_Unicode_CP1_CI_AI;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_db_owner');
GO

CREATE DATABASE h11fdc4_db2 COLLATE BBF_Unicode_CP1_CI_AI;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_db_owner');
GO

DROP DATABASE h11fdc4_db1;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db1_db_owner');
GO

DROP DATABASE h11fdc4_db2;
GO

SELECT COUNT(*) FROM pg_auth_members
WHERE roleid = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_guest')
AND "member" = (SELECT oid FROM pg_roles WHERE rolname = 'h11fdc4_db2_db_owner');
GO


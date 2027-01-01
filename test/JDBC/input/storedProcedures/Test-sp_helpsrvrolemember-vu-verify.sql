SET NOCOUNT ON
GO

INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember
GO

SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END) FROM test_sp_helpsrvrolemember_tbl
-- a where clause which keeps only jdbc_user and the members added by this testcase
-- the logins of other tests are not listed
WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%'
GO

TRUNCATE TABLE test_sp_helpsrvrolemember_tbl
GO

ALTER SERVER ROLE sysadmin ADD MEMBER test_sp_helpsrvrolemember_login
GO

INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'sysadmin'
GO

SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END) FROM test_sp_helpsrvrolemember_tbl
WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%'
GO

TRUNCATE TABLE test_sp_helpsrvrolemember_tbl
GO

ALTER SERVER ROLE sysadmin DROP MEMBER test_sp_helpsrvrolemember_login
GO

INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'sysadmin'
GO

SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END) FROM test_sp_helpsrvrolemember_tbl
WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%'
GO

TRUNCATE TABLE test_sp_helpsrvrolemember_tbl
GO

INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember '     sysadmin'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember '     sysadmin    '
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'sysadmin    '
GO

SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END) FROM test_sp_helpsrvrolemember_tbl
WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%'
GO

TRUNCATE TABLE test_sp_helpsrvrolemember_tbl
GO

INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember '     serveradmin'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember '     serveradmin    '
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'serveradmin    '
GO

SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END) FROM test_sp_helpsrvrolemember_tbl
WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%'
GO

TRUNCATE TABLE test_sp_helpsrvrolemember_tbl
GO

INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'serveradmin'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'SetupAdmin'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'SECURITYADMIN'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'processadmin'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'dbcreator'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'diskadmin'
GO
INSERT INTO test_sp_helpsrvrolemember_tbl (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember 'bulkadmin'
GO

SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END) FROM test_sp_helpsrvrolemember_tbl
-- a where clause which keeps only jdbc_user and the members added by this testcase
-- the logins of other tests are not listed
WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%'
GO

EXEC sp_helpsrvrolemember 'error'
GO
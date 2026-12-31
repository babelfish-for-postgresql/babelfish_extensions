CREATE LOGIN h7d38f2_tester WITH PASSWORD = '12121212';
GO

CREATE USER h7d38f2_test_user FOR LOGIN h7d38f2_tester;
GO

SELECT suser_sname(sid) from database_principals where name = 'h7d38f2_test_user';
GO

DROP USER h7d38f2_test_user;
GO

DROP LOGIN h7d38f2_tester;
GO

CREATE PROC test_sp_helpsrvrolemember_proc @rolename AS sys.SYSNAME = NULL
AS
BEGIN
	DECLARE @tmp_sp_helpsrvrolemember TABLE(ServerRole sys.SYSNAME,
											MemberName sys.SYSNAME,
											MemberSID sys.VARBINARY(85));
	SET NOCOUNT ON;
	INSERT INTO @tmp_sp_helpsrvrolemember (ServerRole, MemberName, MemberSID) EXEC sp_helpsrvrolemember @rolename;
	SET NOCOUNT OFF;
	SELECT ServerRole, MemberName, (CASE WHEN MemberSID IS NULL THEN 0 ELSE 1 END)
	FROM @tmp_sp_helpsrvrolemember
	WHERE MemberName = 'jdbc_user' OR MemberName LIKE 'test_sp_helpsrvrolemember%';
END
GO

CREATE LOGIN test_sp_helpsrvrolemember_login WITH PASSWORD='123'
GO

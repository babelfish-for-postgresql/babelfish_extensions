USE master
go

select * from sys.syscharsets;
go

select * from dbo.SySChaRSets;
go

CREATE DATABASE h537b49_DB1;
GO

-- In case of cross-db, syscharsets should also exist in dbo schema
SELECT * FROM h537b49_db1.sys.SySChaRSets;
GO

SELECT * FROM h537b49_db1.dbo.SySChaRSets;
GO

DROP DATABASE h537b49_DB1;
GO

CREATE DATABASE h537b49_DB1 COLLATE bbf_unicode_cp1_ci_ai;
GO

-- In case of cross-db, syscharsets should also exist in dbo schema
SELECT * FROM h537b49_db1.sys.SySChaRSets;
GO

SELECT * FROM h537b49_db1.dbo.SySChaRSets;
GO

DROP DATABASE h537b49_DB1;
GO

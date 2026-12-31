-- Drop Views
DROP VIEW IF EXISTS dbo.h2ca373_RoundMultipleTypesView;
GO
DROP VIEW IF EXISTS dbo.h2ca373_TestRoundView;
GO
DROP VIEW IF EXISTS dbo.h2ca373_RoundDemoView;
GO

-- Drop Functions
DROP FUNCTION IF EXISTS dbo.h2ca373_RoundMultipleTypes;
GO
DROP FUNCTION IF EXISTS dbo.h2ca373_RoundFloat;
GO
DROP FUNCTION IF EXISTS dbo.h2ca373_RoundDecimal;
GO

-- Drop Tables
DROP TABLE IF EXISTS h2ca373_TestRound;
GO

-- Drop any remaining test tables that might have been created during testing
DROP TABLE IF EXISTS RoundTestTable;
GO

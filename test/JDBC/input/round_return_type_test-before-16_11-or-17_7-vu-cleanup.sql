-- Drop Views
DROP VIEW IF EXISTS dbo.hf550c7_RoundMultipleTypesView;
GO
DROP VIEW IF EXISTS dbo.hf550c7_TestRoundView;
GO
DROP VIEW IF EXISTS dbo.hf550c7_RoundDemoView;
GO

-- Drop Functions
DROP FUNCTION IF EXISTS dbo.hf550c7_RoundMultipleTypes;
GO
DROP FUNCTION IF EXISTS dbo.hf550c7_RoundFloat;
GO
DROP FUNCTION IF EXISTS dbo.hf550c7_RoundDecimal;
GO

-- Drop Tables
DROP TABLE IF EXISTS hf550c7_TestRound;
GO

-- Drop any remaining test tables that might have been created during testing
DROP TABLE IF EXISTS RoundTestTable;
GO

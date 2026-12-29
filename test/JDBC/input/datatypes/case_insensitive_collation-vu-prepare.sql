-- BABEL-3094
-- sys table and view columns need to have the correct output type and collation
create table h8c6861_t_rcv15 ([h8c6861_Test] varchar);
go

CREATE TABLE h8c6861_CaMeLtAbLe(cAmElCoLuMn VARCHAR(100) NOT NULL);
go

CREATE VIEW h8c6861_CaMeLvIeW AS SELECT 'VIEW' + cAmElCoLuMn + 'VIEW' AS CaMeLcOlUmNiNvIeW FROM h8c6861_CaMeLtAbLe;
go

-- BABEL-3165
-- sys.databases.name should have case-insensitive collation
create database h8c6861_TEST;
go

-- BABEL-3323
-- When any sys view contains collatable constants
create view h8c6861_vB as ( SELECT CASE WHEN 'b' = 'B' THEN 'case-insensitive' ELSE 'case-sensitive' END);
go

-- [BABEL-3217]
-- The T-SQL version of information_schema.tables needs to display TABLE_NAME
-- as lowercase for matching with sys.objects
CREATE TABLE [h8c6861_MyTable] ( [Col1] INT, [Col2] INT );
go

-- [BABEL-526]
-- When creating an UDD and then using it for a column datatype,
-- before fix, it used to show error 'type "dbo.mytyp6" does not exist
create type [dbo].[h8c6861_myTyp6] from int;
go

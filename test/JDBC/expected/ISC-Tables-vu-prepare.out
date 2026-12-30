CREATE TABLE hfa4392_isc_tables_vu_prepare_t1(a INT,b INT)
GO

CREATE TYPE hfa4392_isc_table_type1 AS TABLE(a INT)
GO

-- test different schema 
CREATE SCHEMA hfa4392_isc_tables_sc1
GO

CREATE SCHEMA [hfa4392_ISC_TABLES_TABLE_SCHEMA]
GO

CREATE SCHEMA [hfa4392_ISC_TABLES SCHEMA . WITH .. DOTS]
GO

CREATE TABLE hfa4392_isc_tables_sc1.hfa4392_t2(a INT,b INT)
GO

-- Table name which is prefix of schema name
CREATE TABLE [hfa4392_ISC_TABLES_TABLE_SCHEMA]  .  [hfa4392_ISC_TABLES_TABLE] (a INT, b INT)
GO

CREATE TABLE [hfa4392_ISC_TABLES SCHEMA . WITH .. DOTS]  .  [hfa4392_ISC_TABLES TABLE . WITH .. DOTS] (a INT, b INT)
GO

CREATE TYPE hfa4392_isc_tables_sc1.hfa4392_isc_table_type2 AS TABLE(a INT)
GO

--Dep Proc
CREATE PROCEDURE hfa4392_isc_tables_vu_prepare_p1 AS
SELECT * FROM information_schema.tables WHERE TABLE_NAME = 'hfa4392_isc_tables_vu_prepare_t1'
SELECT * FROM information_schema.tables WHERE TABLE_NAME = 'hfa4392_ISC_TABLES_VU_PREPARE_T1'
GO

-- Dep Funcs
CREATE FUNCTION hfa4392_isc_tables_vu_prepare_f1()
RETURNS INT
AS
BEGIN
    RETURN (SELECT COUNT(*) FROM information_schema.tables WHERE TABLE_NAME LIKE 'hfa4392_isc_tables%')
end
GO

CREATE FUNCTION hfa4392_isc_tables_vu_prepare_f2()
RETURNS INT
AS
BEGIN
    RETURN (SELECT COUNT(*) FROM information_schema.tables WHERE TABLE_NAME LIKE 'hfa4392_ISC_TABLES%')
end
GO

-- Dep View
CREATE VIEW hfa4392_isc_tables_vu_prepare_v1 AS
    SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'hfa4392_ISC_TABLES%' ORDER BY TABLE_NAME
GO

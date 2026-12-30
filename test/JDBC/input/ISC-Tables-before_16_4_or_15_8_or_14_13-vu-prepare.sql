CREATE TABLE haf9a9f_isc_tables_vu_prepare_t1(a INT,b INT)
GO

CREATE TYPE haf9a9f_isc_table_type1 AS TABLE(a INT)
GO

-- test different schema 
CREATE SCHEMA haf9a9f_isc_tables_sc1
GO

CREATE SCHEMA [haf9a9f_ISC_TABLES_TABLE_SCHEMA]
GO

CREATE SCHEMA [ISC_TABLES SCHEMA . WITH .. DOTS]
GO

CREATE TABLE haf9a9f_isc_tables_sc1.haf9a9f_t2(a INT,b INT)
GO

-- Table name which is prefix of schema name
CREATE TABLE [haf9a9f_ISC_TABLES_TABLE_SCHEMA]  .  [haf9a9f_ISC_TABLES_TABLE] (a INT, b INT)
GO

CREATE TABLE [ISC_TABLES SCHEMA . WITH .. DOTS]  .  [haf9a9f_ISC_TABLES TABLE . WITH .. DOTS] (a INT, b INT)
GO

CREATE TYPE haf9a9f_isc_tables_sc1.haf9a9f_isc_table_type2 AS TABLE(a INT)
GO

--Dep Proc
CREATE PROCEDURE haf9a9f_isc_tables_vu_prepare_p1 AS
SELECT * FROM information_schema.tables WHERE TABLE_NAME = 'haf9a9f_isc_tables_vu_prepare_t1'
SELECT * FROM information_schema.tables WHERE TABLE_NAME = 'haf9a9f_ISC_TABLES_VU_PREPARE_T1'
GO

-- Dep Funcs
CREATE FUNCTION haf9a9f_isc_tables_vu_prepare_f1()
RETURNS INT
AS
BEGIN
    RETURN (SELECT COUNT(*) FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_isc_tables%')
end
GO

CREATE FUNCTION haf9a9f_isc_tables_vu_prepare_f2()
RETURNS INT
AS
BEGIN
    RETURN (SELECT COUNT(*) FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_ISC_TABLES%')
end
GO

-- Dep View
CREATE VIEW haf9a9f_isc_tables_vu_prepare_v1 AS
    SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_ISC_TABLES%' ORDER BY TABLE_NAME
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_ISC_TABLES%' ORDER BY TABLE_NAME
GO

-- Rename the existing tables to fix the originally stored incorrect bbf_original_rel_name
EXEC sp_rename 'haf9a9f_ISC_TABLES_TABLE_SCHEMA.haf9a9f_ISC_TABLES_TABLE', 'haf9a9f_ISC_TABLES_TABLE2', 'OBJECT'
GO

EXEC sp_rename '"ISC_TABLES SCHEMA . WITH .. DOTS"."haf9a9f_ISC_TABLES TABLE . WITH .. DOTS"', 'haf9a9f_ISC_TABLES TABLE . WITH .. DOTS2', 'OBJECT'
GO

-- create a new table with name which is prefix of schema name to verify new behavior
CREATE TABLE [haf9a9f_ISC_TABLES_TABLE_SCHEMA]  .  [haf9a9f_ISC_TABLES_TABLE] (a INT, b INT)
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_isc_tables%' ORDER BY TABLE_NAME
SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_ISC_TABLES%' ORDER BY TABLE_NAME
GO

-- Table types should not be a result
-- Should not return any rows.
SELECT * FROM information_schema.tables WHERE TABLE_NAME = 'haf9a9f_isc_table_type1'
GO

SELECT * FROM information_schema.tables WHERE TABLE_SCHEMA = 'haf9a9f_isc_tables_sc1'
SELECT * FROM information_schema.tables WHERE TABLE_SCHEMA = 'haf9a9f_ISC_TABLES_SC1'
GO

-- Table types should not be a result
-- Should not return any rows.
SELECT * FROM information_schema.tables WHERE (TABLE_NAME = 'haf9a9f_isc_table_type2' AND TABLE_SCHEMA = 'haf9a9f_isc_tables_sc1')
GO

EXEC haf9a9f_isc_tables_vu_prepare_p1
GO

SELECT * FROM haf9a9f_isc_tables_vu_prepare_f1()
SELECT * FROM haf9a9f_isc_tables_vu_prepare_f2()
GO

-- Drop and re-create isc_tables_vu_prepare_v1 as it might be dependent upon
-- the deprecated version of information_schema.tables view.
DROP VIEW haf9a9f_isc_tables_vu_prepare_v1
GO
CREATE VIEW haf9a9f_isc_tables_vu_prepare_v1 AS
    SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'haf9a9f_ISC_TABLES%' ORDER BY TABLE_NAME
GO

SELECT * FROM haf9a9f_isc_tables_vu_prepare_v1
GO

DROP TABLE [haf9a9f_ISC_TABLES_TABLE_SCHEMA]  .  [haf9a9f_ISC_TABLES_TABLE2]
GO

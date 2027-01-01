SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'hfa4392_isc_tables%' ORDER BY TABLE_NAME
SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE 'hfa4392_ISC_TABLES%' ORDER BY TABLE_NAME
GO

-- Table types should not be a result
-- Should not return any rows.
SELECT * FROM information_schema.tables WHERE TABLE_NAME = 'hfa4392_isc_table_type1'
GO

SELECT * FROM information_schema.tables WHERE TABLE_SCHEMA = 'hfa4392_isc_tables_sc1'
SELECT * FROM information_schema.tables WHERE TABLE_SCHEMA = 'hfa4392_ISC_TABLES_SC1'
GO

-- Table types should not be a result
-- Should not return any rows.
SELECT * FROM information_schema.tables WHERE (TABLE_NAME = 'hfa4392_isc_table_type2' AND TABLE_SCHEMA = 'hfa4392_isc_tables_sc1')
GO

EXEC hfa4392_isc_tables_vu_prepare_p1
GO

SELECT * FROM hfa4392_isc_tables_vu_prepare_f1()
SELECT * FROM hfa4392_isc_tables_vu_prepare_f2()
GO

SELECT * FROM hfa4392_isc_tables_vu_prepare_v1
GO
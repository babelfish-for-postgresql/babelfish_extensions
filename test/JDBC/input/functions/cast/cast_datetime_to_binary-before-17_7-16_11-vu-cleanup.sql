-- Cleanup dependent objects (in reverse order of creation)

-- Drop tables (triggers will be dropped automatically)
DROP TABLE he0809c_test_default_binary;
GO

DROP TABLE he0809c_test_constraint_binary;
GO

-- Drop index (will be dropped with table, but explicit for clarity)
DROP INDEX he0809c_IX_computed_binary ON he0809c_test_computed_binary;
GO

DROP TABLE he0809c_test_computed_binary;
GO

-- Drop stored procedure
DROP PROCEDURE he0809c_sp_convert_datetime_binary;
GO

-- Drop functions
DROP FUNCTION he0809c_fn_get_datetime_binary_range;
GO

DROP FUNCTION he0809c_fn_datetime_to_binary;
GO

-- Drop view
DROP VIEW he0809c_vw_datetime_binary;
GO

-- Drop main test table
DROP TABLE he0809c_test_datetime_binary;
GO
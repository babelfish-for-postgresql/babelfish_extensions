-- Cleanup dependent objects (in reverse order of creation)

-- Drop tables (triggers will be dropped automatically)
DROP TABLE h08f463_test_default_binary;
GO

DROP TABLE h08f463_test_constraint_binary;
GO

-- Drop index (will be dropped with table, but explicit for clarity)
DROP INDEX h08f463_IX_computed_binary ON h08f463_test_computed_binary;
GO

DROP TABLE h08f463_test_computed_binary;
GO

-- Drop stored procedure
DROP PROCEDURE h08f463_sp_convert_datetime_binary;
GO

-- Drop functions
DROP FUNCTION h08f463_fn_get_datetime_binary_range;
GO

DROP FUNCTION h08f463_fn_datetime_to_binary;
GO

-- Drop view
DROP VIEW h08f463_vw_datetime_binary;
GO

-- Drop main test table
DROP TABLE h08f463_test_datetime_binary;
GO
-- Cleanup script for datetime storage rounding version upgrade tests

SELECT 'CLEANUP PHASE - Removing test objects' as cleanup_phase;
GO

-- Drop triggers first (to avoid dependency issues)
DROP TRIGGER ha5697b_tr_datetime_storage_test_audit;
GO

-- Drop views
DROP VIEW ha5697b_datetime_view;
GO

-- Drop functions
DROP FUNCTION ha5697b_get_rounded_datetime;
GO

-- Drop stored procedures
DROP PROCEDURE ha5697b_test_datetime_parameter;
GO

-- Drop tables (in reverse dependency order)
DROP TABLE ha5697b_datetime_audit_log;
GO

DROP TABLE ha5697b_datetime_index_test;
GO
DROP TABLE ha5697b_datetime_aggregation_test;
GO

DROP TABLE ha5697b_datetime_comparison_test;
GO

DROP TABLE ha5697b_datetime_storage_test;
GO

DROP TABLE ha5697b_datetime_test_new;
GO

DROP TABLE ha5697b_datetime_test;
GO

DROP TABLE ha5697b_datetime_unique_index;
GO

SELECT 'CLEANUP COMPLETE - All test objects removed' as cleanup_status;
GO

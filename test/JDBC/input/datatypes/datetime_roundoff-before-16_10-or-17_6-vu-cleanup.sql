-- Cleanup script for datetime storage rounding version upgrade tests

SELECT 'CLEANUP PHASE - Removing test objects' as cleanup_phase;
GO

-- Drop triggers first (to avoid dependency issues)
DROP TRIGGER hd991f9_tr_datetime_storage_test_audit;
GO

-- Drop views
DROP VIEW hd991f9_datetime_view;
GO

-- Drop functions
DROP FUNCTION hd991f9_get_rounded_datetime;
GO

-- Drop stored procedures
DROP PROCEDURE hd991f9_test_datetime_parameter;
GO

-- Drop tables (in reverse dependency order)
DROP TABLE hd991f9_datetime_audit_log;
GO

DROP TABLE hd991f9_datetime_index_test;
GO
DROP TABLE hd991f9_datetime_aggregation_test;
GO

DROP TABLE hd991f9_datetime_comparison_test;
GO

DROP TABLE hd991f9_datetime_storage_test;
GO

DROP TABLE hd991f9_datetime_test_new;
GO

DROP TABLE hd991f9_datetime_test;
GO

DROP TABLE hd991f9_datetime_unique_index;
GO

SELECT 'CLEANUP COMPLETE - All test objects removed' as cleanup_status;
GO

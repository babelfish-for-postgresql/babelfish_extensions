SELECT schemaname, indexname FROM pg_indexes WHERE tablename='table.test' AND indexname LIKE 'ft_index%' ORDER BY schemaname;
GO

SELECT schemaname, indexname FROM pg_indexes WHERE tablename='h8f3091_test_table' AND indexname LIKE 'ft_index%' ORDER BY schemaname;
GO

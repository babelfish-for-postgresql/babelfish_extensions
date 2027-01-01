-- MAX()
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable1';
GO

-- MIN()
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable2';
GO

-- AVG()
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable3';
GO

-- SUM()
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable4';
GO

-- COUNT()
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable5';
GO

-- Mix of different aggregates (MAX, MIN, AVG, SUM, COUNT)
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable6';
GO

-- MAX() with GROUP BY clause
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable7';
GO

-- Aggregation with subquery
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable8';
GO

-- Aggregation with HAVING clause
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable9';
GO

-- Aggregation with calculated MONEY column
EXEC h190eec_get_column_info_p1 'h190eec_ResultTable10';
GO

-- Negative Test Case: Empty table
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableEmpty';
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableNonMoney';
GO

-- Edge Test Case: Extreme values
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableExtreme';
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableMixedNull';
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableOverflow';
GO

-- Verify Check Constraint Test
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableCheck';
GO

-- Verify Complex Dependent Objects Tests
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableView';
GO

EXEC h190eec_get_column_info_p1 'h190eec_ResultTableFunction';
GO

-- Verify Indexed View Test
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableIndexedView';
GO

-- Verify currency symbol test results
EXEC h190eec_get_column_info_p1 'h190eec_ResultTableCurrency1'
GO

EXEC h190eec_get_column_info_p1 'h190eec_ResultTableCurrency2'
GO

EXEC h190eec_get_column_info_p1 'h190eec_ResultTableCurrency3'
GO

EXEC h190eec_get_column_info_p1 'h190eec_ResultTableCurrency4'
GO

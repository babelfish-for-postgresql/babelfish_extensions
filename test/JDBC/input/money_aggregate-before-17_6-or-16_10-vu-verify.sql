-- MAX()
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable1';
GO

-- MIN()
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable2';
GO

-- AVG()
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable3';
GO

-- SUM()
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable4';
GO

-- COUNT()
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable5';
GO

-- Mix of different aggregates (MAX, MIN, AVG, SUM, COUNT)
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable6';
GO

-- MAX() with GROUP BY clause
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable7';
GO

-- Aggregation with subquery
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable8';
GO

-- Aggregation with HAVING clause
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable9';
GO

-- Aggregation with calculated MONEY column
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTable10';
GO

-- Negative Test Case: Empty table
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableEmpty';
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableNonMoney';
GO

-- Edge Test Case: Extreme values
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableExtreme';
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableMixedNull';
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableOverflow';
GO

-- Verify Check Constraint Test
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableCheck';
GO

-- Verify Complex Dependent Objects Tests
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableView';
GO

EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableFunction';
GO

-- Verify Indexed View Test
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableIndexedView';
GO

-- Verify currency symbol test results
EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableCurrency1'
GO

EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableCurrency2'
GO

EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableCurrency3'
GO

EXEC h292fc1_get_column_info_p1 'h292fc1_ResultTableCurrency4'
GO

-- MAX()
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable1';
GO

-- MIN()
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable2';
GO

-- AVG()
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable3';
GO

-- SUM()
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable4';
GO

-- COUNT()
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable5';
GO

-- Mix of different aggregates (MAX, MIN, AVG, SUM, COUNT)
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable6';
GO

-- MAX() with GROUP BY clause
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable7';
GO

-- Aggregation with subquery
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable8';
GO

-- Aggregation with HAVING clause
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable9';
GO

-- Aggregation with calculated MONEY column
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTable10';
GO

-- Negative Test Case: Empty table
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableEmpty';
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableNonMoney';
GO

-- Edge Test Case: Extreme values
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableExtreme';
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableMixedNull';
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableOverflow';
GO

-- Verify Check Constraint Test
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableCheck';
GO

-- Verify Complex Dependent Objects Tests
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableView';
GO

EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableFunction';
GO

-- Verify Indexed View Test
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableIndexedView';
GO

-- Verify currency symbol test results
EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableCurrency1'
GO

EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableCurrency2'
GO

EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableCurrency3'
GO

EXEC h20e9af_get_column_info_p1 'h20e9af_ResultTableCurrency4'
GO

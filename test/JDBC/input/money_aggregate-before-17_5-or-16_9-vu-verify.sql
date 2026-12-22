-- MAX()
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable1';
GO

-- MIN()
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable2';
GO

-- AVG()
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable3';
GO

-- SUM()
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable4';
GO

-- COUNT()
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable5';
GO

-- Mix of different aggregates (MAX, MIN, AVG, SUM, COUNT)
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable6';
GO

-- MAX() with GROUP BY clause
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable7';
GO

-- Aggregation with subquery
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable8';
GO

-- Aggregation with HAVING clause
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable9';
GO

-- Aggregation with calculated MONEY column
EXEC h25d620_get_column_info_p1 'h25d620_ResultTable10';
GO

-- Negative Test Case: Empty table
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableEmpty';
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableNonMoney';
GO

-- Edge Test Case: Extreme values
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableExtreme';
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableMixedNull';
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableOverflow';
GO

-- Verify Check Constraint Test
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableCheck';
GO

-- Verify Complex Dependent Objects Tests
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableView';
GO

EXEC h25d620_get_column_info_p1 'h25d620_ResultTableFunction';
GO

-- Verify Indexed View Test
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableIndexedView';
GO

-- Verify currency symbol test results
EXEC h25d620_get_column_info_p1 'h25d620_ResultTableCurrency1'
GO

EXEC h25d620_get_column_info_p1 'h25d620_ResultTableCurrency2'
GO

EXEC h25d620_get_column_info_p1 'h25d620_ResultTableCurrency3'
GO

EXEC h25d620_get_column_info_p1 'h25d620_ResultTableCurrency4'
GO

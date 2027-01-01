CREATE TABLE h25d620_TestMoneyTable (
    ID INT IDENTITY(1,1) PRIMARY KEY,
    Amount MONEY,
    Description NVARCHAR(100)
);
GO

-- Insert test data
INSERT INTO h25d620_TestMoneyTable (Amount, Description) VALUES 
(100.50, 'Item 1'),
(200.75, 'Item 2'),
(150.25, 'Item 3'),
(300.00, 'Item 4'),
(250.50, 'Item 5'),
(NULL, 'Null Amount');
GO

CREATE PROCEDURE h25d620_get_column_info_p1
    @table_name text
AS
BEGIN
    SELECT c.[name] AS column_name,
           t.[name] AS [type_name],
           c.[max_length],
           c.[precision],
           c.[scale]
    FROM sys.columns c
        INNER JOIN sys.types t
            ON c.user_type_id = t.user_type_id
    WHERE object_id = object_id(@table_name)
    ORDER BY c.[name];
END
GO

-- Test Case 1: MAX aggregation
SELECT MAX(Amount) AS MaxAmount
INTO h25d620_ResultTable1
FROM h25d620_TestMoneyTable;
GO

-- Test Case 2: MIN aggregation
SELECT MIN(Amount) AS MinAmount
INTO h25d620_ResultTable2
FROM h25d620_TestMoneyTable;
GO

-- Test Case 3: AVG aggregation
SELECT AVG(Amount) AS AvgAmount
INTO h25d620_ResultTable3
FROM h25d620_TestMoneyTable;
GO

-- Test Case 4: SUM aggregation
SELECT SUM(Amount) AS TotalAmount
INTO h25d620_ResultTable4
FROM h25d620_TestMoneyTable;
GO

-- Test Case 5: COUNT aggregation (should remain as INT)
SELECT COUNT(Amount) AS CountAmount
INTO h25d620_ResultTable5
FROM h25d620_TestMoneyTable;
GO

-- Test Case 6: Multiple aggregations in one query
SELECT 
    MAX(Amount) AS MaxAmount,
    MIN(Amount) AS MinAmount,
    AVG(Amount) AS AvgAmount,
    SUM(Amount) AS TotalAmount,
    COUNT(Amount) AS CountAmount
INTO h25d620_ResultTable6
FROM h25d620_TestMoneyTable;
GO

-- Test Case 7: Aggregation with GROUP BY
SELECT 
    Description,
    MAX(Amount) AS MaxAmount
INTO h25d620_ResultTable7
FROM h25d620_TestMoneyTable
GROUP BY Description;
GO

-- Test Case 8: Aggregation with subquery
SELECT MaxAmount
INTO h25d620_ResultTable8
FROM (
    SELECT MAX(Amount) AS MaxAmount
    FROM h25d620_TestMoneyTable
) AS Subquery;
GO

-- Test Case 9: Aggregation with HAVING clause
SELECT 
    Description,
    MAX(Amount) AS MaxAmount
INTO h25d620_ResultTable9
FROM h25d620_TestMoneyTable
GROUP BY Description
HAVING MAX(Amount) > 200;
GO

-- Test Case 10: Aggregation with calculated MONEY column
SELECT 
    MAX(Amount * 2) AS DoubleMaxAmount
INTO h25d620_ResultTable10
FROM h25d620_TestMoneyTable;
GO

-- Negative Test Case: Empty table
CREATE TABLE h25d620_EmptyMoneyTable (Amount MONEY);
GO

SELECT MAX(Amount) AS MaxAmount
INTO h25d620_ResultTableEmpty
FROM h25d620_EmptyMoneyTable;
GO

-- Edge Test Case: Extreme values
CREATE TABLE h25d620_ExtremeMoneyTable (Amount MONEY);
GO

INSERT INTO h25d620_ExtremeMoneyTable VALUES 
(922337203685477.5807),  -- Maximum positive value for MONEY
(-922337203685477.5808); -- Minimum negative value for MONEY
GO

SELECT MAX(Amount) AS MaxAmount, MIN(Amount) AS MinAmount
INTO h25d620_ResultTableExtreme
FROM h25d620_ExtremeMoneyTable;
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
CREATE TABLE h25d620_MixedNullMoneyTable (Amount MONEY);
GO

INSERT INTO h25d620_MixedNullMoneyTable VALUES 
(100.00), (NULL), (200.00), (NULL), (300.00);
GO

SELECT 
    AVG(Amount) AS AvgAmount,
    SUM(Amount) AS TotalAmount,
    COUNT(Amount) AS CountNonNull,
    COUNT(*) AS CountAll
INTO h25d620_ResultTableMixedNull
FROM h25d620_MixedNullMoneyTable;
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
CREATE TABLE h25d620_OverflowMoneyTable (Amount MONEY);
GO

INSERT INTO h25d620_OverflowMoneyTable VALUES 
(922337203685477), (922337203685477);
GO

SELECT SUM(Amount) AS TotalAmount
INTO h25d620_ResultTableOverflow
FROM h25d620_OverflowMoneyTable;
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
CREATE TABLE h25d620_NonMoneyTable (Amount VARCHAR(20));
GO

INSERT INTO h25d620_NonMoneyTable VALUES ('100.00'), ('200.00');
GO

SELECT SUM(CAST(Amount AS MONEY)) AS TotalAmount
INTO h25d620_ResultTableNonMoney
FROM h25d620_NonMoneyTable;
GO

-- Check Constraint Test
CREATE TABLE h25d620_CheckConstraintMoneyTable (
    ID INT PRIMARY KEY,
    Amount MONEY CHECK (Amount > 0 AND Amount < 1000)
);
GO

INSERT INTO h25d620_CheckConstraintMoneyTable VALUES (1, 100.00), (2, 200.00), (3, 300.00);
GO

SELECT MAX(Amount) AS MaxCheckAmount
INTO h25d620_ResultTableCheck
FROM h25d620_CheckConstraintMoneyTable;
GO

-- Complex Dependent Objects Test
CREATE VIEW h25d620_MoneyView AS SELECT MAX(Amount) as Amount FROM h25d620_TestMoneyTable;
GO

CREATE FUNCTION h25d620_GetTotalMoney()
RETURNS MONEY
AS
BEGIN
    DECLARE @Total MONEY;
    SELECT @Total = SUM(Amount) FROM h25d620_TestMoneyTable;
    RETURN @Total;
END;
GO

CREATE PROCEDURE h25d620_InsertMoney
    @Amount MONEY
AS
BEGIN
    INSERT INTO h25d620_TestMoneyTable (Amount, Description) VALUES (@Amount, 'From Procedure');
END;
GO

EXEC h25d620_InsertMoney 400.00;
GO

SELECT MAX(Amount) AS MaxViewAmount
INTO h25d620_ResultTableView
FROM h25d620_MoneyView;
GO

SELECT h25d620_GetTotalMoney() AS TotalFunctionAmount
INTO h25d620_ResultTableFunction;
GO

-- Indexed View Test
CREATE TABLE h25d620_IndexedViewBaseTable (
    ID INT PRIMARY KEY,
    Amount MONEY
);
GO

INSERT INTO h25d620_IndexedViewBaseTable VALUES (1, 100.00), (2, 200.00), (3, 300.00);
GO

CREATE VIEW h25d620_IndexedMoneyView
WITH SCHEMABINDING
AS
SELECT ID, Amount, COUNT_BIG(*) AS Count
FROM h25d620_IndexedViewBaseTable
GROUP BY ID, Amount;
GO

SELECT MAX(Amount) AS MaxIndexedViewAmount
INTO h25d620_ResultTableIndexedView
FROM h25d620_IndexedMoneyView;
GO

-- Currency Symbol Test Cases
CREATE TABLE h25d620_CurrencyMoneyTable (
    ID INT IDENTITY(1,1),
    Amount MONEY
);
GO

-- Insert values with different currency symbols
INSERT INTO h25d620_CurrencyMoneyTable (Amount) VALUES
('$100.50'),
('£200.75'),
('€150.25'),
('¥300.00'),
('¢250.50'),
('CHF 175.25');
GO

-- Test different aggregations with currency symbols
SELECT MAX(Amount) AS MaxAmount
INTO h25d620_ResultTableCurrency1
FROM h25d620_CurrencyMoneyTable;
GO

SELECT MIN(Amount) AS MinAmount
INTO h25d620_ResultTableCurrency2
FROM h25d620_CurrencyMoneyTable;
GO

SELECT SUM(Amount) AS TotalAmount
INTO h25d620_ResultTableCurrency3
FROM h25d620_CurrencyMoneyTable;
GO

-- Test with mixed currency symbols in calculations
SELECT 
    MAX(Amount) AS MaxAmount,
    MIN(Amount) AS MinAmount,
    AVG(Amount) AS AvgAmount,
    SUM(Amount) * 1.1 AS TotalWithMarkup
INTO h25d620_ResultTableCurrency4
FROM h25d620_CurrencyMoneyTable;
GO

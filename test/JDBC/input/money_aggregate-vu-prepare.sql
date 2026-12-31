CREATE TABLE h20e9af_TestMoneyTable (
    ID INT IDENTITY(1,1) PRIMARY KEY,
    Amount MONEY,
    Description NVARCHAR(100)
);
GO

-- Insert test data
INSERT INTO h20e9af_TestMoneyTable (Amount, Description) VALUES 
(100.50, 'Item 1'),
(200.75, 'Item 2'),
(150.25, 'Item 3'),
(300.00, 'Item 4'),
(250.50, 'Item 5'),
(NULL, 'Null Amount');
GO

CREATE PROCEDURE h20e9af_get_column_info_p1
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
INTO h20e9af_ResultTable1
FROM h20e9af_TestMoneyTable;
GO

-- Test Case 2: MIN aggregation
SELECT MIN(Amount) AS MinAmount
INTO h20e9af_ResultTable2
FROM h20e9af_TestMoneyTable;
GO

-- Test Case 3: AVG aggregation
SELECT AVG(Amount) AS AvgAmount
INTO h20e9af_ResultTable3
FROM h20e9af_TestMoneyTable;
GO

-- Test Case 4: SUM aggregation
SELECT SUM(Amount) AS TotalAmount
INTO h20e9af_ResultTable4
FROM h20e9af_TestMoneyTable;
GO

-- Test Case 5: COUNT aggregation (should remain as INT)
SELECT COUNT(Amount) AS CountAmount
INTO h20e9af_ResultTable5
FROM h20e9af_TestMoneyTable;
GO

-- Test Case 6: Multiple aggregations in one query
SELECT 
    MAX(Amount) AS MaxAmount,
    MIN(Amount) AS MinAmount,
    AVG(Amount) AS AvgAmount,
    SUM(Amount) AS TotalAmount,
    COUNT(Amount) AS CountAmount
INTO h20e9af_ResultTable6
FROM h20e9af_TestMoneyTable;
GO

-- Test Case 7: Aggregation with GROUP BY
SELECT 
    Description,
    MAX(Amount) AS MaxAmount
INTO h20e9af_ResultTable7
FROM h20e9af_TestMoneyTable
GROUP BY Description;
GO

-- Test Case 8: Aggregation with subquery
SELECT MaxAmount
INTO h20e9af_ResultTable8
FROM (
    SELECT MAX(Amount) AS MaxAmount
    FROM h20e9af_TestMoneyTable
) AS Subquery;
GO

-- Test Case 9: Aggregation with HAVING clause
SELECT 
    Description,
    MAX(Amount) AS MaxAmount
INTO h20e9af_ResultTable9
FROM h20e9af_TestMoneyTable
GROUP BY Description
HAVING MAX(Amount) > 200;
GO

-- Test Case 10: Aggregation with calculated MONEY column
SELECT 
    MAX(Amount * 2) AS DoubleMaxAmount
INTO h20e9af_ResultTable10
FROM h20e9af_TestMoneyTable;
GO

-- Negative Test Case: Empty table
CREATE TABLE h20e9af_EmptyMoneyTable (Amount MONEY);
GO

SELECT MAX(Amount) AS MaxAmount
INTO h20e9af_ResultTableEmpty
FROM h20e9af_EmptyMoneyTable;
GO

-- Edge Test Case: Extreme values
CREATE TABLE h20e9af_ExtremeMoneyTable (Amount MONEY);
GO

INSERT INTO h20e9af_ExtremeMoneyTable VALUES 
(922337203685477.5807),  -- Maximum positive value for MONEY
(-922337203685477.5808); -- Minimum negative value for MONEY
GO

SELECT MAX(Amount) AS MaxAmount, MIN(Amount) AS MinAmount
INTO h20e9af_ResultTableExtreme
FROM h20e9af_ExtremeMoneyTable;
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
CREATE TABLE h20e9af_MixedNullMoneyTable (Amount MONEY);
GO

INSERT INTO h20e9af_MixedNullMoneyTable VALUES 
(100.00), (NULL), (200.00), (NULL), (300.00);
GO

SELECT 
    AVG(Amount) AS AvgAmount,
    SUM(Amount) AS TotalAmount,
    COUNT(Amount) AS CountNonNull,
    COUNT(*) AS CountAll
INTO h20e9af_ResultTableMixedNull
FROM h20e9af_MixedNullMoneyTable;
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
CREATE TABLE h20e9af_OverflowMoneyTable (Amount MONEY);
GO

INSERT INTO h20e9af_OverflowMoneyTable VALUES 
(922337203685477), (922337203685477);
GO

SELECT SUM(Amount) AS TotalAmount
INTO h20e9af_ResultTableOverflow
FROM h20e9af_OverflowMoneyTable;
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
CREATE TABLE h20e9af_NonMoneyTable (Amount VARCHAR(20));
GO

INSERT INTO h20e9af_NonMoneyTable VALUES ('100.00'), ('200.00');
GO

SELECT SUM(CAST(Amount AS MONEY)) AS TotalAmount
INTO h20e9af_ResultTableNonMoney
FROM h20e9af_NonMoneyTable;
GO

-- Check Constraint Test
CREATE TABLE h20e9af_CheckConstraintMoneyTable (
    ID INT PRIMARY KEY,
    Amount MONEY CHECK (Amount > 0 AND Amount < 1000)
);
GO

INSERT INTO h20e9af_CheckConstraintMoneyTable VALUES (1, 100.00), (2, 200.00), (3, 300.00);
GO

SELECT MAX(Amount) AS MaxCheckAmount
INTO h20e9af_ResultTableCheck
FROM h20e9af_CheckConstraintMoneyTable;
GO

-- Complex Dependent Objects Test
CREATE VIEW h20e9af_MoneyView AS SELECT MAX(Amount) as Amount FROM h20e9af_TestMoneyTable;
GO

CREATE FUNCTION h20e9af_GetTotalMoney()
RETURNS MONEY
AS
BEGIN
    DECLARE @Total MONEY;
    SELECT @Total = SUM(Amount) FROM h20e9af_TestMoneyTable;
    RETURN @Total;
END;
GO

CREATE PROCEDURE h20e9af_InsertMoney
    @Amount MONEY
AS
BEGIN
    INSERT INTO h20e9af_TestMoneyTable (Amount, Description) VALUES (@Amount, 'From Procedure');
END;
GO

EXEC h20e9af_InsertMoney 400.00;
GO

SELECT MAX(Amount) AS MaxViewAmount
INTO h20e9af_ResultTableView
FROM h20e9af_MoneyView;
GO

SELECT h20e9af_GetTotalMoney() AS TotalFunctionAmount
INTO h20e9af_ResultTableFunction;
GO

-- Indexed View Test
CREATE TABLE h20e9af_IndexedViewBaseTable (
    ID INT PRIMARY KEY,
    Amount MONEY
);
GO

INSERT INTO h20e9af_IndexedViewBaseTable VALUES (1, 100.00), (2, 200.00), (3, 300.00);
GO

CREATE VIEW h20e9af_IndexedMoneyView
WITH SCHEMABINDING
AS
SELECT ID, Amount, COUNT_BIG(*) AS Count
FROM h20e9af_IndexedViewBaseTable
GROUP BY ID, Amount;
GO

SELECT MAX(Amount) AS MaxIndexedViewAmount
INTO h20e9af_ResultTableIndexedView
FROM h20e9af_IndexedMoneyView;
GO

-- Currency Symbol Test Cases
CREATE TABLE h20e9af_CurrencyMoneyTable (
    ID INT IDENTITY(1,1),
    Amount MONEY
);
GO

-- Insert values with different currency symbols
INSERT INTO h20e9af_CurrencyMoneyTable (Amount) VALUES
('$100.50'),
('£200.75'),
('€150.25'),
('¥300.00'),
('¢250.50'),
('CHF 175.25');
GO

-- Test different aggregations with currency symbols
SELECT MAX(Amount) AS MaxAmount
INTO h20e9af_ResultTableCurrency1
FROM h20e9af_CurrencyMoneyTable;
GO

SELECT MIN(Amount) AS MinAmount
INTO h20e9af_ResultTableCurrency2
FROM h20e9af_CurrencyMoneyTable;
GO

SELECT SUM(Amount) AS TotalAmount
INTO h20e9af_ResultTableCurrency3
FROM h20e9af_CurrencyMoneyTable;
GO

-- Test with mixed currency symbols in calculations
SELECT 
    MAX(Amount) AS MaxAmount,
    MIN(Amount) AS MinAmount,
    AVG(Amount) AS AvgAmount,
    SUM(Amount) * 1.1 AS TotalWithMarkup
INTO h20e9af_ResultTableCurrency4
FROM h20e9af_CurrencyMoneyTable;
GO

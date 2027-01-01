CREATE TABLE h190eec_TestMoneyTable (
    ID INT IDENTITY(1,1) PRIMARY KEY,
    Amount MONEY,
    Description NVARCHAR(100)
);
GO

-- Insert test data
INSERT INTO h190eec_TestMoneyTable (Amount, Description) VALUES 
(100.50, 'Item 1'),
(200.75, 'Item 2'),
(150.25, 'Item 3'),
(300.00, 'Item 4'),
(250.50, 'Item 5'),
(NULL, 'Null Amount');
GO

CREATE PROCEDURE h190eec_get_column_info_p1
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
INTO h190eec_ResultTable1
FROM h190eec_TestMoneyTable;
GO

-- Test Case 2: MIN aggregation
SELECT MIN(Amount) AS MinAmount
INTO h190eec_ResultTable2
FROM h190eec_TestMoneyTable;
GO

-- Test Case 3: AVG aggregation
SELECT AVG(Amount) AS AvgAmount
INTO h190eec_ResultTable3
FROM h190eec_TestMoneyTable;
GO

-- Test Case 4: SUM aggregation
SELECT SUM(Amount) AS TotalAmount
INTO h190eec_ResultTable4
FROM h190eec_TestMoneyTable;
GO

-- Test Case 5: COUNT aggregation (should remain as INT)
SELECT COUNT(Amount) AS CountAmount
INTO h190eec_ResultTable5
FROM h190eec_TestMoneyTable;
GO

-- Test Case 6: Multiple aggregations in one query
SELECT 
    MAX(Amount) AS MaxAmount,
    MIN(Amount) AS MinAmount,
    AVG(Amount) AS AvgAmount,
    SUM(Amount) AS TotalAmount,
    COUNT(Amount) AS CountAmount
INTO h190eec_ResultTable6
FROM h190eec_TestMoneyTable;
GO

-- Test Case 7: Aggregation with GROUP BY
SELECT 
    Description,
    MAX(Amount) AS MaxAmount
INTO h190eec_ResultTable7
FROM h190eec_TestMoneyTable
GROUP BY Description;
GO

-- Test Case 8: Aggregation with subquery
SELECT MaxAmount
INTO h190eec_ResultTable8
FROM (
    SELECT MAX(Amount) AS MaxAmount
    FROM h190eec_TestMoneyTable
) AS Subquery;
GO

-- Test Case 9: Aggregation with HAVING clause
SELECT 
    Description,
    MAX(Amount) AS MaxAmount
INTO h190eec_ResultTable9
FROM h190eec_TestMoneyTable
GROUP BY Description
HAVING MAX(Amount) > 200;
GO

-- Test Case 10: Aggregation with calculated MONEY column
SELECT 
    MAX(Amount * 2) AS DoubleMaxAmount
INTO h190eec_ResultTable10
FROM h190eec_TestMoneyTable;
GO

-- Negative Test Case: Empty table
CREATE TABLE h190eec_EmptyMoneyTable (Amount MONEY);
GO

SELECT MAX(Amount) AS MaxAmount
INTO h190eec_ResultTableEmpty
FROM h190eec_EmptyMoneyTable;
GO

-- Edge Test Case: Extreme values
CREATE TABLE h190eec_ExtremeMoneyTable (Amount MONEY);
GO

INSERT INTO h190eec_ExtremeMoneyTable VALUES 
(922337203685477.5807),  -- Maximum positive value for MONEY
(-922337203685477.5808); -- Minimum negative value for MONEY
GO

SELECT MAX(Amount) AS MaxAmount, MIN(Amount) AS MinAmount
INTO h190eec_ResultTableExtreme
FROM h190eec_ExtremeMoneyTable;
GO

-- Arbitrary Test Case: Mixing NULL and non-NULL values
CREATE TABLE h190eec_MixedNullMoneyTable (Amount MONEY);
GO

INSERT INTO h190eec_MixedNullMoneyTable VALUES 
(100.00), (NULL), (200.00), (NULL), (300.00);
GO

SELECT 
    AVG(Amount) AS AvgAmount,
    SUM(Amount) AS TotalAmount,
    COUNT(Amount) AS CountNonNull,
    COUNT(*) AS CountAll
INTO h190eec_ResultTableMixedNull
FROM h190eec_MixedNullMoneyTable;
GO

-- Edge Test Case: Aggregating calculated values that exceed MONEY range
CREATE TABLE h190eec_OverflowMoneyTable (Amount MONEY);
GO

INSERT INTO h190eec_OverflowMoneyTable VALUES 
(922337203685477), (922337203685477);
GO

SELECT SUM(Amount) AS TotalAmount
INTO h190eec_ResultTableOverflow
FROM h190eec_OverflowMoneyTable;
GO

-- Negative Test Case: Trying to aggregate non-MONEY column as MONEY
CREATE TABLE h190eec_NonMoneyTable (Amount VARCHAR(20));
GO

INSERT INTO h190eec_NonMoneyTable VALUES ('100.00'), ('200.00');
GO

SELECT SUM(CAST(Amount AS MONEY)) AS TotalAmount
INTO h190eec_ResultTableNonMoney
FROM h190eec_NonMoneyTable;
GO

-- Check Constraint Test
CREATE TABLE h190eec_CheckConstraintMoneyTable (
    ID INT PRIMARY KEY,
    Amount MONEY CHECK (Amount > 0 AND Amount < 1000)
);
GO

INSERT INTO h190eec_CheckConstraintMoneyTable VALUES (1, 100.00), (2, 200.00), (3, 300.00);
GO

SELECT MAX(Amount) AS MaxCheckAmount
INTO h190eec_ResultTableCheck
FROM h190eec_CheckConstraintMoneyTable;
GO

-- Complex Dependent Objects Test
CREATE VIEW h190eec_MoneyView AS SELECT MAX(Amount) as Amount FROM h190eec_TestMoneyTable;
GO

CREATE FUNCTION h190eec_GetTotalMoney()
RETURNS MONEY
AS
BEGIN
    DECLARE @Total MONEY;
    SELECT @Total = SUM(Amount) FROM h190eec_TestMoneyTable;
    RETURN @Total;
END;
GO

CREATE PROCEDURE h190eec_InsertMoney
    @Amount MONEY
AS
BEGIN
    INSERT INTO h190eec_TestMoneyTable (Amount, Description) VALUES (@Amount, 'From Procedure');
END;
GO

EXEC h190eec_InsertMoney 400.00;
GO

SELECT MAX(Amount) AS MaxViewAmount
INTO h190eec_ResultTableView
FROM h190eec_MoneyView;
GO

SELECT h190eec_GetTotalMoney() AS TotalFunctionAmount
INTO h190eec_ResultTableFunction;
GO

-- Indexed View Test
CREATE TABLE h190eec_IndexedViewBaseTable (
    ID INT PRIMARY KEY,
    Amount MONEY
);
GO

INSERT INTO h190eec_IndexedViewBaseTable VALUES (1, 100.00), (2, 200.00), (3, 300.00);
GO

CREATE VIEW h190eec_IndexedMoneyView
WITH SCHEMABINDING
AS
SELECT ID, Amount, COUNT_BIG(*) AS Count
FROM h190eec_IndexedViewBaseTable
GROUP BY ID, Amount;
GO

SELECT MAX(Amount) AS MaxIndexedViewAmount
INTO h190eec_ResultTableIndexedView
FROM h190eec_IndexedMoneyView;
GO

-- Currency Symbol Test Cases
CREATE TABLE h190eec_CurrencyMoneyTable (
    ID INT IDENTITY(1,1),
    Amount MONEY
);
GO

-- Insert values with different currency symbols
INSERT INTO h190eec_CurrencyMoneyTable (Amount) VALUES
('$100.50'),
('£200.75'),
('€150.25'),
('¥300.00'),
('¢250.50'),
('CHF 175.25');
GO

-- Test different aggregations with currency symbols
SELECT MAX(Amount) AS MaxAmount
INTO h190eec_ResultTableCurrency1
FROM h190eec_CurrencyMoneyTable;
GO

SELECT MIN(Amount) AS MinAmount
INTO h190eec_ResultTableCurrency2
FROM h190eec_CurrencyMoneyTable;
GO

SELECT SUM(Amount) AS TotalAmount
INTO h190eec_ResultTableCurrency3
FROM h190eec_CurrencyMoneyTable;
GO

-- Test with mixed currency symbols in calculations
SELECT 
    MAX(Amount) AS MaxAmount,
    MIN(Amount) AS MinAmount,
    AVG(Amount) AS AvgAmount,
    SUM(Amount) * 1.1 AS TotalWithMarkup
INTO h190eec_ResultTableCurrency4
FROM h190eec_CurrencyMoneyTable;
GO

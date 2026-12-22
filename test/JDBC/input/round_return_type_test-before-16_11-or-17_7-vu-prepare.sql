-- Create a table to test ROUND function with various data types
CREATE TABLE hf550c7_TestRound(
    numeric_data NUMERIC(10, 4) NOT NULL,
    int_data INT NOT NULL,
    bigint_data BIGINT NOT NULL,
    decimal_data DECIMAL(10,4) NOT NULL,
    float_data FLOAT NOT NULL,
    money_data MONEY NOT NULL,
    round_float_0 AS (ROUND(float_data, 0)) PERSISTED,
    round_float_2 AS (ROUND(float_data, 2)) PERSISTED,
    round_decimal_0 AS (ROUND(decimal_data, 0)) PERSISTED,
    round_decimal_2 AS (ROUND(decimal_data, 2)) PERSISTED,
    round_int_0 AS (ROUND(CAST(int_data AS FLOAT), 0)) PERSISTED,
    round_int_2 AS (ROUND(CAST(int_data AS FLOAT), 2)) PERSISTED
);
GO

-- Function to round FLOAT to specified decimal places
CREATE FUNCTION dbo.hf550c7_RoundFloat
(
    @Input FLOAT,
    @Decimals INT
)
RETURNS FLOAT
AS
BEGIN
    RETURN ROUND(@Input, @Decimals);
END
GO

-- Function to round DECIMAL to specified decimal places
CREATE FUNCTION dbo.hf550c7_RoundDecimal
(
    @Input DECIMAL(18,6),
    @Decimals INT
)
RETURNS DECIMAL(18,6)
AS
BEGIN
    RETURN ROUND(@Input, @Decimals);
END
GO

-- View that demonstrates rounding of different data types
CREATE VIEW dbo.hf550c7_RoundDemoView
AS
SELECT 
    dbo.hf550c7_RoundFloat(3.14159, 2) AS RoundedPiFloat,
    dbo.hf550c7_RoundDecimal(3.14159, 2) AS RoundedPiDecimal,
    ROUND(CAST(314 AS FLOAT) / 100, 2) AS RoundedIntAsPi
GO

-- Insert sample data into TestRound table
INSERT INTO hf550c7_TestRound (numeric_data, int_data, bigint_data, decimal_data, float_data, money_data)
VALUES 
(3.14159, 3, 3, 3.14159, 3.14159, 3.14),
(2.71828, 3, 3, 2.71828, 2.71828, 2.72),
(1.41421, 1, 1, 1.41421, 1.41421, 1.41),
(9.99999, 10, 10, 9.99999, 9.99999, 10.00);
GO

-- View to demonstrate rounding in TestRound table
CREATE VIEW dbo.hf550c7_TestRoundView
AS
SELECT 
    (ROUND(numeric_data, 0)) as round_numeric_0,
    (ROUND(int_data, 0)) as round_int_0,
    (ROUND(bigint_data, 0)) as round_bigint_0,
    (ROUND(decimal_data, 0)) as round_decimal_0,
    (ROUND(float_data, 0)) as round_float_0,
    (ROUND(money_data, 0)) as round_money_0,
    (ROUND(numeric_data, 0, 0)) as round_numeric_0_0,
    (ROUND(int_data, 0, 0)) as round_int_0_0,
    (ROUND(bigint_data, 0, 0)) as round_bigint_0_0,
    (ROUND(decimal_data, 0, 0)) as round_decimal_0_0,
    (ROUND(float_data, 0, 0)) as round_float_0_0,
    (ROUND(money_data, 0, 0)) as round_money_0_0

FROM hf550c7_TestRound
GO

-- Function to round multiple types
CREATE FUNCTION dbo.hf550c7_RoundMultipleTypes
(
    @FloatInput FLOAT,
    @DecimalInput DECIMAL(10,4),
    @IntInput INT,
    @Decimals INT
)
RETURNS TABLE
AS
RETURN
(
    SELECT 
        ROUND(@FloatInput, @Decimals) AS RoundedFloat,
        ROUND(@DecimalInput, @Decimals) AS RoundedDecimal,
        ROUND(CAST(@IntInput AS FLOAT), @Decimals) AS RoundedInt
)
GO

-- View to demonstrate rounding of multiple types
CREATE VIEW dbo.hf550c7_RoundMultipleTypesView
AS
SELECT *
FROM dbo.hf550c7_RoundMultipleTypes(3.14159, 3.14159, 3, 2)
GO


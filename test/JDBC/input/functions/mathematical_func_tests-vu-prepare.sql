-- Test Tables
CREATE TABLE h5887cc_BABEL_5672_sqrt_exact_numeric_table
(
    id INT,
    numeric_val NUMERIC(12,2),
    decimal_val DECIMAL(12,2),
    bigint_val BIGINT,
    int_val INT,
    smallint_val SMALLINT,
    tinyint_val TINYINT,
    money_val MONEY,
    smallmoney_val SMALLMONEY,
    bit_val BIT,
);
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Positive values
VALUES 
(1, 144.00, 144.00, 144, 144, 144, 144, 144.00, 144.00, 1)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Zero values
VALUES 
(2, 0.00, 0.00, 0, 0, 0, 0, 0.00, 0.00, 0)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Irrational result
VALUES 
(3, 2.00, 2.00, 2, 2, 2, 2, 2.00, 2.00, NULL)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- NULL values
VALUES 
(4, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Large values
VALUES 
(5, 9999999999.99, 9999999999.99, 9223372036854775807, 2147483647, 32767, 255, 
    922337203685477.5807, 214748.3647, 1)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Small values
VALUES 
(6, 0.01, 0.01, 1, 1, 1, 1, 0.0001, 0.0001, 0)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Decimal values
VALUES 
(7, 12.25, 12.25, NULL, NULL, NULL, NULL, 12.25, 12.25, NULL)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Negative values
VALUES 
(8, -144.00, -144.00, -144, -144, -144, NULL, -144.00, -144.00, NULL)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_exact_numeric_table                                                    -- Overflow values
VALUES 
(9, 99999999999999999999999999999999999999.99, 99999999999999999999999999999999999999.99, 
    9223372036854775808, 2147483648, 32768, 256, 
    922337203685477.5808, 214748.3648, NULL)
GO

CREATE TABLE h5887cc_BABEL_5672_sqrt_approximate_numeric_table
(
    id INT,
    float_val FLOAT,
    real_val REAL,
);
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Positive values    
VALUES 
(1, 144.00, 144.00) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Zero values    
VALUES 
(2, 0.00 , 0.00) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Irrational result    
VALUES 
(3, 2.00, 2.00) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- NULL values    
VALUES 
(4, NULL, NULL) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Large values    
VALUES 
(5, 1.79E+308, 3.40E+38) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Small values    
VALUES 
(6, 2.23E-308, 1.18E-38) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Decimal values    
VALUES 
(7, 12.25, 12.25) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Negative values    
VALUES 
(8, -144.00, -144.00) 
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Overflow values
VALUES 
(9, 1.79E+309, 3.41E+38)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_approximate_numeric_table                                              -- Underflow values
VALUES 
(10, 2.22507E-308, 1.17549E-38)
GO

CREATE TABLE h5887cc_BABEL_5672_sqrt_char_table
(
    id INT,
    char_val CHAR(10),
    varchar_val VARCHAR(10),
);
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_char_table                                                             -- Positive values
VALUES 
(1, '144', '144')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_char_table                                                             -- Zero values
VALUES 
(2, '0', '0')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_char_table                                                             -- NULL values
VALUES 
(3, NULL, NULL)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_char_table                                                             -- Invalid string
VALUES 
(4, 'ABC', 'ABC')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_char_table                                                             -- Empty string
VALUES 
(5, '', '')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_char_table                                                             -- Overflow values
VALUES 
(6, '1.79E+309', '1.79E+309')
GO

CREATE TABLE h5887cc_BABEL_5672_sqrt_unicode_table
(
    id INT,
    nchar_val NCHAR(10),
    nvarchar_val NVARCHAR(10),
);
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_unicode_table                                                          -- Positive values
VALUES 
(1, N'144', N'144')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_unicode_table                                                          -- Zero values
VALUES 
(2, N'0', N'0')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_unicode_table                                                          -- NULL values
VALUES 
(3, NULL, NULL)
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_unicode_table                                                          -- Invalid string
VALUES 
(4, N'ABC', N'ABC')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_unicode_table                                                          -- Empty string
VALUES 
(5, N'', N'')
GO

INSERT INTO h5887cc_BABEL_5672_sqrt_unicode_table                                                          -- Overflow values
VALUES 
(6, N'1.79E+309', N'1.79E+309')
GO

-- Test Views
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric AS SELECT SQRT(CAST(144.00 AS NUMERIC(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_zero AS SELECT SQRT(CAST(0 AS NUMERIC(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_negative AS SELECT SQRT(CAST(-144.00 AS NUMERIC(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_null AS SELECT SQRT(CAST(NULL AS NUMERIC(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_max AS SELECT SQRT(CAST(99999999999999999999999999999999999999 AS NUMERIC(38,0)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_min AS SELECT SQRT(CAST(0.0000000000000000000000000000000000001 AS NUMERIC(38,37)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_overflow1 AS SELECT SQRT(99999999999999999999999999999999999999.99);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_numeric_overflow2 AS SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS NUMERIC(38,2)));
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal AS SELECT SQRT(CAST(144.00 AS DECIMAL(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_zero AS SELECT SQRT(CAST(0 AS DECIMAL(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_negative AS SELECT SQRT(CAST(-144.00 AS DECIMAL(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_null AS SELECT SQRT(CAST(NULL AS DECIMAL(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_max AS SELECT SQRT(CAST(99999999999999999999999999999999999999 AS DECIMAL(38,0)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_min AS SELECT SQRT(CAST(0.0000000000000000000000000000000000001 AS DECIMAL(38,37)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_overflow1 AS SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS DECIMAL(38,2)));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_decimal_overflow2 AS SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS DECIMAL));
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_bit AS SELECT SQRT(CAST(1 AS BIT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bit_zero AS SELECT SQRT(CAST(0 AS BIT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bit_null AS SELECT SQRT(CAST(NULL AS BIT));
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_int AS SELECT SQRT(CAST(144 AS INT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_int_zero AS SELECT SQRT(CAST(0 AS INT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_int_negative AS SELECT SQRT(CAST(-144 AS INT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_int_null AS SELECT SQRT(CAST(NULL AS INT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_int_max AS SELECT SQRT(2147483647);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_int_min AS SELECT SQRT(-2147483648);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_int_overflow AS SELECT SQRT(2147483648);
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint AS SELECT SQRT(CAST(144 AS BIGINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint_zero AS SELECT SQRT(CAST(0 AS BIGINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint_negative AS SELECT SQRT(CAST(-144 AS BIGINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint_null AS SELECT SQRT(CAST(NULL AS BIGINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint_max AS SELECT SQRT(9223372036854775807);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint_min AS SELECT SQRT(-9223372036854775808);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_bigint_overflow AS SELECT SQRT(9223372036854775808);
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint AS SELECT SQRT(CAST(144 AS SMALLINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint_zero AS SELECT SQRT(CAST(0 AS SMALLINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint_negative AS SELECT SQRT(CAST(-144 AS SMALLINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint_null AS SELECT SQRT(CAST(NULL AS SMALLINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint_max AS SELECT SQRT(32767);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint_min AS SELECT SQRT(-32768);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallint_overflow AS SELECT SQRT(32768);
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_tinyint AS SELECT SQRT(CAST(144 AS TINYINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_tinyint_zero AS SELECT SQRT(CAST(0 AS TINYINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_tinyint_null AS SELECT SQRT(CAST(NULL AS TINYINT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_tinyint_max AS SELECT SQRT(255);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_tinyint_min AS SELECT SQRT(0);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_tinyint_overflow AS SELECT SQRT(256);
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_float AS SELECT SQRT(CAST(144.00 AS FLOAT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_zero AS SELECT SQRT(CAST(0 AS FLOAT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_negative AS SELECT SQRT(CAST(-144.00 AS FLOAT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_null AS SELECT SQRT(CAST(NULL AS FLOAT));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_max AS SELECT SQRT(1.79E+308);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_min AS SELECT SQRT(2.23E-308);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_overflow AS SELECT SQRT(1.79E+309);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_float_underflow AS SELECT SQRT(2.22E-308);
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_real AS SELECT SQRT(CAST(144.00 AS REAL));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_zero AS SELECT SQRT(CAST(0 AS REAL));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_negative AS SELECT SQRT(CAST(-144.00 AS REAL));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_null AS SELECT SQRT(CAST(NULL AS REAL));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_max AS SELECT SQRT(3.40E+38);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_min AS SELECT SQRT(1.18E-38);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_overflow AS SELECT SQRT(3.41E+38);
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_real_underflow AS SELECT SQRT(1.17E-38);
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_money AS SELECT SQRT(CAST(144.00 AS MONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_money_zero AS SELECT SQRT(CAST(0 AS MONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_money_negative AS SELECT SQRT(CAST(-144.00 AS MONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_money_null AS SELECT SQRT(CAST(NULL AS MONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_money_max AS SELECT SQRT(CAST(922337203685477.5807 AS MONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_money_min AS SELECT SQRT(CAST(-922337203685477.5808 AS MONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_money_overflow AS SELECT SQRT(CAST(922337203685477.5808 AS MONEY));
GO

CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney AS SELECT SQRT(CAST(144.00 AS SMALLMONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney_zero AS SELECT SQRT(CAST(0 AS SMALLMONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney_negative AS SELECT SQRT(CAST(-144.00 AS SMALLMONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney_null AS SELECT SQRT(CAST(NULL AS SMALLMONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney_max AS SELECT SQRT(CAST(214748.3647 AS SMALLMONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney_min AS SELECT SQRT(CAST(-214748.3648 AS SMALLMONEY));
GO
CREATE VIEW h5887cc_BABEL_5672_sqrt_smallmoney_overflow AS SELECT SQRT(CAST(214748.3648 AS SMALLMONEY));
GO

-- Test Functions
CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_numeric()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(12.25 AS NUMERIC(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_numeric_zero()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(0 AS NUMERIC(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_numeric_negative()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(-12.25 AS NUMERIC(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_numeric_null()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(NULL AS NUMERIC(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_numeric_overflow()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS NUMERIC(38,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_decimal()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(12.25 AS DECIMAL(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_decimal_zero()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(0 AS DECIMAL(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_decimal_negative()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(-12.25 AS DECIMAL(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_decimal_null()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(NULL AS DECIMAL(12,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_decimal_overflow()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS DECIMAL(38,2))));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_bit()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(1 AS BIT)));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_bit_zero()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(0 AS BIT)));
END
GO

CREATE FUNCTION h5887cc_BABEL_5672_sqrt_test_bit_null()
RETURNS FLOAT
AS
BEGIN
    RETURN (SELECT SQRT(CAST(NULL AS BIT)));
END
GO

-- Test Procedures
CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_numeric_proc
AS
SELECT SQRT(CAST(12.25 AS NUMERIC(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_numeric_zero_proc
AS
SELECT SQRT(CAST(0 AS NUMERIC(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_numeric_negative_proc
AS
SELECT SQRT(CAST(-12.25 AS NUMERIC(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_numeric_null_proc
AS
SELECT SQRT(CAST(NULL AS NUMERIC(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_numeric_overflow_proc
AS
SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS NUMERIC(38,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_decimal_proc
AS
SELECT SQRT(CAST(12.25 AS DECIMAL(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_decimal_zero_proc
AS
SELECT SQRT(CAST(0 AS DECIMAL(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_decimal_negative_proc
AS
SELECT SQRT(CAST(-12.25 AS DECIMAL(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_decimal_null_proc
AS
SELECT SQRT(CAST(NULL AS DECIMAL(12,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_decimal_overflow_proc
AS
SELECT SQRT(CAST(99999999999999999999999999999999999999.99 AS DECIMAL(38,2)));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_bit_proc
AS
SELECT SQRT(CAST(1 AS BIT));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_bit_zero_proc
AS
SELECT SQRT(CAST(0 AS BIT));
GO

CREATE PROCEDURE h5887cc_BABEL_5672_sqrt_test_bit_null_proc
AS
SELECT SQRT(CAST(NULL AS BIT));
GO

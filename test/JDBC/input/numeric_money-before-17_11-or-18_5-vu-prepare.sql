-- implicite casting
create table h056984_babel_5512_t1 (a smallmoney)
GO
insert into h056984_babel_5512_t1 values(6.43)
GO

CREATE TABLE h056984_babel_5512_t2 (Price SMALLMONEY)
INSERT INTO h056984_babel_5512_t2 VALUES (100.50), (200.75), (300.25)
GO

CREATE TABLE h056984_babel_5512_t3 (
    OrderID INT,
    Amount SMALLMONEY,
    CustomerType VARCHAR(10)
)
GO

INSERT INTO h056984_babel_5512_t3 VALUES 
(1, 100.50, 'PREMIUM'),
(2, 200.75, 'REGULAR'),
(3, 300.25, 'PREMIUM')
GO

-- Functions with smallmoney
CREATE FUNCTION h056984_babel_5512_f1
(
    @amount SMALLMONEY,
    @multiplier DECIMAL(10,2)
)
RETURNS SMALLMONEY
AS
BEGIN
    RETURN @amount * @multiplier
END
GO

-- Function with Multiple CASE statements
CREATE FUNCTION h056984_babel_5512_f2
(
    @price SMALLMONEY,
    @customerType VARCHAR(10)
)
RETURNS SMALLMONEY
AS
BEGIN
    RETURN CASE @customerType
        WHEN 'PREMIUM' THEN @price * CAST(0.8 AS SMALLMONEY)
        WHEN 'REGULAR' THEN @price * CAST(0.9 AS SMALLMONEY)
        ELSE @price
    END
END
GO

-- More Complex Stored Procedures
CREATE PROCEDURE h056984_babel_5512_p1
    @basePrice SMALLMONEY,
    @quantity INT,
    @discountPercent SMALLMONEY,
    @taxRate SMALLMONEY,
    @totalPrice SMALLMONEY OUTPUT
AS
BEGIN
    DECLARE @subtotal SMALLMONEY
    DECLARE @discount SMALLMONEY
    DECLARE @tax SMALLMONEY

    SET @subtotal = @basePrice * @quantity
    SET @discount = @subtotal * (@discountPercent / 100)
    SET @subtotal = @subtotal - @discount
    SET @tax = @subtotal * (@taxRate / 100)
    SET @totalPrice = @subtotal + @tax
END
GO

CREATE TYPE h056984_SmallMoneyType FROM SMALLMONEY
GO
CREATE TYPE h056984_MoneyType FROM MONEY
GO

-- Procedure with multiple UDT parameters
CREATE PROCEDURE h056984_babel_5512_p2  @sm1 h056984_SmallMoneyType, @sm2 h056984_SmallMoneyType, @m1 h056984_MoneyType, @m2 h056984_MoneyType, @resultSm h056984_SmallMoneyType OUTPUT, @resultM h056984_MoneyType OUTPUT AS BEGIN SET @resultSm = @sm1 + @sm2 SET @resultM = @m1 + @m2 END
GO

-- Tables with UDT Columns
CREATE TABLE h056984_babel_5512_t4
(
    ID INT PRIMARY KEY,
    SmallMoneyCol h056984_SmallMoneyType,
    MoneyCol h056984_MoneyType
)
GO

INSERT INTO h056984_babel_5512_t4 VALUES
(1, 100.50, 1000.5678),
(2, 200.75, 2000.1234),
(3, 300.25, 3000.9876)
GO

-- Stored Procedures
CREATE PROCEDURE h056984_babel_5512_p3 @basePrice money, @quantity money, @totalPrice money OUTPUT AS BEGIN SET @totalPrice = @basePrice + @quantity END
GO

CREATE PROCEDURE h056984_babel_5512_p4 @basePrice money, @quantity money, @totalPrice h056984_MoneyType OUTPUT AS BEGIN SET @totalPrice = @basePrice + @quantity END
GO

CREATE PROCEDURE h056984_babel_5512_p5 @basePrice h056984_MoneyType, @quantity h056984_MoneyType, @totalPrice h056984_MoneyType OUTPUT AS BEGIN SET @totalPrice = @basePrice + @quantity END
GO

CREATE TYPE h056984_babel_5512_varcharudt FROM varchar
GO

-- varchar
CREATE PROCEDURE h056984_babel_5512_p4_varchar @basePrice varchar, @quantity varchar, @totalPrice h056984_babel_5512_varcharudt OUTPUT AS BEGIN SET @totalPrice = @basePrice + @quantity END
GO

create type h056984_babel_5512_decimaludt FROM decimal
GO

-- decimal
CREATE PROCEDURE h056984_babel_5512_p4_dec @basePrice decimal, @quantity decimal, @totalPrice h056984_babel_5512_decimaludt OUTPUT AS BEGIN SET @totalPrice = @basePrice + @quantity END
GO

-- scale/precision in case of aggregate
CREATE PROCEDURE h056984_babel_5512_get_column_info_p1 @table_name text AS BEGIN SELECT c.[name] AS column_name, t.[name] AS [type_name], c.[max_length], c.[precision],c.[scale] FROM sys.columns c INNER JOIN sys.types t ON c.user_type_id = t.user_type_id WHERE object_id = object_id(@table_name) ORDER BY c.[name];
END
GO

CREATE TABLE h056984_babel_5512_t5 ( ID INT IDENTITY(1,1), Amount Int, a_tiny tinyint, b_smallint smallint, c_big bigint, d_fl float, e_real real, f_mon money, g_smallmoney smallmoney, h_smallmoneyUDT h056984_SmallMoneyType, i_moneyudt h056984_MoneyType);
GO

SELECT SUM(Amount) * 1.1 AS TotalWithMarkup, sum(a_tiny) * 1.1 as mul1, sum(b_smallint) * 1.1 as mul2, sum(c_big) * 1.1 as mul3, sum(d_fl) * 1.1 as mul4, sum(e_real) * 1.1 as mul5, sum(f_mon) * 1.1 as mul6, sum(g_smallmoney) * 1.1 as mul7 , sum(h_smallmoneyUDT) * 1.1 as mul8udtsmallmoney, sum(i_moneyudt) * 1.1 as mul8moneyudt INTO h056984_babel_5512_t6 FROM h056984_babel_5512_t5;
GO

CREATE SCHEMA sys_parameters_vu_prepare_sch
GO

CREATE TYPE sys_parameters_vu_prepare_tt AS TABLE (a INT, b NVARCHAR(10))
GO

CREATE TYPE sys_parameters_vu_prepare_ud FROM VARCHAR(20)
GO

-- input, OUTPUT, default value and table-valued parameters
CREATE PROCEDURE sys_parameters_vu_prepare_modes
    @in INT,
    @out INT OUTPUT,
    @def NVARCHAR(10) = N'x',
    @tvp sys_parameters_vu_prepare_tt READONLY
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_noparams
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_cursor @cur CURSOR VARYING OUTPUT, @n INT
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_strings
    @c1 CHAR(1), @c2 CHAR(8000), @c3 VARCHAR(1), @c4 VARCHAR(8000), @c5 VARCHAR(MAX),
    @c6 NCHAR(1), @c7 NCHAR(4000), @c8 NVARCHAR(1), @c9 NVARCHAR(4000), @c10 NVARCHAR(MAX),
    @c11 BINARY(1), @c12 BINARY(8000), @c13 VARBINARY(1), @c14 VARBINARY(8000), @c15 VARBINARY(MAX),
    @c16 SYSNAME, @c17 sys_parameters_vu_prepare_ud, @c18 XML, @c19 CHAR, @c20 VARCHAR, @c21 NVARCHAR
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_numbers
    @n1 TINYINT, @n2 SMALLINT, @n3 INT, @n4 BIGINT, @n5 BIT, @n6 DECIMAL(1,0), @n7 DECIMAL(38,38),
    @n8 DECIMAL(18,4), @n9 NUMERIC, @n10 NUMERIC(10), @n11 FLOAT, @n12 FLOAT(24), @n13 FLOAT(53),
    @n14 REAL, @n15 MONEY, @n16 SMALLMONEY, @n17 DECIMAL
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_dates
    @d1 DATE, @d2 TIME(0), @d3 TIME(3), @d4 DATETIME2(0), @d5 DATETIME2(4),
    @d6 DATETIMEOFFSET(0), @d7 DATETIMEOFFSET(5), @d8 DATETIME, @d9 SMALLDATETIME,
    @d10 UNIQUEIDENTIFIER, @d11 SQL_VARIANT
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_lobs @t TEXT, @nt NTEXT, @im IMAGE
AS
SELECT 1
GO

-- scalar, multi-statement table-valued and inline table-valued functions
CREATE FUNCTION sys_parameters_vu_prepare_scalar (@i INT, @s VARCHAR(10)) RETURNS DECIMAL(12,2)
AS
BEGIN
    RETURN 1
END
GO

CREATE FUNCTION sys_parameters_vu_prepare_scalar_max () RETURNS NVARCHAR(MAX)
AS
BEGIN
    RETURN N'a'
END
GO

CREATE FUNCTION sys_parameters_vu_prepare_tvf (@i INT, @s NVARCHAR(5))
RETURNS @r TABLE (c INT, d NVARCHAR(5))
AS
BEGIN
    INSERT @r VALUES (@i, @s)
    RETURN
END
GO

CREATE FUNCTION sys_parameters_vu_prepare_itvf (@i INT, @tvp sys_parameters_vu_prepare_tt READONLY)
RETURNS TABLE
AS
RETURN (SELECT @i AS c)
GO

-- names (reported in lower case, BABEL-4763)
CREATE PROCEDURE sys_parameters_vu_prepare_names
    @MixedCase INT,
    @UPPER INT
AS
SELECT 1
GO

CREATE PROCEDURE [sys_parameters_vu_prepare_with space] @a INT
AS
SELECT 1
GO

-- same procedure name in two schemas
CREATE PROCEDURE sys_parameters_vu_prepare_same @a_dbo INT
AS
SELECT 1
GO

CREATE PROCEDURE sys_parameters_vu_prepare_sch.sys_parameters_vu_prepare_same @b_sch INT, @c_sch BIGINT
AS
SELECT 1
GO

-- a login that can execute only one of the procedures
CREATE LOGIN sys_parameters_vu_prepare_login WITH PASSWORD = '12345678'
GO

CREATE USER sys_parameters_vu_prepare_user FOR LOGIN sys_parameters_vu_prepare_login
GO

GRANT EXECUTE ON sys_parameters_vu_prepare_modes TO sys_parameters_vu_prepare_user
GO

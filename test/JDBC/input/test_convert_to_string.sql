-- =============================================
-- Expicit Casting using Convert Function
-- =============================================

-- Create table with all data types
CREATE TABLE convert_source_t1 (
    -- Integer Types
    IntCol INT,
    BigintCol BIGINT,
    SmallintCol SMALLINT,
    TinyintCol TINYINT,
    BitCol BIT,

    -- Decimal Types
    DecimalCol DECIMAL(18,2),
    NumericCol NUMERIC(18,2),
    FloatCol FLOAT,
    RealCol REAL,
    MoneyCol MONEY,
    SmallmoneyCol SMALLMONEY,

    -- Date/Time Types
    DatetimeCol DATETIME,
    DateCol DATE,
    TimeCol TIME,
    Datetime2Col DATETIME2,
    SmalldatetimeCol SMALLDATETIME,
    DatetimeoffsetCol DATETIMEOFFSET,

    -- String Types
    CharCol CHAR(10),
    VarcharCol VARCHAR(50),
    NcharCol NCHAR(10),
    NvarcharCol NVARCHAR(50),
    TextCol TEXT,
    NtextCol NTEXT,

    -- Binary and Other Types
    BinaryCol BINARY(10),
    VarbinaryCol VARBINARY(50),
    ImageCol IMAGE,
    UniqueidCol UNIQUEIDENTIFIER,
    XmlCol XML,
    GeometryCol GEOMETRY,
    GeographyCol GEOGRAPHY,
    SqlvariantCol SQL_VARIANT
);
GO

-- Integer Types
CREATE TYPE h202d03_udt_int FROM INT;
CREATE TYPE h202d03_udt_bigint FROM BIGINT;
CREATE TYPE h202d03_udt_smallint FROM SMALLINT;
CREATE TYPE h202d03_udt_tinyint FROM TINYINT;
CREATE TYPE h202d03_udt_bit FROM BIT;
GO

-- Decimal Types
CREATE TYPE h202d03_udt_decimal FROM DECIMAL(18,2);
CREATE TYPE h202d03_udt_numeric FROM NUMERIC(18,2);
CREATE TYPE h202d03_udt_float FROM FLOAT;
CREATE TYPE h202d03_udt_real FROM REAL;
CREATE TYPE h202d03_udt_money FROM MONEY;
CREATE TYPE h202d03_udt_smallmoney FROM SMALLMONEY;
GO

-- Date/Time Types
CREATE TYPE h202d03_udt_datetime FROM DATETIME;
CREATE TYPE h202d03_udt_date FROM DATE;
CREATE TYPE h202d03_udt_time FROM TIME;
CREATE TYPE h202d03_udt_datetime2 FROM DATETIME2;
CREATE TYPE h202d03_udt_smalldatetime FROM SMALLDATETIME;
CREATE TYPE h202d03_udt_datetimeoffset FROM DATETIMEOFFSET;
GO

-- String Types
CREATE TYPE h202d03_udt_char FROM CHAR(10);
CREATE TYPE h202d03_udt_varchar FROM VARCHAR(50);
CREATE TYPE h202d03_udt_nchar FROM NCHAR(10);
CREATE TYPE h202d03_udt_nvarchar FROM NVARCHAR(50);
CREATE TYPE h202d03_udt_text FROM TEXT;
CREATE TYPE h202d03_udt_ntext FROM NTEXT;
GO

-- Binary and Other Types
CREATE TYPE h202d03_udt_binary FROM BINARY(10);
CREATE TYPE h202d03_udt_varbinary FROM VARBINARY(50);
CREATE TYPE h202d03_udt_image FROM IMAGE;
CREATE TYPE h202d03_udt_uniqueidentifier FROM UNIQUEIDENTIFIER;
CREATE TYPE h202d03_udt_sqlvariant FROM SQL_VARIANT;
GO

-- Create table with UDT columns
CREATE TABLE convert_source_udt_t1 (
    -- Integer Types
    IntCol h202d03_udt_int,
    BigintCol h202d03_udt_bigint,
    SmallintCol h202d03_udt_smallint,
    TinyintCol h202d03_udt_tinyint,
    BitCol h202d03_udt_bit,

    -- Decimal Types
    DecimalCol h202d03_udt_decimal,
    NumericCol h202d03_udt_numeric,
    FloatCol h202d03_udt_float,
    RealCol h202d03_udt_real,
    MoneyCol h202d03_udt_money,
    SmallmoneyCol h202d03_udt_smallmoney,

    -- Date/Time Types
    DatetimeCol h202d03_udt_datetime,
    DateCol h202d03_udt_date,
    TimeCol h202d03_udt_time,
    Datetime2Col h202d03_udt_datetime2,
    SmalldatetimeCol h202d03_udt_smalldatetime,
    DatetimeoffsetCol h202d03_udt_datetimeoffset,

    -- String Types
    CharCol h202d03_udt_char,
    VarcharCol h202d03_udt_varchar,
    NcharCol h202d03_udt_nchar,
    NvarcharCol h202d03_udt_nvarchar,
    TextCol h202d03_udt_text,
    NtextCol h202d03_udt_ntext,

    -- Binary and Other Types
    BinaryCol h202d03_udt_binary,
    VarbinaryCol h202d03_udt_varbinary,
    ImageCol h202d03_udt_image,
    UniqueidCol h202d03_udt_uniqueidentifier,
    SqlvariantCol h202d03_udt_sqlvariant
);
GO

-- Insert test data
INSERT INTO convert_source_t1 VALUES (
    -- Integer Types
    123, 123456789, 12345, 255, 1,
    
    -- Decimal Types
    123.45, 123.45, 123.45, 123.45, 123.45, 123.45,
    
    -- Date/Time Types
    '2024-01-15 12:34:56', '2024-01-15', '12:34:56',
    '2024-01-15 12:34:56.1234567', '2024-01-15 12:34:00',
    '2024-01-15 12:34:56.1234567 +00:00',
    
    -- String Types
    'Test', 'Test String', N'Test', N'Test String',
    'Test Text', N'Test NText',
    
    -- Binary and Other Types
    0x4142434445, 0x4142434445, 0x4142434445,
    '9641D381-A27F-40A0-8FB9-42216F635D4A', '<root>test</root>',
    geometry::STGeomFromText('POINT (3 4)', 0),
    geography::STGeomFromText('POINT(-122.34900 47.65100)', 4326),
    123
);
GO

-- Insert test data
INSERT INTO convert_source_udt_t1 VALUES (
    -- Integer Types
    123, 123456789, 12345, 255, 1,
    
    -- Decimal Types
    123.45, 123.45, 123.45, 123.45, 123.45, 123.45,
    
    -- Date/Time Types
    '2024-01-15 12:34:56', '2024-01-15', '12:34:56',
    '2024-01-15 12:34:56.1234567', '2024-01-15 12:34:00',
    '2024-01-15 12:34:56.1234567 +00:00',
    
    -- String Types
    'Test', 'Test String', N'Test', N'Test String',
    'Test Text', N'Test NText',
    
    -- Binary and Other Types
    0x4142434445, 0x4142434445, 0x4142434445,
    '9641D381-A27F-40A0-8FB9-42216F635D4A',
    123
);
GO

-- Integer Types
SELECT CONVERT(CHAR(10), IntCol), CONVERT(VARCHAR(10), IntCol), CONVERT(NCHAR(10), IntCol), CONVERT(NVARCHAR(10), IntCol), CONVERT(TEXT, IntCol), CONVERT(NTEXT, IntCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), BigintCol), CONVERT(VARCHAR(20), BigintCol), CONVERT(NCHAR(20), BigintCol), CONVERT(NVARCHAR(20), BigintCol), CONVERT(TEXT, BigintCol), CONVERT(NTEXT, BigintCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(10), SmallintCol), CONVERT(VARCHAR(10), SmallintCol), CONVERT(NCHAR(10), SmallintCol), CONVERT(NVARCHAR(10), SmallintCol), CONVERT(TEXT, SmallintCol), CONVERT(NTEXT, SmallintCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(10), TinyintCol), CONVERT(VARCHAR(10), TinyintCol), CONVERT(NCHAR(10), TinyintCol), CONVERT(NVARCHAR(10), TinyintCol), CONVERT(TEXT, TinyintCol), CONVERT(NTEXT, TinyintCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(10), BitCol), CONVERT(VARCHAR(10), BitCol), CONVERT(NCHAR(10), BitCol), CONVERT(NVARCHAR(10), BitCol), CONVERT(TEXT, BitCol), CONVERT(NTEXT, BitCol) FROM convert_source_t1;
GO

-- Integer Types UDT
SELECT CONVERT(CHAR(10), IntCol), CONVERT(VARCHAR(10), IntCol), CONVERT(NCHAR(10), IntCol), CONVERT(NVARCHAR(10), IntCol), CONVERT(TEXT, IntCol), CONVERT(NTEXT, IntCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), BigintCol), CONVERT(VARCHAR(20), BigintCol), CONVERT(NCHAR(20), BigintCol), CONVERT(NVARCHAR(20), BigintCol), CONVERT(TEXT, BigintCol), CONVERT(NTEXT, BigintCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(10), SmallintCol), CONVERT(VARCHAR(10), SmallintCol), CONVERT(NCHAR(10), SmallintCol), CONVERT(NVARCHAR(10), SmallintCol), CONVERT(TEXT, SmallintCol), CONVERT(NTEXT, SmallintCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(10), TinyintCol), CONVERT(VARCHAR(10), TinyintCol), CONVERT(NCHAR(10), TinyintCol), CONVERT(NVARCHAR(10), TinyintCol), CONVERT(TEXT, TinyintCol), CONVERT(NTEXT, TinyintCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(10), BitCol), CONVERT(VARCHAR(10), BitCol), CONVERT(NCHAR(10), BitCol), CONVERT(NVARCHAR(10), BitCol), CONVERT(TEXT, BitCol), CONVERT(NTEXT, BitCol) FROM convert_source_udt_t1;
GO

-- Decimal Types
SELECT CONVERT(CHAR(10), DecimalCol), CONVERT(VARCHAR(10), DecimalCol), CONVERT(NCHAR(10), DecimalCol), CONVERT(NVARCHAR(10), DecimalCol), CONVERT(TEXT, DecimalCol), CONVERT(NTEXT, DecimalCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(10), NumericCol), CONVERT(VARCHAR(10), NumericCol), CONVERT(NCHAR(10), NumericCol), CONVERT(NVARCHAR(10), NumericCol), CONVERT(TEXT, NumericCol), CONVERT(NTEXT, NumericCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), FloatCol), CONVERT(VARCHAR(20), FloatCol), CONVERT(NCHAR(20), FloatCol), CONVERT(NVARCHAR(20), FloatCol), CONVERT(TEXT, FloatCol), CONVERT(NTEXT, FloatCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), RealCol), CONVERT(VARCHAR(20), RealCol), CONVERT(NCHAR(20), RealCol), CONVERT(NVARCHAR(20), RealCol), CONVERT(TEXT, RealCol), CONVERT(NTEXT, RealCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), MoneyCol), CONVERT(VARCHAR(20), MoneyCol), CONVERT(NCHAR(20), MoneyCol), CONVERT(NVARCHAR(20), MoneyCol), CONVERT(TEXT, MoneyCol), CONVERT(NTEXT, MoneyCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), SmallmoneyCol), CONVERT(VARCHAR(20), SmallmoneyCol), CONVERT(NCHAR(20), SmallmoneyCol), CONVERT(NVARCHAR(20), SmallmoneyCol), CONVERT(TEXT, SmallmoneyCol), CONVERT(NTEXT, SmallmoneyCol) FROM convert_source_t1;
GO

-- Decimal Types UDT
SELECT CONVERT(CHAR(10), DecimalCol), CONVERT(VARCHAR(10), DecimalCol), CONVERT(NCHAR(10), DecimalCol), CONVERT(NVARCHAR(10), DecimalCol), CONVERT(TEXT, DecimalCol), CONVERT(NTEXT, DecimalCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(10), NumericCol), CONVERT(VARCHAR(10), NumericCol), CONVERT(NCHAR(10), NumericCol), CONVERT(NVARCHAR(10), NumericCol), CONVERT(TEXT, NumericCol), CONVERT(NTEXT, NumericCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), FloatCol), CONVERT(VARCHAR(20), FloatCol), CONVERT(NCHAR(20), FloatCol), CONVERT(NVARCHAR(20), FloatCol), CONVERT(TEXT, FloatCol), CONVERT(NTEXT, FloatCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), RealCol), CONVERT(VARCHAR(20), RealCol), CONVERT(NCHAR(20), RealCol), CONVERT(NVARCHAR(20), RealCol), CONVERT(TEXT, RealCol), CONVERT(NTEXT, RealCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), MoneyCol), CONVERT(VARCHAR(20), MoneyCol), CONVERT(NCHAR(20), MoneyCol), CONVERT(NVARCHAR(20), MoneyCol), CONVERT(TEXT, MoneyCol), CONVERT(NTEXT, MoneyCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), SmallmoneyCol), CONVERT(VARCHAR(20), SmallmoneyCol), CONVERT(NCHAR(20), SmallmoneyCol), CONVERT(NVARCHAR(20), SmallmoneyCol), CONVERT(TEXT, SmallmoneyCol), CONVERT(NTEXT, SmallmoneyCol) FROM convert_source_udt_t1;
GO

-- Date/Time Types
SELECT CONVERT(CHAR(30), DatetimeCol), CONVERT(VARCHAR(30), DatetimeCol), CONVERT(NCHAR(30), DatetimeCol), CONVERT(NVARCHAR(30), DatetimeCol), CONVERT(TEXT, DatetimeCol), CONVERT(NTEXT, DatetimeCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(30), DateCol), CONVERT(VARCHAR(30), DateCol), CONVERT(NCHAR(30), DateCol), CONVERT(NVARCHAR(30), DateCol), CONVERT(TEXT, DateCol), CONVERT(NTEXT, DateCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(30), TimeCol), CONVERT(VARCHAR(30), TimeCol), CONVERT(NCHAR(30), TimeCol), CONVERT(NVARCHAR(30), TimeCol), CONVERT(TEXT, TimeCol), CONVERT(NTEXT, TimeCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(30), Datetime2Col), CONVERT(VARCHAR(30), Datetime2Col), CONVERT(NCHAR(30), Datetime2Col), CONVERT(NVARCHAR(30), Datetime2Col), CONVERT(TEXT, Datetime2Col), CONVERT(NTEXT, Datetime2Col) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(30), SmalldatetimeCol), CONVERT(VARCHAR(30), SmalldatetimeCol), CONVERT(NCHAR(30), SmalldatetimeCol), CONVERT(NVARCHAR(30), SmalldatetimeCol), CONVERT(TEXT, SmalldatetimeCol), CONVERT(NTEXT, SmalldatetimeCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), DatetimeoffsetCol), CONVERT(VARCHAR(50), DatetimeoffsetCol), CONVERT(NCHAR(50), DatetimeoffsetCol), CONVERT(NVARCHAR(50), DatetimeoffsetCol), CONVERT(TEXT, DatetimeoffsetCol), CONVERT(NTEXT, DatetimeoffsetCol) FROM convert_source_t1;
GO

-- Date/Time Types UDT
SELECT CONVERT(CHAR(30), DatetimeCol), CONVERT(VARCHAR(30), DatetimeCol), CONVERT(NCHAR(30), DatetimeCol), CONVERT(NVARCHAR(30), DatetimeCol), CONVERT(TEXT, DatetimeCol), CONVERT(NTEXT, DatetimeCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(30), DateCol), CONVERT(VARCHAR(30), DateCol), CONVERT(NCHAR(30), DateCol), CONVERT(NVARCHAR(30), DateCol), CONVERT(TEXT, DateCol), CONVERT(NTEXT, DateCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(30), TimeCol), CONVERT(VARCHAR(30), TimeCol), CONVERT(NCHAR(30), TimeCol), CONVERT(NVARCHAR(30), TimeCol), CONVERT(TEXT, TimeCol), CONVERT(NTEXT, TimeCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(30), Datetime2Col), CONVERT(VARCHAR(30), Datetime2Col), CONVERT(NCHAR(30), Datetime2Col), CONVERT(NVARCHAR(30), Datetime2Col), CONVERT(TEXT, Datetime2Col), CONVERT(NTEXT, Datetime2Col) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(30), SmalldatetimeCol), CONVERT(VARCHAR(30), SmalldatetimeCol), CONVERT(NCHAR(30), SmalldatetimeCol), CONVERT(NVARCHAR(30), SmalldatetimeCol), CONVERT(TEXT, SmalldatetimeCol), CONVERT(NTEXT, SmalldatetimeCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(50), DatetimeoffsetCol), CONVERT(VARCHAR(50), DatetimeoffsetCol), CONVERT(NCHAR(50), DatetimeoffsetCol), CONVERT(NVARCHAR(50), DatetimeoffsetCol), CONVERT(TEXT, DatetimeoffsetCol), CONVERT(NTEXT, DatetimeoffsetCol) FROM convert_source_udt_t1;
GO

-- String Types
SELECT CONVERT(CHAR(20), CharCol), CONVERT(VARCHAR(20), CharCol), CONVERT(NCHAR(20), CharCol), CONVERT(NVARCHAR(20), CharCol), CONVERT(TEXT, CharCol), CONVERT(NTEXT, CharCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), VarcharCol), CONVERT(VARCHAR(50), VarcharCol), CONVERT(NCHAR(50), VarcharCol), CONVERT(NVARCHAR(50), VarcharCol), CONVERT(TEXT, VarcharCol), CONVERT(NTEXT, VarcharCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), NcharCol), CONVERT(VARCHAR(20), NcharCol), CONVERT(NCHAR(20), NcharCol), CONVERT(NVARCHAR(20), NcharCol), CONVERT(TEXT, NcharCol), CONVERT(NTEXT, NcharCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), NvarcharCol), CONVERT(VARCHAR(50), NvarcharCol), CONVERT(NCHAR(50), NvarcharCol), CONVERT(NVARCHAR(50), NvarcharCol), CONVERT(TEXT, NvarcharCol), CONVERT(NTEXT, NvarcharCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), TextCol), CONVERT(VARCHAR(50), TextCol), CONVERT(NCHAR(50), TextCol), CONVERT(NVARCHAR(50), TextCol), CONVERT(TEXT, TextCol), CONVERT(NTEXT, TextCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), NtextCol), CONVERT(VARCHAR(50), NtextCol), CONVERT(NCHAR(50), NtextCol), CONVERT(NVARCHAR(50), NtextCol), CONVERT(TEXT, NtextCol), CONVERT(NTEXT, NtextCol) FROM convert_source_t1;
GO

-- String Types UDT
SELECT CONVERT(CHAR(20), CharCol), CONVERT(VARCHAR(20), CharCol), CONVERT(NCHAR(20), CharCol), CONVERT(NVARCHAR(20), CharCol), CONVERT(TEXT, CharCol), CONVERT(NTEXT, CharCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(50), VarcharCol), CONVERT(VARCHAR(50), VarcharCol), CONVERT(NCHAR(50), VarcharCol), CONVERT(NVARCHAR(50), VarcharCol), CONVERT(TEXT, VarcharCol), CONVERT(NTEXT, VarcharCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), NcharCol), CONVERT(VARCHAR(20), NcharCol), CONVERT(NCHAR(20), NcharCol), CONVERT(NVARCHAR(20), NcharCol), CONVERT(TEXT, NcharCol), CONVERT(NTEXT, NcharCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(50), NvarcharCol), CONVERT(VARCHAR(50), NvarcharCol), CONVERT(NCHAR(50), NvarcharCol), CONVERT(NVARCHAR(50), NvarcharCol), CONVERT(TEXT, NvarcharCol), CONVERT(NTEXT, NvarcharCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(50), TextCol), CONVERT(VARCHAR(50), TextCol), CONVERT(NCHAR(50), TextCol), CONVERT(NVARCHAR(50), TextCol), CONVERT(TEXT, TextCol), CONVERT(NTEXT, TextCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(50), NtextCol), CONVERT(VARCHAR(50), NtextCol), CONVERT(NCHAR(50), NtextCol), CONVERT(NVARCHAR(50), NtextCol), CONVERT(TEXT, NtextCol), CONVERT(NTEXT, NtextCol) FROM convert_source_udt_t1;
GO

-- Binary and Other Types
SELECT CONVERT(CHAR(20), BinaryCol), CONVERT(VARCHAR(20), BinaryCol), CONVERT(NCHAR(20), BinaryCol), CONVERT(NVARCHAR(20), BinaryCol), CONVERT(TEXT, BinaryCol), CONVERT(NTEXT, BinaryCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), VarbinaryCol), CONVERT(VARCHAR(20), VarbinaryCol), CONVERT(NCHAR(20), VarbinaryCol), CONVERT(NVARCHAR(20), VarbinaryCol), CONVERT(TEXT, VarbinaryCol), CONVERT(NTEXT, VarbinaryCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), ImageCol), CONVERT(VARCHAR(20), ImageCol), CONVERT(NCHAR(20), ImageCol), CONVERT(NVARCHAR(20), ImageCol), CONVERT(TEXT, ImageCol), CONVERT(NTEXT, ImageCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(36), UniqueidCol), CONVERT(VARCHAR(36), UniqueidCol), CONVERT(NCHAR(36), UniqueidCol), CONVERT(NVARCHAR(36), UniqueidCol), CONVERT(TEXT, UniqueidCol), CONVERT(NTEXT, UniqueidCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), XmlCol), CONVERT(VARCHAR(50), XmlCol), CONVERT(NCHAR(50), XmlCol), CONVERT(NVARCHAR(50), XmlCol), CONVERT(TEXT, XmlCol), CONVERT(NTEXT, XmlCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), GeometryCol), CONVERT(VARCHAR(50), GeometryCol), CONVERT(NCHAR(50), GeometryCol), CONVERT(NVARCHAR(50), GeometryCol), CONVERT(TEXT, GeometryCol), CONVERT(NTEXT, GeometryCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(50), GeographyCol), CONVERT(VARCHAR(50), GeographyCol), CONVERT(NCHAR(50), GeographyCol), CONVERT(NVARCHAR(50), GeographyCol), CONVERT(TEXT, GeographyCol), CONVERT(NTEXT, GeographyCol) FROM convert_source_t1;
GO

SELECT CONVERT(CHAR(20), SqlvariantCol), CONVERT(VARCHAR(20), SqlvariantCol), CONVERT(NCHAR(20), SqlvariantCol), CONVERT(NVARCHAR(20), SqlvariantCol), CONVERT(TEXT, SqlvariantCol), CONVERT(NTEXT, SqlvariantCol) FROM convert_source_t1;
GO

-- Binary and Other Types UDT
SELECT CONVERT(CHAR(20), BinaryCol), CONVERT(VARCHAR(20), BinaryCol), CONVERT(NCHAR(20), BinaryCol), CONVERT(NVARCHAR(20), BinaryCol), CONVERT(TEXT, BinaryCol), CONVERT(NTEXT, BinaryCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), VarbinaryCol), CONVERT(VARCHAR(20), VarbinaryCol), CONVERT(NCHAR(20), VarbinaryCol), CONVERT(NVARCHAR(20), VarbinaryCol), CONVERT(TEXT, VarbinaryCol), CONVERT(NTEXT, VarbinaryCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), ImageCol), CONVERT(VARCHAR(20), ImageCol), CONVERT(NCHAR(20), ImageCol), CONVERT(NVARCHAR(20), ImageCol), CONVERT(TEXT, ImageCol), CONVERT(NTEXT, ImageCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(36), UniqueidCol), CONVERT(VARCHAR(36), UniqueidCol), CONVERT(NCHAR(36), UniqueidCol), CONVERT(NVARCHAR(36), UniqueidCol), CONVERT(TEXT, UniqueidCol), CONVERT(NTEXT, UniqueidCol) FROM convert_source_udt_t1;
GO

SELECT CONVERT(CHAR(20), SqlvariantCol), CONVERT(VARCHAR(20), SqlvariantCol), CONVERT(NCHAR(20), SqlvariantCol), CONVERT(NVARCHAR(20), SqlvariantCol), CONVERT(TEXT, SqlvariantCol), CONVERT(NTEXT, SqlvariantCol) FROM convert_source_udt_t1;
GO


-- =============================================
-- Expicit Casting using Convert Function with Style Parameter: Date and Time related Datatypes
-- =============================================

-- Datetime
-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 0) AS Default_Style_0 FROM convert_source_t1;  -- Nov 15 2023  9:01AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 100) AS Default_Style_100 FROM convert_source_t1;  -- Nov 15 2023  9:01AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 0) AS Default_Style_0 FROM convert_source_udt_t1;  -- Nov 15 2023  9:01AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 100) AS Default_Style_100 FROM convert_source_udt_t1;  -- Nov 15 2023  9:01AM
GO

-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 1) AS US_Style_1 FROM convert_source_t1;   -- 11/15/2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 101) AS US_Style_101 FROM convert_source_t1;   -- 11/15/2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 1) AS US_Style_1 FROM convert_source_udt_t1;   -- 11/15/2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 101) AS US_Style_101 FROM convert_source_udt_t1;   -- 11/15/2023
GO

-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 2) AS ANSI_Style_2 FROM convert_source_t1;   -- 23.11.15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 102) AS ANSI_Style_102 FROM convert_source_t1;   -- 2023.11.15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 2) AS ANSI_Style_2 FROM convert_source_udt_t1;   -- 23.11.15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 102) AS ANSI_Style_102 FROM convert_source_udt_t1;   -- 2023.11.15
GO

-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 3) AS British_Style_3 FROM convert_source_t1;   -- 15/11/23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 103) AS British_Style_103 FROM convert_source_t1;   -- 15/11/2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 3) AS British_Style_3 FROM convert_source_udt_t1;   -- 15/11/23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 103) AS British_Style_103 FROM convert_source_udt_t1;   -- 15/11/2023
GO

-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 4) AS German_Style_4 FROM convert_source_udt_t1;   -- 15.11.23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 104) AS German_Style_104 FROM convert_source_udt_t1;   -- 15.11.2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 4) AS German_Style_4 FROM convert_source_udt_t1;   -- 15.11.23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 104) AS German_Style_104 FROM convert_source_udt_t1;   -- 15.11.2023
GO

-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 5) AS Italian_Style_5 FROM convert_source_t1;   -- 15-11-23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 105) AS Italian_Style_105 FROM convert_source_t1;   -- 15-11-2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 5) AS Italian_Style_5 FROM convert_source_udt_t1;   -- 15-11-23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 105) AS Italian_Style_105 FROM convert_source_udt_t1;   -- 15-11-2023
GO

-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 6) AS Style_6 FROM convert_source_t1;   -- 15 Nov 23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 106) AS Style_106 FROM convert_source_t1;   -- 15 Nov 2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 6) AS Style_6 FROM convert_source_udt_t1;   -- 15 Nov 23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 106) AS Style_106 FROM convert_source_udt_t1;   -- 15 Nov 2023
GO

-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 7) AS Style_7 FROM convert_source_t1;   -- Nov 15, 23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 107) AS Style_107 FROM convert_source_t1;   -- Nov 15, 2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 7) AS Style_7 FROM convert_source_udt_t1;   -- Nov 15, 23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 107) AS Style_107 FROM convert_source_udt_t1;   -- Nov 15, 2023
GO

-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 8) AS Time_Style_8 FROM convert_source_t1;   -- 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 108) AS Time_Style_108 FROM convert_source_t1;   -- 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 8) AS Time_Style_8 FROM convert_source_udt_t1;   -- 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 108) AS Time_Style_108 FROM convert_source_udt_t1;   -- 09:01:23
GO

-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 9) AS Style_9 FROM convert_source_t1;   -- Nov 15 23  9:01:23:123AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 109) AS Style_109 FROM convert_source_t1;   -- Nov 15 2023  9:01:23:123AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 9) AS Style_9 FROM convert_source_udt_t1;   -- Nov 15 23  9:01:23:123AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 109) AS Style_109 FROM convert_source_udt_t1;   -- Nov 15 2023  9:01:23:123AM
GO

-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 10) AS Style_10 FROM convert_source_t1;  -- 11-15-23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 110) AS Style_110 FROM convert_source_t1;  -- 11-15-2023
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 10) AS Style_10 FROM convert_source_udt_t1;  -- 11-15-23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 110) AS Style_110 FROM convert_source_udt_t1;  -- 11-15-2023
GO

-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 11) AS Style_11 FROM convert_source_t1;  -- 23/11/15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 111) AS Style_111 FROM convert_source_t1;  -- 2023/11/15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 11) AS Style_11 FROM convert_source_udt_t1;  -- 23/11/15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 111) AS Style_111 FROM convert_source_udt_t1;  -- 2023/11/15
GO

-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 12) AS Style_12 FROM convert_source_t1;  -- 231115
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 112) AS Style_112 FROM convert_source_t1;  -- 20231115
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 12) AS Style_12 FROM convert_source_udt_t1;  -- 231115
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 112) AS Style_112 FROM convert_source_udt_t1;  -- 20231115
GO

-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 13) AS Style_13 FROM convert_source_t1;  -- 15 Nov 23 09:01:23:123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 113) AS Style_113 FROM convert_source_t1;  -- 15 Nov 2023 09:01:23:123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 13) AS Style_13 FROM convert_source_udt_t1;  -- 15 Nov 23 09:01:23:123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 113) AS Style_113 FROM convert_source_udt_t1;  -- 15 Nov 2023 09:01:23:123
GO

-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 14) AS Style_14 FROM convert_source_t1;  -- 09:01:23:123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 114) AS Style_114 FROM convert_source_t1;  -- 09:01:23:123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 14) AS Style_14 FROM convert_source_udt_t1;  -- 09:01:23:123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 114) AS Style_114 FROM convert_source_udt_t1;  -- 09:01:23:123
GO

-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 20) AS Style_20 FROM convert_source_t1;  -- 2023-11-15 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 120) AS Style_120 FROM convert_source_t1;  -- 2023-11-15 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 20) AS Style_20 FROM convert_source_udt_t1;  -- 2023-11-15 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 120) AS Style_120 FROM convert_source_udt_t1;  -- 2023-11-15 09:01:23
GO

-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 21) AS Style_21 FROM convert_source_t1;    -- 2023-11-15 09:01:23.123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 25) AS Style_25 FROM convert_source_t1;    -- 2023-11-15 09:01:23.123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 121) AS Style_121 FROM convert_source_t1;  -- 2023-11-15 09:01:23.123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 21) AS Style_21 FROM convert_source_udt_t1;    -- 2023-11-15 09:01:23.123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 25) AS Style_25 FROM convert_source_udt_t1;    -- 2023-11-15 09:01:23.123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 121) AS Style_121 FROM convert_source_udt_t1;  -- 2023-11-15 09:01:23.123
GO

-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), DatetimeCol, 22) AS Style_22 FROM convert_source_t1;  -- 11/15/23 09:01:23
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 22) AS Style_22 FROM convert_source_udt_t1;  -- 11/15/23 09:01:23
GO

-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), DatetimeCol, 23) AS Style_23 FROM convert_source_t1;  -- 2023-11-15
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 23) AS Style_23 FROM convert_source_udt_t1;  -- 2023-11-15
GO

-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 126) AS ISO8601_Style_126 FROM convert_source_t1; -- 2023-11-15T09:01:23.123
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 126) AS ISO8601_Style_126 FROM convert_source_udt_t1; -- 2023-11-15T09:01:23.123
GO

-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_t1; -- 2023-11-15T09:01:23.123Z
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_udt_t1; -- 2023-11-15T09:01:23.123Z
GO

-- Hijri (130)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 130) AS Hijri_Style_130 FROM convert_source_t1; -- 30 Rabi' al-Thani 1445
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 130) AS Hijri_Style_130 FROM convert_source_udt_t1; -- 30 Rabi' al-Thani 1445
GO

-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), DatetimeCol, 131) AS HijriTime_Style_131 FROM convert_source_t1;  -- 30 Rabi' al-Thani 1445 09:01:23:123AM
GO
SELECT CONVERT(VARCHAR(50), DatetimeCol, 131) AS HijriTime_Style_131 FROM convert_source_udt_t1;  -- 30 Rabi' al-Thani 1445 09:01:23:123AM
GO

-- SmallDatetime 
-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 0) AS Default_Style_0 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 100) AS Default_Style_100 FROM convert_source_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 1) AS US_Style_1 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 101) AS US_Style_101 FROM convert_source_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 2) AS ANSI_Style_2 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 102) AS ANSI_Style_102 FROM convert_source_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 3) AS British_Style_3 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 103) AS British_Style_103 FROM convert_source_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 4) AS German_Style_4 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 104) AS German_Style_104 FROM convert_source_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 5) AS Italian_Style_5 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 105) AS Italian_Style_105 FROM convert_source_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 6) AS Style_6 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 106) AS Style_106 FROM convert_source_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 7) AS Style_7 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 107) AS Style_107 FROM convert_source_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 8) AS Time_Style_8 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 108) AS Time_Style_108 FROM convert_source_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 9) AS Style_9 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 109) AS Style_109 FROM convert_source_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 10) AS Style_10 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 110) AS Style_110 FROM convert_source_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 11) AS Style_11 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 111) AS Style_111 FROM convert_source_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 12) AS Style_12 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 112) AS Style_112 FROM convert_source_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 13) AS Style_13 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 113) AS Style_113 FROM convert_source_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 14) AS Style_14 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 114) AS Style_114 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 20) AS Style_20 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 120) AS Style_120 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 21) AS Style_21 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 25) AS Style_25 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 121) AS Style_121 FROM convert_source_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 22) AS Style_22 FROM convert_source_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 23) AS Style_23 FROM convert_source_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 126) AS ISO8601_Style_126 FROM convert_source_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 130) AS Hijri_Style_130 FROM convert_source_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 131) AS HijriTime_Style_131 FROM convert_source_t1;
GO

-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 0) AS Default_Style_0 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 100) AS Default_Style_100 FROM convert_source_udt_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 1) AS US_Style_1 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 101) AS US_Style_101 FROM convert_source_udt_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 2) AS ANSI_Style_2 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 102) AS ANSI_Style_102 FROM convert_source_udt_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 3) AS British_Style_3 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 103) AS British_Style_103 FROM convert_source_udt_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 4) AS German_Style_4 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 104) AS German_Style_104 FROM convert_source_udt_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 5) AS Italian_Style_5 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 105) AS Italian_Style_105 FROM convert_source_udt_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 6) AS Style_6 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 106) AS Style_106 FROM convert_source_udt_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 7) AS Style_7 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 107) AS Style_107 FROM convert_source_udt_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 8) AS Time_Style_8 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 108) AS Time_Style_108 FROM convert_source_udt_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 9) AS Style_9 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 109) AS Style_109 FROM convert_source_udt_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 10) AS Style_10 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 110) AS Style_110 FROM convert_source_udt_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 11) AS Style_11 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 111) AS Style_111 FROM convert_source_udt_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 12) AS Style_12 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 112) AS Style_112 FROM convert_source_udt_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 13) AS Style_13 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 113) AS Style_113 FROM convert_source_udt_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 14) AS Style_14 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 114) AS Style_114 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 20) AS Style_20 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 120) AS Style_120 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 21) AS Style_21 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 25) AS Style_25 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 121) AS Style_121 FROM convert_source_udt_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 22) AS Style_22 FROM convert_source_udt_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 23) AS Style_23 FROM convert_source_udt_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 126) AS ISO8601_Style_126 FROM convert_source_udt_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_udt_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 130) AS Hijri_Style_130 FROM convert_source_udt_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), SmallDatetimeCol, 131) AS HijriTime_Style_131 FROM convert_source_udt_t1;
GO

-- Date
-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), DateCol, 0) AS Default_Style_0 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 100) AS Default_Style_100 FROM convert_source_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), DateCol, 1) AS US_Style_1 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 101) AS US_Style_101 FROM convert_source_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), DateCol, 2) AS ANSI_Style_2 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 102) AS ANSI_Style_102 FROM convert_source_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), DateCol, 3) AS British_Style_3 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 103) AS British_Style_103 FROM convert_source_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), DateCol, 4) AS German_Style_4 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 104) AS German_Style_104 FROM convert_source_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), DateCol, 5) AS Italian_Style_5 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 105) AS Italian_Style_105 FROM convert_source_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), DateCol, 6) AS Style_6 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 106) AS Style_106 FROM convert_source_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), DateCol, 7) AS Style_7 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 107) AS Style_107 FROM convert_source_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), DateCol, 8) AS Time_Style_8 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 108) AS Time_Style_108 FROM convert_source_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), DateCol, 9) AS Style_9 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 109) AS Style_109 FROM convert_source_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), DateCol, 10) AS Style_10 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 110) AS Style_110 FROM convert_source_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), DateCol, 11) AS Style_11 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 111) AS Style_111 FROM convert_source_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), DateCol, 12) AS Style_12 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 112) AS Style_112 FROM convert_source_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), DateCol, 13) AS Style_13 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 113) AS Style_113 FROM convert_source_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), DateCol, 14) AS Style_14 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 114) AS Style_114 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), DateCol, 20) AS Style_20 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 120) AS Style_120 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), DateCol, 21) AS Style_21 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 25) AS Style_25 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 121) AS Style_121 FROM convert_source_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), DateCol, 22) AS Style_22 FROM convert_source_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), DateCol, 23) AS Style_23 FROM convert_source_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), DateCol, 126) AS ISO8601_Style_126 FROM convert_source_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), DateCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), DateCol, 130) AS Hijri_Style_130 FROM convert_source_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), DateCol, 131) AS HijriTime_Style_131 FROM convert_source_t1;
GO

-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), DateCol, 0) AS Default_Style_0 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 100) AS Default_Style_100 FROM convert_source_udt_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), DateCol, 1) AS US_Style_1 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 101) AS US_Style_101 FROM convert_source_udt_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), DateCol, 2) AS ANSI_Style_2 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 102) AS ANSI_Style_102 FROM convert_source_udt_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), DateCol, 3) AS British_Style_3 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 103) AS British_Style_103 FROM convert_source_udt_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), DateCol, 4) AS German_Style_4 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 104) AS German_Style_104 FROM convert_source_udt_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), DateCol, 5) AS Italian_Style_5 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 105) AS Italian_Style_105 FROM convert_source_udt_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), DateCol, 6) AS Style_6 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 106) AS Style_106 FROM convert_source_udt_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), DateCol, 7) AS Style_7 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 107) AS Style_107 FROM convert_source_udt_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), DateCol, 8) AS Time_Style_8 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 108) AS Time_Style_108 FROM convert_source_udt_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), DateCol, 9) AS Style_9 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 109) AS Style_109 FROM convert_source_udt_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), DateCol, 10) AS Style_10 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 110) AS Style_110 FROM convert_source_udt_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), DateCol, 11) AS Style_11 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 111) AS Style_111 FROM convert_source_udt_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), DateCol, 12) AS Style_12 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 112) AS Style_112 FROM convert_source_udt_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), DateCol, 13) AS Style_13 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 113) AS Style_113 FROM convert_source_udt_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), DateCol, 14) AS Style_14 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 114) AS Style_114 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), DateCol, 20) AS Style_20 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 120) AS Style_120 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), DateCol, 21) AS Style_21 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 25) AS Style_25 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DateCol, 121) AS Style_121 FROM convert_source_udt_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), DateCol, 22) AS Style_22 FROM convert_source_udt_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), DateCol, 23) AS Style_23 FROM convert_source_udt_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), DateCol, 126) AS ISO8601_Style_126 FROM convert_source_udt_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), DateCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_udt_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), DateCol, 130) AS Hijri_Style_130 FROM convert_source_udt_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), DateCol, 131) AS HijriTime_Style_131 FROM convert_source_udt_t1;
GO

-- Time
-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), TimeCol, 0) AS Default_Style_0 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 100) AS Default_Style_100 FROM convert_source_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), TimeCol, 1) AS US_Style_1 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 101) AS US_Style_101 FROM convert_source_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), TimeCol, 2) AS ANSI_Style_2 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 102) AS ANSI_Style_102 FROM convert_source_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), TimeCol, 3) AS British_Style_3 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 103) AS British_Style_103 FROM convert_source_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), TimeCol, 4) AS German_Style_4 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 104) AS German_Style_104 FROM convert_source_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), TimeCol, 5) AS Italian_Style_5 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 105) AS Italian_Style_105 FROM convert_source_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), TimeCol, 6) AS Style_6 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 106) AS Style_106 FROM convert_source_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), TimeCol, 7) AS Style_7 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 107) AS Style_107 FROM convert_source_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), TimeCol, 8) AS Time_Style_8 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 108) AS Time_Style_108 FROM convert_source_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), TimeCol, 9) AS Style_9 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 109) AS Style_109 FROM convert_source_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), TimeCol, 10) AS Style_10 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 110) AS Style_110 FROM convert_source_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), TimeCol, 11) AS Style_11 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 111) AS Style_111 FROM convert_source_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), TimeCol, 12) AS Style_12 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 112) AS Style_112 FROM convert_source_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), TimeCol, 13) AS Style_13 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 113) AS Style_113 FROM convert_source_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), TimeCol, 14) AS Style_14 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 114) AS Style_114 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), TimeCol, 20) AS Style_20 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 120) AS Style_120 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), TimeCol, 21) AS Style_21 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 25) AS Style_25 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 121) AS Style_121 FROM convert_source_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), TimeCol, 22) AS Style_22 FROM convert_source_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), TimeCol, 23) AS Style_23 FROM convert_source_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), TimeCol, 126) AS ISO8601_Style_126 FROM convert_source_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), TimeCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), TimeCol, 130) AS Hijri_Style_130 FROM convert_source_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), TimeCol, 131) AS HijriTime_Style_131 FROM convert_source_t1;
GO

-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), TimeCol, 0) AS Default_Style_0 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 100) AS Default_Style_100 FROM convert_source_udt_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), TimeCol, 1) AS US_Style_1 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 101) AS US_Style_101 FROM convert_source_udt_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), TimeCol, 2) AS ANSI_Style_2 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 102) AS ANSI_Style_102 FROM convert_source_udt_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), TimeCol, 3) AS British_Style_3 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 103) AS British_Style_103 FROM convert_source_udt_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), TimeCol, 4) AS German_Style_4 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 104) AS German_Style_104 FROM convert_source_udt_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), TimeCol, 5) AS Italian_Style_5 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 105) AS Italian_Style_105 FROM convert_source_udt_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), TimeCol, 6) AS Style_6 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 106) AS Style_106 FROM convert_source_udt_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), TimeCol, 7) AS Style_7 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 107) AS Style_107 FROM convert_source_udt_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), TimeCol, 8) AS Time_Style_8 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 108) AS Time_Style_108 FROM convert_source_udt_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), TimeCol, 9) AS Style_9 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 109) AS Style_109 FROM convert_source_udt_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), TimeCol, 10) AS Style_10 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 110) AS Style_110 FROM convert_source_udt_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), TimeCol, 11) AS Style_11 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 111) AS Style_111 FROM convert_source_udt_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), TimeCol, 12) AS Style_12 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 112) AS Style_112 FROM convert_source_udt_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), TimeCol, 13) AS Style_13 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 113) AS Style_113 FROM convert_source_udt_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), TimeCol, 14) AS Style_14 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 114) AS Style_114 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), TimeCol, 20) AS Style_20 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 120) AS Style_120 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), TimeCol, 21) AS Style_21 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 25) AS Style_25 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), TimeCol, 121) AS Style_121 FROM convert_source_udt_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), TimeCol, 22) AS Style_22 FROM convert_source_udt_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), TimeCol, 23) AS Style_23 FROM convert_source_udt_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), TimeCol, 126) AS ISO8601_Style_126 FROM convert_source_udt_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), TimeCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_udt_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), TimeCol, 130) AS Hijri_Style_130 FROM convert_source_udt_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), TimeCol, 131) AS HijriTime_Style_131 FROM convert_source_udt_t1;
GO

-- Datetime2
-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 0) AS Default_Style_0 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 100) AS Default_Style_100 FROM convert_source_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 1) AS US_Style_1 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 101) AS US_Style_101 FROM convert_source_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 2) AS ANSI_Style_2 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 102) AS ANSI_Style_102 FROM convert_source_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 3) AS British_Style_3 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 103) AS British_Style_103 FROM convert_source_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 4) AS German_Style_4 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 104) AS German_Style_104 FROM convert_source_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 5) AS Italian_Style_5 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 105) AS Italian_Style_105 FROM convert_source_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 6) AS Style_6 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 106) AS Style_106 FROM convert_source_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 7) AS Style_7 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 107) AS Style_107 FROM convert_source_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 8) AS Time_Style_8 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 108) AS Time_Style_108 FROM convert_source_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 9) AS Style_9 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 109) AS Style_109 FROM convert_source_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 10) AS Style_10 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 110) AS Style_110 FROM convert_source_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 11) AS Style_11 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 111) AS Style_111 FROM convert_source_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 12) AS Style_12 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 112) AS Style_112 FROM convert_source_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 13) AS Style_13 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 113) AS Style_113 FROM convert_source_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 14) AS Style_14 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 114) AS Style_114 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 20) AS Style_20 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 120) AS Style_120 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 21) AS Style_21 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 25) AS Style_25 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 121) AS Style_121 FROM convert_source_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), Datetime2Col, 22) AS Style_22 FROM convert_source_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), Datetime2Col, 23) AS Style_23 FROM convert_source_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 126) AS ISO8601_Style_126 FROM convert_source_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 127) AS ISO8601TZ_Style_127 FROM convert_source_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 130) AS Hijri_Style_130 FROM convert_source_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 131) AS HijriTime_Style_131 FROM convert_source_t1;
GO

-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 0) AS Default_Style_0 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 100) AS Default_Style_100 FROM convert_source_udt_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 1) AS US_Style_1 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 101) AS US_Style_101 FROM convert_source_udt_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 2) AS ANSI_Style_2 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 102) AS ANSI_Style_102 FROM convert_source_udt_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 3) AS British_Style_3 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 103) AS British_Style_103 FROM convert_source_udt_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 4) AS German_Style_4 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 104) AS German_Style_104 FROM convert_source_udt_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 5) AS Italian_Style_5 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 105) AS Italian_Style_105 FROM convert_source_udt_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 6) AS Style_6 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 106) AS Style_106 FROM convert_source_udt_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 7) AS Style_7 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 107) AS Style_107 FROM convert_source_udt_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 8) AS Time_Style_8 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 108) AS Time_Style_108 FROM convert_source_udt_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 9) AS Style_9 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 109) AS Style_109 FROM convert_source_udt_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 10) AS Style_10 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 110) AS Style_110 FROM convert_source_udt_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 11) AS Style_11 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 111) AS Style_111 FROM convert_source_udt_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 12) AS Style_12 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 112) AS Style_112 FROM convert_source_udt_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 13) AS Style_13 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 113) AS Style_113 FROM convert_source_udt_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 14) AS Style_14 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 114) AS Style_114 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 20) AS Style_20 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 120) AS Style_120 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 21) AS Style_21 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 25) AS Style_25 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), Datetime2Col, 121) AS Style_121 FROM convert_source_udt_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), Datetime2Col, 22) AS Style_22 FROM convert_source_udt_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), Datetime2Col, 23) AS Style_23 FROM convert_source_udt_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 126) AS ISO8601_Style_126 FROM convert_source_udt_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 127) AS ISO8601TZ_Style_127 FROM convert_source_udt_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 130) AS Hijri_Style_130 FROM convert_source_udt_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), Datetime2Col, 131) AS HijriTime_Style_131 FROM convert_source_udt_t1;
GO

-- Datetimeoffset
-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 0) AS Default_Style_0 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 100) AS Default_Style_100 FROM convert_source_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 1) AS US_Style_1 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 101) AS US_Style_101 FROM convert_source_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 2) AS ANSI_Style_2 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 102) AS ANSI_Style_102 FROM convert_source_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 3) AS British_Style_3 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 103) AS British_Style_103 FROM convert_source_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 4) AS German_Style_4 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 104) AS German_Style_104 FROM convert_source_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 5) AS Italian_Style_5 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 105) AS Italian_Style_105 FROM convert_source_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 6) AS Style_6 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 106) AS Style_106 FROM convert_source_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 7) AS Style_7 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 107) AS Style_107 FROM convert_source_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 8) AS Time_Style_8 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 108) AS Time_Style_108 FROM convert_source_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 9) AS Style_9 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 109) AS Style_109 FROM convert_source_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 10) AS Style_10 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 110) AS Style_110 FROM convert_source_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 11) AS Style_11 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 111) AS Style_111 FROM convert_source_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 12) AS Style_12 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 112) AS Style_112 FROM convert_source_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 13) AS Style_13 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 113) AS Style_113 FROM convert_source_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 14) AS Style_14 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 114) AS Style_114 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 20) AS Style_20 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 120) AS Style_120 FROM convert_source_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 21) AS Style_21 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 25) AS Style_25 FROM convert_source_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 121) AS Style_121 FROM convert_source_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 22) AS Style_22 FROM convert_source_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 23) AS Style_23 FROM convert_source_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 126) AS ISO8601_Style_126 FROM convert_source_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 130) AS Hijri_Style_130 FROM convert_source_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 131) AS HijriTime_Style_131 FROM convert_source_t1;
GO

-- Default Style (0 or 100)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 0) AS Default_Style_0 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 100) AS Default_Style_100 FROM convert_source_udt_t1;
GO
-- US (1 or 101)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 1) AS US_Style_1 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 101) AS US_Style_101 FROM convert_source_udt_t1;
GO
-- ANSI (2 or 102)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 2) AS ANSI_Style_2 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 102) AS ANSI_Style_102 FROM convert_source_udt_t1;
GO
-- British/French (3 or 103)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 3) AS British_Style_3 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 103) AS British_Style_103 FROM convert_source_udt_t1;
GO
-- German (4 or 104)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 4) AS German_Style_4 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 104) AS German_Style_104 FROM convert_source_udt_t1;
GO
-- Italian (5 or 105)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 5) AS Italian_Style_5 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 105) AS Italian_Style_105 FROM convert_source_udt_t1;
GO
-- dd mon yyyy (6 or 106)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 6) AS Style_6 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 106) AS Style_106 FROM convert_source_udt_t1;
GO
-- mon dd, yyyy (7 or 107)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 7) AS Style_7 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 107) AS Style_107 FROM convert_source_udt_t1;
GO
-- HH:mm:ss (8 or 108)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 8) AS Time_Style_8 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 108) AS Time_Style_108 FROM convert_source_udt_t1;
GO
-- mon dd yyyy hh:mi:ss:mmmAM (9 or 109)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 9) AS Style_9 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 109) AS Style_109 FROM convert_source_udt_t1;
GO
-- mm-dd-yy (10 or 110)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 10) AS Style_10 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 110) AS Style_110 FROM convert_source_udt_t1;
GO
-- yy/mm/dd (11 or 111)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 11) AS Style_11 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 111) AS Style_111 FROM convert_source_udt_t1;
GO
-- yyyymmdd (12 or 112)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 12) AS Style_12 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 112) AS Style_112 FROM convert_source_udt_t1;
GO
-- dd mon yyyy HH:mm:ss:mmm (13 or 113)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 13) AS Style_13 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 113) AS Style_113 FROM convert_source_udt_t1;
GO
-- HH:mm:ss:mmm (14 or 114)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 14) AS Style_14 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 114) AS Style_114 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss (20 or 120)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 20) AS Style_20 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 120) AS Style_120 FROM convert_source_udt_t1;
GO
-- yyyy-mm-dd HH:mm:ss.mmm (21 or 25 or 121)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 21) AS Style_21 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 25) AS Style_25 FROM convert_source_udt_t1;
GO
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 121) AS Style_121 FROM convert_source_udt_t1;
GO
-- Style 22: MM/DD/YY HH:MM:SS
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 22) AS Style_22 FROM convert_source_udt_t1;
GO
-- Style 23: YYYY-MM-DD
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 23) AS Style_23 FROM convert_source_udt_t1;
GO
-- ISO8601 (126)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 126) AS ISO8601_Style_126 FROM convert_source_udt_t1;
GO
-- ISO8601 with timezone (127)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 127) AS ISO8601TZ_Style_127 FROM convert_source_udt_t1;
GO
-- Hijri (130)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 130) AS Hijri_Style_130 FROM convert_source_udt_t1;
GO
-- Hijri with time (131)
SELECT CONVERT(VARCHAR(50), DatetimeoffsetCol, 131) AS HijriTime_Style_131 FROM convert_source_udt_t1;
GO

-- =============================================
-- Expicit Casting using Convert Function with Style Parameter: Float and Real related Datatypes
-- =============================================

-- Style 0 (Default - no specific format)
SELECT 
    CONVERT(CHAR(50), FloatCol, 0) AS FloatToChar_0,
    CONVERT(VARCHAR(50), FloatCol, 0) AS FloatToVarchar_0,
    CONVERT(NCHAR(50), FloatCol, 0) AS FloatToNchar_0,
    CONVERT(NVARCHAR(50), FloatCol, 0) AS FloatToNvarchar_0
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 0) AS RealToChar_0,
    CONVERT(VARCHAR(50), RealCol, 0) AS RealToVarchar_0,
    CONVERT(NCHAR(50), RealCol, 0) AS RealToNchar_0,
    CONVERT(NVARCHAR(50), RealCol, 0) AS RealToNvarchar_0
FROM convert_source_t1;
GO

-- Style 1 (No decimal point)
SELECT 
    CONVERT(CHAR(50), FloatCol, 1) AS FloatToChar_1,
    CONVERT(VARCHAR(50), FloatCol, 1) AS FloatToVarchar_1,
    CONVERT(NCHAR(50), FloatCol, 1) AS FloatToNchar_1,
    CONVERT(NVARCHAR(50), FloatCol, 1) AS FloatToNvarchar_1
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 1) AS RealToChar_1,
    CONVERT(VARCHAR(50), RealCol, 1) AS RealToVarchar_1,
    CONVERT(NCHAR(50), RealCol, 1) AS RealToNchar_1,
    CONVERT(NVARCHAR(50), RealCol, 1) AS RealToNvarchar_1
FROM convert_source_t1;
GO

-- Style 2 (With decimal point and at least one decimal place)
SELECT 
    CONVERT(CHAR(50), FloatCol, 2) AS FloatToChar_2,
    CONVERT(VARCHAR(50), FloatCol, 2) AS FloatToVarchar_2,
    CONVERT(NCHAR(50), FloatCol, 2) AS FloatToNchar_2,
    CONVERT(NVARCHAR(50), FloatCol, 2) AS FloatToNvarchar_2
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 2) AS RealToChar_2,
    CONVERT(VARCHAR(50), RealCol, 2) AS RealToVarchar_2,
    CONVERT(NCHAR(50), RealCol, 2) AS RealToNchar_2,
    CONVERT(NVARCHAR(50), RealCol, 2) AS RealToNvarchar_2
FROM convert_source_t1;
GO

-- Style 3 (With commas every three digits)
SELECT 
    CONVERT(CHAR(50), FloatCol, 3) AS FloatToChar_3,
    CONVERT(VARCHAR(50), FloatCol, 3) AS FloatToVarchar_3,
    CONVERT(NCHAR(50), FloatCol, 3) AS FloatToNchar_3,
    CONVERT(NVARCHAR(50), FloatCol, 3) AS FloatToNvarchar_3
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 3) AS RealToChar_3,
    CONVERT(VARCHAR(50), RealCol, 3) AS RealToVarchar_3,
    CONVERT(NCHAR(50), RealCol, 3) AS RealToNchar_3,
    CONVERT(NVARCHAR(50), RealCol, 3) AS RealToNvarchar_3
FROM convert_source_t1;
GO

-- Style 126
SELECT 
    CONVERT(CHAR(50), FloatCol, 126) AS FloatToChar_126,
    CONVERT(VARCHAR(50), FloatCol, 126) AS FloatToVarchar_126,
    CONVERT(NCHAR(50), FloatCol, 126) AS FloatToNchar_126,
    CONVERT(NVARCHAR(50), FloatCol, 126) AS FloatToNvarchar_126
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 126) AS RealToChar_126,
    CONVERT(VARCHAR(50), RealCol, 126) AS RealToVarchar_126,
    CONVERT(NCHAR(50), RealCol, 126) AS RealToNchar_126,
    CONVERT(NVARCHAR(50), RealCol, 126) AS RealToNvarchar_126
FROM convert_source_t1;
GO

-- Style 128
SELECT 
    CONVERT(CHAR(50), FloatCol, 128) AS FloatToChar_128,
    CONVERT(VARCHAR(50), FloatCol, 128) AS FloatToVarchar_128,
    CONVERT(NCHAR(50), FloatCol, 128) AS FloatToNchar_128,
    CONVERT(NVARCHAR(50), FloatCol, 128) AS FloatToNvarchar_128
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 128) AS RealToChar_128,
    CONVERT(VARCHAR(50), RealCol, 128) AS RealToVarchar_128,
    CONVERT(NCHAR(50), RealCol, 128) AS RealToNchar_128,
    CONVERT(NVARCHAR(50), RealCol, 128) AS RealToNvarchar_128
FROM convert_source_t1;
GO

-- Style 129
SELECT 
    CONVERT(CHAR(50), FloatCol, 129) AS FloatToChar_129,
    CONVERT(VARCHAR(50), FloatCol, 129) AS FloatToVarchar_129,
    CONVERT(NCHAR(50), FloatCol, 129) AS FloatToNchar_129,
    CONVERT(NVARCHAR(50), FloatCol, 129) AS FloatToNvarchar_129
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 129) AS RealToChar_129,
    CONVERT(VARCHAR(50), RealCol, 129) AS RealToVarchar_129,
    CONVERT(NCHAR(50), RealCol, 129) AS RealToNchar_129,
    CONVERT(NVARCHAR(50), RealCol, 129) AS RealToNvarchar_129
FROM convert_source_t1;
GO


-- Style 0 (Default - no specific format)
SELECT 
    CONVERT(CHAR(50), FloatCol, 0) AS FloatToChar_0,
    CONVERT(VARCHAR(50), FloatCol, 0) AS FloatToVarchar_0,
    CONVERT(NCHAR(50), FloatCol, 0) AS FloatToNchar_0,
    CONVERT(NVARCHAR(50), FloatCol, 0) AS FloatToNvarchar_0
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 0) AS RealToChar_0,
    CONVERT(VARCHAR(50), RealCol, 0) AS RealToVarchar_0,
    CONVERT(NCHAR(50), RealCol, 0) AS RealToNchar_0,
    CONVERT(NVARCHAR(50), RealCol, 0) AS RealToNvarchar_0
FROM convert_source_udt_t1;
GO

-- Style 1 (No decimal point)
SELECT 
    CONVERT(CHAR(50), FloatCol, 1) AS FloatToChar_1,
    CONVERT(VARCHAR(50), FloatCol, 1) AS FloatToVarchar_1,
    CONVERT(NCHAR(50), FloatCol, 1) AS FloatToNchar_1,
    CONVERT(NVARCHAR(50), FloatCol, 1) AS FloatToNvarchar_1
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 1) AS RealToChar_1,
    CONVERT(VARCHAR(50), RealCol, 1) AS RealToVarchar_1,
    CONVERT(NCHAR(50), RealCol, 1) AS RealToNchar_1,
    CONVERT(NVARCHAR(50), RealCol, 1) AS RealToNvarchar_1
FROM convert_source_udt_t1;
GO

-- Style 2 (With decimal point and at least one decimal place)
SELECT 
    CONVERT(CHAR(50), FloatCol, 2) AS FloatToChar_2,
    CONVERT(VARCHAR(50), FloatCol, 2) AS FloatToVarchar_2,
    CONVERT(NCHAR(50), FloatCol, 2) AS FloatToNchar_2,
    CONVERT(NVARCHAR(50), FloatCol, 2) AS FloatToNvarchar_2
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 2) AS RealToChar_2,
    CONVERT(VARCHAR(50), RealCol, 2) AS RealToVarchar_2,
    CONVERT(NCHAR(50), RealCol, 2) AS RealToNchar_2,
    CONVERT(NVARCHAR(50), RealCol, 2) AS RealToNvarchar_2
FROM convert_source_udt_t1;
GO

-- Style 3 (With commas every three digits)
SELECT 
    CONVERT(CHAR(50), FloatCol, 3) AS FloatToChar_3,
    CONVERT(VARCHAR(50), FloatCol, 3) AS FloatToVarchar_3,
    CONVERT(NCHAR(50), FloatCol, 3) AS FloatToNchar_3,
    CONVERT(NVARCHAR(50), FloatCol, 3) AS FloatToNvarchar_3
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 3) AS RealToChar_3,
    CONVERT(VARCHAR(50), RealCol, 3) AS RealToVarchar_3,
    CONVERT(NCHAR(50), RealCol, 3) AS RealToNchar_3,
    CONVERT(NVARCHAR(50), RealCol, 3) AS RealToNvarchar_3
FROM convert_source_udt_t1;
GO

-- Style 126
SELECT 
    CONVERT(CHAR(50), FloatCol, 126) AS FloatToChar_126,
    CONVERT(VARCHAR(50), FloatCol, 126) AS FloatToVarchar_126,
    CONVERT(NCHAR(50), FloatCol, 126) AS FloatToNchar_126,
    CONVERT(NVARCHAR(50), FloatCol, 126) AS FloatToNvarchar_126
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 126) AS RealToChar_126,
    CONVERT(VARCHAR(50), RealCol, 126) AS RealToVarchar_126,
    CONVERT(NCHAR(50), RealCol, 126) AS RealToNchar_126,
    CONVERT(NVARCHAR(50), RealCol, 126) AS RealToNvarchar_126
FROM convert_source_udt_t1;
GO

-- Style 128
SELECT 
    CONVERT(CHAR(50), FloatCol, 128) AS FloatToChar_128,
    CONVERT(VARCHAR(50), FloatCol, 128) AS FloatToVarchar_128,
    CONVERT(NCHAR(50), FloatCol, 128) AS FloatToNchar_128,
    CONVERT(NVARCHAR(50), FloatCol, 128) AS FloatToNvarchar_128
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 128) AS RealToChar_128,
    CONVERT(VARCHAR(50), RealCol, 128) AS RealToVarchar_128,
    CONVERT(NCHAR(50), RealCol, 128) AS RealToNchar_128,
    CONVERT(NVARCHAR(50), RealCol, 128) AS RealToNvarchar_128
FROM convert_source_udt_t1;
GO

-- Style 129
SELECT 
    CONVERT(CHAR(50), FloatCol, 129) AS FloatToChar_129,
    CONVERT(VARCHAR(50), FloatCol, 129) AS FloatToVarchar_129,
    CONVERT(NCHAR(50), FloatCol, 129) AS FloatToNchar_129,
    CONVERT(NVARCHAR(50), FloatCol, 129) AS FloatToNvarchar_129
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), RealCol, 129) AS RealToChar_129,
    CONVERT(VARCHAR(50), RealCol, 129) AS RealToVarchar_129,
    CONVERT(NCHAR(50), RealCol, 129) AS RealToNchar_129,
    CONVERT(NVARCHAR(50), RealCol, 129) AS RealToNvarchar_129
FROM convert_source_udt_t1;
GO


-- =============================================
-- Expicit Casting using Convert Function with Style Parameter: Money and Smallmoney related Datatypes
-- =============================================

-- Style 0 (Default - no specific format)
SELECT 
    CONVERT(CHAR(50), MoneyCol, 0) AS MoneyToChar_0,
    CONVERT(VARCHAR(50), MoneyCol, 0) AS MoneyToVarchar_0,
    CONVERT(NCHAR(50), MoneyCol, 0) AS MoneyToNchar_0,
    CONVERT(NVARCHAR(50), MoneyCol, 0) AS MoneyToNvarchar_0
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 0) AS SmallmoneyToChar_0,
    CONVERT(VARCHAR(50), SmallmoneyCol, 0) AS SmallmoneyToVarchar_0,
    CONVERT(NCHAR(50), SmallmoneyCol, 0) AS SmallmoneyToNchar_0,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 0) AS SmallmoneyToNvarchar_0
FROM convert_source_t1;
GO

-- Style 1 (No commas)
SELECT 
    CONVERT(CHAR(50), MoneyCol, 1) AS MoneyToChar_1,
    CONVERT(VARCHAR(50), MoneyCol, 1) AS MoneyToVarchar_1,
    CONVERT(NCHAR(50), MoneyCol, 1) AS MoneyToNchar_1,
    CONVERT(NVARCHAR(50), MoneyCol, 1) AS MoneyToNvarchar_1
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 1) AS SmallmoneyToChar_1,
    CONVERT(VARCHAR(50), SmallmoneyCol, 1) AS SmallmoneyToVarchar_1,
    CONVERT(NCHAR(50), SmallmoneyCol, 1) AS SmallmoneyToNchar_1,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 1) AS SmallmoneyToNvarchar_1
FROM convert_source_t1;
GO

-- Style 2 (With commas)
SELECT 
    CONVERT(CHAR(50), MoneyCol, 2) AS MoneyToChar_2,
    CONVERT(VARCHAR(50), MoneyCol, 2) AS MoneyToVarchar_2,
    CONVERT(NCHAR(50), MoneyCol, 2) AS MoneyToNchar_2,
    CONVERT(NVARCHAR(50), MoneyCol, 2) AS MoneyToNvarchar_2
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 2) AS SmallmoneyToChar_2,
    CONVERT(VARCHAR(50), SmallmoneyCol, 2) AS SmallmoneyToVarchar_2,
    CONVERT(NCHAR(50), SmallmoneyCol, 2) AS SmallmoneyToNchar_2,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 2) AS SmallmoneyToNvarchar_2
FROM convert_source_t1;
GO

-- Style 126
SELECT 
    CONVERT(CHAR(50), MoneyCol, 126) AS MoneyToChar_2,
    CONVERT(VARCHAR(50), MoneyCol, 126) AS MoneyToVarchar_2,
    CONVERT(NCHAR(50), MoneyCol, 126) AS MoneyToNchar_2,
    CONVERT(NVARCHAR(50), MoneyCol, 126) AS MoneyToNvarchar_2
FROM convert_source_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 126) AS SmallmoneyToChar_2,
    CONVERT(VARCHAR(50), SmallmoneyCol, 126) AS SmallmoneyToVarchar_2,
    CONVERT(NCHAR(50), SmallmoneyCol, 126) AS SmallmoneyToNchar_2,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 126) AS SmallmoneyToNvarchar_2
FROM convert_source_t1;
GO


-- Style 0 (Default - no specific format)
SELECT 
    CONVERT(CHAR(50), MoneyCol, 0) AS MoneyToChar_0,
    CONVERT(VARCHAR(50), MoneyCol, 0) AS MoneyToVarchar_0,
    CONVERT(NCHAR(50), MoneyCol, 0) AS MoneyToNchar_0,
    CONVERT(NVARCHAR(50), MoneyCol, 0) AS MoneyToNvarchar_0
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 0) AS SmallmoneyToChar_0,
    CONVERT(VARCHAR(50), SmallmoneyCol, 0) AS SmallmoneyToVarchar_0,
    CONVERT(NCHAR(50), SmallmoneyCol, 0) AS SmallmoneyToNchar_0,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 0) AS SmallmoneyToNvarchar_0
FROM convert_source_udt_t1;
GO

-- Style 1 (No commas)
SELECT 
    CONVERT(CHAR(50), MoneyCol, 1) AS MoneyToChar_1,
    CONVERT(VARCHAR(50), MoneyCol, 1) AS MoneyToVarchar_1,
    CONVERT(NCHAR(50), MoneyCol, 1) AS MoneyToNchar_1,
    CONVERT(NVARCHAR(50), MoneyCol, 1) AS MoneyToNvarchar_1
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 1) AS SmallmoneyToChar_1,
    CONVERT(VARCHAR(50), SmallmoneyCol, 1) AS SmallmoneyToVarchar_1,
    CONVERT(NCHAR(50), SmallmoneyCol, 1) AS SmallmoneyToNchar_1,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 1) AS SmallmoneyToNvarchar_1
FROM convert_source_udt_t1;
GO

-- Style 2 (With commas)
SELECT 
    CONVERT(CHAR(50), MoneyCol, 2) AS MoneyToChar_2,
    CONVERT(VARCHAR(50), MoneyCol, 2) AS MoneyToVarchar_2,
    CONVERT(NCHAR(50), MoneyCol, 2) AS MoneyToNchar_2,
    CONVERT(NVARCHAR(50), MoneyCol, 2) AS MoneyToNvarchar_2
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 2) AS SmallmoneyToChar_2,
    CONVERT(VARCHAR(50), SmallmoneyCol, 2) AS SmallmoneyToVarchar_2,
    CONVERT(NCHAR(50), SmallmoneyCol, 2) AS SmallmoneyToNchar_2,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 2) AS SmallmoneyToNvarchar_2
FROM convert_source_udt_t1;
GO

-- Style 126
SELECT 
    CONVERT(CHAR(50), MoneyCol, 126) AS MoneyToChar_2,
    CONVERT(VARCHAR(50), MoneyCol, 126) AS MoneyToVarchar_2,
    CONVERT(NCHAR(50), MoneyCol, 126) AS MoneyToNchar_2,
    CONVERT(NVARCHAR(50), MoneyCol, 126) AS MoneyToNvarchar_2
FROM convert_source_udt_t1;
GO
SELECT
    CONVERT(CHAR(50), SmallmoneyCol, 126) AS SmallmoneyToChar_2,
    CONVERT(VARCHAR(50), SmallmoneyCol, 126) AS SmallmoneyToVarchar_2,
    CONVERT(NCHAR(50), SmallmoneyCol, 126) AS SmallmoneyToNchar_2,
    CONVERT(NVARCHAR(50), SmallmoneyCol, 126) AS SmallmoneyToNvarchar_2
FROM convert_source_udt_t1;
GO


-- =============================================
-- Expicit Casting using Convert Function with Style Parameter: Xml related Datatypes
-- =============================================

-- Style 0 (Default - no specific format)
SELECT
    CONVERT(CHAR(1000), XmlCol, 0) AS XmlToChar_0,
    CONVERT(VARCHAR(1000), XmlCol, 0) AS XmlToVarchar_0,
    CONVERT(NCHAR(1000), XmlCol, 0) AS XmlToNchar_0,
    CONVERT(NVARCHAR(1000), XmlCol, 0) AS XmlToNvarchar_0
FROM convert_source_t1;
GO

-- Style 1 (Strip whitespace)
SELECT
    CONVERT(CHAR(1000), XmlCol, 1) AS XmlToChar_1,
    CONVERT(VARCHAR(1000), XmlCol, 1) AS XmlToVarchar_1,
    CONVERT(NCHAR(1000), XmlCol, 1) AS XmlToNchar_1,
    CONVERT(NVARCHAR(1000), XmlCol, 1) AS XmlToNvarchar_1
FROM convert_source_t1;
GO

-- Style 2
SELECT
    CONVERT(CHAR(1000), XmlCol, 2) AS XmlToChar_2,
    CONVERT(VARCHAR(1000), XmlCol, 2) AS XmlToVarchar_2,
    CONVERT(NCHAR(1000), XmlCol, 2) AS XmlToNchar_2,
    CONVERT(NVARCHAR(1000), XmlCol, 2) AS XmlToNvarchar_2
FROM convert_source_t1;
GO

-- Style 3 
SELECT
    CONVERT(CHAR(1000), XmlCol, 3) AS XmlToChar_3,
    CONVERT(VARCHAR(1000), XmlCol, 3) AS XmlToVarchar_3,
    CONVERT(NCHAR(1000), XmlCol, 3) AS XmlToNchar_3,
    CONVERT(NVARCHAR(1000), XmlCol, 3) AS XmlToNvarchar_3
FROM convert_source_t1;
GO


-- =============================================
-- Expicit Casting using Convert Function with Style Parameter: Binary, Varbinary and Image
-- =============================================

-- Create test table
CREATE TABLE convert_binary_source (
    ID INT PRIMARY KEY,
    BinaryCol BINARY(10),
    VarbinaryCol VARBINARY(50),
    ImageCol IMAGE,
    Description VARCHAR(100)
);
GO

-- Create test table with UDT columns
CREATE TABLE convert_binary_source_udt (
    ID INT PRIMARY KEY,
    BinaryCol h202d03_udt_binary,
    VarbinaryCol h202d03_udt_varbinary,
    ImageCol h202d03_udt_image,
    Description VARCHAR(100)
);
GO

-- Insert test data
INSERT INTO convert_binary_source VALUES
-- Basic binary data
(1, 0x41424344, 0x41424344, 0x41424344, 'Simple ABCD'),
-- Zeros
(2, 0x00000000, 0x00000000, 0x00000000, 'All zeros'),
-- Mixed hex values
(3, 0x41424300, 0x41424300, 0x41424300, 'ABC with trailing zero'),
-- Max values
(4, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 'All F values'),
-- SQL Server string 'SQL'
(5, 0x53514C00, 0x53514C00, 0x53514C00, 'SQL with trailing zero'),
-- Mixed values
(6, 0x4142FF00, 0x4142FF00, 0x4142FF00, 'AB with FF and trailing zero');
GO

-- Insert test data
INSERT INTO convert_binary_source_udt VALUES
-- Basic binary data
(1, 0x41424344, 0x41424344, 0x41424344, 'Simple ABCD'),
-- Zeros
(2, 0x00000000, 0x00000000, 0x00000000, 'All zeros'),
-- Mixed hex values
(3, 0x41424300, 0x41424300, 0x41424300, 'ABC with trailing zero'),
-- Max values
(4, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 'All F values'),
-- SQL Server string 'SQL'
(5, 0x53514C00, 0x53514C00, 0x53514C00, 'SQL with trailing zero'),
-- Mixed values
(6, 0x4142FF00, 0x4142FF00, 0x4142FF00, 'AB with FF and trailing zero');
GO

-- Style 0 (Default style)
SELECT 
    -- BINARY to string types
    CONVERT(CHAR(20), BinaryCol, 0) AS BinaryToChar_0,
    CONVERT(VARCHAR(20), BinaryCol, 0) AS BinaryToVarchar_0,
    CONVERT(NCHAR(20), BinaryCol, 0) AS BinaryToNchar_0,
    CONVERT(NVARCHAR(20), BinaryCol, 0) AS BinaryToNvarchar_0
FROM convert_binary_source;
GO
SELECT
    -- VARBINARY to string types
    CONVERT(CHAR(20), VarbinaryCol, 0) AS VarbinaryToChar_0,
    CONVERT(VARCHAR(20), VarbinaryCol, 0) AS VarbinaryToVarchar_0,
    CONVERT(NCHAR(20), VarbinaryCol, 0) AS VarbinaryToNchar_0,
    CONVERT(NVARCHAR(20), VarbinaryCol, 0) AS VarbinaryToNvarchar_0
FROM convert_binary_source;
GO
SELECT
    -- IMAGE to string types
    CONVERT(CHAR(20), ImageCol, 0) AS ImageToChar_0,
    CONVERT(VARCHAR(20), ImageCol, 0) AS ImageToVarchar_0,
    CONVERT(NCHAR(20), ImageCol, 0) AS ImageToNchar_0,
    CONVERT(NVARCHAR(20), ImageCol, 0) AS ImageToNvarchar_0
FROM convert_binary_source;
GO

-- Style 1 (Shows 0x prefix)
SELECT 
    -- BINARY to string types
    CONVERT(CHAR(20), BinaryCol, 1) AS BinaryToChar_1,
    CONVERT(VARCHAR(20), BinaryCol, 1) AS BinaryToVarchar_1,
    CONVERT(NCHAR(20), BinaryCol, 1) AS BinaryToNchar_1,
    CONVERT(NVARCHAR(20), BinaryCol, 1) AS BinaryToNvarchar_1
FROM convert_binary_source;
GO
SELECT
    -- VARBINARY to string types
    CONVERT(CHAR(20), VarbinaryCol, 1) AS VarbinaryToChar_1,
    CONVERT(VARCHAR(20), VarbinaryCol, 1) AS VarbinaryToVarchar_1,
    CONVERT(NCHAR(20), VarbinaryCol, 1) AS VarbinaryToNchar_1,
    CONVERT(NVARCHAR(20), VarbinaryCol, 1) AS VarbinaryToNvarchar_1
FROM convert_binary_source;
GO
SELECT
    -- IMAGE to string types
    CONVERT(CHAR(20), ImageCol, 1) AS ImageToChar_1,
    CONVERT(VARCHAR(20), ImageCol, 1) AS ImageToVarchar_1,
    CONVERT(NCHAR(20), ImageCol, 1) AS ImageToNchar_1,
    CONVERT(NVARCHAR(20), ImageCol, 1) AS ImageToNvarchar_1
FROM convert_binary_source;
GO

-- Style 2 (Shows binary values)
SELECT 
    -- BINARY to string types
    CONVERT(CHAR(20), BinaryCol, 2) AS BinaryToChar_2,
    CONVERT(VARCHAR(20), BinaryCol, 2) AS BinaryToVarchar_2,
    CONVERT(NCHAR(20), BinaryCol, 2) AS BinaryToNchar_2,
    CONVERT(NVARCHAR(20), BinaryCol, 2) AS BinaryToNvarchar_2
FROM convert_binary_source;
GO
SELECT
    -- VARBINARY to string types
    CONVERT(CHAR(20), VarbinaryCol, 2) AS VarbinaryToChar_2,
    CONVERT(VARCHAR(20), VarbinaryCol, 2) AS VarbinaryToVarchar_2,
    CONVERT(NCHAR(20), VarbinaryCol, 2) AS VarbinaryToNchar_2,
    CONVERT(NVARCHAR(20), VarbinaryCol, 2) AS VarbinaryToNvarchar_2
FROM convert_binary_source;
GO
SELECT
    -- IMAGE to string types
    CONVERT(CHAR(20), ImageCol, 2) AS ImageToChar_2,
    CONVERT(VARCHAR(20), ImageCol, 2) AS ImageToVarchar_2,
    CONVERT(NCHAR(20), ImageCol, 2) AS ImageToNchar_2,
    CONVERT(NVARCHAR(20), ImageCol, 2) AS ImageToNvarchar_2
FROM convert_binary_source;
GO

-- UDT
-- Style 0 (Default style)
SELECT 
    -- BINARY to string types
    CONVERT(CHAR(20), BinaryCol, 0) AS BinaryToChar_0,
    CONVERT(VARCHAR(20), BinaryCol, 0) AS BinaryToVarchar_0,
    CONVERT(NCHAR(20), BinaryCol, 0) AS BinaryToNchar_0,
    CONVERT(NVARCHAR(20), BinaryCol, 0) AS BinaryToNvarchar_0
FROM convert_binary_source;
GO
SELECT
    -- VARBINARY to string types
    CONVERT(CHAR(20), VarbinaryCol, 0) AS VarbinaryToChar_0,
    CONVERT(VARCHAR(20), VarbinaryCol, 0) AS VarbinaryToVarchar_0,
    CONVERT(NCHAR(20), VarbinaryCol, 0) AS VarbinaryToNchar_0,
    CONVERT(NVARCHAR(20), VarbinaryCol, 0) AS VarbinaryToNvarchar_0
FROM convert_binary_source;
GO
SELECT
    -- IMAGE to string types
    CONVERT(CHAR(20), ImageCol, 0) AS ImageToChar_0,
    CONVERT(VARCHAR(20), ImageCol, 0) AS ImageToVarchar_0,
    CONVERT(NCHAR(20), ImageCol, 0) AS ImageToNchar_0,
    CONVERT(NVARCHAR(20), ImageCol, 0) AS ImageToNvarchar_0
FROM convert_binary_source_udt;
GO

-- Style 1 (Shows 0x prefix)
SELECT 
    -- BINARY to string types
    CONVERT(CHAR(20), BinaryCol, 1) AS BinaryToChar_1,
    CONVERT(VARCHAR(20), BinaryCol, 1) AS BinaryToVarchar_1,
    CONVERT(NCHAR(20), BinaryCol, 1) AS BinaryToNchar_1,
    CONVERT(NVARCHAR(20), BinaryCol, 1) AS BinaryToNvarchar_1
FROM convert_binary_source;
GO
SELECT
    -- VARBINARY to string types
    CONVERT(CHAR(20), VarbinaryCol, 1) AS VarbinaryToChar_1,
    CONVERT(VARCHAR(20), VarbinaryCol, 1) AS VarbinaryToVarchar_1,
    CONVERT(NCHAR(20), VarbinaryCol, 1) AS VarbinaryToNchar_1,
    CONVERT(NVARCHAR(20), VarbinaryCol, 1) AS VarbinaryToNvarchar_1
FROM convert_binary_source;
GO
SELECT
    -- IMAGE to string types
    CONVERT(CHAR(20), ImageCol, 1) AS ImageToChar_1,
    CONVERT(VARCHAR(20), ImageCol, 1) AS ImageToVarchar_1,
    CONVERT(NCHAR(20), ImageCol, 1) AS ImageToNchar_1,
    CONVERT(NVARCHAR(20), ImageCol, 1) AS ImageToNvarchar_1
FROM convert_binary_source_udt;
GO

-- Style 2 (Shows binary values)
SELECT 
    -- BINARY to string types
    CONVERT(CHAR(20), BinaryCol, 2) AS BinaryToChar_2,
    CONVERT(VARCHAR(20), BinaryCol, 2) AS BinaryToVarchar_2,
    CONVERT(NCHAR(20), BinaryCol, 2) AS BinaryToNchar_2,
    CONVERT(NVARCHAR(20), BinaryCol, 2) AS BinaryToNvarchar_2
FROM convert_binary_source;
GO
SELECT
    -- VARBINARY to string types
    CONVERT(CHAR(20), VarbinaryCol, 2) AS VarbinaryToChar_2,
    CONVERT(VARCHAR(20), VarbinaryCol, 2) AS VarbinaryToVarchar_2,
    CONVERT(NCHAR(20), VarbinaryCol, 2) AS VarbinaryToNchar_2,
    CONVERT(NVARCHAR(20), VarbinaryCol, 2) AS VarbinaryToNvarchar_2
FROM convert_binary_source;
GO
SELECT
    -- IMAGE to string types
    CONVERT(CHAR(20), ImageCol, 2) AS ImageToChar_2,
    CONVERT(VARCHAR(20), ImageCol, 2) AS ImageToVarchar_2,
    CONVERT(NCHAR(20), ImageCol, 2) AS ImageToNchar_2,
    CONVERT(NVARCHAR(20), ImageCol, 2) AS ImageToNvarchar_2
FROM convert_binary_source_udt;
GO

-- Test with different string lengths
SELECT 
    -- Short length (potential truncation)
    CONVERT(VARCHAR(5), BinaryCol, 0) AS BinaryToVarchar_Short_0,
    CONVERT(VARCHAR(5), BinaryCol, 1) AS BinaryToVarchar_Short_1,
    CONVERT(VARCHAR(5), BinaryCol, 2) AS BinaryToVarchar_Short_2,
    -- Long length
    CONVERT(VARCHAR(100), BinaryCol, 0) AS BinaryToVarchar_Long_0,
    CONVERT(VARCHAR(100), BinaryCol, 1) AS BinaryToVarchar_Long_1,
    CONVERT(VARCHAR(100), BinaryCol, 2) AS BinaryToVarchar_Long_2
FROM convert_binary_source;
GO

-- Compare styles side by side for same input
SELECT 
    -- All styles for BINARY
    CONVERT(VARCHAR(20), BinaryCol, 0) AS Binary_Style0,
    CONVERT(VARCHAR(20), BinaryCol, 1) AS Binary_Style1,
    CONVERT(VARCHAR(20), BinaryCol, 2) AS Binary_Style2,
    -- Show lengths
    LEN(CONVERT(VARCHAR(20), BinaryCol, 0)) AS Binary_Style0_Len,
    LEN(CONVERT(VARCHAR(20), BinaryCol, 1)) AS Binary_Style1_Len,
    LEN(CONVERT(VARCHAR(20), BinaryCol, 2)) AS Binary_Style2_Len
FROM convert_binary_source;
GO

-- Test NULL values
SELECT
    CONVERT(VARCHAR(20), CAST(NULL AS BINARY(10)), 0) AS NullBinary_Style0,
    CONVERT(VARCHAR(20), CAST(NULL AS BINARY(10)), 1) AS NullBinary_Style1,
    CONVERT(VARCHAR(20), CAST(NULL AS BINARY(10)), 2) AS NullBinary_Style2;
GO


-- =============================================
-- Dependent objects
-- =============================================

-- Create View that tests conversion of Integer Types to String Types
CREATE VIEW convert_view_integers AS
SELECT 
    IntCol,
    -- CHAR conversions
    CONVERT(CHAR(20), IntCol) AS IntToChar,
    CONVERT(CHAR(20), BigintCol) AS BigintToChar,
    CONVERT(CHAR(20), SmallintCol) AS SmallintToChar,
    CONVERT(CHAR(20), TinyintCol) AS TinyintToChar,
    CONVERT(CHAR(20), BitCol) AS BitToChar,
    
    -- VARCHAR conversions
    CONVERT(VARCHAR(20), IntCol) AS IntToVarchar,
    CONVERT(VARCHAR(20), BigintCol) AS BigintToVarchar,
    CONVERT(VARCHAR(20), SmallintCol) AS SmallintToVarchar,
    CONVERT(VARCHAR(20), TinyintCol) AS TinyintToVarchar,
    CONVERT(VARCHAR(20), BitCol) AS BitToVarchar,
    
    -- NCHAR conversions
    CONVERT(NCHAR(20), IntCol) AS IntToNChar,
    CONVERT(NCHAR(20), BigintCol) AS BigintToNChar,
    CONVERT(NCHAR(20), SmallintCol) AS SmallintToNChar,
    CONVERT(NCHAR(20), TinyintCol) AS TinyintToNChar,
    CONVERT(NCHAR(20), BitCol) AS BitToNChar,
    
    -- NVARCHAR conversions
    CONVERT(NVARCHAR(20), IntCol) AS IntToNVarchar,
    CONVERT(NVARCHAR(20), BigintCol) AS BigintToNVarchar,
    CONVERT(NVARCHAR(20), SmallintCol) AS SmallintToNVarchar,
    CONVERT(NVARCHAR(20), TinyintCol) AS TinyintToNVarchar,
    CONVERT(NVARCHAR(20), BitCol) AS BitToNVarchar
FROM convert_source_t1;
GO

-- Create View for Decimal Types conversions
CREATE VIEW convert_view_decimals AS
SELECT 
    -- CHAR conversions
    CONVERT(CHAR(30), DecimalCol) AS DecimalToChar,
    CONVERT(CHAR(30), NumericCol) AS NumericToChar,
    CONVERT(CHAR(30), FloatCol) AS FloatToChar,
    CONVERT(CHAR(30), RealCol) AS RealToChar,
    CONVERT(CHAR(30), MoneyCol) AS MoneyToChar,
    CONVERT(CHAR(30), SmallmoneyCol) AS SmallmoneyToChar,
    
    -- VARCHAR conversions with different styles
    CONVERT(VARCHAR(30), MoneyCol, 0) AS MoneyToVarchar_Style0,
    CONVERT(VARCHAR(30), MoneyCol, 1) AS MoneyToVarchar_Style1,
    CONVERT(VARCHAR(30), MoneyCol, 2) AS MoneyToVarchar_Style2,
    
    -- NVARCHAR conversions for floating point
    CONVERT(NVARCHAR(30), FloatCol) AS FloatToNVarchar,
    CONVERT(NVARCHAR(30), RealCol) AS RealToNVarchar
FROM convert_source_t1;
GO

-- Create View for DateTime Types conversions
CREATE VIEW convert_view_datetimes AS
SELECT 
    -- Default style conversions
    CONVERT(CHAR(30), DatetimeCol) AS DatetimeToChar,
    CONVERT(VARCHAR(30), DateCol) AS DateToVarchar,
    CONVERT(NCHAR(30), TimeCol) AS TimeToNChar,
    CONVERT(NVARCHAR(30), Datetime2Col) AS Datetime2ToNVarchar,
    
    -- Style 101 (mm/dd/yyyy) conversions
    CONVERT(VARCHAR(30), DatetimeCol, 101) AS DatetimeToVarchar_101,
    CONVERT(VARCHAR(30), DateCol, 101) AS DateToVarchar_101,
    CONVERT(VARCHAR(30), Datetime2Col, 101) AS Datetime2ToVarchar_101,
    
    -- Style 120 (ODBC canonical) conversions
    CONVERT(VARCHAR(30), DatetimeCol, 120) AS DatetimeToVarchar_120,
    CONVERT(VARCHAR(30), Datetime2Col, 120) AS Datetime2ToVarchar_120,
    
    -- Time-specific formats
    CONVERT(VARCHAR(30), TimeCol, 108) AS TimeToVarchar_108,
    CONVERT(VARCHAR(30), TimeCol, 114) AS TimeToVarchar_114
FROM convert_source_t1;
GO

-- Create View for Binary Types conversions
CREATE VIEW convert_view_binary AS
SELECT 
    -- Style 0 conversions (default)
    CONVERT(VARCHAR(50), BinaryCol, 0) AS BinaryToVarchar_0,
    CONVERT(VARCHAR(50), VarbinaryCol, 0) AS VarbinaryToVarchar_0,
    CONVERT(VARCHAR(50), ImageCol, 0) AS ImageToVarchar_0,
    
    -- Style 1 conversions (with 0x prefix)
    CONVERT(VARCHAR(50), BinaryCol, 1) AS BinaryToVarchar_1,
    CONVERT(VARCHAR(50), VarbinaryCol, 1) AS VarbinaryToVarchar_1,
    CONVERT(VARCHAR(50), ImageCol, 1) AS ImageToVarchar_1,
    
    -- Style 2 conversions (binary format)
    CONVERT(VARCHAR(50), BinaryCol, 2) AS BinaryToVarchar_2,
    CONVERT(VARCHAR(50), VarbinaryCol, 2) AS VarbinaryToVarchar_2,
    CONVERT(VARCHAR(50), ImageCol, 2) AS ImageToVarchar_2
FROM convert_source_t1;
GO

-- Create View for Special Types conversions
CREATE VIEW convert_view_special AS
SELECT 
    CONVERT(VARCHAR(40), UniqueidCol) AS GuidToVarchar,
    CONVERT(NVARCHAR(MAX), XmlCol) AS XmlToNVarchar,
    CONVERT(VARCHAR(MAX), GeometryCol) AS GeometryToVarchar,
    CONVERT(VARCHAR(MAX), GeographyCol) AS GeographyToVarchar,
    CONVERT(VARCHAR(50), SqlvariantCol) AS SqlvariantToVarchar
FROM convert_source_t1;
GO


SELECT * FROM convert_view_integers
GO
SELECT * FROM convert_view_decimals
GO
SELECT * FROM convert_view_datetimes
GO
SELECT * FROM convert_view_binary
GO
SELECT * FROM convert_view_special
GO

-- Table with Computed Columns for Integer Types
CREATE TABLE convert_computed_integers (
    ID INT IDENTITY(1,1),
    IntValue INT,
    BigintValue BIGINT,
    SmallintValue SMALLINT,
    TinyintValue TINYINT,
    BitValue BIT,
    
    -- Computed columns with CHAR conversion
    IntToChar AS CONVERT(CHAR(20), IntValue) PERSISTED,
    BigintToChar AS CONVERT(CHAR(20), BigintValue) PERSISTED,
    
    -- Computed columns with VARCHAR conversion
    IntToVarchar AS CONVERT(VARCHAR(20), IntValue) PERSISTED,
    SmallintToVarchar AS CONVERT(VARCHAR(20), SmallintValue) PERSISTED,
    
    -- Computed columns with NVARCHAR conversion
    TinyintToNVarchar AS CONVERT(NVARCHAR(20), TinyintValue) PERSISTED,
    BitToNVarchar AS CONVERT(NVARCHAR(20), BitValue) PERSISTED
);
GO

-- Table with Computed Columns for Decimal Types
CREATE TABLE convert_computed_decimals (
    ID INT IDENTITY(1,1),
    DecimalValue DECIMAL(18,2),
    NumericValue NUMERIC(18,2),
    MoneyValue MONEY,
    SmallMoneyValue SMALLMONEY,
    
    -- Computed columns with default style
    DecimalToChar AS CONVERT(CHAR(20), DecimalValue) PERSISTED,
    NumericToVarchar AS CONVERT(VARCHAR(20), NumericValue) PERSISTED,
    
    -- Computed columns with money formatting styles
    MoneyStyle0 AS CONVERT(VARCHAR(20), MoneyValue, 0) PERSISTED,
    MoneyStyle1 AS CONVERT(VARCHAR(20), MoneyValue, 1) PERSISTED,
    MoneyStyle2 AS CONVERT(VARCHAR(20), MoneyValue, 2) PERSISTED
);
GO

-- Table with Computed Columns for DateTime Types
CREATE TABLE convert_computed_datetime (
    ID INT IDENTITY(1,1),
    DateTimeValue DATETIME,
    DateValue DATE,
    TimeValue TIME,
    
    -- Default style conversions
    DateTimeToChar AS CONVERT(CHAR(30), DateTimeValue) PERSISTED,
    DateToVarchar AS CONVERT(VARCHAR(30), DateValue) PERSISTED,
    
    -- Style 101 (mm/dd/yyyy)
    DateTimeStyle101 AS CONVERT(VARCHAR(30), DateTimeValue, 101) PERSISTED,
    DateStyle101 AS CONVERT(VARCHAR(30), DateValue, 101) PERSISTED,
    
    -- Style 108 (hh:mm:ss)
    TimeStyle108 AS CONVERT(VARCHAR(30), TimeValue, 108) PERSISTED
);
GO

-- Table with Computed Columns for Binary Types
CREATE TABLE convert_computed_binary (
    ID INT IDENTITY(1,1),
    BinaryValue BINARY(10),
    VarbinaryValue VARBINARY(50),
    
    -- Style 0 (default)
    BinaryStyle0 AS CONVERT(VARCHAR(50), BinaryValue, 0) PERSISTED,
    VarbinaryStyle0 AS CONVERT(VARCHAR(50), VarbinaryValue, 0) PERSISTED,
    
    -- Style 1 (with 0x prefix)
    BinaryStyle1 AS CONVERT(VARCHAR(50), BinaryValue, 1) PERSISTED,
    VarbinaryStyle1 AS CONVERT(VARCHAR(50), VarbinaryValue, 1) PERSISTED,
    
    -- Style 2 (binary format)
    BinaryStyle2 AS CONVERT(VARCHAR(50), BinaryValue, 2) PERSISTED,
    VarbinaryStyle2 AS CONVERT(VARCHAR(50), VarbinaryValue, 2) PERSISTED
);
GO

-- Table with Computed Columns for Special Types
CREATE TABLE convert_computed_special (
    ID INT IDENTITY(1,1),
    UniqueidValue UNIQUEIDENTIFIER,
    XmlValue XML,
    GeometryValue GEOMETRY,
    GeographyValue GEOGRAPHY,
    SqlVariantValue SQL_VARIANT,
    
    -- UNIQUEIDENTIFIER conversions
    GuidToChar AS CONVERT(CHAR(36), UniqueidValue) PERSISTED,
    GuidToVarchar AS CONVERT(VARCHAR(36), UniqueidValue) PERSISTED,
    GuidToNchar AS CONVERT(NCHAR(36), UniqueidValue) PERSISTED,
    GuidToNvarchar AS CONVERT(NVARCHAR(36), UniqueidValue) PERSISTED,
    
    -- XML conversions
    XmlToVarcharMax AS CONVERT(VARCHAR(MAX), XmlValue) PERSISTED,
    XmlToNvarcharMax AS CONVERT(NVARCHAR(MAX), XmlValue) PERSISTED,
    -- With style 1 (strip whitespace)
    XmlToVarcharStripped AS CONVERT(VARCHAR(MAX), XmlValue, 1) PERSISTED,
    
    -- GEOMETRY conversions
    GeometryToVarchar AS CONVERT(VARCHAR(MAX), GeometryValue) PERSISTED,
    GeometryToNvarchar AS CONVERT(NVARCHAR(MAX), GeometryValue) PERSISTED,
    
    -- GEOGRAPHY conversions
    GeographyToVarchar AS CONVERT(VARCHAR(MAX), GeographyValue) PERSISTED,
    GeographyToNvarchar AS CONVERT(NVARCHAR(MAX), GeographyValue) PERSISTED,
    
    -- SQL_VARIANT conversions
    SqlVariantToVarchar AS CONVERT(VARCHAR(MAX), SqlVariantValue) PERSISTED,
    SqlVariantToNvarchar AS CONVERT(NVARCHAR(MAX), SqlVariantValue) PERSISTED
);
GO

-- Tables with Check Constraints for Integer Types
CREATE TABLE convert_check_integers (
    ID INT IDENTITY(1,1),
    IntValue INT,
    -- Ensure string representation is not longer than 5 characters
    CONSTRAINT h202d03_CHK_IntLength CHECK (LEN(CONVERT(VARCHAR(20), IntValue)) <= 5),
    -- Ensure string representation starts with a digit
    CONSTRAINT h202d03_CHK_IntStartsWithDigit CHECK (LEFT(CONVERT(VARCHAR(20), IntValue), 1) LIKE '[0-9]'),
    -- Ensure no negative numbers (checking string representation)
    CONSTRAINT h202d03_CHK_IntNotNegative CHECK (LEFT(CONVERT(VARCHAR(20), IntValue), 1) <> '-')
);
GO

-- Tables with Check Constraints for Decimal Types
CREATE TABLE convert_check_decimals (
    ID INT IDENTITY(1,1),
    DecimalValue DECIMAL(18,2),
    MoneyValue MONEY,
    
    -- Ensure decimal has exactly 2 decimal places in string representation
    CONSTRAINT h202d03_CHK_DecimalFormat CHECK (
        CONVERT(VARCHAR(20), DecimalValue) LIKE '%.%' AND
        LEN(SUBSTRING(CONVERT(VARCHAR(20), DecimalValue), 
            CHARINDEX('.', CONVERT(VARCHAR(20), DecimalValue)) + 1, 20)) = 2
    ),
    
    -- Ensure money value formatted with style 1 is less than 10 characters
    CONSTRAINT h202d03_CHK_MoneyLength CHECK (LEN(CONVERT(VARCHAR(20), MoneyValue, 1)) < 10)
);
GO

-- Tables with Check Constraints for DateTime Types
CREATE TABLE convert_check_datetime (
    ID INT IDENTITY(1,1),
    DateTimeValue DATETIME,
    
    -- Ensure date is after 2000 using string comparison
    CONSTRAINT h202d03_CHK_DateTime2000 CHECK (
        CONVERT(VARCHAR(10), DateTimeValue, 120) >= '2000-01-01'
    ),
    
    -- Ensure time part is during business hours (09:00-17:00)
    CONSTRAINT h202d03_CHK_BusinessHours CHECK (
        CONVERT(VARCHAR(8), DateTimeValue, 108) >= '09:00:00' AND
        CONVERT(VARCHAR(8), DateTimeValue, 108) <= '17:00:00'
    ),
    
    -- Ensure it's not a weekend using converted date
    CONSTRAINT h202d03_CHK_NotWeekend CHECK (
        DATEPART(WEEKDAY, CONVERT(DATE, CONVERT(VARCHAR(10), DateTimeValue, 120))) NOT IN (1, 7)
    )
);
GO

-- Tables with Check Constraints for Binary Types
CREATE TABLE convert_check_binary (
    ID INT IDENTITY(1,1),
    BinaryValue BINARY(4),
    
    -- Ensure hex representation starts with '41' (letter 'A')
    CONSTRAINT h202d03_CHK_BinaryStartsWithA CHECK (
        LEFT(CONVERT(VARCHAR(20), BinaryValue, 1), 4) = '0x41'
    ),
    
    -- Ensure binary representation is exactly 32 bits
    CONSTRAINT h202d03_CHK_BinaryLength CHECK (
        LEN(CONVERT(VARCHAR(50), BinaryValue, 2)) = 32
    )
);
GO

-- Tables with Check Constraints for Special Types
CREATE TABLE convert_check_special (
    ID INT IDENTITY(1,1),
    UniqueidValue UNIQUEIDENTIFIER,
    XmlValue XML,
    GeometryValue GEOMETRY,
    GeographyValue GEOGRAPHY,
    SqlVariantValue SQL_VARIANT,
    
    CONSTRAINT h202d03_CHK_Uniqueid_Format CHECK (
        CONVERT(VARCHAR(36), UniqueidValue) LIKE 
        '[0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F]-' +
        '[0-9A-F][0-9A-F][0-9A-F][0-9A-F]-' +
        '[0-9A-F][0-9A-F][0-9A-F][0-9A-F]-' +
        '[0-9A-F][0-9A-F][0-9A-F][0-9A-F]-' +
        '[0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F]'
    ),
    
    CONSTRAINT h202d03_CHK_Xml_WellFormed CHECK (
        CONVERT(NVARCHAR(MAX), XmlValue) LIKE '<%>%</%>' AND
        DATALENGTH(CONVERT(NVARCHAR(MAX), XmlValue)) > 0
    ),
    
    CONSTRAINT h202d03_CHK_Geometry_Valid CHECK (
        CONVERT(VARCHAR(MAX), GeometryValue) LIKE 'POINT%' OR
        CONVERT(VARCHAR(MAX), GeometryValue) LIKE 'LINESTRING%' OR
        CONVERT(VARCHAR(MAX), GeometryValue) LIKE 'POLYGON%'
    ),
    
    CONSTRAINT h202d03_CHK_Geography_Valid CHECK (
        CONVERT(VARCHAR(MAX), GeographyValue) LIKE 'POINT%' OR
        CONVERT(VARCHAR(MAX), GeographyValue) LIKE 'LINESTRING%' OR
        CONVERT(VARCHAR(MAX), GeographyValue) LIKE 'POLYGON%'
    ),
    
    CONSTRAINT h202d03_CHK_SqlVariant_Valid CHECK (
        DATALENGTH(CONVERT(VARCHAR(MAX), SqlVariantValue)) > 0 AND
        LEN(CONVERT(VARCHAR(MAX), SqlVariantValue)) <= 8000
    )
);
GO

-- Test data for computed columns
INSERT INTO convert_computed_integers (IntValue, BigintValue, SmallintValue, TinyintValue, BitValue)
VALUES (12345, 123456789, 1234, 123, 1),
       (-789, -987654321, -456, 255, 0);

INSERT INTO convert_computed_decimals (DecimalValue, NumericValue, MoneyValue, SmallMoneyValue)
VALUES (123.45, 678.90, 1234.56, 89.99),
       (-123.45, -678.90, -1234.56, -89.99);

INSERT INTO convert_computed_datetime (DateTimeValue, DateValue, TimeValue)
VALUES ('2024-01-15 14:30:00', '2024-01-15', '14:30:00'),
       ('2024-02-01 09:15:00', '2024-02-01', '09:15:00');

INSERT INTO convert_computed_binary (BinaryValue, VarbinaryValue)
VALUES (0x41424344, 0x414243444546),
       (0x45464748, 0x474849504951);
GO

INSERT INTO convert_computed_special (UniqueidValue, XmlValue, GeometryValue, GeographyValue, SqlVariantValue)
VALUES ('9641D381-A27F-40A0-8FB9-42216F635D4A', '<?xml version="1.0" encoding="UTF-8"?>
                <!DOCTYPE note [
                    <!ELEMENT note (to,from,heading,body)>
                    <!ELEMENT to (#PCDATA)>
                    <!ELEMENT from (#PCDATA)>
                    <!ELEMENT heading (#PCDATA)>
                    <!ELEMENT body (#PCDATA)>
                ]>
                <note>
                    <to>John   Doe</to>
                    <from>Jane	Smith</from>
                    <heading>
                        Reminder
                    </heading>
                    <body>Meeting at    3 PM</body>
                </note>', geometry::STGeomFromText('POINT (3 4)', 0), geography::STGeomFromText('POINT(-122.34900 47.65100)', 4326), 123);
GO

SELECT * FROM convert_computed_integers
GO
SELECT * FROM convert_computed_decimals
GO
SELECT * FROM convert_computed_datetime
GO
SELECT * FROM convert_computed_binary
GO
SELECT * FROM convert_computed_special
GO

-- Test data for check constraints (valid cases)
INSERT INTO convert_check_integers (IntValue)
VALUES (12345), (999), (1);

INSERT INTO convert_check_decimals (DecimalValue, MoneyValue)
VALUES (123.45, 123.45), (678.90, 999.99);

INSERT INTO convert_check_datetime (DateTimeValue)
VALUES ('2024-01-15 14:30:00'), ('2024-01-16 09:15:00');

INSERT INTO convert_check_binary (BinaryValue)
VALUES (0x41424344);
GO

INSERT INTO convert_check_binary (BinaryValue)
VALUES (0x41424344);
GO

INSERT INTO convert_check_special (
    XmlValue,
    GeometryValue,
    GeographyValue,
    SqlVariantValue
)
VALUES (
    '<root><element>Test XML Data</element></root>',
    geometry::STGeomFromText('POINT (3 4)', 0),
    geography::STGeomFromText('POINT(-122.34900 47.65100)', 4326),
    CAST('Test SQL_VARIANT' AS VARCHAR(50))
);

-- Test data for check constraints (invalid cases - should fail)
BEGIN TRY
    INSERT INTO convert_check_integers (IntValue) VALUES (123456); -- Too long
END TRY
BEGIN CATCH
    SELECT 'Integer length constraint violation' AS Error_Type, ERROR_MESSAGE() AS Error_Details;
END CATCH;
GO

BEGIN TRY
    INSERT INTO convert_check_decimals (DecimalValue, MoneyValue) 
    VALUES (123.456, 123.45); -- More than 2 decimal places
END TRY
BEGIN CATCH
    SELECT 'Decimal format constraint violation' AS Error_Type, ERROR_MESSAGE() AS Error_Details;
END CATCH;
GO

BEGIN TRY
    INSERT INTO convert_check_datetime (DateTimeValue)
    VALUES ('1999-12-31 14:30:00'); -- Before 2000
END TRY
BEGIN CATCH
    SELECT 'DateTime constraint violation' AS Error_Type, ERROR_MESSAGE() AS Error_Details;
END CATCH;
GO

-- Invalid XML
BEGIN TRY
    INSERT INTO convert_check_special (XmlValue)
    VALUES ('<invalid>No closing tag');
END TRY
BEGIN CATCH
    SELECT 'Invalid XML' AS TestCase, ERROR_MESSAGE() AS ErrorMessage;
END CATCH;
GO

-- Invalid Geometry
BEGIN TRY
    INSERT INTO convert_check_special (GeometryValue)
    VALUES (geometry::STGeomFromText('INVALID (1 1)', 0));
END TRY
BEGIN CATCH
    SELECT 'Invalid Geometry' AS TestCase, ERROR_MESSAGE() AS ErrorMessage;
END CATCH;
GO

-- Invalid Geography
BEGIN TRY
    INSERT INTO convert_check_special (GeographyValue)
    VALUES (geography::STGeomFromText('POINT(-200 100)', 4326));
END TRY
BEGIN CATCH
    SELECT 'Invalid Geography' AS TestCase, ERROR_MESSAGE() AS ErrorMessage;
END CATCH;
GO

-- Invalid SQL_VARIANT (exceeds max length)
BEGIN TRY
    INSERT INTO convert_check_special (SqlVariantValue)
    VALUES (CAST(REPLICATE('A', 9000) AS VARCHAR(9000)));
END TRY
BEGIN CATCH
    SELECT 'Invalid SQL_VARIANT' AS TestCase, ERROR_MESSAGE() AS ErrorMessage;
END CATCH;
GO


-- Cleanup
DROP TABLE convert_check_binary;
DROP TABLE convert_check_datetime;
DROP TABLE convert_check_decimals;
DROP TABLE convert_check_integers;
DROP TABLE convert_check_special;
DROP TABLE convert_computed_binary;
DROP TABLE convert_computed_datetime;
DROP TABLE convert_computed_decimals;
DROP TABLE convert_computed_integers;
DROP TABLE convert_computed_special;
GO

DROP VIEW convert_view_integers
DROP VIEW convert_view_decimals
DROP VIEW convert_view_datetimes
DROP VIEW convert_view_binary
DROP VIEW convert_view_special
GO

DROP TABLE convert_binary_source_udt;
GO

DROP TABLE convert_binary_source;
GO

DROP TABLE convert_source_udt_t1;
GO

DROP TYPE h202d03_udt_int;
DROP TYPE h202d03_udt_bigint;
DROP TYPE h202d03_udt_smallint;
DROP TYPE h202d03_udt_tinyint;
DROP TYPE h202d03_udt_bit;
DROP TYPE h202d03_udt_decimal;
DROP TYPE h202d03_udt_numeric;
DROP TYPE h202d03_udt_float;
DROP TYPE h202d03_udt_real;
DROP TYPE h202d03_udt_money;
DROP TYPE h202d03_udt_smallmoney;
DROP TYPE h202d03_udt_datetime;
DROP TYPE h202d03_udt_date;
DROP TYPE h202d03_udt_time;
DROP TYPE h202d03_udt_datetime2;
DROP TYPE h202d03_udt_smalldatetime;
DROP TYPE h202d03_udt_datetimeoffset;
DROP TYPE h202d03_udt_char;
DROP TYPE h202d03_udt_varchar;
DROP TYPE h202d03_udt_nchar;
DROP TYPE h202d03_udt_nvarchar;
DROP TYPE h202d03_udt_text;
DROP TYPE h202d03_udt_ntext;
DROP TYPE h202d03_udt_binary;
DROP TYPE h202d03_udt_varbinary;
DROP TYPE h202d03_udt_image;
DROP TYPE h202d03_udt_uniqueidentifier;
DROP TYPE h202d03_udt_sqlvariant;
GO

DROP TABLE convert_source_t1;
GO

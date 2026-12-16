-- Objects that cast bit to datetime and smalldatetime, created on the base
-- version so that the upgrade (which replaces the cast functions with a C
-- function) can be verified to keep them working.
CREATE TABLE bit_datetime_casts_t (
    id INT PRIMARY KEY,
    b BIT
)
GO

INSERT INTO bit_datetime_casts_t VALUES (1, 1), (2, 0), (3, NULL)
GO

CREATE VIEW bit_datetime_casts_v AS
    SELECT id, CAST(b AS DATETIME) AS b_datetime, CAST(b AS SMALLDATETIME) AS b_smalldatetime
    FROM bit_datetime_casts_t
GO

CREATE TABLE bit_datetime_casts_cc (
    b BIT,
    b_datetime AS CAST(b AS DATETIME),
    b_smalldatetime AS CAST(b AS SMALLDATETIME)
)
GO

INSERT INTO bit_datetime_casts_cc (b) VALUES (1)
GO

-- implicit casts: column defaults and the columns of this table
CREATE TABLE bit_datetime_casts_i (
    id INT,
    dt DATETIME DEFAULT (CAST(1 AS BIT)),
    sdt SMALLDATETIME DEFAULT (CAST(0 AS BIT))
)
GO

CREATE FUNCTION bit_datetime_casts_f (@b BIT)
RETURNS DATETIME
AS
BEGIN
    RETURN CAST(@b AS DATETIME)
END
GO

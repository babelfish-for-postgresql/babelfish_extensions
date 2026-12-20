-- Objects that cast numeric to smallint, int and bigint, created on the base
-- version so that the upgrade (which replaces the cast functions with C
-- functions) can be verified to keep them working.
CREATE TABLE numeric_int_casts_t (
    id INT PRIMARY KEY,
    n NUMERIC(38, 10),
    d DECIMAL(10, 3)
)
GO

INSERT INTO numeric_int_casts_t VALUES
    (1, 12.9, 12.900),
    (2, -12.9, -12.900),
    (3, 0.5, 0.500),
    (4, -0.5, -0.500),
    (5, 32767.9999999999, 32767.999),
    (6, -32768.9999999999, -32768.999),
    (7, 2147483647.9999999999, 9999999.999),
    (8, -2147483648.9999999999, -9999999.999),
    (9, 9223372036854775807.9999999999, 0),
    (10, -9223372036854775808.9999999999, 0),
    (11, NULL, NULL),
    (12, 9223372036854775808, 0)
GO

CREATE VIEW numeric_int_casts_v AS
    SELECT id,
        CAST(n AS SMALLINT) AS n_smallint, CAST(n AS INT) AS n_int, CAST(n AS BIGINT) AS n_bigint,
        CAST(d AS INT) AS d_int
    FROM numeric_int_casts_t
    WHERE id IN (1, 2, 3, 4, 11)
GO

-- implicit casts: column defaults and the columns of this table
CREATE TABLE numeric_int_casts_i (
    id INT,
    si SMALLINT DEFAULT (CAST(12.9 AS NUMERIC(5, 1))),
    i INT DEFAULT (CAST(-12.9 AS NUMERIC(5, 1))),
    bi BIGINT DEFAULT (CAST(0.5 AS NUMERIC(5, 1)))
)
GO

CREATE FUNCTION numeric_int_casts_f (@n NUMERIC(20, 5))
RETURNS INT
AS
BEGIN
    RETURN CAST(@n AS INT)
END
GO

-- Each cast in its own TRY/CATCH: the result, or the error number and message.
CREATE PROCEDURE numeric_int_casts_p @n NUMERIC(38, 10)
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @r TABLE (seq INT, target VARCHAR(10), result BIGINT, error_number INT, error_message VARCHAR(200))
    BEGIN TRY
        INSERT INTO @r (seq, target, result) VALUES (1, 'smallint', CAST(@n AS SMALLINT))
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, target, error_number, error_message) VALUES (1, 'smallint', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, target, result) VALUES (2, 'int', CAST(@n AS INT))
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, target, error_number, error_message) VALUES (2, 'int', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, target, result) VALUES (3, 'bigint', CAST(@n AS BIGINT))
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, target, error_number, error_message) VALUES (3, 'bigint', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    SELECT target, result, error_number, error_message FROM @r ORDER BY seq
END
GO

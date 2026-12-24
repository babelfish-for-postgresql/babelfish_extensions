-- Objects that use the tinyint operators, the smallmoney with tinyint
-- operators and int divided by money, created on the base version so that
-- the upgrade (which replaces the operator functions with C functions) can
-- be verified to keep them working.
CREATE TABLE tinyint_money_operators_t (
    id INT PRIMARY KEY,
    a TINYINT,
    b TINYINT,
    sm SMALLMONEY,
    m MONEY,
    si SMALLINT,
    i INT,
    bi BIGINT
)
GO

INSERT INTO tinyint_money_operators_t VALUES
    (1, 200, 55, 10.5000, 3.0000, 7, 7, 7),
    (2, 15, 17, -842.1500, 0.0001, 32767, 2147483647, 92233720),
    (3, 0, 1, 214748.3647, -7.5000, -32768, -2147483648, -922337203685477),
    (4, 255, 255, -214748.3648, 922337203685477.5807, 1, 1, 1),
    (5, NULL, 3, NULL, NULL, NULL, NULL, NULL),
    (6, 9, 0, 0.0001, 0, 5, 5, 5)
GO

CREATE VIEW tinyint_money_operators_v1 AS
    SELECT id,
        a + b AS t_pl, b - a AS t_mi, a * b AS t_mul, b / a AS t_div,
        sm + a AS sm_t_pl, sm - a AS sm_t_mi, sm * a AS sm_t_mul, sm / a AS sm_t_div,
        a + sm AS t_sm_pl, a - sm AS t_sm_mi, a * sm AS t_sm_mul, a / sm AS t_sm_div,
        CAST(si / m AS MONEY) AS si_m_div, CAST(i / m AS MONEY) AS i_m_div, CAST(bi / m AS MONEY) AS bi_m_div
    FROM tinyint_money_operators_t
    WHERE id IN (2, 5)
GO

CREATE VIEW tinyint_money_operators_v2 AS
    SELECT id, -a AS t_um
    FROM tinyint_money_operators_t
    WHERE id IN (3, 5)
GO

CREATE TABLE tinyint_money_operators_cc (
    a TINYINT,
    b TINYINT,
    sm SMALLMONEY,
    t_mul AS (a * b),
    sm_t_div AS (sm / a),
    t_sm_mi AS (b - sm)
)
GO

INSERT INTO tinyint_money_operators_cc (a, b, sm) VALUES (15, 17, 100.5000)
GO

CREATE TABLE tinyint_money_operators_d (
    id INT,
    t TINYINT DEFAULT (CAST(15 AS TINYINT) * CAST(17 AS TINYINT)),
    sm SMALLMONEY DEFAULT (CAST(1.5 AS SMALLMONEY) + CAST(2 AS TINYINT))
)
GO

CREATE FUNCTION tinyint_money_operators_f (@a TINYINT, @b TINYINT)
RETURNS TINYINT
AS
BEGIN
    RETURN @a - @b
END
GO

-- Each operator in its own TRY/CATCH: the result, or the error number and message.
CREATE PROCEDURE tinyint_money_operators_p_tinyint @a TINYINT, @b TINYINT
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @t TABLE (seq INT, op VARCHAR(10), result TINYINT, error_number INT, error_message VARCHAR(200))
    BEGIN TRY
        INSERT INTO @t (seq, op, result) VALUES (1, 'a + b', @a + @b)
    END TRY
    BEGIN CATCH
        INSERT INTO @t (seq, op, error_number, error_message) VALUES (1, 'a + b', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @t (seq, op, result) VALUES (2, 'a - b', @a - @b)
    END TRY
    BEGIN CATCH
        INSERT INTO @t (seq, op, error_number, error_message) VALUES (2, 'a - b', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @t (seq, op, result) VALUES (3, 'a * b', @a * @b)
    END TRY
    BEGIN CATCH
        INSERT INTO @t (seq, op, error_number, error_message) VALUES (3, 'a * b', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @t (seq, op, result) VALUES (4, 'a / b', @a / @b)
    END TRY
    BEGIN CATCH
        INSERT INTO @t (seq, op, error_number, error_message) VALUES (4, 'a / b', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @t (seq, op, result) VALUES (5, '-a', -@a)
    END TRY
    BEGIN CATCH
        INSERT INTO @t (seq, op, error_number, error_message) VALUES (5, '-a', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    SELECT op, result, error_number, error_message FROM @t ORDER BY seq
END
GO

CREATE PROCEDURE tinyint_money_operators_p_smallmoney @sm SMALLMONEY, @t TINYINT
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @r TABLE (seq INT, op VARCHAR(10), result SMALLMONEY, error_number INT, error_message VARCHAR(200))
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (1, 'sm + t', @sm + @t)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (1, 'sm + t', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (2, 'sm - t', @sm - @t)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (2, 'sm - t', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (3, 'sm * t', @sm * @t)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (3, 'sm * t', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (4, 'sm / t', @sm / @t)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (4, 'sm / t', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (5, 't + sm', @t + @sm)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (5, 't + sm', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (6, 't - sm', @t - @sm)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (6, 't - sm', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (7, 't * sm', @t * @sm)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (7, 't * sm', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (8, 't / sm', @t / @sm)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (8, 't / sm', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    SELECT op, result, error_number, error_message FROM @r ORDER BY seq
END
GO

CREATE PROCEDURE tinyint_money_operators_p_money @si SMALLINT, @i INT, @bi BIGINT, @m MONEY
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @r TABLE (seq INT, op VARCHAR(10), result MONEY, error_number INT, error_message VARCHAR(200))
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (1, 'si / m', @si / @m)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (1, 'si / m', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (2, 'i / m', @i / @m)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (2, 'i / m', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    BEGIN TRY
        INSERT INTO @r (seq, op, result) VALUES (3, 'bi / m', @bi / @m)
    END TRY
    BEGIN CATCH
        INSERT INTO @r (seq, op, error_number, error_message) VALUES (3, 'bi / m', ERROR_NUMBER(), ERROR_MESSAGE())
    END CATCH
    SELECT op, result, error_number, error_message FROM @r ORDER BY seq
END
GO

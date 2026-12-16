-- Objects that use DATEDIFF, DATEDIFF_BIG and @@MAX_PRECISION, created on the
-- base version so that the upgrade (which rewrites the PL/pgSQL wrappers as
-- SQL functions) can be verified to keep them working.
CREATE TABLE inline_sql_date_functions_t (
    id INT PRIMARY KEY,
    d DATE,
    dt DATETIME,
    dt2 DATETIME2,
    sdt SMALLDATETIME,
    dto DATETIMEOFFSET,
    tm TIME,
    d_e DATE,
    dt_e DATETIME,
    dt2_e DATETIME2,
    sdt_e SMALLDATETIME,
    dto_e DATETIMEOFFSET,
    tm_e TIME
)
GO

INSERT INTO inline_sql_date_functions_t VALUES
    (1, '2023-12-31', '2023-12-31 23:59:59.997', '2023-12-31 23:59:59.9999999', '2023-12-31 23:59:00',
        '2023-12-31 23:59:59.9999999 -08:00', '23:59:59.999999',
        '2024-01-01', '2024-01-01 00:00:00', '2024-01-01 00:00:00', '2024-01-01 00:00:00',
        '2024-01-01 00:00:00 +05:30', '00:00:00'),
    (2, '2024-03-01', '2024-03-01 12:00:00', '2024-03-01 12:00:00.1234567', '2024-03-01 12:00:00',
        '2024-03-01 12:00:00 +00:00', '12:00:00',
        '2020-02-29', '2020-02-29 06:30:15.123', '2020-02-29 06:30:15.7654321', '2020-02-29 06:30:00',
        '2020-02-29 06:30:15 -05:00', '06:30:15.5'),
    (3, '1753-01-01', '1753-01-01 00:00:00', '0001-01-01 00:00:00', '1900-01-01 00:00:00',
        '0001-01-01 00:00:00 +00:00', '00:00:00',
        '9999-12-31', '9999-12-31 23:59:59.997', '9999-12-31 23:59:59.9999999', '2079-06-06 23:59:00',
        '9999-12-31 23:59:59.9999999 +00:00', '23:59:59.999999'),
    (4, NULL, NULL, NULL, NULL, NULL, NULL,
        '2024-01-01', '2024-01-01', '2024-01-01', '2024-01-01', '2024-01-01 00:00:00 +00:00', '01:00:00')
GO

CREATE VIEW inline_sql_date_functions_v AS
    SELECT id,
        DATEDIFF(day, d, d_e) AS d_day, DATEDIFF(hour, dt, dt_e) AS dt_hour, DATEDIFF(minute, dt2, dt2_e) AS dt2_minute,
        DATEDIFF(month, sdt, sdt_e) AS sdt_month, DATEDIFF(minute, dto, dto_e) AS dto_minute, DATEDIFF(second, tm, tm_e) AS tm_second,
        DATEDIFF_BIG(millisecond, d, d_e) AS d_ms, DATEDIFF_BIG(second, dt, dt_e) AS dt_second,
        DATEDIFF_BIG(nanosecond, dt2, dt2_e) AS dt2_ns, DATEDIFF_BIG(microsecond, tm, tm_e) AS tm_us
    FROM inline_sql_date_functions_t
    WHERE id IN (1, 2, 4)
GO

CREATE TABLE inline_sql_date_functions_cc (
    d DATE,
    d_e DATE,
    days AS DATEDIFF(day, d, d_e),
    seconds AS DATEDIFF_BIG(second, d, d_e),
    CONSTRAINT inline_sql_date_functions_cc_chk CHECK (DATEDIFF(day, d, d_e) >= 0)
)
GO

INSERT INTO inline_sql_date_functions_cc (d, d_e) VALUES ('2024-02-28', '2024-03-01')
GO

CREATE TABLE inline_sql_date_functions_d (
    id INT,
    days INT DEFAULT (DATEDIFF(day, '2024-01-01', '2024-03-01')),
    prec TINYINT DEFAULT (@@MAX_PRECISION)
)
GO

CREATE FUNCTION inline_sql_date_functions_f (@a DATETIME2, @b DATETIME2)
RETURNS BIGINT
AS
BEGIN
    RETURN DATEDIFF(day, @a, @b) * 1000000 + DATEDIFF_BIG(hour, @a, @b)
END
GO

-- created with QUOTED_IDENTIFIER OFF: the functions refer to their datepart parameter as "datepart"
SET QUOTED_IDENTIFIER OFF
GO

CREATE PROCEDURE inline_sql_date_functions_p @id INT
AS
BEGIN
    BEGIN TRY
        SELECT DATEDIFF(second, dt2, dt2_e) AS dt2_second, DATEDIFF_BIG(second, dt2, dt2_e) AS dt2_second_big, "quoted" AS s
        FROM inline_sql_date_functions_t
        WHERE id = @id
    END TRY
    BEGIN CATCH
        SELECT ERROR_NUMBER() AS error_number, ERROR_MESSAGE() AS error_message
    END CATCH
END
GO

SET QUOTED_IDENTIFIER ON
GO

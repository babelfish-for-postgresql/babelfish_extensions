CREATE TYPE sys_year_month_day_ud FROM DATE;
GO

CREATE TYPE sys_year_month_day_udt FROM DATETIME;
GO

CREATE TYPE sys_year_month_day_udto FROM DATETIMEOFFSET;
GO

CREATE TYPE sys_year_month_day_uv FROM VARCHAR(40);
GO

CREATE TABLE sys_year_month_day_t (
    id INT PRIMARY KEY,
    d DATE,
    dt DATETIME,
    dt2 DATETIME2,
    sdt SMALLDATETIME,
    dto DATETIMEOFFSET,
    tm TIME,
    v VARCHAR(40),
    nv NVARCHAR(40),
    c CHAR(30),
    i INT,
    bi BIGINT,
    si SMALLINT,
    ti TINYINT,
    n NUMERIC(10, 2),
    f FLOAT,
    r REAL,
    m MONEY,
    sm SMALLMONEY,
    b BIT,
    ud sys_year_month_day_ud,
    udt sys_year_month_day_udt,
    udto sys_year_month_day_udto,
    uv sys_year_month_day_uv
);
GO

INSERT INTO sys_year_month_day_t
VALUES
    (1, '2024-12-31', '2024-12-31 23:30:00', '2024-12-31 23:30:00.1234567', '2024-12-31 23:30:00', '2024-12-31 23:30:00 -05:00',
        '23:30:00', '2024-12-31 23:30:00', N'2024-12-31 23:30:00', '2024-12-31',
        45000, 45000, 20000, 200, 45000.75, 45000.75, 45000.75, 45000.75, 45000.75, 1,
        '2024-12-31', '2024-12-31 23:30:00', '2024-12-31 23:30:00 -05:00', '2024-12-31 23:30:00'),
    (2, '2020-02-29', '2020-02-29 00:00:00', '0001-01-01 00:00:00', '1900-01-01 00:00:00', '2020-03-01 00:30:00 +05:30',
        '00:00:00', '2020-02-29', N'2020-02-29', '2020-02-29',
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        '2020-02-29', '2020-02-29 00:00:00', '2020-03-01 00:30:00 +05:30', '2020-02-29'),
    (3, NULL, NULL, NULL, NULL, NULL,
        NULL, NULL, NULL, NULL,
        NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
        NULL, NULL, NULL, NULL);
GO

-- datetimeoffset values near midnight with positive and negative offsets
CREATE TABLE sys_year_month_day_dto (
    id INT PRIMARY KEY,
    dto DATETIMEOFFSET
);
GO

INSERT INTO sys_year_month_day_dto
VALUES
    (1, '2023-12-31 23:59:59.999999 -14:00'),
    (2, '2023-12-31 23:59:59.999999 +14:00'),
    (3, '2024-01-01 00:00:00 -14:00'),
    (4, '2024-01-01 00:00:00 +14:00'),
    (5, '2024-01-01 00:00:00 +00:00'),
    (6, '2024-02-29 23:30:00 -03:30'),
    (7, '2024-03-01 00:29:59 +05:45'),
    (8, '2024-06-30 18:30:00 -08:00'),
    (9, '2024-07-01 05:29:59.999999 +05:30'),
    (10, '2024-12-31 23:30:00 -00:01'),
    (11, '2024-12-31 23:30:00 +00:01'),
    (12, '0001-01-01 00:00:00 +00:00'),
    (13, '9999-12-31 23:59:59.9999999 +00:00'),
    (14, NULL);
GO

CREATE VIEW sys_year_month_day_view
AS
SELECT
    id,
    YEAR(dt) AS y_dt,
    MONTH(dt) AS m_dt,
    DAY(dt) AS d_dt,
    YEAR(dto) AS y_dto,
    DAY(dto) AS d_dto,
    YEAR(v) AS y_v
FROM sys_year_month_day_t;
GO

CREATE TABLE sys_year_month_day_computed (
    id INT PRIMARY KEY,
    dt DATETIME,
    y AS YEAR(dt),
    m AS MONTH(dt),
    d AS DAY(dt)
);
GO

INSERT INTO sys_year_month_day_computed (id, dt)
VALUES
    (1, '2024-12-31 23:30:00');
GO

CREATE FUNCTION sys_year_month_day_func (@d DATETIME2, @o DATETIMEOFFSET)
RETURNS INT
AS
BEGIN
    RETURN YEAR(@d) * 10000 + MONTH(@o) * 100 + DAY(@o);
END;
GO

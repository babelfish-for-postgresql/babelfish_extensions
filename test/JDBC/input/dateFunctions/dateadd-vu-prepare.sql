SELECT set_config('babelfishpg_tsql.escape_hatch_rowversion', 'ignore', 'false')
GO

CREATE PROCEDURE dateadd_p1 as (select dateadd(day, 2, cast('1900-01-01' as date)));
GO

CREATE PROCEDURE dateadd_p2 as (select dateadd(hour, 2, cast('01:01:21' as time)));
GO

CREATE PROCEDURE dateadd_p3 as (select dateadd(hour, 5, cast('01:01:21 +10:00' as datetimeoffset)));
GO

CREATE PROCEDURE dateadd_p4 as (select dateadd(second, 1, cast('1999-12-31 23:59:59' as datetime)));
GO

CREATE PROCEDURE dateadd_p5 as (select dateadd(millisecond, 1, cast('1999-12-31 23:59:59' as datetime)));
GO

CREATE PROCEDURE dateadd_p6 as (select dateadd(millisecond, 1, cast('1999-12-31 23:59:59' as datetime2)));
GO

CREATE PROCEDURE dateadd_p7 as (select dateadd(day, 2, cast('01:01:21' as time)));
GO

CREATE PROCEDURE dateadd_p8 as (select dateadd(hour, 2, cast('1900-01-01' as date)));
GO

CREATE PROCEDURE dateadd_p9 as (select dateadd(minute, -70, cast('2016-12-26 00:30:05.523456+8' as datetimeoffset)));
GO

CREATE PROCEDURE dateadd_p10 as (select sys.dateadd_internal_datetime('day', 1, cast('2016-12-26 00:30:05' as datetime), 3));
GO

CREATE VIEW dateadd_v1 as (select dateadd(day, 1, '2024-12-31'))
GO

CREATE VIEW dateadd_v2 as (select dateadd(hour, 1, cast('2024-12-31' as datetime)))
GO

CREATE VIEW dateadd_v3 as (select dateadd(week, 1, cast('2024-12-31' as datetime2)))
GO

CREATE VIEW dateadd_v4 as (select dateadd(millisecond, 500, cast('2024-12-31 00:23:00.002343' as time)))
GO

CREATE VIEW dateadd_v5 as (select dateadd(year, 1, cast('2024-12-31' as smalldatetime)))
GO

CREATE VIEW dateadd_v6 as (select dateadd(minute, 1, cast('2024-12-31' as datetimeoffset)))
GO

-- Create a table with all the UDTs for date/time
CREATE TYPE h624d3d_UDT_TIME FROM TIME NOT NULL
CREATE TYPE h624d3d_UDT_DATE FROM DATE NOT NULL
CREATE TYPE h624d3d_UDT_DATETIME FROM DATETIME NOT NULL
CREATE TYPE h624d3d_UDT_DATETIME2 FROM DATETIME2 NOT NULL
CREATE TYPE UDT_TIMESTAMP FROM TIMESTAMP NOT NULL
CREATE TYPE h624d3d_UDT_SMALLDATETIME FROM SMALLDATETIME NOT NULL
CREATE TYPE h624d3d_UDT_DATETIMEOFFSET FROM DATETIMEOFFSET NOT NULL
GO
CREATE TABLE UdtTable
(
    ID INT PRIMARY KEY,
    UdtTime h624d3d_UDT_TIME,
    UdtDate h624d3d_UDT_DATE,
    UdtDatetime h624d3d_UDT_DATETIME,
    UdtDatetime2 h624d3d_UDT_DATETIME2,
    UdtTimestamp UDT_TIMESTAMP,
    UdtSmalldatetime h624d3d_UDT_SMALLDATETIME,
    UdtDatetimeOffset h624d3d_UDT_DATETIMEOFFSET
)
GO

-- Valid values
INSERT INTO UdtTable (ID, UdtTime, UdtDate, UdtDatetime, UdtDatetime2, UdtTimestamp, UdtSmalldatetime, UdtDatetimeOffset) 
VALUES (1, '14:30:25', '2024-12-09', '2024-12-09 14:30:25.123', '2024-12-09 14:30:25.1234567', '2024-12-09 14:30:25', '2024-12-09 14:30:00', CAST('2025-12-15 20:43:34.7733333 +00:00' AS DATETIMEOFFSET));
GO

DECLARE @time TIME, @date DATE, @datetime DATETIME, @datetime2 DATETIME2, @timestamp TIMESTAMP, @smalldatetime SMALLDATETIME, @datetimeoffset DATETIMEOFFSET
SET @time = CAST('14:30:25.4444' AS TIME)
SET @date = CAST('2024-12-09 14:30:25.123' AS DATE)
SET @datetime = CAST('2024-12-09 14:30:25.123' AS DATETIME)
SET @datetime2 = CAST('2024-12-09 14:30:25' AS DATETIME2)
SET @timestamp = CAST('2038-01-19 03:14:07.9999999' AS TIMESTAMP)
SET @smalldatetime = CAST('2069-06-06 23:58:59.99999' AS SMALLDATETIME)
SET @datetimeoffset = CAST('2025-12-15 20:48:42.7933333 +00:00' AS DATETIMEOFFSET)
INSERT INTO UdtTable (ID, UdtTime, UdtDate, UdtDatetime, UdtDatetime2, UdtTimestamp, UdtSmalldatetime, UdtDatetimeOffset) 
VALUES (2, @time, @date, @datetime, @datetime2, @timestamp, @smalldatetime, @datetimeoffset);
GO

-- String literals
INSERT INTO UdtTable (ID, UdtTime, UdtDate, UdtDatetime, UdtDatetime2, UdtTimestamp, UdtSmalldatetime, UdtDatetimeOffset) 
VALUES (3, '23:59:59', '1900-01-01', '1753-01-01 00:00:00', '1800-01-01 00:00:00', '1900-01-01 00:00:00', '1900-01-01 00:00:00', CAST('2025-12-15 20:48:42.7933333 +00:00' AS DATETIMEOFFSET));
GO

-- Edge cases
INSERT INTO UdtTable (ID, UdtTime, UdtDate, UdtDatetime, UdtDatetime2, UdtTimestamp, UdtSmalldatetime, UdtDatetimeOffset) 
VALUES (4, '00:00:00', '1994-12-31', '1999-01-31 23:59:59.997', '9995-12-31 23:59:59.9999999', '2038-01-19 03:14:07', '2069-06-06 23:59:00', CAST('2080-12-31 00:00:00.00 +00:00' AS DATETIMEOFFSET));
GO

-- String representations (days since base date)
INSERT INTO UdtTable (ID, UdtTime, UdtDate, UdtDatetime, UdtDatetime2, UdtTimestamp, UdtSmalldatetime, UdtDatetimeOffset) 
VALUES (5, '12:00:00', CAST('20241212' AS DATE), CAST('20241212' AS DATETIME), CAST('20241212' AS DATETIME2), CAST('20241212' AS TIMESTAMP), CAST('20241212' AS SMALLDATETIME), CAST('20241212' AS DATETIMEOFFSET));
GO

SELECT set_config('babelfishpg_tsql.escape_hatch_rowversion', 'strict', 'false')
GO
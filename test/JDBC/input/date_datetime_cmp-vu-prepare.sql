-- datetime column with an index, for index scan plans with a date operand
CREATE TABLE date_datetime_cmp_t1 (
    datetime_col DATETIME
)
GO

INSERT INTO date_datetime_cmp_t1 (datetime_col) SELECT CAST('2023-06-13 14:30:00' AS DATETIME) FROM generate_series(1, 10)
GO

INSERT INTO date_datetime_cmp_t1 (datetime_col) SELECT CAST('2023-06-15 14:30:00' AS DATETIME) FROM generate_series(1, 1000)
GO

INSERT INTO date_datetime_cmp_t1 (datetime_col) SELECT CAST('2023-06-17 14:30:00' AS DATETIME) FROM generate_series(1, 10)
GO

INSERT INTO date_datetime_cmp_t1 (datetime_col) SELECT CAST('2023-06-19 00:00:00' AS DATETIME) FROM generate_series(1, 10)
GO

CREATE NONCLUSTERED INDEX date_datetime_cmp_ind1 ON date_datetime_cmp_t1
(
    datetime_col ASC
)
GO

-- date and datetime pairs, including dates outside the datetime range
CREATE TABLE date_datetime_cmp_t2 (id INT, date_col DATE, datetime_col DATETIME)
GO

INSERT INTO date_datetime_cmp_t2 VALUES (1, '0001-01-01', '2020-10-05 09:00:00')
INSERT INTO date_datetime_cmp_t2 VALUES (2, '1753-01-01', '1753-01-01 00:00:00')
INSERT INTO date_datetime_cmp_t2 VALUES (3, '1753-01-01', '1753-01-01 00:00:00.003')
INSERT INTO date_datetime_cmp_t2 VALUES (4, '2020-10-05', '2020-10-05 00:00:00')
INSERT INTO date_datetime_cmp_t2 VALUES (5, '2020-10-06', '2020-10-05 23:59:59.997')
INSERT INTO date_datetime_cmp_t2 VALUES (6, '9999-12-31', '9999-12-31 00:00:00')
INSERT INTO date_datetime_cmp_t2 VALUES (7, '9999-12-31', '9999-12-31 23:59:59.997')
INSERT INTO date_datetime_cmp_t2 VALUES (8, NULL, '2020-10-05 09:00:00')
INSERT INTO date_datetime_cmp_t2 VALUES (9, '2020-10-05', NULL)
INSERT INTO date_datetime_cmp_t2 VALUES (10, '1752-12-31', '1753-01-01 00:00:00')
GO

-- sql_variant column holding date and datetime values
CREATE TABLE date_datetime_cmp_sv (id INT, v SQL_VARIANT)
GO

INSERT INTO date_datetime_cmp_sv VALUES (1, CAST('0001-01-01' AS DATE))
INSERT INTO date_datetime_cmp_sv VALUES (2, CAST('2020-10-05 09:00:00' AS DATETIME))
INSERT INTO date_datetime_cmp_sv VALUES (3, CAST('9999-12-31' AS DATE))
INSERT INTO date_datetime_cmp_sv VALUES (4, CAST('2020-10-05' AS DATE))
INSERT INTO date_datetime_cmp_sv VALUES (5, CAST('1753-01-01 00:00:00' AS DATETIME))
INSERT INTO date_datetime_cmp_sv VALUES (6, CAST('2020-10-05 00:00:00' AS DATETIME))
GO

CREATE PROCEDURE date_datetime_cmp_p1 AS
SELECT id FROM date_datetime_cmp_t2 WHERE date_col < datetime_col ORDER BY id;
GO

CREATE PROCEDURE date_datetime_cmp_p2 AS
SELECT id FROM date_datetime_cmp_t2 WHERE datetime_col >= date_col ORDER BY id;
GO

-- one view per date/datetime operator and argument order
CREATE VIEW date_datetime_cmp_v_dt_eq AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE datetime_col = CAST('2023-06-19' AS DATE);
GO

CREATE VIEW date_datetime_cmp_v_d_eq AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE CAST('2023-06-19' AS DATE) = datetime_col;
GO

CREATE VIEW date_datetime_cmp_v_dt_ne AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE datetime_col <> CAST('2023-06-15' AS DATE);
GO

CREATE VIEW date_datetime_cmp_v_d_ne AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE CAST('2023-06-15' AS DATE) <> datetime_col;
GO

CREATE VIEW date_datetime_cmp_v_dt_lt AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE datetime_col < CAST('2023-06-14' AS DATE);
GO

CREATE VIEW date_datetime_cmp_v_d_lt AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE CAST('2023-06-14' AS DATE) < datetime_col;
GO

CREATE VIEW date_datetime_cmp_v_dt_le AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE datetime_col <= CAST('2023-06-14' AS DATE);
GO

CREATE VIEW date_datetime_cmp_v_d_le AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE CAST('2023-06-14' AS DATE) <= datetime_col;
GO

CREATE VIEW date_datetime_cmp_v_dt_gt AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE datetime_col > CAST('2023-06-16' AS DATE);
GO

CREATE VIEW date_datetime_cmp_v_d_gt AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE CAST('2023-06-16' AS DATE) > datetime_col;
GO

CREATE VIEW date_datetime_cmp_v_dt_ge AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE datetime_col >= CAST('2023-06-16' AS DATE);
GO

CREATE VIEW date_datetime_cmp_v_d_ge AS
SELECT COUNT(*) AS cnt FROM date_datetime_cmp_t1 WHERE CAST('2023-06-16' AS DATE) >= datetime_col;
GO

CREATE TABLE h2504de_babel_index_nulls_order_tbl (a INT, b VARCHAR(10))
go

INSERT INTO h2504de_babel_index_nulls_order_tbl VALUES 
(1, 'abc'), (2, 'def'), (3, 'ghi'), (4, 'jkl'),
(5, 'mno'), (6, 'pqr'), (7, 'stu'), (8, 'xyz'),
(1, 'abc'), (2, 'def'), (3, 'ghi'), (4, 'jkl'),
(5, 'mno'), (6, 'pqr'), (7, 'stu'), (8, 'xyz'),
(NULL, NULL)
go

CREATE INDEX h2504de_babel_index_nulls_order_asc_idx_a ON h2504de_babel_index_nulls_order_tbl (a ASC)
go
CREATE INDEX h2504de_babel_index_nulls_order_desc_idx_b ON h2504de_babel_index_nulls_order_tbl (b DESC)
go
CREATE INDEX h2504de_babel_index_nulls_order_default_idx_ab ON h2504de_babel_index_nulls_order_tbl (a, b)
go

SELECT indexname, indexdef FROM pg_indexes WHERE tablename = 'h2504de_babel_index_nulls_order_tbl'
ORDER BY indexname
go

CREATE VIEW h2504de_babel_index_nulls_order_a_v1 AS
SELECT TOP 1 a FROM h2504de_babel_index_nulls_order_tbl WHERE a <= 5 OR a IS NULL ORDER BY a DESC
go

CREATE VIEW h2504de_babel_index_nulls_order_a_v2 AS
SELECT TOP 1 a FROM h2504de_babel_index_nulls_order_tbl WHERE a > 5 OR a IS NULL ORDER BY a ASC
go

CREATE VIEW h2504de_babel_index_nulls_order_a_v3 AS
SELECT TOP 1 a FROM h2504de_babel_index_nulls_order_tbl WHERE a > 5 OR a IS NULL ORDER BY a
go

CREATE VIEW h2504de_babel_index_nulls_order_b_v1 AS
SELECT TOP 1 b FROM h2504de_babel_index_nulls_order_tbl WHERE b <= 'sss' OR b IS NULL ORDER BY b DESC
go

CREATE VIEW h2504de_babel_index_nulls_order_b_v2 AS
SELECT TOP 1 b FROM h2504de_babel_index_nulls_order_tbl WHERE b > 'sss' OR b IS NULL ORDER BY b ASC
go

CREATE VIEW h2504de_babel_index_nulls_order_b_v3 AS
SELECT TOP 1 b FROM h2504de_babel_index_nulls_order_tbl WHERE b > 'sss' OR b IS NULL ORDER BY b
go

CREATE VIEW h2504de_babel_index_nulls_order_ab_v1 AS
SELECT TOP 1 a, b FROM h2504de_babel_index_nulls_order_tbl WHERE (a = 3 AND b <= 'sss') OR b IS NULL ORDER BY b DESC
go

CREATE VIEW h2504de_babel_index_nulls_order_ab_v2 AS
SELECT TOP 1 a, b FROM h2504de_babel_index_nulls_order_tbl WHERE (a = 3 AND b <= 'sss') OR b IS NULL ORDER BY b ASC
go

CREATE VIEW h2504de_babel_index_nulls_order_ab_v3 AS
SELECT TOP 1 a, b FROM h2504de_babel_index_nulls_order_tbl WHERE (a = 3 AND b <= 'sss') OR b IS NULL ORDER BY b
go

CREATE VIEW h2504de_babel_index_nulls_order_ab_v4 AS
SELECT TOP 1 a, b FROM h2504de_babel_index_nulls_order_tbl WHERE (a > 5 AND b = 'xyz') OR a IS NULL ORDER BY a DESC
go

CREATE VIEW h2504de_babel_index_nulls_order_ab_v5 AS
SELECT TOP 1 a, b FROM h2504de_babel_index_nulls_order_tbl WHERE (a > 5 AND b = 'xyz') OR a IS NULL ORDER BY a ASC
go

CREATE VIEW h2504de_babel_index_nulls_order_ab_v6 AS
SELECT TOP 1 a, b FROM h2504de_babel_index_nulls_order_tbl WHERE (a > 5 AND b = 'xyz') OR a IS NULL ORDER BY a
go

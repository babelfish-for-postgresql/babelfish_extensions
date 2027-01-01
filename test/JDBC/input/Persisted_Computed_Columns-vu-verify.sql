-- Verify: Test PERSISTED computed columns with deterministic STABLE functions

SELECT set_config('babelfishpg_tsql.enable_stable_functions_in_computed_columns', 'on', false)
GO

SET QUOTED_IDENTIFIER ON
SET CONCAT_NULL_YIELDS_NULL ON
SET ANSI_NULLS ON
SET ANSI_PADDING ON
SET ANSI_WARNINGS ON
SET ARITHABORT ON
SET NUMERIC_ROUNDABORT OFF
GO

-- DDL: Should FAIL cases

-- CONVERT without explicit style (non-deterministic)
CREATE TABLE pcc_bad1 (d DATE, c AS CONVERT(VARCHAR(10), d) PERSISTED)
GO

-- Temporal CONVERT styles that T-SQL treats as non-deterministic
CREATE TABLE pcc_bad_convert_100 (d DATETIME, c AS CONVERT(VARCHAR(30), d, 100) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_106 (d DATETIME, c AS CONVERT(VARCHAR(30), d, 106) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_107 (d DATETIME, c AS CONVERT(VARCHAR(30), d, 107) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_109 (d DATETIME, c AS CONVERT(VARCHAR(30), d, 109) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_113 (d DATETIME, c AS CONVERT(VARCHAR(30), d, 113) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_100_fraction (d DATETIME, c AS CONVERT(VARCHAR(30), d, 100.9) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_out_of_range (
    d DATETIME,
    c AS CONVERT(VARCHAR(30), d, 2147483648) PERSISTED
)
GO

-- Temporal CONVERT style must be a non-NULL constant expression
CREATE TABLE pcc_bad_convert_null (d DATETIME, c AS CONVERT(VARCHAR(30), d, NULL) PERSISTED)
GO
CREATE TABLE pcc_bad_convert_column (
    d DATETIME,
    style INT,
    c AS CONVERT(VARCHAR(30), d, style) PERSISTED
)
GO

-- The temporal CONVERT style must be a literal constant
CREATE TABLE pcc_convert_const_style (
    d DATETIME,
    c AS CONVERT(VARCHAR(30), d, 20 + 1) PERSISTED
)
GO

-- A user-defined function in the style must be rejected without execution
CREATE FUNCTION pcc_convert_style_func()
RETURNS INT
AS
BEGIN
    RETURN 101
END
GO
EXEC sys.sp_babelfish_volatility 'pcc_convert_style_func', 'immutable'
GO
CREATE TABLE pcc_convert_function_style (
    d DATETIME,
    c AS CONVERT(VARCHAR(30), d, dbo.pcc_convert_style_func()) PERSISTED
)
GO
DROP FUNCTION pcc_convert_style_func
GO

-- Non-temporal sources do not require an explicit style
CREATE TABLE pcc_convert_non_temporal (
    n INT,
    c AS CONVERT(VARCHAR(30), n) PERSISTED
)
GO
DROP TABLE pcc_convert_non_temporal
GO

-- GETDATE (volatile)
CREATE TABLE pcc_bad2 (c AS GETDATE() PERSISTED)
GO

-- NEWID (volatile)
CREATE TABLE pcc_bad3 (c AS NEWID() PERSISTED)
GO

-- Unreviewed DATETRUNC text overload must not be admitted by name alone
CREATE TABLE pcc_bad_datetrunc_text (
    d VARCHAR(30),
    c AS DATETRUNC(day, d) PERSISTED
)
GO

-- QUOTED_IDENTIFIER OFF at CREATE time
SET QUOTED_IDENTIFIER OFF
GO
CREATE TABLE pcc_bad4 (a VARCHAR(10), b VARCHAR(10), c AS (a+b) PERSISTED)
GO
SET QUOTED_IDENTIFIER ON
GO

-- CONCAT_NULL_YIELDS_NULL OFF at CREATE time
SET CONCAT_NULL_YIELDS_NULL OFF
GO
CREATE TABLE pcc_bad5 (a VARCHAR(10), b VARCHAR(10), c AS (a+b) PERSISTED)
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Bulk load table (with index on computed column for index tests)
CREATE TABLE pcc_bulk (
    id INT,
    a VARCHAR(20),
    b VARCHAR(20),
    c AS (a + b) PERSISTED
)
GO

CREATE INDEX ix_pcc_bulk_c ON pcc_bulk(c)
GO

-- Test data for SELECT re-evaluation and index coverage

-- Bulk: 10 non-null rows
INSERT INTO pcc_bulk (id, a, b) VALUES (1, 'A1', 'B1')
INSERT INTO pcc_bulk (id, a, b) VALUES (2, 'A2', 'B2')
INSERT INTO pcc_bulk (id, a, b) VALUES (3, 'A3', 'B3')
INSERT INTO pcc_bulk (id, a, b) VALUES (4, 'A4', 'B4')
INSERT INTO pcc_bulk (id, a, b) VALUES (5, 'A5', 'B5')
INSERT INTO pcc_bulk (id, a, b) VALUES (6, 'A6', 'B6')
INSERT INTO pcc_bulk (id, a, b) VALUES (7, 'A7', 'B7')
INSERT INTO pcc_bulk (id, a, b) VALUES (8, 'A8', 'B8')
INSERT INTO pcc_bulk (id, a, b) VALUES (9, 'A9', 'B9')
INSERT INTO pcc_bulk (id, a, b) VALUES (10, 'A10', 'B10')
GO

-- Bulk: 10 null rows (c = NULL because b is NULL and CONCAT_NULL_YIELDS_NULL ON)
INSERT INTO pcc_bulk (id, a, b) VALUES (11, 'X11', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (12, 'X12', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (13, 'X13', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (14, 'X14', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (15, 'X15', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (16, 'X16', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (17, 'X17', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (18, 'X18', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (19, 'X19', NULL)
INSERT INTO pcc_bulk (id, a, b) VALUES (20, 'X20', NULL)
GO

-- Additional non-null row
INSERT INTO pcc_concat (a, b) VALUES ('New', 'Row')
GO

-- The TDS bulk-copy path uses the same affected-relation validation
CREATE TABLE pcc_bulk_dml_source (id INT, a VARCHAR(20), b VARCHAR(20))
GO
CREATE TABLE pcc_bulk_dml_target (
    id INT,
    a VARCHAR(20),
    b VARCHAR(20),
    c AS (a + b) PERSISTED
)
GO
INSERT INTO pcc_bulk_dml_source VALUES (1, 'A', 'B'), (2, 'X', NULL)
GO
SET CONCAT_NULL_YIELDS_NULL OFF
GO
insertbulk#!#pcc_bulk_dml_source#!#pcc_bulk_dml_target#!#3
SELECT COUNT(*) AS rejected_bulk_rows FROM pcc_bulk_dml_target
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO
insertbulk#!#pcc_bulk_dml_source#!#pcc_bulk_dml_target#!#3
SELECT id, a, b, c FROM pcc_bulk_dml_target ORDER BY id
GO
DROP TABLE pcc_bulk_dml_source
DROP TABLE pcc_bulk_dml_target
GO

-- Relation-level DML validation coverage
CREATE TABLE pcc_dml_immutable (
    id INT PRIMARY KEY,
    a INT,
    b INT,
    c AS (a + b) PERSISTED
)
GO
CREATE TABLE #pcc_dml_temp (
    id INT PRIMARY KEY,
    a VARCHAR(20),
    b VARCHAR(20),
    c AS (a + b) PERSISTED
)
GO

-- DML SET-option validation applies only to whitelisted STABLE columns
SET CONCAT_NULL_YIELDS_NULL OFF
GO
INSERT INTO pcc_concat (a, b) VALUES ('Bad', 'Insert')
GO
UPDATE pcc_concat SET a = 'Changed' WHERE id = 1
GO
DELETE FROM pcc_concat WHERE id = 3
GO
-- Validation happens when the target relation is initialized, even if no row matches
UPDATE pcc_concat SET a = 'NoRow' WHERE id = -1
GO
DELETE FROM pcc_concat WHERE id = -1
GO
-- Temporary affected tables use the same relation-level validation
INSERT INTO #pcc_dml_temp VALUES (1, 'X', NULL)
GO
-- IMMUTABLE-only computed columns are outside this feature's DML validation
INSERT INTO pcc_dml_immutable VALUES (1, 2, 3)
GO

-- Tables without affected computed columns remain unchanged
INSERT INTO pcc_normal VALUES (2, 'no_stable_computed_col')
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO
SELECT id, a, b, c FROM pcc_dml_immutable
GO
SELECT COUNT(*) AS temp_rows FROM #pcc_dml_temp
GO
DROP TABLE #pcc_dml_temp
DROP TABLE pcc_dml_immutable
GO

-- SELECT re-evaluation
-- SELECT with correct GUCs (uses stored values)
SELECT id, a, b, c FROM pcc_concat ORDER BY id
GO

-- SELECT with CONCAT_NULL_YIELDS_NULL OFF (re-evaluates)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT id, a, b, c FROM pcc_concat ORDER BY id
GO

-- WHERE clause uses re-evaluated value
SELECT id, a, b, c FROM pcc_concat WHERE c = 'X'
GO

-- COUNT with re-evaluation (all rows non-null with GUC OFF)
SELECT COUNT(*) AS cnt FROM pcc_concat WHERE c IS NOT NULL
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- COUNT with correct GUC (NULL rows stay NULL)
SELECT COUNT(*) AS cnt FROM pcc_concat WHERE c IS NOT NULL
GO

-- Verify all whitelisted function outputs
SELECT * FROM pcc_convert ORDER BY id
GO

SELECT * FROM pcc_eomonth ORDER BY id
GO

SELECT * FROM pcc_cast ORDER BY id
GO

SELECT * FROM pcc_concatws ORDER BY id
GO

SELECT * FROM pcc_datetrunc ORDER BY id
GO

SELECT * FROM pcc_castbig ORDER BY id
GO

SELECT * FROM pcc_castsmall ORDER BY id
GO

SELECT * FROM pcc_conv_money ORDER BY id
GO

-- Type, typmod and collation of the stored column
SELECT name, system_type_name, max_length, collation_name
FROM sys.sp_describe_first_result_set_internal(N'SELECT c FROM pcc_type_collation', NULL, 0)
GO
SELECT id, c, CASE WHEN c = 'a' THEN 1 ELSE 0 END AS case_equal
FROM pcc_type_collation ORDER BY id
GO

-- The rewritten expression keeps the stored column's metadata and collation
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT name, system_type_name, max_length, collation_name
FROM sys.sp_describe_first_result_set_internal(N'SELECT c FROM pcc_type_collation', NULL, 0)
GO
SELECT id, c, CASE WHEN c = 'a' THEN 1 ELSE 0 END AS case_equal
FROM pcc_type_collation ORDER BY id
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Query plan verification (BABELFISH_SHOWPLAN_ALL)
SELECT set_config('max_parallel_workers_per_gather', '0', false)
GO

-- Plan with GUC=ON (no re-evaluation, uses stored column)
SET BABELFISH_SHOWPLAN_ALL ON
GO
SELECT COUNT(*) FROM pcc_concat WHERE c IS NOT NULL
GO
SET BABELFISH_SHOWPLAN_ALL OFF
GO

-- Plan with GUC=OFF (expression substitution, re-evaluation)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SET BABELFISH_SHOWPLAN_ALL ON
GO
SELECT COUNT(*) FROM pcc_concat WHERE c IS NOT NULL
GO
SET BABELFISH_SHOWPLAN_ALL OFF
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Index on computed column: query plan with and without re-evaluation

-- Force index usage so the plan is deterministic
SELECT set_config('enable_seqscan', 'off', false)
GO

-- Plan with GUC=ON (index on stored column can be used)
SET BABELFISH_SHOWPLAN_ALL ON
GO
SELECT id FROM pcc_bulk WHERE c = 'A1B1'
GO
SET BABELFISH_SHOWPLAN_ALL OFF
GO

-- Plan with GUC=OFF 
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SET BABELFISH_SHOWPLAN_ALL ON
GO
SELECT id FROM pcc_bulk WHERE c = 'A1B1'
GO
SET BABELFISH_SHOWPLAN_ALL OFF
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

SELECT set_config('enable_seqscan', 'on', false)
GO

-- Index correctness: same point query returns same row regardless of GUC
SELECT id, c FROM pcc_bulk WHERE c = 'A1B1'
GO
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT id, c FROM pcc_bulk WHERE c = 'A1B1'
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- COUNT non-null with GUC=ON
SELECT COUNT(*) AS cnt FROM pcc_bulk WHERE c IS NOT NULL
GO

-- COUNT non-null with GUC=OFF
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT COUNT(*) AS cnt FROM pcc_bulk WHERE c IS NOT NULL
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Views

-- View with correct GUCs
SELECT COUNT(*) AS cnt FROM pcc_view WHERE c IS NOT NULL
GO

-- View with wrong GUC (re-evaluates through view)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT COUNT(*) AS cnt FROM pcc_view WHERE c IS NOT NULL
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- CTEs

-- CTE with correct GUCs
;WITH cte AS (SELECT c FROM pcc_concat WHERE c IS NOT NULL)
SELECT COUNT(*) AS cnt FROM cte
GO

-- CTE with wrong GUC (re-evaluates)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
;WITH cte AS (SELECT c FROM pcc_concat WHERE c IS NOT NULL)
SELECT COUNT(*) AS cnt FROM cte
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- INSERT...SELECT

CREATE TABLE pcc_dst (val VARCHAR(50))
GO

-- INSERT...SELECT with correct GUCs
INSERT INTO pcc_dst SELECT c FROM pcc_concat WHERE a = 'Hello'
SELECT * FROM pcc_dst
DELETE FROM pcc_dst
GO

-- INSERT...SELECT with wrong GUC (pcc_dst has no computed cols so INSERT passes)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
INSERT INTO pcc_dst SELECT c FROM pcc_concat WHERE a = 'X'
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO
SELECT * FROM pcc_dst
DELETE FROM pcc_dst
GO

-- JOINs

-- Self-JOIN with correct GUCs
SELECT t1.id, t1.c, t2.id AS id2, t2.c AS c2
FROM pcc_concat t1 JOIN pcc_concat t2 ON t1.c = t2.c
WHERE t1.id < t2.id
ORDER BY t1.id
GO

-- Self-JOIN with wrong GUC
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT t1.id, t1.c, t2.id AS id2, t2.c AS c2
FROM pcc_concat t1 JOIN pcc_concat t2 ON t1.c = t2.c
WHERE t1.id < t2.id
ORDER BY t1.id
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- JOIN between two different tables with computed cols
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT e.full_name, m.c, m.d
FROM pcc_concatfn e JOIN pcc_multi m ON e.first_name = m.a
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Outer JOINs with correct GUCs
-- Computed table on the preserved side
SELECT p.id AS pcc_id, p.c, k.id AS key_id
FROM pcc_concat p LEFT OUTER JOIN pcc_outer_join_keys k ON p.id = k.id
WHERE p.id IN (1, 2)
ORDER BY p.id
GO

-- Computed table on the null-extended side
SELECT k.id AS key_id, p.id AS pcc_id, p.c
FROM pcc_outer_join_keys k LEFT OUTER JOIN pcc_concat p ON k.id = p.id
ORDER BY k.id
GO

-- Expression that returns non-NULL from a null input.  This verifies that
-- rewriting preserves null extension for the complete expression.
CREATE TABLE pcc_outer_nulling (
    id INT PRIMARY KEY,
    a VARCHAR(20),
    c AS (a + 'suffix') PERSISTED
)
GO
INSERT INTO pcc_outer_nulling (id, a) VALUES (2, 'A'), (3, 'B')
GO

SELECT k.id AS key_id, p.id AS pcc_id, p.c
FROM pcc_outer_join_keys k LEFT OUTER JOIN pcc_outer_nulling p ON k.id = p.id
ORDER BY k.id
GO

-- Outer JOINs with wrong GUC re-evaluate real rows and preserve null extension
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT p.id AS pcc_id, p.c, k.id AS key_id
FROM pcc_concat p LEFT OUTER JOIN pcc_outer_join_keys k ON p.id = k.id
WHERE p.id IN (1, 2)
ORDER BY p.id
GO

SELECT k.id AS key_id, p.id AS pcc_id, p.c
FROM pcc_outer_join_keys k LEFT OUTER JOIN pcc_concat p ON k.id = p.id
ORDER BY k.id
GO

-- LEFT JOIN: the unmatched computed row must remain NULL, not 'suffix'
SELECT k.id AS key_id, p.id AS pcc_id, p.c
FROM pcc_outer_join_keys k LEFT OUTER JOIN pcc_outer_nulling p ON k.id = p.id
ORDER BY k.id
GO

-- RIGHT JOIN: the unmatched computed row must remain NULL
SELECT k.id AS key_id, p.id AS pcc_id, p.c
FROM pcc_outer_nulling p RIGHT OUTER JOIN pcc_outer_join_keys k ON p.id = k.id
ORDER BY k.id
GO

-- FULL JOIN: retain both unmatched sides, null-extending the missing computed row
SELECT COALESCE(k.id, p.id) AS id, p.c
FROM pcc_outer_join_keys k FULL OUTER JOIN pcc_outer_nulling p ON k.id = p.id
ORDER BY id
GO

SET CONCAT_NULL_YIELDS_NULL ON
GO
DROP TABLE pcc_outer_nulling
GO

-- Subqueries

SET CONCAT_NULL_YIELDS_NULL OFF
GO

-- IN subquery
SELECT id, a, b, c FROM pcc_concat WHERE c IN (SELECT c FROM pcc_concat WHERE a = 'X')
GO

-- Scalar subquery
SELECT a, (SELECT MAX(c) FROM pcc_concat) AS max_c FROM pcc_concat WHERE a = 'X'
GO

-- EXISTS subquery
SELECT t1.id, t1.c FROM pcc_concat t1
WHERE EXISTS (SELECT 1 FROM pcc_multi t2 WHERE t1.c = t2.c)
GO

-- Correlated scalar subquery
SELECT t.id,
       COALESCE((SELECT TOP (1) t.c FROM pcc_multi m ORDER BY m.id), '<NULL>') AS computed_value
FROM pcc_concat t
WHERE t.id = 2
GO

-- CROSS APPLY with an outer computed-column reference
SELECT t.id, COALESCE(x.computed_value, '<NULL>') AS computed_value
FROM pcc_concat t
CROSS APPLY (
    SELECT TOP (1) t.c AS computed_value FROM pcc_multi m ORDER BY m.id
) x
WHERE t.id = 2
GO

-- OUTER APPLY with an outer computed-column reference
SELECT t.id, COALESCE(x.computed_value, '<NULL>') AS computed_value
FROM pcc_concat t
OUTER APPLY (
    SELECT TOP (1) t.c AS computed_value FROM pcc_multi m ORDER BY m.id
) x
WHERE t.id = 2
GO

SET CONCAT_NULL_YIELDS_NULL ON
GO

-- DATETRUNC(week) follows DATEFIRST when each PERSISTED value is written
SET DATEFIRST 7
GO
CREATE TABLE pcc_datetrunc_week (
    id INT,
    d DATE,
    week_start AS DATETRUNC(week, d) PERSISTED
)
GO
INSERT INTO pcc_datetrunc_week VALUES (1, '2024-01-03')
GO
SET DATEFIRST 1
GO
INSERT INTO pcc_datetrunc_week VALUES (2, '2024-01-03')
GO
SELECT id, CONVERT(VARCHAR(10), week_start, 23) AS week_start
FROM pcc_datetrunc_week ORDER BY id
GO
DROP TABLE pcc_datetrunc_week
GO
SET DATEFIRST 7
GO

-- UNION / GROUP BY / HAVING / ORDER BY

SET CONCAT_NULL_YIELDS_NULL OFF
GO

-- UNION
SELECT c FROM pcc_concat WHERE a = 'X'
UNION
SELECT c FROM pcc_concat WHERE a = 'Hello'
GO

-- GROUP BY computed column
SELECT c, COUNT(*) AS cnt FROM pcc_concat GROUP BY c ORDER BY c
GO

-- HAVING on computed column
SELECT c, COUNT(*) AS cnt FROM pcc_concat GROUP BY c HAVING c IS NOT NULL ORDER BY c
GO

-- ORDER BY computed column
SELECT id, a, b, c FROM pcc_concat ORDER BY c
GO

SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Foreign key interactions

-- FK violation (value doesn't exist)
INSERT INTO pcc_fk_child VALUES (2, 99)
GO

-- SELECT from FK child with wrong GUC (should PASS — child has no computed cols)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT * FROM pcc_fk_child
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

--INSERT with GUC ON 
SET CONCAT_NULL_YIELDS_NULL ON
GO
SELECT a, b, c INTO pcc_ctas_dest_on FROM pcc_ctas_source
GO
--SELECT from destination table
SELECT a, b, c FROM pcc_ctas_dest_on ORDER BY a
GO

-- Test 2: CTAS with GUC=OFF (re-evaluates)
SET CONCAT_NULL_YIELDS_NULL OFF
GO

SELECT a, b, c INTO pcc_ctas_dest_off FROM pcc_ctas_source
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO
--SELECT from destination table
SELECT a, b, c FROM pcc_ctas_dest_off ORDER BY a
GO

--Checking the destination table with opposite GUC from the time of Insertion
SET CONCAT_NULL_YIELDS_NULL ON
GO

SELECT a, b, c FROM pcc_ctas_dest_off ORDER BY a
GO

SET CONCAT_NULL_YIELDS_NULL OFF
GO

SELECT a, b, c FROM pcc_ctas_dest_on ORDER BY a
GO

SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Bulk load re-evaluation

-- COUNT with GUC=ON 
SELECT COUNT(*) AS cnt FROM pcc_bulk WHERE c IS NOT NULL
GO

-- COUNT with GUC=OFF 
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT COUNT(*) AS cnt FROM pcc_bulk WHERE c IS NOT NULL
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- Partition tables
CREATE PARTITION FUNCTION pcc_part_func (INT)
AS RANGE RIGHT FOR VALUES (10, 20, 30, 40)
GO

CREATE PARTITION SCHEME pcc_part_scheme
AS PARTITION pcc_part_func ALL TO ([PRIMARY])
GO

-- Partitioned table with PERSISTED computed col (not partition key)
CREATE TABLE pcc_part_persisted (
    id INT,
    a INT,
    b INT,
    c AS (a + b) PERSISTED
) ON pcc_part_scheme(id)
GO

INSERT INTO pcc_part_persisted (id, a, b) VALUES (5, 1, 2), (15, 3, 4), (25, 5, 6), (35, 7, 8), (45, 9, 10)
GO

SELECT * FROM pcc_part_persisted ORDER BY id
GO

-- Partitioned table with CONCAT for re-evaluation
CREATE TABLE pcc_part_concat (
    id INT,
    first_name VARCHAR(20),
    last_name VARCHAR(20),
    full_name AS (first_name + ' ' + last_name) PERSISTED
) ON pcc_part_scheme(id)
GO

INSERT INTO pcc_part_concat (id, first_name, last_name) VALUES
    (5, 'Alice', 'Adams'), (15, 'Bob', NULL), (25, 'Charlie', 'Clark'),
    (35, 'David', 'Davis'), (45, 'Eve', 'Evans')
GO

-- Routed partition inserts are validated after the target partition is opened
SET CONCAT_NULL_YIELDS_NULL OFF
GO
INSERT INTO pcc_part_concat (id, first_name, last_name) VALUES (55, 'Wrong', NULL)
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- SELECT with correct GUCs on partitioned table
SELECT * FROM pcc_part_concat ORDER BY id
GO

-- SELECT with wrong GUC on partitioned table (re-evaluates)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT * FROM pcc_part_concat ORDER BY id
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- COUNT re-evaluation on partitioned table
SET CONCAT_NULL_YIELDS_NULL OFF
GO
SELECT COUNT(*) AS non_null_cnt FROM pcc_part_concat WHERE full_name IS NOT NULL
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO
SELECT COUNT(*) AS non_null_cnt FROM pcc_part_concat WHERE full_name IS NOT NULL
GO

-- Partitioned table with CONVERT
CREATE TABLE pcc_part_convert (
    id INT,
    d DATE,
    formatted AS CONVERT(VARCHAR(10), d, 101) PERSISTED
) ON pcc_part_scheme(id)
GO

INSERT INTO pcc_part_convert (id, d) VALUES (5, '2024-01-15'), (15, '2024-06-20'), (25, '2024-12-25')
GO

SELECT * FROM pcc_part_convert ORDER BY id
GO

-- ALTER TABLE ADD PERSISTED computed col to partitioned table
CREATE TABLE pcc_part_base (
    id INT,
    x INT,
    y INT
) ON pcc_part_scheme(id)
GO

INSERT INTO pcc_part_base VALUES (5, 10, 20), (15, 30, 40)
GO

ALTER TABLE pcc_part_base ADD z AS (x + y) PERSISTED
GO

SELECT * FROM pcc_part_base ORDER BY id
GO

-- Drop partition tables, scheme and function
DROP TABLE pcc_part_base
GO
DROP TABLE pcc_part_convert
GO
DROP TABLE pcc_part_concat
GO
DROP TABLE pcc_part_persisted
GO
DROP PARTITION SCHEME pcc_part_scheme
GO
DROP PARTITION FUNCTION pcc_part_func
GO

-- ALTER TABLE ADD computed column
ALTER TABLE pcc_concat ADD d AS (b + a) PERSISTED
GO
SELECT id, a, b, c, d FROM pcc_concat ORDER BY id
GO

-- ALTER TABLE ADD computed col with wrong GUC (should FAIL)
SET CONCAT_NULL_YIELDS_NULL OFF
GO
ALTER TABLE pcc_concat ADD e AS (a + 'suffix') PERSISTED
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO

-- DROP computed column
ALTER TABLE pcc_concat DROP COLUMN d
GO

-- Verify data after ALTER TABLE operations
SELECT id, a, b, c FROM pcc_concat ORDER BY id
GO

-- Cached procedure SELECT follows SET option changes (transient custom plan)
CREATE TABLE pcc_cached (id INT PRIMARY KEY, a VARCHAR(20), b VARCHAR(20), c AS (a + b) PERSISTED)
GO
INSERT INTO pcc_cached (id, a, b) VALUES (1, 'X', NULL)
GO
CREATE PROCEDURE pcc_cached_proc AS SELECT c FROM pcc_cached WHERE id = 1
GO
-- warm the cached plan under the default settings: NULL
EXEC pcc_cached_proc
GO
EXEC pcc_cached_proc
GO
EXEC pcc_cached_proc
GO
EXEC pcc_cached_proc
GO
EXEC pcc_cached_proc
GO
EXEC pcc_cached_proc
GO
-- cached plan re-evaluates under OFF: X
SET CONCAT_NULL_YIELDS_NULL OFF
GO
EXEC pcc_cached_proc
GO
-- cached DML is also validated at execution time
CREATE PROCEDURE pcc_cached_ins_proc AS INSERT INTO pcc_cached (id, a, b) VALUES (2, 'Y', NULL)
GO
EXEC pcc_cached_ins_proc
GO
-- back to defaults: stored value, NULL
SET CONCAT_NULL_YIELDS_NULL ON
GO
EXEC pcc_cached_proc
GO

-- The STABLE-function GUC gates DDL and DML validation. Existing STABLE
-- columns retain SELECT re-evaluation and custom-plan selection when it is off.
SELECT set_config('babelfishpg_tsql.enable_stable_functions_in_computed_columns', 'off', false)
GO
SET CONCAT_NULL_YIELDS_NULL OFF
GO
-- cached SELECT still re-evaluates: X
EXEC pcc_cached_proc
GO
-- DML validation is disabled together with the feature
EXEC pcc_cached_ins_proc
GO
SELECT id, a, b, c FROM pcc_cached ORDER BY id
GO
-- STABLE function in a PERSISTED computed column is rejected (should FAIL)
CREATE TABLE pcc_feature_off (id INT, a VARCHAR(20), b VARCHAR(20), c AS (a + b) PERSISTED)
GO
-- IMMUTABLE expression is still allowed while STABLE-function DDL is disabled
CREATE TABLE pcc_feature_off_imm (id INT, x INT, y AS (x * 2) PERSISTED)
GO
INSERT INTO pcc_feature_off_imm (id, x) VALUES (1, 21)
GO
SELECT id, x, y FROM pcc_feature_off_imm
GO

-- Re-enable whitelisted STABLE-function DDL support
SELECT set_config('babelfishpg_tsql.enable_stable_functions_in_computed_columns', 'on', false)
GO
EXEC pcc_cached_proc
GO
SET CONCAT_NULL_YIELDS_NULL ON
GO
EXEC pcc_cached_proc
GO

DROP PROCEDURE pcc_cached_proc
GO
DROP PROCEDURE pcc_cached_ins_proc
GO
DROP TABLE pcc_cached
GO
DROP TABLE IF EXISTS pcc_feature_off
GO
DROP TABLE pcc_feature_off_imm
GO

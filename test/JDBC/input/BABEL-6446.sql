-- UNION/INTERSECT/EXCEPT branch with GROUP BY, DISTINCT or ORDER BY whose
-- column type differs from the set operation result type
CREATE TABLE #babel_6446_s (vc varchar(100), nvc nvarchar(100), c char(10), nc nchar(10))
GO
INSERT INTO #babel_6446_s VALUES ('30','30','30','30'), ('030','030','030','030'), ('7','7','7','7'),
  ('10','10','10','10'), ('30','30','30','30'), (NULL,NULL,NULL,NULL)
GO
CREATE TABLE #babel_6446_n (i int, n numeric(10,2), f float, r real)
GO
INSERT INTO #babel_6446_n VALUES (30,30.00,30.5,30.5), (30,30.00,30.5,30.5), (7,7.25,1.1,1.1),
  (10,10.10,1.1000001,1.1000001), (NULL,NULL,NULL,NULL)
GO
CREATE TABLE #babel_6446_c (c5 char(5), c10 char(10), nc5 nchar(5), nc10 nchar(10), vc3 varchar(3))
GO
INSERT INTO #babel_6446_c VALUES ('ab','abcdefgh','ab','abcdefgh','x'), ('a','a','a','a','y')
GO

-- string branch grouped before the cast: '30' and '030' stay two rows
SELECT vc AS TypeFlag FROM #babel_6446_s GROUP BY vc UNION ALL SELECT 40 AS TypeFlag ORDER BY 1
GO
SELECT VC AS TypeFlag FROM #babel_6446_s GROUP BY vc UNION ALL SELECT 40 AS TypeFlag ORDER BY 1
GO
SELECT DISTINCT nvc FROM #babel_6446_s UNION ALL SELECT 40 ORDER BY 1
GO
SELECT c, COUNT(*) AS n FROM #babel_6446_s GROUP BY c UNION ALL SELECT 40, 0 ORDER BY 1, 2
GO
SELECT nc FROM #babel_6446_s GROUP BY nc HAVING COUNT(*) >= 1 UNION SELECT 40 ORDER BY 1
GO
SELECT vc, ROW_NUMBER() OVER (PARTITION BY vc ORDER BY vc) AS rn FROM #babel_6446_s UNION ALL SELECT 40, 0 ORDER BY 1, 2
GO
SELECT k FROM (SELECT TOP 3 vc AS k FROM #babel_6446_s ORDER BY vc) a UNION ALL SELECT 40 ORDER BY 1
GO
SELECT vc FROM #babel_6446_s GROUP BY vc INTERSECT SELECT 30 ORDER BY 1
GO
SELECT vc FROM #babel_6446_s GROUP BY vc EXCEPT SELECT 30 ORDER BY 1
GO
SELECT 40 AS k UNION ALL SELECT vc FROM #babel_6446_s GROUP BY vc ORDER BY 1
GO
SELECT vc FROM #babel_6446_s GROUP BY vc UNION ALL SELECT CAST(40.5 AS numeric(10,2)) ORDER BY 1
GO
SELECT vc FROM #babel_6446_s GROUP BY vc UNION ALL SELECT CAST(40.5 AS float) ORDER BY 1
GO
SELECT c FROM #babel_6446_s GROUP BY c UNION ALL SELECT NULL ORDER BY 1
GO
SELECT nc FROM #babel_6446_s GROUP BY nc UNION SELECT '40' ORDER BY 1
GO
SELECT k, COUNT(*) AS n FROM (SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION ALL SELECT 40) u GROUP BY k ORDER BY 1
GO
SELECT DISTINCT CAST(SQL_VARIANT_PROPERTY(CAST(k AS sql_variant), 'BaseType') AS varchar(20)) AS t
FROM (SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION ALL SELECT 40) u WHERE k IS NOT NULL
GO

-- numeric branches grouped before the cast
SELECT r, COUNT(*) AS n FROM #babel_6446_n GROUP BY r UNION SELECT CAST(3.0 AS float), 1 ORDER BY 1, 2
GO
SELECT COUNT(*) AS n FROM (SELECT DISTINCT r FROM #babel_6446_n UNION ALL SELECT CAST(3.0 AS float)) u
GO
SELECT i, COUNT(*) AS n FROM #babel_6446_n GROUP BY i UNION SELECT CAST(3.5 AS numeric(4,1)), 1 ORDER BY 1, 2
GO
SELECT n, SUM(n) AS s FROM #babel_6446_n GROUP BY n UNION ALL SELECT CAST(3.5 AS float), 0 ORDER BY 1, 2
GO

-- result length applies to every branch
SELECT '[' + k + ']' AS cat, DATALENGTH(k) AS dl, LEN(k) AS l
FROM (SELECT c5 AS k FROM #babel_6446_c UNION ALL SELECT c10 FROM #babel_6446_c) u ORDER BY 1
GO
SELECT '[' + k + ']' AS cat, DATALENGTH(k) AS dl, LEN(k) AS l
FROM (SELECT nc5 AS k FROM #babel_6446_c GROUP BY nc5 UNION ALL SELECT nc10 FROM #babel_6446_c) u ORDER BY 1
GO
SELECT '[' + k + ']' AS cat, DATALENGTH(k) AS dl, LEN(k) AS l
FROM (SELECT vc3 AS k FROM #babel_6446_c GROUP BY vc3 UNION ALL SELECT c10 FROM #babel_6446_c) u ORDER BY 1
GO
SELECT c5 AS k FROM #babel_6446_c GROUP BY c5 UNION ALL SELECT nc10 FROM #babel_6446_c ORDER BY 1
GO
SELECT k INTO #babel_6446_t FROM (SELECT c5 AS k FROM #babel_6446_c GROUP BY c5 UNION ALL SELECT nc10 FROM #babel_6446_c) u
GO
SELECT DATALENGTH(k) AS dl, '[' + k + ']' AS cat FROM #babel_6446_t ORDER BY 2
GO
CREATE TABLE #babel_6446_ins (k int)
GO
INSERT INTO #babel_6446_ins SELECT vc FROM #babel_6446_s GROUP BY vc UNION ALL SELECT 40
GO
SELECT k FROM #babel_6446_ins ORDER BY 1
GO

CREATE TABLE #babel_6446_o (id int)
GO
INSERT INTO #babel_6446_o VALUES (1), (2)
GO
-- nested set operations: each inner node removes duplicates in its own type
SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION SELECT nvc FROM #babel_6446_s GROUP BY nvc UNION ALL SELECT 40 ORDER BY 1
GO
SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION SELECT c FROM #babel_6446_s GROUP BY c EXCEPT SELECT 7 ORDER BY 1
GO
SELECT CAST(40.5 AS float) AS k UNION ALL (SELECT vc FROM #babel_6446_s GROUP BY vc UNION SELECT nvc FROM #babel_6446_s GROUP BY nvc) ORDER BY 1
GO
-- a UNION chain is one node
SELECT col FROM (SELECT CAST(0 AS bit) AS col UNION SELECT CAST(100 AS int) UNION SELECT CAST(1 AS sql_variant)) t ORDER BY col
GO
-- branch that references an outer column
SELECT o.id, (SELECT COUNT(*) FROM (SELECT vc AS k FROM #babel_6446_s s WHERE o.id = 1 GROUP BY vc UNION ALL SELECT 40) u) AS n
FROM #babel_6446_o o ORDER BY 1
GO
SELECT o.id, a.k FROM #babel_6446_o o CROSS APPLY
  (SELECT vc AS k FROM #babel_6446_s WHERE vc IS NOT NULL AND o.id = 2 GROUP BY vc UNION ALL SELECT 40) a ORDER BY 1, 2
GO
-- CTE, derived table, table alias, sp_executesql
WITH cte AS (SELECT a.vc AS k FROM #babel_6446_s AS a GROUP BY a.vc UNION ALL SELECT 40)
SELECT k FROM cte ORDER BY 1
GO
SELECT d.k FROM (SELECT DISTINCT a.nvc AS k FROM #babel_6446_s a UNION SELECT 40) d ORDER BY 1
GO
EXEC sp_executesql N'SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION ALL SELECT @p ORDER BY 1', N'@p int', @p = 40
GO
-- type change in one branch and a length change in another
SELECT '[' + CAST(k AS varchar(20)) + ']' AS cat FROM
  (SELECT c5 AS k FROM #babel_6446_c GROUP BY c5 UNION ALL SELECT c10 FROM #babel_6446_c UNION ALL SELECT vc3 FROM #babel_6446_c GROUP BY vc3) u ORDER BY 1
GO

CREATE TABLE #babel_6446_ci (v varchar(10))
GO
INSERT INTO #babel_6446_ci VALUES ('a'), ('A'), ('b')
GO
-- inner UNION ALL under a UNION, nested INTERSECT and EXCEPT
SELECT k FROM (SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION ALL SELECT nvc FROM #babel_6446_s GROUP BY nvc) u UNION SELECT 40 ORDER BY 1
GO
SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION ALL SELECT nvc FROM #babel_6446_s GROUP BY nvc UNION SELECT 40 ORDER BY 1
GO
SELECT vc AS k FROM #babel_6446_s GROUP BY vc INTERSECT SELECT nvc FROM #babel_6446_s GROUP BY nvc UNION ALL SELECT 40 ORDER BY 1
GO
SELECT vc AS k FROM #babel_6446_s GROUP BY vc EXCEPT SELECT '7' UNION ALL SELECT 40 ORDER BY 1
GO
SELECT 40 AS k UNION ALL (SELECT DISTINCT vc FROM #babel_6446_s INTERSECT SELECT DISTINCT c FROM #babel_6446_s) ORDER BY 1
GO
-- @variable branch
DECLARE @v int = 40
SELECT vc AS k FROM #babel_6446_s GROUP BY vc UNION ALL SELECT @v ORDER BY 1
GO
-- recursive CTE whose anchor groups on its column
WITH r (k, n) AS (SELECT vc, 1 FROM #babel_6446_s WHERE vc IS NOT NULL GROUP BY vc
                  UNION ALL SELECT k, n + 1 FROM r WHERE n < 2)
SELECT k, n FROM r ORDER BY 1, 2
GO
-- grouped column with a non-default collation
SELECT v COLLATE Latin1_General_CS_AS AS k FROM #babel_6446_ci GROUP BY v COLLATE Latin1_General_CS_AS UNION ALL SELECT N'z' ORDER BY 1
GO
SELECT k, COUNT(*) AS n FROM (SELECT v AS k FROM #babel_6446_ci GROUP BY v UNION ALL SELECT N'z') u GROUP BY k ORDER BY 1
GO

-- prepared statements over a grouped branch whose type changes
CREATE TABLE #babel_6446_p (vc varchar(100))
GO
INSERT INTO #babel_6446_p VALUES ('30'), ('030'), ('7'), ('30'), (NULL)
GO
DECLARE @h int
EXEC sp_prepare @h OUTPUT, N'@p int', N'SELECT vc AS k FROM #babel_6446_p GROUP BY vc UNION ALL SELECT @p ORDER BY 1'
EXEC sp_execute @h, 40
EXEC sp_unprepare @h
GO
DECLARE @h int
EXEC sp_prepexec @h OUTPUT, N'@p int', N'SELECT DISTINCT vc AS k FROM #babel_6446_p UNION SELECT @p ORDER BY 1', 40
EXEC sp_unprepare @h
GO

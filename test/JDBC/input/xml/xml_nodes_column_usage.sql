-- The column returned by nodes() can only be used with exist(), nodes(),
-- query(), value(), or in IS NULL / IS NOT NULL checks (error 493 otherwise,
-- 525 for an explicit conversion)
set quoted_identifier on
go

CREATE TABLE xml_nodes_col_t (id INT, x XML)
go

INSERT INTO xml_nodes_col_t VALUES (1, '<Root><row id="1"><name>James</name></row><row id="2"><name>Ann</name></row></Root>')
go

-- direct use in INSERT ... SELECT must fail and store nothing
DECLARE @m XML = '<Root><row id="1"><name>James</name></row></Root>'
INSERT INTO xml_nodes_col_t (id, x) SELECT 2, T.C FROM @m.nodes('/Root/row') AS T(C)
go

SELECT COUNT(*) AS cnt FROM xml_nodes_col_t
go

-- direct use in the select list
DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT T.C FROM @m.nodes('/Root/row') AS T(C)
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT C FROM @m.nodes('/Root/row') AS T(C)
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT * FROM @m.nodes('/Root/row') AS T(C)
go

SELECT s.id, T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- conversions
DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT CAST(T.C AS NVARCHAR(MAX)) FROM @m.nodes('/Root/row') AS T(C)
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT CONVERT(VARCHAR(100), T.C) FROM @m.nodes('/Root/row') AS T(C)
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT TRY_CAST(T.C AS NVARCHAR(10)) FROM @m.nodes('/Root/row') AS T(C)
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT TRY_CONVERT(NVARCHAR(10), T.C) FROM @m.nodes('/Root/row') AS T(C)
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
SELECT CAST(T.C AS NVARCHAR) FROM @m.nodes('/Root/row') AS T(C)
go

-- implicit conversion on assignment to a string column
CREATE TABLE xml_nodes_col_s (s NVARCHAR(100))
go

DECLARE @m XML = '<Root><row id="1"/></Root>'
INSERT INTO xml_nodes_col_s SELECT T.C FROM @m.nodes('/Root/row') AS T(C)
go

DROP TABLE xml_nodes_col_s
go

-- assignment to a variable
DECLARE @m XML = '<Root><row id="1"/></Root>', @v XML
SELECT @v = T.C FROM @m.nodes('/Root/row') AS T(C)
go

-- UPDATE ... FROM
UPDATE xml_nodes_col_t SET x = T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- derived table, CTE and subquery
SELECT d.C.value('@id', 'int') FROM (SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)) d
go

WITH cte AS (SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)) SELECT COUNT(*) FROM cte
go

SELECT 1 WHERE EXISTS (SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C))
go

-- view, inline function, dynamic SQL
CREATE VIEW xml_nodes_col_v1 AS SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

CREATE FUNCTION xml_nodes_col_f1() RETURNS TABLE AS RETURN (SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C))
go

DECLARE @m XML = '<r><i>1</i></r>'
EXEC sp_executesql N'SELECT T.C FROM @p.nodes(''/r/i'') AS T(C)', N'@p XML', @m
go

-- GROUP BY, HAVING, ORDER BY, aggregates and expressions
SELECT CAST(T.C AS NVARCHAR(4000)) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) GROUP BY CAST(T.C AS NVARCHAR(4000))
go

SELECT CONCAT(T.C, '') FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) GROUP BY CONCAT(T.C, '')
go

SELECT COUNT(*) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) GROUP BY CONVERT(NVARCHAR(100), T.C)
go

SELECT COUNT(*) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) GROUP BY s.id HAVING MAX(CAST(T.C AS NVARCHAR(10))) = 'x'
go

SELECT s.id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY CAST(T.C AS NVARCHAR(100))
go

SELECT COUNT(T.C) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT COALESCE(T.C, NULL) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- nested conversions report the conversion applied to the column
SELECT CAST(CAST(T.C AS NVARCHAR(10)) AS INT) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- SELECT INTO
SELECT T.C AS c INTO #xml_nodes_col_tmp FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- other target types, implicit conversions and expressions
CREATE TABLE xml_nodes_col_w (vc VARCHAR(400), nvc NVARCHAR(400), vb VARBINARY(MAX), sv SQL_VARIANT)
go

CREATE FUNCTION xml_nodes_col_f2 (@x XML) RETURNS NVARCHAR(400) AS BEGIN RETURN CAST(@x AS NVARCHAR(400)) END
go

DECLARE @m XML = '<r>1</r>'
SELECT CAST(T.C AS XML) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CONVERT(VARBINARY(MAX), T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CONVERT(NVARCHAR(MAX), T.C, 1) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CAST(T.C AS INT) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CONVERT(DATETIME, T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CAST(T.C AS INT) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CAST(T.C AS UNIQUEIDENTIFIER) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CAST(T.C AS SQL_VARIANT) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
DECLARE @v NVARCHAR(400)
SELECT @v = T.C FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CONCAT(T.C, 'a') FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT T.C + 'a' FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT DATALENGTH(T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT ISNULL(T.C, '<x/>') FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CASE WHEN 1 = 1 THEN T.C END FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT 1 FROM @m.nodes('/r') AS T(C) WHERE T.C LIKE '%r%'
go

DECLARE @m XML = '<r>1</r>'
SELECT xml_nodes_col_f2(T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
INSERT INTO xml_nodes_col_w (vc) SELECT T.C FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
INSERT INTO xml_nodes_col_w (vb) SELECT T.C FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
INSERT INTO xml_nodes_col_w (sv) SELECT T.C FROM @m.nodes('/r') AS T(C)
go

INSERT INTO xml_nodes_col_w (vc) VALUES ('x')
go

DECLARE @m XML = '<r>1</r>'
UPDATE xml_nodes_col_w SET nvc = T.C FROM xml_nodes_col_w CROSS APPLY @m.nodes('/r') AS T(C)
go

SELECT CAST(T.C.value('.', 'int') AS DATETIME) AS d, CAST(T.C.query('.') AS VARCHAR(20)) AS q, DATALENGTH(T.C.value('.', 'varchar(10)')) AS len
FROM (SELECT CAST('<r>1</r>' AS XML) AS x) s CROSS APPLY s.x.nodes('/r') AS T(C)
go

DROP FUNCTION xml_nodes_col_f2
go

DROP TABLE xml_nodes_col_w
go

-- other paths the column could take out of the query
UPDATE k SET k.id = k.id OUTPUT T.C FROM xml_nodes_col_t k CROSS APPLY (SELECT x FROM xml_nodes_col_t WHERE id = 1) s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) UNION ALL SELECT CAST('<z/>' AS XML)
go

SELECT CAST(T.C AS NVARCHAR(300)) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) UNION SELECT N'z'
go

SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) FOR XML PATH('r')
go

SELECT T.C AS c FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) FOR JSON PATH
go

EXEC('SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes(''/Root/row'') AS T(C)')
go

EXEC sp_describe_first_result_set N'SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes(''/Root/row'') AS T(C)'
go

DECLARE @tv TABLE (c XML)
INSERT INTO @tv SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

CREATE TABLE #xml_nodes_col_tmp2 (c XML)
INSERT INTO #xml_nodes_col_tmp2 SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

DECLARE @v XML
DECLARE xml_nodes_col_cur CURSOR FOR SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
OPEN xml_nodes_col_cur
FETCH NEXT FROM xml_nodes_col_cur INTO @v
CLOSE xml_nodes_col_cur
DEALLOCATE xml_nodes_col_cur
go

CREATE FUNCTION xml_nodes_col_f3() RETURNS @t TABLE (c XML) AS BEGIN INSERT INTO @t SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C); RETURN; END
go

SELECT * FROM xml_nodes_col_f3()
go

DROP FUNCTION xml_nodes_col_f3
go

CREATE TABLE xml_nodes_col_trg (x XML)
go

CREATE TRIGGER xml_nodes_col_tr ON xml_nodes_col_trg AFTER INSERT AS BEGIN SELECT T.C FROM inserted i CROSS APPLY i.x.nodes('/a') AS T(C); END
go

INSERT INTO xml_nodes_col_trg VALUES ('<a/>')
go

SELECT COUNT(*) FROM xml_nodes_col_trg
go

DROP TABLE xml_nodes_col_trg
go

-- allowed forms of the same paths
SELECT T.C.query('.') FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY T.C.value('@id', 'int') FOR XML PATH('r')
go

SELECT T.C.value('@id', 'int') AS id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY 1 FOR JSON PATH
go

DECLARE @i INT
DECLARE xml_nodes_col_cur2 CURSOR FOR SELECT T.C.value('@id', 'int') FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY 1
OPEN xml_nodes_col_cur2
FETCH NEXT FROM xml_nodes_col_cur2 INTO @i
CLOSE xml_nodes_col_cur2
DEALLOCATE xml_nodes_col_cur2
SELECT @i AS i
go

-- the error does not roll back an open transaction
BEGIN TRAN
go
DECLARE @m XML = '<r><i>1</i></r>'
SELECT T.C FROM @m.nodes('/r/i') AS T(C)
go
SELECT @@TRANCOUNT
go
ROLLBACK
go

-- allowed uses
SELECT s.id, T.C.value('(name)[1]', 'varchar(20)') AS name, T.C.query('.') AS q, T.C.exist('name') AS e
FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
ORDER BY 1, 2
go

SELECT U.D.value('.', 'varchar(20)') AS name
FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY T.C.nodes('name') AS U(D)
ORDER BY 1
go

SELECT COUNT(*) AS not_null_cnt FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) WHERE T.C IS NOT NULL
go

SELECT COUNT(*) AS null_cnt FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) WHERE T.C IS NULL
go

SELECT T.C.value('@id', 'int') AS id
FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
WHERE T.C.exist('name[. = "Ann"]') = 1
go

-- conversions of method results are allowed
SELECT CAST(T.C.value('@id', 'int') AS VARCHAR(10)) AS id_str, CAST(T.C.query('name') AS NVARCHAR(100)) AS q
FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
ORDER BY 1
go

-- allowed uses with WITH XMLNAMESPACES
DECLARE @n XML = '<a:Root xmlns:a="urn:a"><a:row id="7"><a:name>Zed</a:name></a:row></a:Root>'
;WITH XMLNAMESPACES ('urn:a' AS a)
SELECT T.C.value('@id', 'int') AS id, T.C.exist('@id') AS e
FROM @n.nodes('/a:Root/a:row') AS T(C)
WHERE T.C IS NOT NULL
go

DECLARE @n XML = '<a:Root xmlns:a="urn:a"><a:row id="7"><a:name>Zed</a:name></a:row></a:Root>'
;WITH XMLNAMESPACES ('urn:a' AS a)
SELECT T.C FROM @n.nodes('/a:Root/a:row') AS T(C)
go

-- a correlated subquery may use the outer column through a method
SELECT s.id, (SELECT COUNT(*) FROM T.C.nodes('name') AS U(D) WHERE U.D IS NOT NULL) AS names
FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
ORDER BY 1, 2
go

-- method-only counterparts of the rejected forms keep working
DECLARE @m XML = '<Root><row id="1"><name>James</name></row></Root>', @v VARCHAR(20), @q XML
SELECT @v = T.C.value('(name)[1]', 'varchar(20)'), @q = T.C.query('.') FROM @m.nodes('/Root/row') AS T(C)
SELECT @v AS v, @q AS q
go

SELECT C.value('@id', 'int') AS id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY 1
go

SELECT d.id FROM (SELECT T.C.value('@id', 'int') AS id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)) d ORDER BY d.id
go

WITH cte AS (SELECT T.C.query('.') AS q FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C))
SELECT CAST(q AS NVARCHAR(200)) AS q FROM cte ORDER BY 1
go

SELECT 1 AS one WHERE EXISTS (SELECT 1 FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) WHERE T.C.exist('@id') = 1)
go

SELECT d.name, COUNT(*) AS cnt
FROM (SELECT T.C.value('(name)[1]', 'varchar(20)') AS name FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) WHERE T.C.value('@id', 'int') > 0) d
GROUP BY d.name ORDER BY d.name
go

CREATE TABLE xml_nodes_col_u (id INT, s VARCHAR(20))
go

INSERT INTO xml_nodes_col_u VALUES (1, NULL)
go

UPDATE u SET u.s = T.C.value('(name)[1]', 'varchar(20)')
FROM xml_nodes_col_u u JOIN xml_nodes_col_t s ON s.id = u.id CROSS APPLY s.x.nodes('/Root/row[2]') AS T(C)
go

SELECT * FROM xml_nodes_col_u
go

DROP TABLE xml_nodes_col_u
go

CREATE PROCEDURE xml_nodes_col_p1 AS
BEGIN
	DECLARE @m XML = '<r><i>2</i><i>1</i></r>'
	SELECT T.C.value('.', 'int') AS v FROM @m.nodes('/r/i') AS T(C) ORDER BY 1
END
go

EXEC xml_nodes_col_p1
go

DROP PROCEDURE xml_nodes_col_p1
go

CREATE PROCEDURE xml_nodes_col_p2 AS
BEGIN
	DECLARE @m XML = '<r><i>1</i></r>'
	SELECT T.C FROM @m.nodes('/r/i') AS T(C)
END
go

-- the procedure body is analyzed when it runs
EXEC xml_nodes_col_p2
go

-- and again on every run
EXEC xml_nodes_col_p2
go

DROP PROCEDURE xml_nodes_col_p2
go

-- query() output is a normal XML value and can be stored and read back
INSERT INTO xml_nodes_col_t (id, x)
SELECT 3, T.C.query('.') FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row[1]') AS T(C) WHERE s.id = 1
go

SELECT id, x FROM xml_nodes_col_t WHERE id = 3
go

SELECT n.c.value('.', 'varchar(20)') AS name FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/row/name') AS n(c) WHERE s.id = 3
go

CREATE VIEW xml_nodes_col_v2 AS
SELECT s.id, T.C.value('@id', 'int') AS row_id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT * FROM xml_nodes_col_v2 ORDER BY 1, 2
go

DROP VIEW xml_nodes_col_v2
go

-- bare column in grouping, sorting, windows, joins and comparisons: xml has
-- no equality or ordering operator, so parse analysis rejects these first
SELECT COUNT(*) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) GROUP BY T.C
go

SELECT DISTINCT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT s.id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY T.C
go

SELECT ROW_NUMBER() OVER (PARTITION BY T.C ORDER BY s.id) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT ROW_NUMBER() OVER (ORDER BY T.C) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT 1 FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS a(C) CROSS APPLY s.x.nodes('/Root/row') AS b(C) WHERE a.C = b.C
go

SELECT 1 FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS a(C) JOIN xml_nodes_col_t s2 ON a.C = s2.x
go

SELECT 1 FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) WHERE T.C = '<row/>'
go

-- a conversion in the same clauses reaches the check
SELECT DISTINCT CAST(T.C AS NVARCHAR(100)) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT ROW_NUMBER() OVER (PARTITION BY CAST(T.C AS NVARCHAR(100)) ORDER BY s.id) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT 1 FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS a(C) JOIN xml_nodes_col_t s2 ON CONVERT(NVARCHAR(100), a.C) = N'x'
go

-- FULL JOIN of two nodes() sources
SELECT T.C FROM (xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)) FULL JOIN (xml_nodes_col_t s2 CROSS APPLY s2.x.nodes('/Root/row') AS U(D)) ON s.id = s2.id
go

SELECT COUNT(*) FROM (xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)) FULL JOIN (xml_nodes_col_t s2 CROSS APPLY s2.x.nodes('/Root/row') AS U(D)) ON 1 = 1 GROUP BY CAST(U.D AS NVARCHAR(100))
go

SELECT T.C.value('@id', 'int') AS a, U.D.value('@id', 'int') AS b
FROM (xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)) FULL JOIN (xml_nodes_col_t s2 CROSS APPLY s2.x.nodes('/Root/row') AS U(D))
ON T.C.value('@id', 'int') = U.D.value('@id', 'int')
ORDER BY 1, 2
go

-- two nodes() sources with only the second one misused: the message names it
SELECT T.C.value('@id', 'int'), U.D FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY s.x.nodes('/Root/row') AS U(D)
go

-- the column of a nodes() call on a nodes() column
SELECT U.D FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY T.C.nodes('name') AS U(D)
go

SELECT CAST(U.D AS NVARCHAR(100)) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY T.C.nodes('name') AS U(D)
go

-- NULL input
DECLARE @x XML = NULL
SELECT T.C FROM @x.nodes('/a') AS T(C)
go

DECLARE @x XML = NULL
SELECT COUNT(*) AS cnt FROM @x.nodes('/a') AS T(C)
go

-- whole-row reference to the nodes() alias, FOR XML / FOR JSON AUTO and RAW
SELECT T FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) FOR XML AUTO
go

SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) FOR JSON AUTO
go

SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) FOR XML RAW
go

SELECT T.C.value('@id', 'int') AS id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY 1 FOR XML AUTO
go

SELECT T.C.value('@id', 'int') AS id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) ORDER BY 1 FOR JSON AUTO
go

-- assignment to a variable is not an explicit conversion
DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400) = N''
SELECT @v += T.C FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v VARCHAR(MAX)
SELECT @v = T.C FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400)
SELECT @v = CONCAT(T.C, N'') FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400)
SELECT @v = CAST(T.C AS NVARCHAR(10)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400)
UPDATE xml_nodes_col_t SET id = id, @v = T.C FROM xml_nodes_col_t CROSS APPLY @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400)
UPDATE xml_nodes_col_t SET id = id, @v = T.C.value('.', 'nvarchar(10)') FROM xml_nodes_col_t CROSS APPLY @m.nodes('/r') AS T(C) WHERE xml_nodes_col_t.id = 1
SELECT @v AS v
go

-- xml has no cast to int, so this fails before the check
DECLARE @m XML = '<r>1</r>', @i INT
SELECT @i = T.C FROM @m.nodes('/r') AS T(C)
go

-- the alias is reported in lower case
DECLARE @m XML = '<r>1</r>'
SELECT T.MyCol FROM @m.nodes('/r') AS T(MyCol)
go

-- each conversion family reports its target type, without length or precision
DECLARE @m XML = '<r>1</r>'
SELECT CONVERT(VARCHAR(20), T.C, 2) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CONVERT(VARCHAR(MAX), T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CONVERT(DATETIME, T.C, 121) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CAST(T.C AS CHAR(5)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CONVERT(DECIMAL(10,2), T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CONVERT(MONEY, T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CONVERT(DATE, T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CONVERT(TIME, T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CONVERT(VARBINARY(10), T.C) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CAST(T.C AS NUMERIC(5,1)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CAST(T.C AS DATETIME2(3)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT TRY_CAST(CAST(T.C AS NVARCHAR(10)) AS DECIMAL(5,1)) FROM @m.nodes('/r') AS T(C)
go

-- OUTPUT ... INTO
DECLARE @o TABLE (x XML)
INSERT INTO xml_nodes_col_t (id, x) OUTPUT inserted.x INTO @o SELECT 5, T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- OUTPUT ... INTO cannot name a nodes() alias yet, with or without a method
DECLARE @o TABLE (x XML)
UPDATE k SET k.id = k.id OUTPUT T.C INTO @o FROM xml_nodes_col_t k CROSS APPLY (SELECT x FROM xml_nodes_col_t WHERE id = 1) s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

DECLARE @o TABLE (x XML)
UPDATE k SET k.id = k.id OUTPUT T.C.query('.') INTO @o FROM xml_nodes_col_t k CROSS APPLY (SELECT x FROM xml_nodes_col_t WHERE id = 1) s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

-- ALTER VIEW to a direct use fails and keeps the previous definition
CREATE VIEW xml_nodes_col_v3 AS SELECT T.C.value('@id', 'int') AS id FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

ALTER VIEW xml_nodes_col_v3 AS SELECT T.C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT * FROM xml_nodes_col_v3 ORDER BY 1
go

ALTER VIEW xml_nodes_col_v3 AS SELECT T.C.query('.') AS q FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT COUNT(*) AS cnt FROM xml_nodes_col_v3
go

ALTER VIEW xml_nodes_col_v3 AS SELECT CAST(T.C AS NVARCHAR(100)) AS c FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT COUNT(*) AS cnt FROM xml_nodes_col_v3
go

DROP VIEW xml_nodes_col_v3
go

-- nodes() needs a subquery, which constraints and computed columns do not allow
CREATE TABLE xml_nodes_col_ck (x XML CHECK ((SELECT COUNT(*) FROM x.nodes('/a') AS T(C)) > 0))
go

CREATE TABLE xml_nodes_col_cc (x XML, c AS ((SELECT TOP 1 T.C.value('.', 'int') FROM x.nodes('/a') AS T(C))))
go

-- dynamic and prepared statements fail on every run
DECLARE @m XML = '<r><i>1</i></r>'
EXEC sp_executesql N'SELECT T.C FROM @p.nodes(''/r/i'') AS T(C)', N'@p XML', @m
EXEC sp_executesql N'SELECT T.C FROM @p.nodes(''/r/i'') AS T(C)', N'@p XML', @m
go

DECLARE @h INT, @m XML = '<r><i>1</i></r>'
EXEC sp_prepexec @h OUTPUT, N'@p XML', N'SELECT T.C FROM @p.nodes(''/r/i'') AS T(C)', @m
go

DECLARE @h INT, @m XML = '<r><i>1</i></r>'
EXEC sp_prepexec @h OUTPUT, N'@p XML', N'SELECT T.C.value(''.'', ''int'') AS v FROM @p.nodes(''/r/i'') AS T(C)', @m
EXEC sp_execute @h, @m
EXEC sp_unprepare @h
go

-- EXISTS does not use a bare * select list, but a named column or the
-- alias.* of the nodes() alias is a use, as in T-SQL
SELECT s.id FROM xml_nodes_col_t s WHERE EXISTS (SELECT * FROM s.x.nodes('/Root/row') AS U(D)) ORDER BY 1
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT * FROM @x.nodes('/a') AS T(c)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT T.* FROM @x.nodes('/a') AS T(c)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT [T].* FROM @x.nodes('/a') AS [T](c)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT T./*c*/* FROM @x.nodes('/a') AS T(c)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT *, T.c FROM @x.nodes('/a') AS T(c)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT * FROM @x.nodes('/a') AS T(c) UNION ALL SELECT * FROM @x.nodes('/a') AS U(d)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT s.* FROM xml_nodes_col_t s CROSS APPLY @x.nodes('/a') AS T(c)) SELECT 'yes' AS r
go

DECLARE @x XML = '<a/>'
IF EXISTS (SELECT TOP 1 * FROM @x.nodes('/a') AS T(c)) SELECT 'yes' AS r
go

-- SELECT INTO checks the EXISTS subquery after parse analysis too
DECLARE @x XML = '<a/>'
SELECT 1 AS a INTO #xml_nodes_col_into WHERE EXISTS (SELECT T.c FROM @x.nodes('/a') AS T(c))
go

DECLARE @x XML = '<a/>'
SELECT 1 AS a INTO #xml_nodes_col_into2 WHERE EXISTS (SELECT * FROM @x.nodes('/a') AS T(c))
SELECT a FROM #xml_nodes_col_into2
DROP TABLE #xml_nodes_col_into2
go

DECLARE @x XML = '<a/>'
IF NOT EXISTS (SELECT T.c FROM @x.nodes('/b') AS T(c)) SELECT 'none' AS r
go

SELECT s.id FROM xml_nodes_col_t s WHERE EXISTS (SELECT CAST(U.D AS NVARCHAR(10)) FROM s.x.nodes('/Root/row') AS U(D))
go

CREATE VIEW xml_nodes_col_v4 AS SELECT s.id FROM xml_nodes_col_t s WHERE EXISTS (SELECT * FROM s.x.nodes('/Root/row') AS U(D))
go

SELECT * FROM xml_nodes_col_v4 ORDER BY 1
go

DROP VIEW xml_nodes_col_v4
go

-- a conversion the user wrote in an assignment reports its own type
DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400)
SELECT @v = CAST(T.C AS NVARCHAR(400)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400) = N''
SELECT @v += CAST(T.C AS NVARCHAR(400)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(400)
SELECT @v = TRY_CAST(T.C AS INT) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @v NVARCHAR(MAX)
SELECT @v = N'a' + CAST(T.C AS NVARCHAR(MAX)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>', @d DATE
SELECT @d = CONVERT(DATE, T.C) FROM @m.nodes('/r') AS T(C)
go

-- a conversion helper under a CAST is the innermost conversion
DECLARE @m XML = '<r>1</r>'
SELECT CAST(CONVERT(DATE, T.C) AS NVARCHAR(10)) FROM @m.nodes('/r') AS T(C)
go

DECLARE @m XML = '<r>1</r>'
SELECT CAST(TRY_CAST(T.C AS INT) AS VARCHAR(10)) FROM @m.nodes('/r') AS T(C)
go

-- 493 and 525 are compile errors in T-SQL: in the batch that raises them a
-- CATCH block is not taken and the rest of the batch is skipped; a caller of EXEC() or
-- sp_executesql sees a statement error and goes on
CREATE TABLE xml_nodes_col_mark (k VARCHAR(40))
go

BEGIN TRY
  DECLARE @m XML = '<r/>'
  SELECT T.C FROM @m.nodes('/r') AS T(C)
  INSERT INTO xml_nodes_col_mark VALUES ('try after 493')
END TRY
BEGIN CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('catch ' + CAST(ERROR_NUMBER() AS VARCHAR(10)))
END CATCH
INSERT INTO xml_nodes_col_mark VALUES ('batch after 493')
go

BEGIN TRY
  DECLARE @m XML = '<r/>'
  SELECT CAST(T.C AS NVARCHAR(10)) FROM @m.nodes('/r') AS T(C)
END TRY
BEGIN CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('catch ' + CAST(ERROR_NUMBER() AS VARCHAR(10)))
END CATCH
INSERT INTO xml_nodes_col_mark VALUES ('batch after 525')
go

BEGIN TRY
  EXEC ('DECLARE @m XML = ''<r/>''; SELECT CAST(T.C AS NVARCHAR(10)) FROM @m.nodes(''/r'') AS T(C)')
END TRY
BEGIN CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('exec catch ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) + ' ' + LEFT(ERROR_MESSAGE(), 20))
END CATCH
INSERT INTO xml_nodes_col_mark VALUES ('exec batch after 525')
go

CREATE PROCEDURE xml_nodes_col_p3 AS
BEGIN
  EXEC ('DECLARE @m XML = ''<r/>''; SELECT T.C FROM @m.nodes(''/r'') AS T(C)')
  INSERT INTO xml_nodes_col_mark VALUES ('procedure after 493')
END
go

EXEC xml_nodes_col_p3
go

SELECT k FROM xml_nodes_col_mark ORDER BY k
go

-- Babelfish checks each statement as it runs, so unlike T-SQL, which
-- compiles the whole batch first, statements before the error have run
INSERT INTO xml_nodes_col_mark VALUES ('before 493 in batch')
DECLARE @m XML = '<r/>'
SELECT T.C FROM @m.nodes('/r') AS T(C)
INSERT INTO xml_nodes_col_mark VALUES ('after 493 in batch')
go

SELECT k FROM xml_nodes_col_mark WHERE k LIKE '%in batch' ORDER BY k
go

-- SET XACT_ABORT ON rolls the transaction back, as in T-SQL
SET XACT_ABORT ON
BEGIN TRAN
INSERT INTO xml_nodes_col_mark VALUES ('in xact_abort tran')
go

DECLARE @m XML = '<r/>'
SELECT T.C FROM @m.nodes('/r') AS T(C)
go

SELECT @@TRANCOUNT AS trancount, (SELECT COUNT(*) FROM xml_nodes_col_mark WHERE k = 'in xact_abort tran') AS kept
go

IF @@TRANCOUNT > 0 ROLLBACK
SET XACT_ABORT OFF
go

-- the internal function behind nodes() returns the same tagged rows, so a
-- direct call outside FROM is rejected, and its column in FROM is checked
DECLARE @m XML = '<r><i>1</i></r>'
SELECT sys.bbf_xmlnodes('/r/i', @m) AS v
go

DECLARE @m XML = '<r><i>1</i></r>'
SELECT CAST(bbf_xmlnodes('/r/i', @m) AS NVARCHAR(200)) AS v
go

DECLARE @m XML = '<r><i>1</i></r>'
SELECT COUNT(*) FROM @m.nodes('/r/i') AS T(C) WHERE EXISTS (SELECT sys.bbf_xmlnodes('/r/i', @m))
go

DECLARE @m XML = '<r><i>1</i></r>'
SELECT * FROM sys.bbf_xmlnodes('/r/i', @m) AS T(C)
go

DECLARE @m XML = '<r><i>1</i></r>'
SELECT T.C.value('.', 'int') AS v FROM sys.bbf_xmlnodes('/r/i', @m) AS T(C)
go

-- wrong argument types fail as before
DECLARE @m XML = '<r/>'
SELECT sys.bbf_xmlnodes(@m, '/r')
go

-- a cast PostgreSQL has no path for fails before the check, with the same
-- batch behaviour as 525: the CATCH block is not taken and the batch ends
DELETE FROM xml_nodes_col_mark
go

BEGIN TRY
  DECLARE @m XML = '<r/>'
  SELECT CAST(T.C AS INT) FROM @m.nodes('/r') AS T(C)
END TRY
BEGIN CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('catch ' + CAST(ERROR_NUMBER() AS VARCHAR(10)))
END CATCH
INSERT INTO xml_nodes_col_mark VALUES ('batch after cast to int')
go

-- direct use in a procedure body with its own TRY/CATCH: the CATCH is not
-- taken and the procedure ends; its caller goes on
CREATE PROCEDURE xml_nodes_col_p4 AS
BEGIN
  BEGIN TRY
    DECLARE @m XML = '<r/>'
    SELECT T.C FROM @m.nodes('/r') AS T(C)
  END TRY
  BEGIN CATCH
    INSERT INTO xml_nodes_col_mark VALUES ('p4 catch')
  END CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('p4 after')
END
go

EXEC xml_nodes_col_p4
INSERT INTO xml_nodes_col_mark VALUES ('caller after p4')
go

-- the same procedure called inside TRY: the caller's CATCH is taken
BEGIN TRY
  EXEC xml_nodes_col_p4
END TRY
BEGIN CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('outer catch ' + CAST(ERROR_NUMBER() AS VARCHAR(10)))
END CATCH
go

-- EXEC() of the statement in a procedure with TRY/CATCH: the CATCH is taken
CREATE PROCEDURE xml_nodes_col_p5 AS
BEGIN
  BEGIN TRY
    EXEC ('DECLARE @m XML = ''<r/>''; SELECT T.C FROM @m.nodes(''/r'') AS T(C)')
  END TRY
  BEGIN CATCH
    INSERT INTO xml_nodes_col_mark VALUES ('p5 catch ' + CAST(ERROR_NUMBER() AS VARCHAR(10)))
  END CATCH
  INSERT INTO xml_nodes_col_mark VALUES ('p5 after')
END
go

EXEC xml_nodes_col_p5
go

-- a procedure running the statement through EXEC() in an open transaction
-- goes on, and the transaction stays open
BEGIN TRAN
EXEC xml_nodes_col_p3
INSERT INTO xml_nodes_col_mark VALUES ('in tran after p3, trancount ' + CAST(@@TRANCOUNT AS VARCHAR(5)))
COMMIT
go

-- a trigger with direct use fails the INSERT, which is rolled back
CREATE TABLE xml_nodes_col_trg_t (id INT)
go

CREATE TRIGGER xml_nodes_col_trg ON xml_nodes_col_trg_t AFTER INSERT AS
BEGIN
  DECLARE @m XML = '<r/>'
  SELECT T.C FROM @m.nodes('/r') AS T(C)
END
go

INSERT INTO xml_nodes_col_trg_t VALUES (1)
INSERT INTO xml_nodes_col_mark VALUES ('after trigger insert')
go

-- T-SQL runs triggers as if XACT_ABORT were ON: an error that reaches the
-- trigger from EXEC() also ends the outer batch, for 493 as for other errors
-- XACT_ABORT affects (306, 8134), and a CATCH in the trigger still ends it
-- with 3616.  RAISERROR is not affected by XACT_ABORT, so the batch goes on;
-- T-SQL also keeps the inserted row there, while Babelfish rolls it back (an
-- existing difference for any error in a trigger, so trg_rows below is 0).

DROP TRIGGER xml_nodes_col_trg
go

CREATE TRIGGER xml_nodes_col_trg ON xml_nodes_col_trg_t AFTER INSERT AS
BEGIN
  EXEC ('DECLARE @m XML = ''<r/>''; SELECT T.C FROM @m.nodes(''/r'') AS T(C)')
END
go

INSERT INTO xml_nodes_col_trg_t VALUES (1)
INSERT INTO xml_nodes_col_mark VALUES ('after trigger exec 493')
go

DROP TRIGGER xml_nodes_col_trg
go

CREATE TRIGGER xml_nodes_col_trg ON xml_nodes_col_trg_t AFTER INSERT AS
BEGIN
  EXEC ('DECLARE @m XML = ''<r/>''; SELECT 1 AS a ORDER BY @m')
END
go

INSERT INTO xml_nodes_col_trg_t VALUES (1)
INSERT INTO xml_nodes_col_mark VALUES ('after trigger exec 306')
go

DROP TRIGGER xml_nodes_col_trg
go

CREATE TRIGGER xml_nodes_col_trg ON xml_nodes_col_trg_t AFTER INSERT AS
BEGIN
  EXEC ('SELECT 1/0 AS z')
END
go

INSERT INTO xml_nodes_col_trg_t VALUES (1)
INSERT INTO xml_nodes_col_mark VALUES ('after trigger exec 8134')
go

DROP TRIGGER xml_nodes_col_trg
go

CREATE TRIGGER xml_nodes_col_trg ON xml_nodes_col_trg_t AFTER INSERT AS
BEGIN
  BEGIN TRY
    EXEC ('DECLARE @m XML = ''<r/>''; SELECT T.C FROM @m.nodes(''/r'') AS T(C)')
  END TRY
  BEGIN CATCH
    SELECT 'trigger caught ' + CAST(ERROR_NUMBER() AS VARCHAR(10)) AS k
  END CATCH
END
go

INSERT INTO xml_nodes_col_trg_t VALUES (1)
INSERT INTO xml_nodes_col_mark VALUES ('after trigger catch 493')
go

DROP TRIGGER xml_nodes_col_trg
go

CREATE TRIGGER xml_nodes_col_trg ON xml_nodes_col_trg_t AFTER INSERT AS
BEGIN
  EXEC ('RAISERROR(''boom'', 16, 1)')
END
go

INSERT INTO xml_nodes_col_trg_t VALUES (1)
INSERT INTO xml_nodes_col_mark VALUES ('after trigger exec raiserror')
go

SELECT COUNT(*) AS trg_rows FROM xml_nodes_col_trg_t
go

SELECT k FROM xml_nodes_col_mark ORDER BY k
go

DROP TABLE xml_nodes_col_trg_t
go

DROP PROCEDURE xml_nodes_col_p4
go

DROP PROCEDURE xml_nodes_col_p5
go

-- more assignment forms
DECLARE @x XML = '<a>1</a>', @v NVARCHAR(100)
SELECT @v = CASE WHEN 1 = 1 THEN T.C END FROM @x.nodes('/a') AS T(C)
go

DECLARE @x XML = '<a>1</a>', @v NVARCHAR(100) = N''
SELECT @v += CAST(T.C AS NVARCHAR(10)) FROM @x.nodes('/a') AS T(C)
go

DECLARE @x XML = '<a>1</a>', @n INT = 0
SELECT @n -= CAST(T.C AS INT) FROM @x.nodes('/a') AS T(C)
go

-- more places the column can appear
SELECT (SELECT (SELECT T.C)) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT d.v FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY (SELECT T.C AS v) d
go

SELECT v.c FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY (VALUES (T.C)) AS v(c)
go

SELECT LAG(T.C) OVER (ORDER BY s.id) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT FIRST_VALUE(T.C) OVER (ORDER BY s.id) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT IIF(1 = 1, T.C, NULL) FROM xml_nodes_col_t s OUTER APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT CHOOSE(1, T.C) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

CREATE FUNCTION xml_nodes_col_f2 (@p XML) RETURNS INT AS BEGIN RETURN 1 END
go

SELECT dbo.xml_nodes_col_f2(T.C) FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

DROP FUNCTION xml_nodes_col_f2
go

CREATE FUNCTION xml_nodes_col_tvf2 (@p XML) RETURNS TABLE AS RETURN (SELECT 1 AS one)
go

SELECT q.one FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) CROSS APPLY dbo.xml_nodes_col_tvf2(T.C) q
go

DROP FUNCTION xml_nodes_col_tvf2
go

-- an unqualified name of the column through a join
SELECT C FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C) JOIN xml_nodes_col_t s2 ON s2.id = s.id
go

-- direct calls of the internal function in a CTE and a derived table
DECLARE @x XML = '<a/>';
WITH c AS (SELECT sys.bbf_xmlnodes('/a', @x) AS v) SELECT COUNT(*) FROM c
go

DECLARE @x XML = '<a/>'
SELECT COUNT(*) FROM (SELECT sys.bbf_xmlnodes('/a', @x) AS v) d
go

-- nodes() reached only through the range table of an outer query (CTE,
-- nested derived tables, a UNION ALL leaf, a view) or only through an
-- expression subquery: the search for nodes() must find each of them
DECLARE @x XML = '<a/>';
WITH c AS (SELECT T.C AS v FROM @x.nodes('/a') AS T(C)) SELECT COUNT(*) FROM (SELECT v FROM c) d
go

DECLARE @x XML = '<a/>'
SELECT COUNT(*) FROM (SELECT v FROM (SELECT T.C AS v FROM @x.nodes('/a') AS T(C)) d1) d2
go

DECLARE @x XML = '<a/>'
SELECT COUNT(*) FROM (SELECT 1 AS v UNION ALL SELECT 2 FROM @x.nodes('/a') AS T(C) WHERE CAST(T.C AS NVARCHAR(10)) = 'a') u
go

DECLARE @x XML = '<a/>'
SELECT (SELECT TOP 1 T.C FROM @x.nodes('/a') AS T(C)) AS v
go

CREATE VIEW xml_nodes_col_v9 AS SELECT T.C.value('local-name(.)', 'varchar(10)') AS n FROM xml_nodes_col_t s CROSS APPLY s.x.nodes('/Root/row') AS T(C)
go

SELECT COUNT(*) FROM (SELECT n FROM xml_nodes_col_v9) d
go

-- the function lookup is cached per session; creating any function
-- invalidates it, and nodes() is still recognised afterwards
CREATE FUNCTION xml_nodes_col_f9 () RETURNS INT AS BEGIN RETURN 1 END
go

DECLARE @x XML = '<a/>'
SELECT T.C FROM @x.nodes('/a') AS T(C)
go

DROP FUNCTION xml_nodes_col_f9
go

DROP VIEW xml_nodes_col_v9
go

DROP PROCEDURE xml_nodes_col_p3
go

DROP TABLE xml_nodes_col_mark
go

DROP TABLE xml_nodes_col_t
go

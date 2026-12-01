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

DROP TABLE xml_nodes_col_t
go

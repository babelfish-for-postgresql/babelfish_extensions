-- OUTPUT and OUTPUT ... INTO whose OUTPUT list references inserted and deleted
-- columns inside expressions (CASE, ISNULL, COALESCE, CAST, IIF, boolean
-- operators, IN, BETWEEN, COLLATE) for UPDATE, DELETE and INSERT, columns of
-- other tables in FROM, and a target named through an alias in FROM.
CREATE TABLE #babel_7414_t (id INT NOT NULL PRIMARY KEY, v VARCHAR(10) NULL, n INT NULL);
CREATE TABLE #babel_7414_src (id INT, w VARCHAR(10));
CREATE TABLE #babel_7414_out (r INT, s VARCHAR(20));
INSERT INTO #babel_7414_src VALUES (1, 'w1'), (2, 'w2');
GO

-- UPDATE, CASE on deleted, no affected rows
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT);
UPDATE #babel_7414_t SET v = 'u' OUTPUT CASE WHEN deleted.v IS NULL THEN 0 ELSE 1 END INTO @t (r) WHERE 1 = 0;
SELECT r FROM @t;
GO

-- UPDATE, CASE on deleted, ISNULL, COALESCE and CAST on inserted and deleted
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (id INT, r1 INT, r2 INT, r3 INT, r4 INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT deleted.id, CASE WHEN deleted.v IS NULL THEN 0 ELSE 1 END, ISNULL(LEN(deleted.v), 0),
	COALESCE(LEN(inserted.v), 0), CAST(LEN(deleted.v) AS INT)
INTO @t (id, r1, r2, r3, r4);
SELECT id, r1, r2, r3, r4 FROM @t ORDER BY id;
GO

-- UPDATE, nested CAST(COALESCE(CASE)), boolean operators, IIF, IN and BETWEEN
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (id INT, s VARCHAR(20), r1 INT, r2 INT, r3 INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT deleted.id,
	CAST(COALESCE(CASE WHEN deleted.v IS NULL THEN NULL ELSE deleted.v + 'x' END, 'y') AS VARCHAR(5)),
	CASE WHEN NOT (deleted.v IS NULL) AND (deleted.n > 5 OR deleted.id = 2) THEN 1 ELSE 0 END,
	IIF(deleted.v IS NULL, 1, 0),
	CASE WHEN deleted.id IN (1, 2) THEN 1 WHEN deleted.n BETWEEN 20 AND 40 THEN 2 ELSE 0 END
INTO @t (id, s, r1, r2, r3);
SELECT id, s, r1, r2, r3 FROM @t ORDER BY id;
GO

-- UPDATE, inserted and deleted in one expression, same column plain and inside an expression
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, s1 VARCHAR(20), s2 VARCHAR(20), s3 VARCHAR(20), s4 VARCHAR(20), n INT);
UPDATE #babel_7414_t SET v = ISNULL(v, '') + 'u'
OUTPUT CASE WHEN inserted.v <> ISNULL(deleted.v, '') THEN 1 ELSE 0 END,
	inserted.v + '/' + ISNULL(deleted.v, '-'), deleted.v, ISNULL(deleted.v, 'z'), inserted.v, LEN(inserted.v)
INTO @t (r, s1, s2, s3, s4, n);
SELECT r, s1, s2, s3, s4, n FROM @t ORDER BY s1;
GO

-- UPDATE, local variables and column references in one expression, no INTO column list
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, s VARCHAR(20));
DECLARE @d VARCHAR(5) = 'dflt', @s VARCHAR(5) = '!';
UPDATE #babel_7414_t SET v = 'u' OUTPUT deleted.id, ISNULL(deleted.v, @d) + @s INTO @t;
SELECT r, s FROM @t ORDER BY r;
GO

-- UPDATE with FROM, upper-case and bracketed qualifiers, COLLATE, column alias
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (s1 VARCHAR(20), s2 VARCHAR(20), s3 VARCHAR(20));
UPDATE #babel_7414_t SET v = 'j'
OUTPUT ISNULL(DELETED.V, '-') + ':' + INSERTED.V, ISNULL([deleted].[v], 'z') AS x,
	deleted.v COLLATE Latin1_General_CI_AS
INTO @t (s1, s2, s3)
FROM #babel_7414_src s WHERE s.id = #babel_7414_t.id;
SELECT s1, s2, s3 FROM @t ORDER BY s1;
GO

-- UPDATE TOP, OUTPUT INTO a temp table
DELETE FROM #babel_7414_t;
DELETE FROM #babel_7414_out;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
UPDATE TOP (1) #babel_7414_t SET v = 'u' OUTPUT deleted.id, ISNULL(deleted.v, 'z') INTO #babel_7414_out WHERE id = 2;
SELECT r, s FROM #babel_7414_out ORDER BY r;
GO

-- DELETE, plain column, CASE and simple CASE on deleted
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, r2 INT, s VARCHAR(20));
DELETE #babel_7414_t
OUTPUT deleted.id, CASE WHEN deleted.v IS NULL THEN 0 ELSE 1 END,
	CASE deleted.v WHEN 'a' THEN 'A' ELSE ISNULL(deleted.v, 'null') END
INTO @t (r, r2, s) WHERE id < 3;
SELECT r, r2, s FROM @t ORDER BY r;
SELECT id, v, n FROM #babel_7414_t ORDER BY id;
GO

-- DELETE with FROM and JOIN, OUTPUT INTO a temp table
DELETE FROM #babel_7414_t;
DELETE FROM #babel_7414_out;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DELETE t OUTPUT deleted.id, COALESCE(deleted.v, 'none') INTO #babel_7414_out
FROM #babel_7414_t t JOIN #babel_7414_src s ON s.id = t.id;
SELECT r, s FROM #babel_7414_out ORDER BY r;
GO

-- INSERT VALUES and INSERT SELECT, expressions on inserted
DELETE FROM #babel_7414_t;
DELETE FROM #babel_7414_out;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, s VARCHAR(20), r2 INT);
INSERT INTO #babel_7414_t
OUTPUT inserted.id, UPPER(COALESCE(inserted.v, CAST(inserted.n AS VARCHAR(10)), 'none')),
	ISNULL(NULLIF(LEN(RTRIM(inserted.v)), 0), -1)
INTO @t VALUES (5, 'q', NULL), (6, ' ', 7), (7, NULL, NULL);
SELECT r, s, r2 FROM @t ORDER BY r;
INSERT INTO #babel_7414_t (id, v, n)
OUTPUT inserted.id, CAST(ISNULL(inserted.n, -1) AS VARCHAR(10)) + ISNULL(inserted.v, '?') INTO #babel_7414_out (r, s)
SELECT id + 10, v, n FROM #babel_7414_t WHERE id < 4;
SELECT r, s FROM #babel_7414_out ORDER BY r;
GO

-- inside a procedure
CREATE PROCEDURE babel_7414_proc AS
BEGIN
	DECLARE @t TABLE (r INT, s VARCHAR(20));
	UPDATE #babel_7414_t SET v = 'p'
	OUTPUT CASE WHEN deleted.v IS NULL THEN 0 ELSE 1 END, ISNULL(deleted.v, '-') + '>' + inserted.v INTO @t (r, s);
	SELECT r, s FROM @t ORDER BY s;
END
GO

DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
EXEC babel_7414_proc;
GO

-- deleted.* alone, and a deleted column followed by a column qualified by the target table name (error)
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (id INT, v VARCHAR(10), n INT);
UPDATE #babel_7414_t SET v = 'u' OUTPUT deleted.* INTO @t;
SELECT id, v, n FROM @t ORDER BY id;
GO

DECLARE @t TABLE (s VARCHAR(20), r INT);
UPDATE #babel_7414_t SET v = 'u' OUTPUT deleted.v, #babel_7414_t.id INTO @t (s, r) WHERE id = 2;
SELECT s, r FROM @t;
GO

-- plain OUTPUT, inserted and deleted inside expressions
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT deleted.id, ISNULL(deleted.v, '-') + '>' + inserted.v, CASE WHEN deleted.n IS NULL THEN 0 ELSE 1 END
WHERE id = 2;
GO

DELETE FROM #babel_7414_t
OUTPUT CAST(deleted.id AS VARCHAR(10)) + ':' + COALESCE(deleted.v, 'none')
WHERE id = 1;
GO

INSERT INTO #babel_7414_t
OUTPUT inserted.id, COALESCE(inserted.v, CAST(inserted.n AS VARCHAR(10)), 'none')
VALUES (4, NULL, 40);
GO

-- OUTPUT INTO, column of another table in FROM, alone and inside an expression
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, s VARCHAR(20), s2 VARCHAR(20));
UPDATE #babel_7414_t SET v = 'u'
OUTPUT deleted.id, s.w, ISNULL(deleted.v, '-') + s.w
INTO @t (r, s, s2)
FROM #babel_7414_src s
WHERE s.id = #babel_7414_t.id;
SELECT r, s, s2 FROM @t ORDER BY r;
GO

-- OUTPUT INTO, column of a derived table in FROM
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10);
DECLARE @t TABLE (s VARCHAR(20));
UPDATE #babel_7414_t SET v = 'u'
OUTPUT d.item INTO @t
FROM (SELECT 'b' AS item) AS d;
SELECT s FROM @t;
GO

-- OUTPUT INTO, inserted.* followed by an expression on deleted
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL);
DECLARE @t TABLE (id INT, v VARCHAR(10), n INT, s VARCHAR(20));
UPDATE #babel_7414_t SET v = 'u'
OUTPUT inserted.*, ISNULL(deleted.v, 'was null') INTO @t;
SELECT id, v, n, s FROM @t ORDER BY id;
GO

-- target named through an alias in FROM, comma join with another table
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, s VARCHAR(20), s2 VARCHAR(20));
UPDATE t SET v = 'u'
OUTPUT deleted.id, deleted.v, CASE WHEN deleted.v IS NULL THEN 'null' ELSE deleted.v + '>' + inserted.v END
INTO @t (r, s, s2)
FROM #babel_7414_t t, #babel_7414_src s
WHERE s.id = t.id;
SELECT r, s, s2 FROM @t ORDER BY r;
GO

-- target named through an alias in FROM, JOIN with another table, plain OUTPUT
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
UPDATE t SET v = 'u'
OUTPUT inserted.id, ISNULL(deleted.v, '-') + '>' + inserted.v
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id
WHERE t.id = 2;
GO

-- DELETE, target named through an alias in FROM, comma join with another table
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (r INT, s VARCHAR(20));
DELETE t
OUTPUT deleted.id, ISNULL(deleted.v, 'none') INTO @t
FROM #babel_7414_src s, #babel_7414_t t
WHERE t.id = s.id;
SELECT r, s FROM @t ORDER BY r;
SELECT id, v, n FROM #babel_7414_t ORDER BY id;
GO

-- self join: the target is the FROM entry with the target's alias, or without an alias when named by table name
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', 20), (3, 'bb', 30);
UPDATE t SET n = o.n * 2
OUTPUT inserted.id, deleted.n, inserted.n
FROM #babel_7414_t o
JOIN #babel_7414_t t ON t.id = o.id + 1;
SELECT id, n FROM #babel_7414_t ORDER BY id;
GO
UPDATE #babel_7414_t SET n = o.n + 1
OUTPUT inserted.id, deleted.n, inserted.n
FROM #babel_7414_t o
JOIN #babel_7414_t ON #babel_7414_t.id = o.id + 1;
GO
UPDATE t SET n = 0
FROM #babel_7414_t o
JOIN #babel_7414_t t ON t.id = o.id + 2;
SELECT id, n FROM #babel_7414_t ORDER BY id;
GO
DECLARE @t TABLE (r INT, s VARCHAR(20));
DELETE t
OUTPUT deleted.id, deleted.v INTO @t
FROM #babel_7414_t o
JOIN #babel_7414_t t ON t.id = o.id + 1;
SELECT r, s FROM @t ORDER BY r;
SELECT id FROM #babel_7414_t ORDER BY id;
GO
INSERT INTO #babel_7414_t VALUES (2, 'a', 20), (3, 'bb', 30);
DELETE t
FROM #babel_7414_t o
JOIN #babel_7414_t t ON t.id = o.id + 1;
SELECT id FROM #babel_7414_t ORDER BY id;
GO
-- subqueries, whole rows, system columns and the old and new aliases in OUTPUT (error)
UPDATE #babel_7414_t SET v = 'u'
OUTPUT (SELECT inserted.id);
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT CASE WHEN deleted.id IN (SELECT id FROM #babel_7414_src) THEN 1 ELSE 0 END;
GO
DECLARE @t TABLE (r INT);
DELETE FROM #babel_7414_t
OUTPUT (SELECT deleted.id) INTO @t;
GO
DELETE FROM #babel_7414_t
OUTPUT deleted;
GO
INSERT INTO #babel_7414_t
OUTPUT inserted
VALUES (9, 'x', 9);
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT inserted.ctid;
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT inserted.id, (SELECT MAX(id) FROM #babel_7414_src);
GO
UPDATE t SET v = 'u'
OUTPUT (SELECT s.w)
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
GO
UPDATE t SET v = 'u'
OUTPUT s
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
GO
DELETE t
OUTPUT s.ctid
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
GO
INSERT INTO #babel_7414_t
OUTPUT old.id
VALUES (9, 'x', 9);
GO
DELETE FROM #babel_7414_t
OUTPUT new.id;
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT old.id, new.id;
GO
-- subqueries
INSERT INTO #babel_7414_t
OUTPUT (SELECT inserted.id)
VALUES (9, 'x', 9);
GO
DELETE FROM #babel_7414_t
OUTPUT (SELECT deleted.id);
GO
DECLARE @t TABLE (r INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT (SELECT inserted.id) INTO @t;
GO
-- whole rows
UPDATE #babel_7414_t SET v = 'u'
OUTPUT inserted;
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT (inserted).id;
GO
DECLARE @t TABLE (r INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT CASE WHEN inserted IS NOT NULL THEN 1 END INTO @t;
GO
UPDATE t SET v = 'u'
OUTPUT CASE WHEN t IS NOT NULL THEN 1 END
FROM #babel_7414_t t;
GO
DELETE t
OUTPUT CASE WHEN s IS NOT NULL THEN 1 END
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
GO
-- system columns
DELETE FROM #babel_7414_t
OUTPUT deleted.xmin;
GO
INSERT INTO #babel_7414_t
OUTPUT inserted.ctid
VALUES (9, 'x', 9);
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT inserted.tableoid;
GO
UPDATE t SET v = 'u'
OUTPUT s.ctid
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT #babel_7414_t.ctid;
GO
UPDATE #babel_7414_t SET v = 'u'
OUTPUT ctid;
GO
-- a subquery in SET @variable = ... is still allowed
DECLARE @m INT;
UPDATE #babel_7414_t SET @m = (SELECT MAX(id) FROM #babel_7414_src), v = 'u';
SELECT @m;
GO
-- a derived table or CTE column named like a system column is an ordinary column
UPDATE t SET v = 'x'
OUTPUT inserted.id, d.xmin, d.ctid
FROM #babel_7414_t t
JOIN (SELECT id, id + 100 AS xmin, id + 200 AS ctid FROM #babel_7414_src) d ON d.id = t.id;
GO
WITH c AS (SELECT id, id + 300 AS xmax FROM #babel_7414_src)
DELETE t
OUTPUT deleted.id, c.xmax
FROM #babel_7414_t t
JOIN c ON c.id = t.id;
GO
-- inserted and deleted on a view that has a column named like a system column
CREATE TABLE babel_7414_vt (id INT, a INT);
INSERT INTO babel_7414_vt VALUES (1, 10);
GO
CREATE VIEW babel_7414_v AS SELECT id, a AS xmin FROM babel_7414_vt;
GO
UPDATE babel_7414_v SET xmin = 11
OUTPUT deleted.xmin, inserted.xmin
WHERE id = 1;
GO
DROP VIEW babel_7414_v;
DROP TABLE babel_7414_vt;
GO
-- target named through an alias in FROM, JOIN, column of the other table in OUTPUT and OUTPUT INTO
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
UPDATE t SET n = 1
OUTPUT inserted.id, s.w
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
GO
DECLARE @t TABLE (r INT, s VARCHAR(20));
UPDATE t SET n = 2
OUTPUT inserted.id, s.w INTO @t
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
SELECT r, s FROM @t ORDER BY r;
GO
DECLARE @t TABLE (r INT, s VARCHAR(20));
DELETE t
OUTPUT deleted.id, s.w INTO @t
FROM #babel_7414_t t
JOIN #babel_7414_src s ON s.id = t.id;
SELECT r, s FROM @t ORDER BY r;
SELECT id, v, n FROM #babel_7414_t ORDER BY id;
GO
-- target named through an alias in FROM, unqualified column in WHERE
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
UPDATE t SET n = t.n + 1
OUTPUT deleted.id, deleted.n, inserted.n
FROM #babel_7414_t t
WHERE n > 0;
GO
-- self join, column of the other side in OUTPUT
UPDATE t SET n = o.n
OUTPUT inserted.id, o.id, o.n
FROM #babel_7414_t t
JOIN #babel_7414_t o ON o.id = t.id + 2;
GO
-- CTE in FROM, column of the CTE in OUTPUT
WITH c AS (SELECT id, w FROM #babel_7414_src)
UPDATE #babel_7414_t SET v = c.w
OUTPUT inserted.id, deleted.v, c.w
FROM #babel_7414_t
JOIN c ON c.id = #babel_7414_t.id;
DELETE FROM #babel_7414_t WHERE id < 3;
GO
-- two long column names with the same first characters
CREATE TABLE #babel_7414_long (
    abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij_1 INT,
    abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij_2 INT
);
INSERT INTO #babel_7414_long VALUES (1, 2);
GO

DECLARE @t TABLE (a INT, b INT);
UPDATE #babel_7414_long SET abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij_1 = 11
OUTPUT inserted.abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij_1 * 10,
    ISNULL(deleted.abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij_2, 0) * 100
INTO @t;
SELECT a, b FROM @t;
GO

-- OUTPUT INTO with a column qualified by the target table name or alias (error)
DECLARE @t TABLE (r INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT ISNULL(#babel_7414_t.n, 0) INTO @t;
GO

DECLARE @t TABLE (r INT);
UPDATE t SET v = 'u'
OUTPUT t.id INTO @t
FROM #babel_7414_t t;
GO

DECLARE @t TABLE (r INT);
DELETE FROM #babel_7414_t
OUTPUT #babel_7414_t.id INTO @t
WHERE id = 2;
GO
DECLARE @t TABLE (r INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT #babel_7414_t.id INTO @t
FROM #babel_7414_t;
GO

DECLARE @t TABLE (r INT);
INSERT INTO #babel_7414_t
OUTPUT #babel_7414_t.id INTO @t
VALUES (9, 'x', 9);
GO

DROP TABLE #babel_7414_long;
GO

-- OUTPUT INTO, NULL and string literals into non-string columns
CREATE TABLE #babel_7414_lit (i INT, d DATE);
GO

DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL), (3, 'bb', 30);
DECLARE @t TABLE (i INT, d DATETIME, n NUMERIC(5,2));
UPDATE #babel_7414_t SET v = 'u'
OUTPUT NULL, '20240101', '1.5' INTO @t
WHERE id = 1;
INSERT INTO #babel_7414_t
OUTPUT inserted.id, '2024-02-03', NULL INTO @t
VALUES (4, 'c', NULL);
DELETE FROM #babel_7414_t
OUTPUT '42', NULL, deleted.n INTO @t
WHERE id = 3;
SELECT i, d, n FROM @t ORDER BY i;
UPDATE #babel_7414_t SET v = 'u'
OUTPUT NULL, '2024-03-04' INTO #babel_7414_lit
WHERE id = 2;
SELECT i, d FROM #babel_7414_lit;
GO

-- OUTPUT INTO with inserted.* and deleted.*
DELETE FROM #babel_7414_t;
INSERT INTO #babel_7414_t VALUES (1, NULL, 10), (2, 'a', NULL);
DECLARE @t TABLE (id INT, v VARCHAR(10), n INT, id2 INT, v2 VARCHAR(10), n2 INT);
UPDATE #babel_7414_t SET v = 'u'
OUTPUT inserted.*, deleted.* INTO @t;
SELECT id, v, n, id2, v2, n2 FROM @t ORDER BY id;
GO

-- target tables named inserted and deleted
CREATE TABLE inserted (x INT);
CREATE TABLE deleted (x INT);
INSERT INTO deleted VALUES (1);
GO

INSERT INTO inserted OUTPUT inserted.x VALUES (10);
GO

DECLARE @t TABLE (x INT);
INSERT INTO inserted OUTPUT inserted.x INTO @t VALUES (11);
SELECT x FROM @t;
GO

UPDATE deleted SET x = x + 1
OUTPUT deleted.x, inserted.x;
GO

DECLARE @t TABLE (o INT, n INT);
UPDATE deleted SET x = x + 1
OUTPUT deleted.x, inserted.x INTO @t;
SELECT o, n FROM @t;
GO

UPDATE inserted SET x = x + 100
OUTPUT deleted.x, inserted.x
WHERE x = 10;
GO

DELETE FROM inserted
OUTPUT deleted.x
WHERE x = 110;
GO

DROP TABLE inserted;
DROP TABLE deleted;
GO

-- trigger: UPDATE ... FROM the trigger's inserted table, OUTPUT inserted and deleted
CREATE TABLE babel_7414_trg_t (id INT, v VARCHAR(10));
CREATE TABLE babel_7414_trg_log (id INT, o VARCHAR(10), n VARCHAR(10));
INSERT INTO babel_7414_trg_t VALUES (1, 'a'), (2, 'b');
GO

CREATE TRIGGER babel_7414_trg ON babel_7414_trg_t AFTER INSERT AS
BEGIN
    UPDATE babel_7414_trg_t SET v = 'trg'
    OUTPUT deleted.id, deleted.v, inserted.v INTO babel_7414_trg_log
    FROM inserted
    WHERE inserted.id = babel_7414_trg_t.id;
END
GO

INSERT INTO babel_7414_trg_t VALUES (3, 'new');
SELECT id, o, n FROM babel_7414_trg_log ORDER BY id;
SELECT id, v FROM babel_7414_trg_t ORDER BY id;
GO

DROP TRIGGER babel_7414_trg;
DROP TABLE babel_7414_trg_t;
DROP TABLE babel_7414_trg_log;
DROP TABLE #babel_7414_lit;
GO

DROP PROCEDURE babel_7414_proc;
GO

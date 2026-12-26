-- FOR JSON AUTO keeps the ORDER BY row order and merges a row only into
-- the object of the row right before it
CREATE TABLE babel7045_p (id INT, b VARCHAR(10))
CREATE TABLE babel7045_c (id INT, p INT, v INT)
CREATE TABLE babel7045_g (id INT, c INT, w INT)
INSERT INTO babel7045_p VALUES (1, 'x'), (2, 'X'), (3, 'x  '), (4, NULL), (5, NULL), (6, 'y')
INSERT INTO babel7045_c VALUES (1, 1, 10), (2, 1, 11), (3, 2, 20), (4, 3, 30), (5, 6, 60), (6, 6, 61)
INSERT INTO babel7045_g VALUES (1, 1, 100), (2, 1, 101), (3, 2, 102), (4, 5, 103)
GO

-- ORDER BY on the child: same parent rows that are not next to each other stay apart
SELECT p.id, c.v FROM babel7045_p p JOIN babel7045_c c ON c.p = p.id ORDER BY c.v DESC FOR JSON AUTO
GO

-- equal values next to each other merge, by the column collation, and NULLs match
SELECT p.b, c.v FROM babel7045_p p LEFT JOIN babel7045_c c ON c.p = p.id ORDER BY p.id FOR JSON AUTO
GO

-- same parent values with a different row in between do not merge
SELECT p.b, c.v FROM babel7045_p p JOIN babel7045_c c ON c.p = p.id WHERE p.id IN (1, 6) ORDER BY c.v % 2, c.v FOR JSON AUTO
GO

-- three levels: merge stops at the first level that changes
SELECT p.id, c.v, g.w FROM babel7045_p p JOIN babel7045_c c ON c.p = p.id LEFT JOIN babel7045_g g ON g.c = c.id ORDER BY p.id, c.id, g.id FOR JSON AUTO, INCLUDE_NULL_VALUES
GO

-- the nested array comes after all columns of its parent
SELECT p.id, c.v, p.b, g.w, c.id AS cid FROM babel7045_p p JOIN babel7045_c c ON c.p = p.id JOIN babel7045_g g ON g.c = c.id ORDER BY g.id FOR JSON AUTO, ROOT('r')
GO

-- the column collation decides, so case-sensitive values stay apart
SELECT p.b, c.v FROM (SELECT id, b COLLATE Latin1_General_CS_AS AS b FROM babel7045_p) p JOIN babel7045_c c ON c.p = p.id ORDER BY p.id FOR JSON AUTO
GO

-- text, ntext and xml values never match, NULLs of any type do
SELECT p.t, c.v FROM (SELECT id, CAST(b AS TEXT) AS t FROM babel7045_p) p JOIN babel7045_c c ON c.p = p.id ORDER BY c.id FOR JSON AUTO
GO
SELECT p.nt, p.x, c.v FROM (SELECT id, CAST(N'n' AS NTEXT) AS nt, CAST('<a/>' AS XML) AS x FROM babel7045_p) p JOIN babel7045_c c ON c.p = p.id WHERE p.id = 1 ORDER BY c.id FOR JSON AUTO
GO
SELECT p.x, c.v FROM (SELECT id, CAST(NULL AS XML) AS x FROM babel7045_p) p JOIN babel7045_c c ON c.p = p.id ORDER BY c.id FOR JSON AUTO
GO

-- cross join without merging, and WITHOUT_ARRAY_WRAPPER
SELECT p.id, c.v FROM babel7045_p p CROSS JOIN babel7045_c c WHERE p.id < 3 AND c.id < 3 ORDER BY c.id, p.id FOR JSON AUTO, WITHOUT_ARRAY_WRAPPER
GO

-- inside a view, a procedure and a subquery
CREATE VIEW babel7045_v AS SELECT (SELECT p.id, c.v FROM babel7045_p p JOIN babel7045_c c ON c.p = p.id ORDER BY c.v DESC FOR JSON AUTO) AS j
GO
CREATE PROCEDURE babel7045_proc AS SELECT p.b, c.v FROM babel7045_p p JOIN babel7045_c c ON c.p = p.id ORDER BY p.id DESC, c.v FOR JSON AUTO
GO
SELECT * FROM babel7045_v
GO
EXEC babel7045_proc
GO
SELECT p.id, (SELECT c.v, g.w FROM babel7045_c c JOIN babel7045_g g ON g.c = c.id WHERE c.p = p.id ORDER BY g.w DESC FOR JSON AUTO) AS j FROM babel7045_p p WHERE p.id < 3 ORDER BY p.id
GO

DROP PROCEDURE babel7045_proc
DROP VIEW babel7045_v
DROP TABLE babel7045_p, babel7045_c, babel7045_g
GO

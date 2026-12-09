-- OUTPUT ... INTO whose OUTPUT list has items that reference no column
-- (constants, variables, functions without column arguments), alone and
-- mixed with column references. The target must get one row per affected row.
CREATE TABLE babel_7402_src (a INT, b VARCHAR(10));
CREATE TABLE babel_7402_k (a INT);
CREATE TABLE babel_7402_log (id INT IDENTITY(1,1), c1 INT, c2 VARCHAR(20), c3 INT, c4 VARCHAR(20), c5 INT, dflt INT DEFAULT 99);
CREATE TABLE babel_7402_log1 (x INT);
CREATE TABLE babel_7402_log2 (x INT, y VARCHAR(20));
CREATE TABLE babel_7402_log3 (a INT, b VARCHAR(10), x INT);
CREATE TABLE babel_7402_log3b (x INT, a INT, b VARCHAR(10));
CREATE TABLE babel_7402_logd (d DATETIME, v INT);
GO

INSERT INTO babel_7402_k VALUES (2), (4);
GO

-------------------------------------------------------------------------
-- DELETE, OUTPUT list without column references
-------------------------------------------------------------------------
-- no affected rows
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) WHERE a > 100;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- one row, constant
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) WHERE a = 1;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- several rows, variable
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
DELETE FROM babel_7402_src OUTPUT @v INTO babel_7402_log (c3) WHERE a >= 2;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- deterministic functions without column arguments
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
DELETE FROM babel_7402_src OUTPUT UPPER('x'), CAST(@v AS VARCHAR(10)) INTO babel_7402_log (c2, c4);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- several items, column list in a different order
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
DELETE FROM babel_7402_src OUTPUT 1, 'a', @v INTO babel_7402_log (c3, c2, c1) WHERE a <= 3;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- target without column list
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 1, 'a' INTO babel_7402_log2 WHERE a IN (1, 5);
SELECT @@ROWCOUNT AS affected;
SELECT x, y FROM babel_7402_log2 ORDER BY x, y;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 7 INTO babel_7402_log1;
SELECT @@ROWCOUNT AS affected;
SELECT x FROM babel_7402_log1 ORDER BY x;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- table variable target
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
DECLARE @tv TABLE (x INT, y INT);
DELETE FROM babel_7402_src OUTPUT 1, @v INTO @tv WHERE a > 2;
SELECT @@ROWCOUNT AS affected;
SELECT x, y FROM @tv ORDER BY x, y;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- TOP
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE TOP (2) FROM babel_7402_src OUTPUT 1 INTO babel_7402_log (c1);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT COUNT(*) AS src_rows FROM babel_7402_src;
GO

-- FROM with a join
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE s OUTPUT 3 INTO babel_7402_log (c1) FROM babel_7402_src s JOIN babel_7402_k k ON s.a = k.a;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-- nondeterministic function, checked by count only
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT GETDATE() INTO babel_7402_logd (d) WHERE a <= 4;
SELECT @@ROWCOUNT AS affected;
SELECT COUNT(*) AS cnt, COUNT(d) AS cnt_d FROM babel_7402_logd;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-------------------------------------------------------------------------
-- DELETE, items without column references mixed with columns
-------------------------------------------------------------------------
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 1, deleted.a INTO babel_7402_log (c1, c3) WHERE a <= 3;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT deleted.a, 1 INTO babel_7402_log (c1, c3) WHERE a >= 3;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
DELETE FROM babel_7402_src OUTPUT @v, deleted.a, 2, deleted.b INTO babel_7402_log (c1, c3, c5, c2);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT deleted.a, deleted.a, 1 INTO babel_7402_log (c1, c3, c5) WHERE a IN (2, 3, 4);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
DELETE FROM babel_7402_src OUTPUT deleted.a + 1, @v INTO babel_7402_log (c1, c3) WHERE a <> 3;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT deleted.*, 1 INTO babel_7402_log3 WHERE a <= 2;
SELECT @@ROWCOUNT AS affected;
SELECT a, b, x FROM babel_7402_log3 ORDER BY a;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 1, deleted.* INTO babel_7402_log3b WHERE a >= 4;
SELECT @@ROWCOUNT AS affected;
SELECT x, a, b FROM babel_7402_log3b ORDER BY a;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE s OUTPUT 5, deleted.a INTO babel_7402_log (c1, c3) FROM babel_7402_src s JOIN babel_7402_k k ON s.a = k.a;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @tv TABLE (x INT, y INT);
DELETE FROM babel_7402_src OUTPUT 1, deleted.a INTO @tv WHERE a < 4;
SELECT @@ROWCOUNT AS affected;
SELECT x, y FROM @tv ORDER BY y;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-------------------------------------------------------------------------
-- UPDATE, OUTPUT list without column references
-------------------------------------------------------------------------
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
UPDATE babel_7402_src SET b = 'u' OUTPUT 1 INTO babel_7402_log (c1) WHERE a > 100;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
UPDATE babel_7402_src SET b = 'u' OUTPUT @v INTO babel_7402_log (c1) WHERE a = 2;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
UPDATE babel_7402_src SET b = 'u' OUTPUT 1, 'a', @v INTO babel_7402_log (c3, c2, c1);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
UPDATE babel_7402_src SET b = 'u' OUTPUT LEN('abc'), CAST(@v AS VARCHAR(10)) INTO babel_7402_log2 WHERE a IN (1, 3, 5);
SELECT @@ROWCOUNT AS affected;
SELECT x, y FROM babel_7402_log2 ORDER BY x, y;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @tv TABLE (x INT);
UPDATE babel_7402_src SET b = 'u' OUTPUT 0 INTO @tv WHERE a >= 4;
SELECT @@ROWCOUNT AS affected;
SELECT x FROM @tv ORDER BY x;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
UPDATE TOP (3) babel_7402_src SET b = 't' OUTPUT 1 INTO babel_7402_log (c1);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT COUNT(*) AS updated_rows FROM babel_7402_src WHERE b = 't';
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
UPDATE s SET b = 'j' OUTPUT 2 INTO babel_7402_log (c1) FROM babel_7402_src s JOIN babel_7402_k k ON s.a = k.a;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-------------------------------------------------------------------------
-- UPDATE, items without column references mixed with columns
-------------------------------------------------------------------------
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
UPDATE babel_7402_src SET b = 'u' + b OUTPUT 1, inserted.b, deleted.b, deleted.a INTO babel_7402_log (c1, c2, c4, c3) WHERE a <= 3;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
UPDATE babel_7402_src SET a = a + 10 OUTPUT deleted.a, @v, inserted.a INTO babel_7402_log (c3, c1, c5) WHERE a >= 2;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
UPDATE babel_7402_src SET b = 'u' OUTPUT inserted.*, 1 INTO babel_7402_log3 WHERE a IN (2, 4);
SELECT @@ROWCOUNT AS affected;
SELECT a, b, x FROM babel_7402_log3 ORDER BY a;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
UPDATE babel_7402_src SET b = 'u' OUTPUT deleted.a + 1, @v INTO babel_7402_log (c1, c3);
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-------------------------------------------------------------------------
-- INSERT ... VALUES
-------------------------------------------------------------------------
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) VALUES (6, 'b6');
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) VALUES (6, 'b6'), (7, 'b7'), (8, 'b8');
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
INSERT INTO babel_7402_src OUTPUT @v, 'a' INTO babel_7402_log2 VALUES (6, 'b6'), (7, 'b7');
SELECT @@ROWCOUNT AS affected;
SELECT x, y FROM babel_7402_log2 ORDER BY x, y;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
INSERT INTO babel_7402_src OUTPUT UPPER('x'), CAST(@v AS VARCHAR(10)) INTO babel_7402_log (c2, c4) VALUES (6, 'b6'), (7, 'b7'), (8, 'b8'), (9, 'b9');
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT 1, inserted.a INTO babel_7402_log (c1, c3) VALUES (6, 'b6'), (7, 'b7'), (8, 'b8');
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
INSERT INTO babel_7402_src OUTPUT inserted.a, 1, inserted.b, @v INTO babel_7402_log (c3, c1, c2, c5) VALUES (6, 'b6'), (7, 'b7');
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT inserted.*, 2 INTO babel_7402_log3 VALUES (6, 'b6'), (7, 'b7');
SELECT @@ROWCOUNT AS affected;
SELECT a, b, x FROM babel_7402_log3 ORDER BY a;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @tv TABLE (x INT);
INSERT INTO babel_7402_src OUTPUT 9 INTO @tv VALUES (6, 'b6'), (7, 'b7'), (8, 'b8');
SELECT @@ROWCOUNT AS affected;
SELECT x FROM @tv ORDER BY x;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

-------------------------------------------------------------------------
-- INSERT ... SELECT
-------------------------------------------------------------------------
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) SELECT a + 10, b FROM babel_7402_src WHERE a > 100;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) SELECT a + 10, b FROM babel_7402_src WHERE a = 1;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @v INT = 42;
INSERT INTO babel_7402_src OUTPUT 1, 'a', @v INTO babel_7402_log (c3, c2, c1) SELECT a + 10, b FROM babel_7402_src;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT inserted.a, 1 INTO babel_7402_log (c1, c3) SELECT a + 10, b FROM babel_7402_src WHERE a <= 3;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DECLARE @tv TABLE (x INT);
INSERT INTO babel_7402_src OUTPUT 8 INTO @tv SELECT a + 10, b FROM babel_7402_src WHERE a >= 3;
SELECT @@ROWCOUNT AS affected;
SELECT x FROM @tv ORDER BY x;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT INTO babel_7402_src OUTPUT 3, inserted.b INTO babel_7402_log (c1, c2) SELECT s.a + 20, s.b FROM babel_7402_src s JOIN babel_7402_k k ON s.a = k.a;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
INSERT TOP (2) INTO babel_7402_src OUTPUT 1 INTO babel_7402_log (c1) SELECT a + 10, b FROM babel_7402_src;
SELECT @@ROWCOUNT AS affected;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT COUNT(*) AS src_rows FROM babel_7402_src;
GO

-------------------------------------------------------------------------
-- identity and default columns left out of the column list are filled
-------------------------------------------------------------------------
DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
DELETE FROM babel_7402_src OUTPUT 1 INTO babel_7402_log (c1);
SELECT @@ROWCOUNT AS affected;
SELECT COUNT(*) AS cnt, COUNT(id) AS cnt_id, COUNT(DISTINCT id) AS distinct_id, MIN(dflt) AS min_dflt, MAX(dflt) AS max_dflt FROM babel_7402_log;
GO

-- procedure parameter
CREATE PROCEDURE babel_7402_proc @p INT
AS
	DELETE FROM babel_7402_src OUTPUT @p INTO babel_7402_log (c1) WHERE a >= 4;
GO

DELETE FROM babel_7402_src;
DELETE FROM babel_7402_log;
DELETE FROM babel_7402_log1;
DELETE FROM babel_7402_log2;
DELETE FROM babel_7402_log3;
DELETE FROM babel_7402_log3b;
DELETE FROM babel_7402_logd;
INSERT INTO babel_7402_src VALUES (1, 'b1'), (2, 'b2'), (3, 'b3'), (4, 'b4'), (5, 'b5');
EXEC babel_7402_proc 77;
SELECT c1, c2, c3, c4, c5, dflt FROM babel_7402_log ORDER BY c1, c2, c3, c4, c5;
SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DROP PROCEDURE babel_7402_proc;
DROP TABLE babel_7402_src;
DROP TABLE babel_7402_k;
DROP TABLE babel_7402_log;
DROP TABLE babel_7402_log1;
DROP TABLE babel_7402_log2;
DROP TABLE babel_7402_log3;
DROP TABLE babel_7402_log3b;
DROP TABLE babel_7402_logd;
GO

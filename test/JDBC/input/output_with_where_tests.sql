-- INSERT with OUTPUT
CREATE TABLE insert_table (ID INT IDENTITY(1,1), Name VARCHAR(50), Value INT);
GO

INSERT INTO insert_table (Name, Value) VALUES ('A', 10), ('B', 20), ('C', 30);
GO

DECLARE @ResultTable TABLE (NewID INT, NewName VARCHAR(50), NewValue INT);

INSERT INTO insert_table (Name, Value)
OUTPUT Inserted.ID, Inserted.Name, Inserted.Value INTO @ResultTable
SELECT Name, Value
FROM (VALUES ('D', 40), ('E', 50), ('F', 60), ('G', 70)) AS Source(Name, Value)
WHERE Value > 45;
GO

DROP TABLE insert_table;
GO

-- DELETE with OUTPUT
CREATE TABLE delete_table (id INT IDENTITY(1,1), name VARCHAR(50), Price DECIMAL(10,2));
GO

INSERT INTO delete_table (name, Price) VALUES ('Old Product 1', 99.99), ('Old Product 2', 149.99);
GO

CREATE TABLE #temp_delete_table (ID INT IDENTITY(1,1), DeletedID INT, DeletedName VARCHAR(50), DeletedPrice DECIMAL(10,2));
GO

DELETE FROM delete_table
OUTPUT Deleted.id, Deleted.name, Deleted.Price INTO #temp_delete_table
WHERE Price > 100;
GO

DROP TABLE delete_table;
DROP TABLE #temp_delete_table;
GO

-- UPDATE with OUTPUT
CREATE TABLE TestTable (ID INT, TEXTVal VARCHAR(100))
GO

INSERT INTO TestTable
VALUES (1, 'John'),
       (2, 'Jane'),
       (3, 'Bob'),
       (4, 'Alice');
GO

CREATE TABLE #TmpTable (
    c1 INT IDENTITY,
    ID_New INT,
    TEXTVal_New VARCHAR(100),
    ID_Old INT,
    TEXTVal_Old VARCHAR(100)
);
GO

UPDATE TestTable SET TEXTVal = 'NewValue'
OUTPUT Inserted.ID, Inserted.TEXTVal, Deleted.ID, Deleted.TEXTVal INTO #TmpTable WHERE ID IN (1,2)
GO

-- additional tests to prove IDENTITY_INSERT is not affected by the fix:
SET IDENTITY_INSERT #TmpTable ON
GO

UPDATE TestTable SET TEXTVal = 'NewValue'
OUTPUT Inserted.ID, Inserted.TEXTVal, Deleted.ID, Deleted.TEXTVal INTO #TmpTable WHERE ID IN (1,2)
GO

DROP TABLE TestTable;
DROP TABLE #TmpTable;
GO

-- BABEL-7402: OUTPUT ... INTO with no column reference in the OUTPUT list
CREATE TABLE babel_7402_src (a INT, b VARCHAR(10));
CREATE TABLE babel_7402_log (id INT IDENTITY(1,1), x INT, v INT);
CREATE TABLE babel_7402_log1 (x INT);
CREATE TABLE babel_7402_log_d (d DATETIME, v INT);
GO

INSERT INTO babel_7402_src VALUES (1, 'one'), (2, 'two'), (3, 'three'), (4, 'four'), (5, 'five'), (6, 'six');
GO

-- constant
DELETE FROM babel_7402_src OUTPUT 1 INTO babel_7402_log (x) WHERE a IN (1, 2);
GO

-- constant, target without column list
DELETE FROM babel_7402_src OUTPUT 10 INTO babel_7402_log1 WHERE a = 3;
GO

-- local variable
DECLARE @v INT = 42;
UPDATE babel_7402_src SET b = 'upd' OUTPUT @v INTO babel_7402_log (v) WHERE a IN (4, 5);
GO

-- function without column arguments and a local variable
DECLARE @v INT = 7;
UPDATE babel_7402_src SET b = 'upd2' OUTPUT GETDATE(), @v INTO babel_7402_log_d (d, v) WHERE a = 6;
GO

SELECT COUNT(*) AS cnt, COUNT(d) AS cnt_d, MIN(v) AS min_v FROM babel_7402_log_d;
GO

-- constant and local variable into a column list
DECLARE @v INT = 9;
INSERT INTO babel_7402_src OUTPUT 2, @v INTO babel_7402_log (x, v) VALUES (7, 'seven'), (8, 'eight');
GO

-- INSERT ... SELECT
INSERT INTO babel_7402_src OUTPUT 3 INTO babel_7402_log1 SELECT a + 10, b FROM babel_7402_src WHERE a IN (7, 8);
GO

-- table variable target
DECLARE @t TABLE (x INT);
DELETE FROM babel_7402_src OUTPUT 0 INTO @t WHERE a IN (17, 18);
UPDATE babel_7402_src SET b = 'tv' OUTPUT 5 INTO @t WHERE a = 7;
INSERT INTO babel_7402_src OUTPUT 6 INTO @t VALUES (9, 'nine');
SELECT x FROM @t ORDER BY x;
GO

-- no affected rows
DELETE FROM babel_7402_src OUTPUT 99 INTO babel_7402_log (x) WHERE a = 100;
GO

-- constant mixed with a column reference
DELETE FROM babel_7402_src OUTPUT 4, deleted.a INTO babel_7402_log (x, v) WHERE a IN (8, 9);
GO

-- control: column reference only
UPDATE babel_7402_src SET b = 'ctl' OUTPUT inserted.a INTO babel_7402_log (v) WHERE a = 4;
GO

-- procedure parameter
CREATE PROCEDURE babel_7402_proc @p INT
AS
	DELETE FROM babel_7402_src OUTPUT @p INTO babel_7402_log (v) WHERE a = 7;
GO

EXEC babel_7402_proc 77;
GO

SELECT x, v FROM babel_7402_log ORDER BY x, v;
GO

SELECT x FROM babel_7402_log1 ORDER BY x;
GO

SELECT a, b FROM babel_7402_src ORDER BY a;
GO

DROP PROCEDURE babel_7402_proc;
DROP TABLE babel_7402_src;
DROP TABLE babel_7402_log;
DROP TABLE babel_7402_log1;
DROP TABLE babel_7402_log_d;
GO

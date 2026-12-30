-- UPDATE/DELETE ... WHERE CURRENT OF: FROM and joins, cursors that are
-- refused, errors that end only the statement, cursor names, cursor copies
CREATE TABLE where_current_of_cases_t (id INT PRIMARY KEY, v INT, s INT);
INSERT INTO where_current_of_cases_t VALUES (1, 0, 0), (2, 0, 0), (3, 0, 0);
CREATE TABLE where_current_of_cases_o (id INT PRIMARY KEY, w INT);
INSERT INTO where_current_of_cases_o VALUES (1, 0), (2, 0), (3, 0);
GO

-- FROM and joins: the filter applies to the target of the statement

-- the target is an alias of the cursor's table
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
FETCH c;
UPDATE x SET v = 50 FROM where_current_of_cases_t x JOIN where_current_of_cases_o y ON x.id = y.id WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- the target is the other table of the join: not the cursor's table
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE y SET w = 99 FROM where_current_of_cases_t x JOIN where_current_of_cases_o y ON x.id = y.id WHERE CURRENT OF c;
DELETE y FROM where_current_of_cases_t x JOIN where_current_of_cases_o y ON x.id = y.id WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_o ORDER BY id;
GO

-- the cursor reads the other table of the join, which is the target
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_o ORDER BY id;
OPEN c;
FETCH c;
UPDATE y SET w = 11 FROM where_current_of_cases_t x JOIN where_current_of_cases_o y ON x.id = y.id WHERE CURRENT OF c;
FETCH c;
DELETE y FROM where_current_of_cases_t x JOIN where_current_of_cases_o y ON x.id = y.id WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_o ORDER BY id;
GO

-- self join: the row of the cursor is the row of the target, y
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
FETCH c;
UPDATE y SET s = 7 FROM where_current_of_cases_t x JOIN where_current_of_cases_t y ON y.id = x.id + 1 WHERE CURRENT OF c;
UPDATE x SET s = 8 FROM where_current_of_cases_t x JOIN where_current_of_cases_t y ON y.id = x.id + 1 WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- self join whose condition leaves out the row of the cursor: nothing
-- changes, and that is not a concurrency error
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE y SET s = 9 FROM where_current_of_cases_t x JOIN where_current_of_cases_t y ON y.id = x.id + 1 WHERE CURRENT OF c;
SELECT @@ROWCOUNT AS row_count;
DELETE y FROM where_current_of_cases_t x JOIN where_current_of_cases_t y ON y.id = x.id + 1 WHERE CURRENT OF c;
SELECT @@ROWCOUNT AS row_count;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- DELETE with FROM, the target being an alias of the cursor's table
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
FETCH c;
FETCH c;
DELETE x FROM where_current_of_cases_t x JOIN where_current_of_cases_o y ON x.id = y.id WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
INSERT INTO where_current_of_cases_t VALUES (3, 0, 0);
GO

-- cursors that cannot be used: INSENSITIVE, STATIC, FAST_FORWARD, READ_ONLY,
-- FOR READ ONLY and FOR UPDATE OF a column list
DECLARE c INSENSITIVE CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF c;
DELETE FROM where_current_of_cases_t WHERE CURRENT OF c;
GO

DECLARE c INSENSITIVE SCROLL CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF c;
GO

DECLARE c CURSOR STATIC FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF c;
GO

DECLARE c CURSOR FAST_FORWARD FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF c;
GO

DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id FOR READ ONLY;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF c;
GO

DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id FOR UPDATE OF s;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF c;
UPDATE where_current_of_cases_t SET s = 1 WHERE CURRENT OF c;
DELETE FROM where_current_of_cases_t WHERE CURRENT OF c;
GO

DECLARE @c CURSOR;
SET @c = CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id FOR READ ONLY;
OPEN @c;
FETCH @c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF @c;
GO

DECLARE @c CURSOR;
SET @c = CURSOR STATIC FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN @c;
FETCH @c;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF @c;
GO

DECLARE @c CURSOR;
SET @c = CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id FOR UPDATE OF s;
OPEN @c;
FETCH @c;
UPDATE where_current_of_cases_t SET s = 1 WHERE CURRENT OF @c;
GO

-- FOR UPDATE without a column list can be used
DECLARE @c CURSOR;
SET @c = CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id FOR UPDATE;
OPEN @c;
FETCH @c;
UPDATE where_current_of_cases_t SET s = 2 WHERE CURRENT OF @c;
GO
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id FOR UPDATE;
OPEN c;
FETCH c;
FETCH c;
UPDATE where_current_of_cases_t SET s = 3 WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
UPDATE where_current_of_cases_t SET v = 0, s = 0;
GO

-- each error ends only the statement: the next statement of the batch runs,
-- outside and inside a transaction

-- 16916: the cursor does not exist
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF where_current_of_cases_nosuch;
SELECT 'after 16916' AS next_statement, @@TRANCOUNT AS trancount;
GO
BEGIN TRANSACTION;
UPDATE where_current_of_cases_t SET v = 1 WHERE id = 1;
DELETE FROM where_current_of_cases_t WHERE CURRENT OF where_current_of_cases_nosuch;
SELECT 'after 16916' AS next_statement, @@TRANCOUNT AS trancount;
COMMIT;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- 16917: the cursor is not open
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
UPDATE where_current_of_cases_t SET v = 2 WHERE CURRENT OF c;
SELECT 'after 16917' AS next_statement, @@TRANCOUNT AS trancount;
BEGIN TRANSACTION;
UPDATE where_current_of_cases_t SET v = 2 WHERE id = 1;
UPDATE where_current_of_cases_t SET v = 2 WHERE CURRENT OF c;
SELECT 'after 16917' AS next_statement, @@TRANCOUNT AS trancount;
COMMIT;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- 16929: the cursor is read-only
DECLARE c CURSOR STATIC FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 3 WHERE CURRENT OF c;
SELECT 'after 16929' AS next_statement, @@TRANCOUNT AS trancount;
BEGIN TRANSACTION;
UPDATE where_current_of_cases_t SET v = 3 WHERE id = 1;
UPDATE where_current_of_cases_t SET v = 3 WHERE CURRENT OF c;
SELECT 'after 16929' AS next_statement, @@TRANCOUNT AS trancount;
COMMIT;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- 16930: the cursor is not on a row
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
UPDATE where_current_of_cases_t SET v = 4 WHERE CURRENT OF c;
SELECT 'after 16930' AS next_statement, @@TRANCOUNT AS trancount;
BEGIN TRANSACTION;
UPDATE where_current_of_cases_t SET v = 4 WHERE id = 1;
UPDATE where_current_of_cases_t SET v = 4 WHERE CURRENT OF c;
SELECT 'after 16930' AS next_statement, @@TRANCOUNT AS trancount;
COMMIT;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- 16932: the cursor is on another table
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_o ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET v = 5 WHERE CURRENT OF c;
SELECT 'after 16932' AS next_statement, @@TRANCOUNT AS trancount;
BEGIN TRANSACTION;
UPDATE where_current_of_cases_t SET v = 5 WHERE id = 1;
UPDATE where_current_of_cases_t SET v = 5 WHERE CURRENT OF c;
SELECT 'after 16932' AS next_statement, @@TRANCOUNT AS trancount;
COMMIT;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
GO

-- 16934: the row changed after it was fetched
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
UPDATE where_current_of_cases_t SET s = s + 1 WHERE id = 1;
UPDATE where_current_of_cases_t SET v = 6 WHERE CURRENT OF c;
SELECT 'after 16934' AS next_statement, @@TRANCOUNT AS trancount;
BEGIN TRANSACTION;
UPDATE where_current_of_cases_t SET v = 6 WHERE id = 2;
UPDATE where_current_of_cases_t SET v = 6 WHERE CURRENT OF c;
SELECT 'after 16934' AS next_statement, @@TRANCOUNT AS trancount;
COMMIT;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
UPDATE where_current_of_cases_t SET v = 0, s = 0;
GO

-- cursor names with brackets and in mixed case (brackets only in WHERE CURRENT
-- OF: DECLARE, OPEN, FETCH, CLOSE and DEALLOCATE do not accept them yet)
DECLARE Where_Current_Of_Cases_Cur CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN where_current_of_cases_cur;
FETCH WHERE_CURRENT_OF_CASES_CUR;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF [where_current_of_cases_cur];
UPDATE where_current_of_cases_t SET s = 1 WHERE CURRENT OF Where_Current_Of_Cases_Cur;
FETCH where_current_of_CASES_cur;
DELETE FROM where_current_of_cases_t WHERE CURRENT OF [WHERE_current_of_cases_CUR];
CLOSE where_current_of_cases_cur;
DEALLOCATE where_current_of_cases_cur;
SELECT * FROM where_current_of_cases_t ORDER BY id;
INSERT INTO where_current_of_cases_t VALUES (2, 0, 0);
UPDATE where_current_of_cases_t SET v = 0, s = 0;
GO

DECLARE @Where_Current_Of_Cases_Var CURSOR;
SET @where_current_of_cases_var = CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN @WHERE_CURRENT_OF_CASES_VAR;
FETCH @where_current_of_cases_var;
UPDATE where_current_of_cases_t SET v = 2 WHERE CURRENT OF @Where_Current_Of_Cases_Var;
SELECT * FROM where_current_of_cases_t ORDER BY id;
UPDATE where_current_of_cases_t SET v = 0;
GO

-- two names for the same cursor: only the variable that opened the cursor
-- may be used in WHERE CURRENT OF, and a FETCH through the other one moves the
-- cursor away from the row the first one keeps
DECLARE @c CURSOR, @c2 CURSOR;
SET @c = CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN @c;
FETCH @c;
SET @c2 = @c;
FETCH @c2;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF @c2;
DELETE FROM where_current_of_cases_t WHERE CURRENT OF @c2;
UPDATE where_current_of_cases_t SET v = 2 WHERE CURRENT OF @c;
FETCH @c;
UPDATE where_current_of_cases_t SET v = 3 WHERE CURRENT OF @c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
UPDATE where_current_of_cases_t SET v = 0;
GO

DECLARE @v CURSOR;
DECLARE c CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN c;
FETCH c;
SET @v = c;
FETCH @v;
UPDATE where_current_of_cases_t SET v = 1 WHERE CURRENT OF @v;
FETCH c;
UPDATE where_current_of_cases_t SET v = 2 WHERE CURRENT OF c;
CLOSE c;
DEALLOCATE c;
SELECT * FROM where_current_of_cases_t ORDER BY id;
UPDATE where_current_of_cases_t SET v = 0;
GO

-- a copy of a cursor that is not used by WHERE CURRENT OF is not affected
DECLARE @c CURSOR, @c2 CURSOR;
SET @c = CURSOR FOR SELECT id FROM where_current_of_cases_t ORDER BY id;
OPEN @c;
FETCH @c;
SET @c2 = @c;
FETCH @c2;
FETCH @c;
CLOSE @c;
DEALLOCATE @c;
GO

DROP TABLE where_current_of_cases_t;
DROP TABLE where_current_of_cases_o;
GO

CREATE TABLE he1a944_t1 (c1 int)
GO
INSERT INTO he1a944_t1(c1) VALUES(1), (3), (4), (257)
GO

CREATE TABLE he1a944_t2 (c1 int)
GO

CREATE PROC he1a944_p1
@limit int
AS
    SELECT * FROM he1a944_t1 WHERE c1 <= @limit
GO

INSERT INTO he1a944_t2(c1)
EXEC('EXEC he1a944_p1 1000000')
GO

SELECT * FROM he1a944_t2;
GO

-- Test more than one level of nested EXEC
CREATE PROC he1a944_p2
@limit int
AS
	EXEC he1a944_p1 @limit
GO

INSERT INTO he1a944_t2(c1)
EXEC('EXEC he1a944_p2 1000000')
GO

SELECT * from he1a944_t2;
GO

-- Cleanup
DROP TABLE he1a944_t1
GO
DROP TABLE he1a944_t2
GO
DROP PROC he1a944_p1
GO
DROP PROC he1a944_p2
GO

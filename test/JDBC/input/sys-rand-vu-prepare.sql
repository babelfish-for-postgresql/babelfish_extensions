-- Objects that depend on sys.rand() / sys.rand(int), created on the base
-- version so that the upgrade (which replaces sys.rand() with a C function)
-- can be verified to keep them working.
CREATE TABLE sys_rand_vu_prepare_t1 (id INT PRIMARY KEY)
GO

INSERT INTO sys_rand_vu_prepare_t1 VALUES (1), (2), (3), (4), (5)
GO

CREATE TABLE sys_rand_vu_prepare_log (iter INT, val FLOAT)
GO

-- View that calls RAND() once per row
CREATE VIEW sys_rand_vu_prepare_v1 AS
    SELECT id, RAND() AS r FROM sys_rand_vu_prepare_t1
GO

-- Procedure: seed once, then call RAND() in a loop. With a fixed seed the
-- sequence is deterministic, so the logged values must not change across
-- the upgrade.
CREATE PROCEDURE sys_rand_vu_prepare_p1 @seed INT, @n INT
AS
BEGIN
    DECLARE @i INT = 1
    DECLARE @r FLOAT
    DELETE FROM sys_rand_vu_prepare_log
    SET @r = RAND(@seed)
    INSERT INTO sys_rand_vu_prepare_log VALUES (0, @r)
    WHILE @i <= @n
    BEGIN
        SET @r = RAND()
        INSERT INTO sys_rand_vu_prepare_log VALUES (@i, @r)
        SET @i = @i + 1
    END
END
GO

-- Procedure: RAND() in a loop without a seed; every value must be in [0,1)
CREATE PROCEDURE sys_rand_vu_prepare_p2 @n INT, @bad INT OUTPUT
AS
BEGIN
    DECLARE @i INT = 1
    DECLARE @r FLOAT
    SET @bad = 0
    WHILE @i <= @n
    BEGIN
        SET @r = RAND()
        IF @r < 0 OR @r >= 1 SET @bad = @bad + 1
        SET @i = @i + 1
    END
END
GO

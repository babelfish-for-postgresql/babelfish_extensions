-- Procedures used to verify that the plan of an EXEC statement is kept and
-- reused across executions in a nonatomic context (batches, procedures,
-- triggers), including when the called procedure ends the transaction.
CREATE TABLE exec_plan_cache_vu_prepare_t1 (id INT, v INT)
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_inner @a INT, @b INT OUTPUT
AS
BEGIN
    SET @b = @a * 2
    INSERT INTO exec_plan_cache_vu_prepare_t1 VALUES (@a, @b)
    RETURN @a + 1
END
GO

-- EXEC in a loop inside a procedure, with OUTPUT and return code
CREATE PROCEDURE exec_plan_cache_vu_prepare_loop @n INT
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 1, @out INT, @rc INT, @sum INT = 0
    WHILE @i <= @n
    BEGIN
        EXEC @rc = exec_plan_cache_vu_prepare_inner @i, @out OUTPUT
        SET @sum = @sum + @out + @rc
        SET @i = @i + 1
    END
    SELECT @sum AS sum_out_plus_rc, (SELECT COUNT(*) FROM exec_plan_cache_vu_prepare_t1) AS rows_inserted
END
GO

-- Callee commits the caller's transaction and starts a new one
CREATE PROCEDURE exec_plan_cache_vu_prepare_commit @a INT
AS
BEGIN
    INSERT INTO exec_plan_cache_vu_prepare_t1 VALUES (@a, -1)
    COMMIT
    BEGIN TRAN
    INSERT INTO exec_plan_cache_vu_prepare_t1 VALUES (@a, -2)
END
GO

-- Caller EXECs the committing procedure repeatedly from a loop
CREATE PROCEDURE exec_plan_cache_vu_prepare_commit_loop @n INT
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 1
    WHILE @i <= @n
    BEGIN
        BEGIN TRAN
        EXEC exec_plan_cache_vu_prepare_commit @i
        ROLLBACK
        SET @i = @i + 1
    END
END
GO

-- Callee raises an error on even input
CREATE PROCEDURE exec_plan_cache_vu_prepare_fail @a INT
AS
BEGIN
    IF @a % 2 = 0 RAISERROR('even input', 16, 1)
    INSERT INTO exec_plan_cache_vu_prepare_t1 VALUES (@a, 0)
END
GO

-- Nested procedures with OUTPUT parameters
CREATE PROCEDURE exec_plan_cache_vu_prepare_l3 @x INT OUTPUT
AS
    SET @x = @x + 1
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_l2 @x INT OUTPUT
AS
BEGIN
    EXEC exec_plan_cache_vu_prepare_l3 @x OUTPUT
    EXEC exec_plan_cache_vu_prepare_l3 @x OUTPUT
END
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_l1 @x INT OUTPUT
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 0
    WHILE @i < 10
    BEGIN
        EXEC exec_plan_cache_vu_prepare_l2 @x OUTPUT
        SET @i = @i + 1
    END
END
GO

-- Callee that will be redefined between two EXECs of the same caller
CREATE PROCEDURE exec_plan_cache_vu_prepare_ver
AS
    SELECT 'v1' AS ver
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_call_ver
AS
    EXEC exec_plan_cache_vu_prepare_ver
GO

-- Callee whose OUTPUT parameter layout will change between two EXECs of the
-- same caller
CREATE PROCEDURE exec_plan_cache_vu_prepare_sig @a INT, @b INT OUTPUT
AS
    SET @b = @a + 1
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_call_sig
AS
BEGIN
    DECLARE @a INT = 10, @b INT = -1
    EXEC exec_plan_cache_vu_prepare_sig @a, @b OUTPUT
    SELECT @a AS a, @b AS b
END
GO

-- Callee that reports the plan_cache_mode it runs under; it is redefined
-- WITH RECOMPILE in the verify step (RECOMPILE needs 16.4 or later, so the
-- RECOMPILE objects themselves are created there, on the target version)
CREATE PROCEDURE exec_plan_cache_vu_prepare_plain
AS
    SELECT CAST(current_setting('plan_cache_mode') AS VARCHAR(30)) AS plan_cache_mode_in_callee
GO

-- plain caller of a plain callee; the callee is later redefined WITH RECOMPILE
CREATE PROCEDURE exec_plan_cache_vu_prepare_call_plain
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 0
    WHILE @i < 3
    BEGIN
        EXEC exec_plan_cache_vu_prepare_plain
        SET @i = @i + 1
    END
END
GO

-- Scalar function executed with EXEC @rc = func, in a loop inside a procedure
CREATE FUNCTION exec_plan_cache_vu_prepare_f1 (@a INT)
RETURNS INT
AS
BEGIN
    RETURN @a + 1
END
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_call_func
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 1, @rc INT, @sum INT = 0
    WHILE @i <= 10
    BEGIN
        EXEC @rc = exec_plan_cache_vu_prepare_f1 @i
        SET @sum = @sum + @rc
        SET @i = @i + 1
    END
    SELECT @sum AS sum_rc
END
GO

-- INSERT ... EXEC in a loop inside a procedure
CREATE TABLE exec_plan_cache_vu_prepare_t3 (id INT, v INT)
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_rows @n INT
AS
    SELECT @n AS id, @n * 2 AS v
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_call_insert_exec @n INT
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 1
    WHILE @i <= @n
    BEGIN
        INSERT INTO exec_plan_cache_vu_prepare_t3 EXEC exec_plan_cache_vu_prepare_rows @i
        SET @i = @i + 1
    END
END
GO

-- Ownership chaining: a login with EXECUTE on the outer procedure only
CREATE LOGIN exec_plan_cache_vu_prepare_login WITH PASSWORD = '12345678'
GO
CREATE USER exec_plan_cache_vu_prepare_user FOR LOGIN exec_plan_cache_vu_prepare_login
GO
CREATE PROCEDURE exec_plan_cache_vu_prepare_chain_inner
AS
    SELECT COUNT(*) AS cnt FROM exec_plan_cache_vu_prepare_t1
GO
CREATE PROCEDURE exec_plan_cache_vu_prepare_chain_outer
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 0
    WHILE @i < 3
    BEGIN
        EXEC exec_plan_cache_vu_prepare_chain_inner
        SET @i = @i + 1
    END
END
GO
GRANT EXECUTE ON exec_plan_cache_vu_prepare_chain_outer TO exec_plan_cache_vu_prepare_user
GO
-- Same, with parameters and an OUTPUT parameter on the inner EXEC
CREATE PROCEDURE exec_plan_cache_vu_prepare_chain_inner2 @a INT, @b INT OUTPUT
AS
    SET @b = @a * 2
GO
CREATE PROCEDURE exec_plan_cache_vu_prepare_chain_outer2
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @i INT = 1, @o INT, @s INT = 0
    WHILE @i <= 3
    BEGIN
        EXEC exec_plan_cache_vu_prepare_chain_inner2 @i, @o OUTPUT
        SET @s = @s + @o
        SET @i = @i + 1
    END
    SELECT @s AS sum_out
END
GO
GRANT EXECUTE ON exec_plan_cache_vu_prepare_chain_outer2 TO exec_plan_cache_vu_prepare_user
GO
-- Recursive procedure whose EXEC has an OUTPUT parameter
CREATE PROCEDURE exec_plan_cache_vu_prepare_rec @n INT, @acc INT OUTPUT
AS
BEGIN
    IF @n <= 0
    BEGIN
        SET @acc = 0
        RETURN
    END
    DECLARE @sub INT, @m INT = @n - 1
    EXEC exec_plan_cache_vu_prepare_rec @m, @sub OUTPUT
    SET @acc = @sub + @n
END
GO

-- Trigger that EXECs a procedure for each statement
CREATE TABLE exec_plan_cache_vu_prepare_t2 (id INT)
GO

CREATE PROCEDURE exec_plan_cache_vu_prepare_from_trigger @a INT
AS
    INSERT INTO exec_plan_cache_vu_prepare_t1 VALUES (@a, 100)
GO

CREATE TRIGGER exec_plan_cache_vu_prepare_trg ON exec_plan_cache_vu_prepare_t2 AFTER INSERT
AS
BEGIN
    DECLARE @id INT
    SELECT @id = MAX(id) FROM inserted
    EXEC exec_plan_cache_vu_prepare_from_trigger @id
END
GO

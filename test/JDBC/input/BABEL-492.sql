-- Test for functions/procedures with multiple definitions
-- Datatype mismatch
SELECT exp(cast(12 AS BINARY));
GO

-- Multiple procedures with same name and equal number of parameters
CREATE PROC h60e64d_p492 @a INT, @b FLOAT AS
SELECT @a, @b;
GO

EXEC h60e64d_p492 4;
GO

DROP PROC h60e64d_p492(INT, FLOAT);
GO

-- Procedures with different number of parameters
CREATE PROC h60e64d_p492 @a INT AS -- Accepts 1 parameter
SELECT @a;
GO

EXEC h60e64d_p492 1, 2; -- 2 arguments supplied
GO

DROP PROC h60e64d_p492(INT);
GO

-- Test for unique functions/procedures (Only one definition exists)
-- Procedure with no parameters
CREATE PROC h60e64d_p492 AS
SELECT 1;
GO

EXEC h60e64d_p492 2, 3; -- Supply arguments to procedure with no parameters
GO

DROP PROC h60e64d_p492;
GO

-- Some parameters not specified.
CREATE PROC h60e64d_p492 @a INT, @b FLOAT, @c DECIMAL AS
SELECT @a, @b, @c;
GO

EXEC h60e64d_p492 1, 2; -- Only positional arguments
GO

EXEC h60e64d_p492 @b=2, @a=1; -- Only named arguments
GO

EXEC h60e64d_p492 1, @c=3; -- Mixed positional and named arguments
GO

EXEC h60e64d_p492 1, @x=2, @y=3; -- Unknown non-default argument names
GO

EXEC h60e64d_p492 1, 2, 3, 4; -- Supply arguments more than the procedure expects
GO

DROP PROC h60e64d_p492;
GO

-- Procedure with default parameters.
CREATE PROC h60e64d_p492 @a INT, @b FLOAT, @c INT = 3 AS
SELECT @a, @b, @c;
GO

EXEC h60e64d_p492 1, 2, 3; -- Valid call
GO

EXEC h60e64d_p492 1, 2, @x=5; -- Unknown default argument name
GO

DECLARE @var DATETIME2;
SET @var= GETDATE();
EXEC h60e64d_p492 1, @var; -- Invalid datatype
GO

DROP PROC h60e64d_p492;
GO
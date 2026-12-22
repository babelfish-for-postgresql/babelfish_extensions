USE master;
GO

CREATE SCHEMA h6bee26_test
GO

CREATE TABLE h6bee26_t (a int)
GO

CREATE PROCEDURE h6bee26_foo AS SELECT 1
GO

CREATE PROCEDURE h6bee26_test.h6bee26_bar AS SELECT 2
GO

SELECT * FROM h6bee26_t
GO

SELECT * FROM ..h6bee26_t
GO

SELECT * FROM master..h6bee26_t
GO

SELECT * FROM .fake_schema.h6bee26_t
GO

EXEC h6bee26_test.h6bee26_bar
GO

EXEC .h6bee26_test.h6bee26_bar
GO

EXEC master..h6bee26_bar
GO

EXEC ..h6bee26_bar
GO

EXEC h6bee26_foo
GO

EXEC ..h6bee26_foo
GO

EXEC master..h6bee26_foo
GO

EXEC .schema.h6bee26_foo
GO

DROP TABLE h6bee26_t
GO

DROP PROCEDURE h6bee26_foo
GO

DROP PROCEDURE h6bee26_test.h6bee26_bar
GO

DROP SCHEMA h6bee26_test
GO


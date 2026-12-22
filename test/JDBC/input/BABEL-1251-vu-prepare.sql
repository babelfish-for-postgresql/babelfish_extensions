CREATE SCHEMA babel_1251_vu_prepare;
GO

-- Test id as second column
CREATE TABLE babel_1251_vu_prepare.h0a0c6e_t1(col1 INT, id INT IDENTITY(1, 1) NOT NULL);
go

CREATE TABLE babel_1251_vu_prepare.h0a0c6e_t2(col1 VARCHAR(32), id INT IDENTITY(1, -1), col2 INT);
go

CREATE TABLE babel_1251_vu_prepare.h0a0c6e_t3(col1 VARCHAR(32), col2 INT, id INT IDENTITY);
go
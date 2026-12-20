-- tsql
USE master
GO

CREATE TABLE sp_rename_vu_table1(sp_rename_vu_t1_col1 int, sp_rename_vu_t1_col2 int);
GO

CREATE TABLE sp_rename_vu_table2(sp_rename_vu_t2_col1 int, sp_rename_vu_t2_col2 int);
GO

SET quoted_identifier ON
GO

CREATE TABLE sp_rename_vu_table_delim("sp_rename_vu_td1_col1" int, [sp_rename_vu_td1_col2] int);
GO

CREATE SCHEMA sp_rename_vu_schema1;
GO

CREATE TABLE sp_rename_vu_schema1.sp_rename_vu_table1(sp_rename_vu_s1_t1_col1 int, sp_rename_vu_s1_t1_col2 int);
GO

CREATE TABLE sp_rename_vu_schema1.sp_rename_vu_table2(sp_rename_vu_s1_t2_col1 int, sp_rename_vu_s1_t2_col2 int);
GO

CREATE VIEW sp_rename_vu_view1 as SELECT sp_rename_vu_t1_col1 FROM sp_rename_vu_table1;
GO

CREATE VIEW sp_rename_vu_schema1.sp_rename_vu_view1 as SELECT sp_rename_vu_s1_t1_col1 FROM sp_rename_vu_table1;
GO

CREATE PROCEDURE sp_rename_vu_proc1
AS
SELECT 1;
GO

CREATE PROCEDURE sp_rename_vu_schema1.sp_rename_vu_proc2
AS
SELECT 1;
GO

CREATE FUNCTION sp_rename_vu_func1() 
RETURNS INT
AS 
BEGIN
    RETURN 1;
END
GO

CREATE FUNCTION sp_rename_vu_func2(@id INT) 
RETURNS INT
AS 
BEGIN
    RETURN 1;
END
GO

CREATE FUNCTION sp_rename_vu_schema1.sp_rename_vu_func3(@id INT) 
RETURNS INT
AS 
BEGIN
    RETURN 1;
END
GO

CREATE SEQUENCE sp_rename_vu_seq1 
START WITH 1  
INCREMENT BY 1;  
GO

CREATE SEQUENCE sp_rename_vu_schema1.sp_rename_vu_seq1 
START WITH 1  
INCREMENT BY 1;  
GO

CREATE SEQUENCE sp_rename_vu_seq2
START WITH 1  
INCREMENT BY 1;  
GO

CREATE TRIGGER sp_rename_vu_trig1 ON sp_rename_vu_table2 
AFTER INSERT, UPDATE AS 
RAISERROR ('Testing sp_rename trigger', 16, 10);
GO

CREATE TRIGGER sp_rename_vu_schema1.sp_rename_vu_trig1 ON sp_rename_vu_schema1.sp_rename_vu_table2 
AFTER INSERT, UPDATE AS 
RAISERROR ('Testing sp_rename trigger', 16, 10);
GO

CREATE TYPE sp_rename_vu_tabletype1 AS TABLE(a int);
GO

CREATE TYPE sp_rename_vu_schema1.sp_rename_vu_tabletype1 AS TABLE(a int);
GO

CREATE TYPE sp_rename_vu_alias1 FROM VARCHAR(11) NOT NULL;
GO

CREATE TYPE sp_rename_vu_schema1.sp_rename_vu_alias1 FROM VARCHAR(11) NOT NULL;
GO

-- Dependency test for function babelfish_split_identifier
-- Create a view which depends upon babelfish_split_identifier function only
-- if the function exists.
IF OBJECT_ID('sys.babelfish_split_identifier') IS NOT NULL
BEGIN
    EXEC sp_executesql N'
        CREATE VIEW babelfish_split_identifier_view AS SELECT * FROM sys.babelfish_split_identifier(''ABC.DEF.GHI'')';
END
GO

-- CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE constraints created here (before
-- an upgrade) are renamed in the verify step. Column-level names are used
-- because no older version hashed them; names of 64 bytes or more are created
-- in the verify step, as older versions stored them truncated. The UNIQUE
-- column is NOT NULL because older versions reject a nullable UNIQUE column.
CREATE SCHEMA sprn6257_s;
GO

CREATE TABLE sprn6257_p (
    a INT CONSTRAINT sprn6257_pk PRIMARY KEY,
    b INT NOT NULL CONSTRAINT sprn6257_uq UNIQUE,
    c INT CONSTRAINT sprn6257_ck CHECK (c > 0));
GO

CREATE TABLE sprn6257_f (
    a INT CONSTRAINT sprn6257_fk REFERENCES sprn6257_p(a),
    b INT CONSTRAINT sprn6257_ck2 CHECK (b > 0));
GO

CREATE TABLE sprn6257_s.sprn6257_st (
    a INT CONSTRAINT sprn6257_s_pk PRIMARY KEY,
    b INT CONSTRAINT sprn6257_s_ck CHECK (b > 0),
    c INT CONSTRAINT sprn6257_s_df DEFAULT 0);
GO

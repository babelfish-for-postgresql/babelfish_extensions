-- sla 700000

-- tsql

USE master
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

EXEC sp_rename 'sp_rename_vu_table1', 'sp_rename_vu_table1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_table2', 'sp_rename_vu_table2_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_view1', 'sp_rename_vu_view1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_view1', 'sp_rename_vu_view1_new2', 'OBJECT';
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_view1_new2', 'sp_rename_vu_view1_new', 'OBJECT';
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

SELECT ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME, ROUTINE_TYPE 
FROM information_schema.routines WHERE ROUTINE_NAME LIKE '%sp_rename_vu%' 
ORDER BY ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME
GO

SELECT nspname, funcname, orig_name, funcsignature 
FROM sys.babelfish_function_ext WHERE funcname LIKE '%sp_rename_vu%'
ORDER BY nspname, funcname, orig_name, funcsignature
GO

EXEC sp_rename 'sp_rename_vu_proc1', 'sp_rename_vu_proc1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_func1', 'sp_rename_vu_func1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_proc2', 'sp_rename_vu_proc2_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_func3', 'sp_rename_vu_func3_new', 'OBJECT';
GO

SELECT ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME, ROUTINE_TYPE 
FROM information_schema.routines WHERE ROUTINE_NAME LIKE '%sp_rename_vu%'
ORDER BY ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME
GO

SELECT nspname, funcname, orig_name, funcsignature 
FROM sys.babelfish_function_ext WHERE funcname LIKE '%sp_rename_vu%' 
ORDER BY nspname, funcname, orig_name, funcsignature
GO

-- Null input for objname
SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

EXEC sp_rename NULL, 'sp_rename_vu_view1_new', 'OBJECT';
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO


-- Null input for newname: error, requiring input for newname
EXEC sp_rename 'sp_rename_vu_view1_new', NULL, 'OBJECT';
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

EXEC sp_rename 'sp_rename_vu_view1_new', 'sp_rename_vu_view1', 'OBJECT';
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

-- Non-matching objname input
EXEC sp_rename 'aaaa', 'sp_rename_vu_view1', 'OBJECT';
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO


-- Non-matching objtype input: error, objtype not supported
EXEC sp_rename 'sp_rename_vu_view1_new', 'sp_rename_vu_view1', 'AAAA';
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

-- case-insensitive
EXEC sp_rename 'SP_RENAME_vu_table1_new', 'sp_rename_vu_table1_case_insensitive1', 'OBJECT';
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

EXEC sp_rename 'sp_rename_vu_table1_case_insensitive1', 'SP_RENAME_vu_TABLE1_case_insensitive2', 'OBJECT';
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

EXEC sp_rename 'sp_rename_vu_view1', 'sp_REName_vu_view1_CASE_insensitive1', 'OBJECT';
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

-- Null input for objtype: looked up as an object (or table.column) in the
-- default schema; this view is in another schema, so 15225
EXEC sp_rename 'sp_rename_vu_view1_new', 'sp_rename_vu_view1';
GO

-- When objname input is in db.schema.subname format
EXEC sp_rename 'master.dbo.sp_rename_vu_view1_case_insensitive1', 'sp_rename_vu_view1', 'OBJECT';
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

SELECT schema_name, object_name 
FROM sys.babelfish_view_def WHERE object_name LIKE '%sp_rename_vu%' 
ORDER BY schema_name, object_name
GO

-- When objname input is in more than 3 part format(db.schema.subname): Error
EXEC sp_rename 'master.dbo.dbo2.sp_rename_vu_view1', 'sp_rename_vu_view12', 'OBJECT';
GO

-- checking if procedure/function orig_names are updated correctly
EXEC sp_rename 'sp_rename_vu_func2', 'sp_rename_vu_FUNC2_neW', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_proc1_new', 'sp_rename_vu_PRoc1_new2', 'OBJECT';
GO

SELECT nspname, funcname, orig_name, funcsignature 
FROM sys.babelfish_function_ext WHERE funcname LIKE '%sp_rename_vu%' 
ORDER BY nspname, funcname, orig_name, funcsignature
GO

-- SEQUENCE
SELECT SEQUENCE_CATALOG, SEQUENCE_SCHEMA, SEQUENCE_NAME 
FROM information_schema.sequences WHERE SEQUENCE_NAME LIKE '%sp_rename_vu%' 
ORDER BY SEQUENCE_CATALOG, SEQUENCE_SCHEMA, SEQUENCE_NAME
GO

EXEC sp_rename 'sp_rename_vu_seq1', 'sp_rename_vu_seq1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_seq1', 'sp_rename_vu_seq1_new2', 'OBJECT';
GO

SELECT SEQUENCE_CATALOG, SEQUENCE_SCHEMA, SEQUENCE_NAME 
FROM information_schema.sequences WHERE SEQUENCE_NAME LIKE '%sp_rename_vu%' 
ORDER BY SEQUENCE_CATALOG, SEQUENCE_SCHEMA, SEQUENCE_NAME
GO

-- Trigger
SELECT name, parent_class
FROM sys.triggers WHERE name LIKE '%sp_rename_vu%' 
ORDER BY parent_class, name
GO

SELECT nspname, funcname, orig_name, funcsignature 
FROM sys.babelfish_function_ext WHERE funcname LIKE '%sp_rename_vu%' 
ORDER BY nspname, funcname, orig_name, funcsignature
GO

INSERT INTO sp_rename_vu_table2(sp_rename_vu_t2_col1, sp_rename_vu_t2_col2) VALUES (1, 2);
GO

EXEC sp_rename 'sp_rename_vu_trig1', 'sp_rename_vu_trig1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_trig1', 'sp_rename_vu_trig1_schema1_new', 'OBJECT';
GO

SELECT name, parent_class
FROM sys.triggers WHERE name LIKE '%sp_rename_vu%' 
ORDER BY parent_class, name
GO

SELECT nspname, funcname, orig_name, funcsignature 
FROM sys.babelfish_function_ext WHERE funcname LIKE '%sp_rename_vu%' 
ORDER BY nspname, funcname, orig_name, funcsignature
GO

INSERT INTO sp_rename_vu_table2(sp_rename_vu_t2_col1, sp_rename_vu_t2_col2) VALUES (1, 2);
GO

-- Table Type
SELECT name FROM sys.table_types
WHERE name LIKE '%sp_rename_vu%' 
ORDER BY schema_id, type_table_object_id, name;
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

EXEC sp_rename 'sp_rename_vu_tabletype1', 'sp_rename_vu_tabletype1_new', 'OBJECT';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_tabletype1', 'sp_rename_vu_tabletype1_schema1_new', 'OBJECT';
GO

SELECT name FROM sys.table_types
WHERE name LIKE '%sp_rename_vu%' 
ORDER BY schema_id, type_table_object_id, name;
GO

SELECT * FROM information_schema.tables WHERE TABLE_NAME LIKE '%sp_rename_vu%' 
ORDER BY TABLE_CATALOG, TABLE_SCHEMA, TABLE_NAME
GO

-- Column
EXEC sp_rename 'sp_rename_vu_table1_case_insensitive2', 'sp_rename_vu_table1', 'OBJECT';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table1' 
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

EXEC sp_rename 'sp_rename_vu_table1.sp_rename_vu_t1_col1', 'sp_rename_vu_t1_col1_new', 'COLUMN';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table1' 
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

INSERT INTO sp_rename_vu_table1(sp_rename_vu_t1_col1_new) VALUES (10);
GO

SELECT sp_rename_vu_t1_col1_new from sp_rename_vu_table1;
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table2_new'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_table2_new.sp_rename_vu_s1_t2_col1', 'sp_rename_vu_s1_t2_col1_new', 'COLUMN';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table2_new'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

-- COLUMN: error-case
EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_table2_new.sp_rename_vu_s1_t2_wrong_col', 'sp_rename_vu_s1_t2_col1_new', 'COLUMN';
GO

-- COLUMN: delimited identifer
SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table_delim'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

EXEC sp_rename 'sp_rename_vu_table_delim."sp_rename_vu_td1_col1"', 'sp_rename_vu_td1_col1_new', 'COLUMN';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table_delim'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

EXEC sp_rename 'sp_rename_vu_table_delim.[sp_rename_vu_td1_col1_new]', '[sp_rename_vu_td1_col1_new]', 'COLUMN';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table_delim'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

EXEC sp_rename 'sp_rename_vu_table_delim."[sp_rename_vu_td1_col1_new]"', '[SP_rename_vu_td1_col1_MIXED]', 'COLUMN';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table_delim'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

EXEC sp_rename 'sp_rename_vu_table_delim."[SP_rename_vu_td1_col1_MIXED]"', '[  SP_rename_vu_td1_col1_MIXED_spaces   ]', 'COLUMN';
GO

SELECT COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME 
FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_NAME = 'sp_rename_vu_table_delim'
ORDER BY COLUMN_NAME, TABLE_SCHEMA, TABLE_NAME;
GO

SET quoted_identifier OFF
GO

-- USERDATATYPE
SELECT t1.name, s1.name
FROM sys.types t1 INNER JOIN sys.schemas s1 ON t1.schema_id = s1.schema_id 
WHERE t1.is_user_defined = 1 AND t1.name LIKE '%sp_rename_vu%'
ORDER BY t1.name, s1.name;
GO

CREATE TABLE sp_rename_vu_alias1_table1(col1 sp_rename_vu_alias1);
GO

EXEC sp_rename 'sp_rename_vu_alias1', 'sp_rename_vu_alias2', 'USERDATATYPE';
GO

EXEC sp_rename 'sp_rename_vu_schema1.sp_rename_vu_alias1', 'sp_rename_vu_alias2', 'USERDATATYPE';
GO

SELECT t1.name, s1.name
FROM sys.types t1 INNER JOIN sys.schemas s1 ON t1.schema_id = s1.schema_id 
WHERE t1.is_user_defined = 1 AND t1.name LIKE '%sp_rename_vu%'
ORDER BY t1.name, s1.name;
GO

CREATE TABLE sp_rename_vu_alias1_table2(col1 sp_rename_vu_alias1);
GO

CREATE TABLE sp_rename_vu_alias1_table2(col1 sp_rename_vu_alias2);
GO

INSERT INTO sp_rename_vu_alias1_table1(col1) VALUES ('abc');
GO

INSERT INTO sp_rename_vu_alias1_table2(col1) VALUES ('abcd');
GO

SELECT * FROM sp_rename_vu_alias1_table1;
GO

SELECT * FROM sp_rename_vu_alias1_table2;
GO

-- Helper Function
DECLARE @sp_rename_helperfunc_out1 nvarchar(776);
DECLARE @sp_rename_helperfunc_out2 nvarchar(776);
DECLARE @sp_rename_helperfunc_out3 nvarchar(776);
DECLARE @sp_rename_helperfunc_out4 nvarchar(776);
EXEC sys.babelfish_sp_rename_word_parse 'sp_rename_vu_schema1.sp_rename_vu_table2_new.sp_rename_vu_s1_t2_col1_new', 'COLUMN', @sp_rename_helperfunc_out1 OUT, @sp_rename_helperfunc_out2 OUT, @sp_rename_helperfunc_out3 OUT, @sp_rename_helperfunc_out4 OUT;
SELECT @sp_rename_helperfunc_out1, @sp_rename_helperfunc_out2, @sp_rename_helperfunc_out3, @sp_rename_helperfunc_out4;
GO

-- ****Given objtype is valid but not supported yet****
-- Index
EXEC sp_rename N'sp_rename_vu_index1', N'sp_rename_vu_index2', N'INDEX';
GO

-- create index with len
CREATE INDEX sp_rename_indexnamegreaterthan64abcdefghijklmnopqrstuvwxyzabcdefghi ON sp_rename_vu_table1(sp_rename_vu_t1_col1_new);
GO

EXEC sp_rename 'sp_rename_vu_table1.sp_rename_indexnamegreaterthan64abcdefghijklmnopqrstuvwxyzabcdefghi',
        'sp_rename_indexnamegreaterthan64abcdefghijklmnopqrstuvwxyzabcdefghijkl', 'INDEX';
GO

SELECT name FROM sys.indexes WHERE name like 'sp_rename_indexnamegreaterthan64%';
GO

DROP INDEX sp_rename_indexnamegreaterthan64abcdefghijklmnopqrstuvwxyzabcdefghijkl ON sp_rename_vu_table1;
GO

-- Statistics
EXEC sp_rename 'sp_rename_vu_stat1', 'sp_rename_vu_stat2', 'STATISTICS';
GO

IF OBJECT_ID('babelfish_split_identifier_view') IS NULL
BEGIN
    EXEC sp_executesql N'
        CREATE VIEW babelfish_split_identifier_view AS SELECT * FROM sys.babelfish_split_identifier(''ABC.DEF.GHI'')';
END
GO

SELECT * FROM babelfish_split_identifier_view;
GO

-- ****CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE constraints****
-- Constraints from the prepare step (created before an upgrade in the upgrade tests)
EXEC sp_rename 'sprn6257_ck', 'sprn6257_ck_new', 'OBJECT';
GO

EXEC sp_rename 'dbo.sprn6257_fk', 'sprn6257_fk_new', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_pk_new', 'OBJECT';
GO

EXEC sp_rename 'dbo.sprn6257_uq', 'sprn6257_uq_new', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE name LIKE 'sprn6257%' AND type IN ('C', 'F', 'PK', 'UQ') ORDER BY name;
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

SELECT name, OBJECT_NAME(parent_object_id), OBJECT_NAME(referenced_object_id) FROM sys.foreign_keys WHERE name LIKE 'sprn6257%' ORDER BY 1;
GO

SELECT name, type FROM sys.key_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY name;
GO

-- the backing indexes of the PK and UQ are renamed too
SELECT name, is_primary_key, is_unique_constraint FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p') AND name IS NOT NULL ORDER BY name;
GO

SELECT CASE WHEN OBJECT_ID('sprn6257_ck_new') IS NOT NULL THEN 'new found' END,
       CASE WHEN OBJECT_ID('sprn6257_ck') IS NULL THEN 'old gone' END,
       CASE WHEN OBJECT_ID('dbo.sprn6257_pk_new', 'PK') IS NOT NULL THEN 'new found' END,
       CASE WHEN OBJECT_ID('dbo.sprn6257_pk', 'PK') IS NULL THEN 'old gone' END;
GO

-- the renamed constraints are still enforced, under their new names
INSERT INTO sprn6257_p VALUES (1, 1, 0);
GO

INSERT INTO sprn6257_f VALUES (2, 1);
GO

-- case-insensitive @objname; rename back
EXEC sp_rename 'DBO.SPRN6257_CK_NEW', 'sprn6257_ck', 'OBJECT';
GO

EXEC sp_rename 'Sprn6257_Fk_New', 'sprn6257_fk', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_PK_NEW', 'sprn6257_pk', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_uq_new', 'sprn6257_uq', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE name LIKE 'sprn6257%' AND type IN ('C', 'F', 'PK', 'UQ') ORDER BY name;
GO

-- a rename that only changes the case is allowed; like CREATE, short names
-- show in lower case
EXEC sp_rename 'sprn6257_pk', 'SPRN6257_PK', 'OBJECT';
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p') AND is_primary_key = 1 ORDER BY 1;
GO

-- a PK/UQ renamed to a mixed-case name keeps its name when the table is renamed
EXEC sp_rename 'sprn6257_uq', 'Sprn6257_Uq_Mixed', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_p', 'sprn6257_p_t2', 'OBJECT';
GO

SELECT name, type FROM sys.key_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p_t2') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p_t2') AND name IS NOT NULL ORDER BY name;
GO

EXEC sp_rename 'sprn6257_p_t2', 'sprn6257_p', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_uq_mixed', 'sprn6257_uq', 'OBJECT';
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p') AND name IS NOT NULL ORDER BY name;
GO

-- schema-qualified names in another schema
EXEC sp_rename 'sprn6257_s.sprn6257_s_ck', 'sprn6257_s_ck_new', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_s.sprn6257_s_pk', 'sprn6257_s_pk_new', 'OBJECT';
GO

SELECT s.name, o.name, o.type FROM sys.objects o JOIN sys.schemas s ON o.schema_id = s.schema_id WHERE o.name LIKE 'sprn6257_s%' AND o.type IN ('C', 'PK') ORDER BY o.name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_s.sprn6257_st') AND name IS NOT NULL ORDER BY 1;
GO

-- the constraint is not in the default schema (dbo), or in the schema given
EXEC sp_rename 'sprn6257_s_ck_new', 'sprn6257_s_ck', 'OBJECT';
GO

EXEC sp_rename 'dbo.sprn6257_s_ck_new', 'sprn6257_s_ck', 'OBJECT';
GO

-- a schema-qualified @newname is taken literally, as in T-SQL
EXEC sp_rename 'sprn6257_s.sprn6257_s_ck_new', 'dbo.sprn6257_s_ck', 'OBJECT';
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_s.sprn6257_st') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_s.[dbo.sprn6257_s_ck]', 'sprn6257_s_ck', 'OBJECT';
GO

-- missing constraint
EXEC sp_rename 'sprn6257_nosuch', 'sprn6257_x', 'OBJECT';
GO

-- the new name is in use: same table, another table, a table
EXEC sp_rename 'sprn6257_ck', 'sprn6257_uq', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_ck2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_f', 'OBJECT';
GO

-- the new name is in use by a procedure
CREATE PROCEDURE sprn6257_proc AS SELECT 1;
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_proc', 'OBJECT';
GO

DROP PROCEDURE sprn6257_proc;
GO

-- NOT NULL constraints are not in sys.objects, so their names are not a
-- collision with another table's constraint
SELECT conname FROM pg_catalog.pg_constraint WHERE conname = 'sprn6257_p_a_not_null' ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_ck2', 'sprn6257_p_a_not_null', 'OBJECT';
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_f') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_p_a_not_null', 'sprn6257_ck2', 'OBJECT';
GO

-- the same name in another schema is not a collision
EXEC sp_rename 'sprn6257_s.sprn6257_s_pk_new', 'sprn6257_pk', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_s.sprn6257_pk', 'sprn6257_s_pk', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE name LIKE 'sprn6257%' AND type IN ('C', 'F', 'PK', 'UQ') ORDER BY name;
GO

-- a DEFAULT made by vu-prepare, renamed by the name sys.default_constraints
-- shows (the user name, or after an upgrade from a release that did not
-- store it, the generated one)
DECLARE @df_name sys.sysname = 'sprn6257_s.' + (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_s.sprn6257_st'));
EXEC sp_rename @df_name, 'sprn6257_s_df_new', 'OBJECT';
GO

SELECT name, is_system_named, COL_NAME(parent_object_id, parent_column_id) AS col FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_s.sprn6257_st');
GO

EXEC sp_rename 'sprn6257_s.sprn6257_s_df_new', 'sprn6257_s_df', 'OBJECT';
GO

-- long names (64 bytes or more) go through the identifier mapping
CREATE TABLE sprn6257_l (
    a INT CONSTRAINT sprn6257_l_pk_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz PRIMARY KEY,
    b INT CONSTRAINT sprn6257_l_ck CHECK (b > 0),
    c INT CONSTRAINT sprn6257_l_uq UNIQUE,
    d INT CONSTRAINT sprn6257_l_fk REFERENCES sprn6257_p(a));
GO

EXEC sp_rename 'sprn6257_l_uq', 'Sprn6257_L_Uq_ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_l_fk', 'sprn6257_l_fk_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz', 'OBJECT';
GO

SELECT name FROM sys.foreign_keys WHERE parent_object_id = OBJECT_ID('sprn6257_l') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_l_pk_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz', 'sprn6257_l_pk_zyxwvutsrqponmlkjihgfedcbazyxwvutsrqponmlkjihgfedcba', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_l_ck', 'sprn6257_l_ck_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_l') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_l') AND name IS NOT NULL ORDER BY 1;
GO

SELECT CASE WHEN OBJECT_ID('sprn6257_l_ck_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz') IS NOT NULL THEN 'found' END;
GO

SELECT original_identifier_name FROM sys.babelfish_identifier_mapping WHERE original_identifier_name LIKE 'sprn6257_l%' ORDER BY 1;
GO

-- long to short drops the mapping row
EXEC sp_rename 'sprn6257_l_pk_zyxwvutsrqponmlkjihgfedcbazyxwvutsrqponmlkjihgfedcba', 'sprn6257_l_pk', 'OBJECT';
GO

SELECT name FROM sys.key_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_l') ORDER BY 1;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_l') AND name IS NOT NULL ORDER BY 1;
GO

SELECT original_identifier_name FROM sys.babelfish_identifier_mapping WHERE original_identifier_name LIKE 'sprn6257_l%' ORDER BY 1;
GO

DROP TABLE sprn6257_l;
GO

SELECT COUNT(*) FROM sys.babelfish_identifier_mapping WHERE original_identifier_name LIKE 'sprn6257_l%';
GO

-- partitioned table: PK and UQ are renamed through sp_rename
CREATE PARTITION FUNCTION sprn6257_pf (INT) AS RANGE RIGHT FOR VALUES (10, 20);
GO

CREATE PARTITION SCHEME sprn6257_ps AS PARTITION sprn6257_pf ALL TO ([PRIMARY]);
GO

CREATE TABLE sprn6257_pt (
    a INT, b INT CONSTRAINT sprn6257_pt_ck CHECK (b > 0),
    c INT CONSTRAINT sprn6257_pt_fk REFERENCES sprn6257_p(a),
    CONSTRAINT sprn6257_pt_pk PRIMARY KEY (a),
    CONSTRAINT sprn6257_pt_uq UNIQUE (a, b)) ON sprn6257_ps(a);
GO

EXEC sp_rename 'sprn6257_pt_pk', 'sprn6257_pt_pk_new', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pt_uq', 'sprn6257_pt_uq_new', 'OBJECT';
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_pt') AND name IS NOT NULL ORDER BY name;
GO

-- the catalog views list a CHECK or FOREIGN KEY of a partitioned table once,
-- as in T-SQL, and renaming it renames its partition copies too
SELECT name, type FROM sys.objects WHERE name LIKE 'sprn6257_pt_%' ORDER BY name;
GO

SELECT name FROM sys.check_constraints WHERE name LIKE 'sprn6257_pt_%';
GO

SELECT name FROM sys.foreign_keys WHERE name LIKE 'sprn6257_pt_%';
GO

SELECT name, type FROM sys.all_objects WHERE name LIKE 'sprn6257_pt_%' ORDER BY name;
GO

EXEC sp_rename 'sprn6257_pt_ck', 'sprn6257_pt_ck_new', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pt_fk', 'sprn6257_pt_fk_new';
GO

SELECT name, type FROM sys.objects WHERE name LIKE 'sprn6257_pt_%' ORDER BY name;
GO

SELECT COUNT(*) FROM sys.check_constraints WHERE name = 'sprn6257_pt_ck_new';
GO

SELECT COUNT(*) FROM sys.foreign_keys WHERE name = 'sprn6257_pt_fk_new';
GO

INSERT INTO sprn6257_pt VALUES (5, 1, 99);
GO

INSERT INTO sprn6257_pt VALUES (15, -1, NULL);
GO

DROP TABLE sprn6257_pt;
GO

DROP PARTITION SCHEME sprn6257_ps;
GO

DROP PARTITION FUNCTION sprn6257_pf;
GO

-- two tables of one schema with the same CHECK name: sp_rename and the
-- internal procedure both report the ambiguity
CREATE TABLE sprn6257_d1 (a INT CONSTRAINT sprn6257_dup_ck CHECK (a > 0));
GO

CREATE TABLE sprn6257_d2 (a INT CONSTRAINT sprn6257_dup_ck CHECK (a > 0));
GO

EXEC sp_rename 'sprn6257_dup_ck', 'sprn6257_dup_ck_new', 'OBJECT';
GO

EXEC sys.babelfish_sp_rename_internal 'sprn6257_dup_ck', 'sprn6257_dup_ck_new', 'dbo', 'C';
GO

DROP TABLE sprn6257_d1;
GO

DROP TABLE sprn6257_d2;
GO

-- temp tables are not in sys.objects, so their constraints are not found
CREATE TABLE #sprn6257_tmp (a INT CONSTRAINT sprn6257_tmp_pk PRIMARY KEY, b INT CONSTRAINT sprn6257_tmp_ck CHECK (b > 0));
GO

EXEC sp_rename 'sprn6257_tmp_ck', 'sprn6257_tmp_ck_new', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_tmp_pk', 'sprn6257_tmp_pk_new', 'OBJECT';
GO

DROP TABLE #sprn6257_tmp;
GO

-- direct calls of the internal procedure: shared schemas are not searched,
-- and a NULL @schemaname is an error
EXEC sys.babelfish_sp_rename_internal 'babelfish_sysdatabases_pkey', 'sprn6257_x', 'sys', 'PK';
GO

EXEC sys.babelfish_sp_rename_internal 'sprn6257_ck', 'sprn6257_x', NULL, 'C';
GO

-- edge constraints do not exist in Babelfish
EXEC sys.babelfish_sp_rename_internal 'sprn6257_ec', 'sprn6257_ec_new', 'dbo', 'EC';
GO

-- a long PRIMARY KEY name and a long index name are kept when the table is
-- renamed
CREATE TABLE sprnlong6257_t (
    a INT CONSTRAINT sprnlong6257_pk_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz PRIMARY KEY,
    b INT);
GO

CREATE INDEX sprnlong6257_ix_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz ON sprnlong6257_t (b);
GO

EXEC sp_rename 'sprnlong6257_t', 'sprnlong6257_t2', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprnlong6257_t2') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprnlong6257_t2') AND name IS NOT NULL ORDER BY 1;
GO

EXEC sp_rename 'sprnlong6257_t2', 'sprnlong6257_t', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprnlong6257_t') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprnlong6257_t') AND name IS NOT NULL ORDER BY 1;
GO

DROP TABLE sprnlong6257_t;
GO

-- a PK/UQ renamed to a long name keeps it when the table is renamed, and can
-- be dropped by that name
CREATE TABLE sprn6257_lt (a INT CONSTRAINT sprn6257_lt_pk PRIMARY KEY, b INT CONSTRAINT sprn6257_lt_uq UNIQUE);
GO

EXEC sp_rename 'sprn6257_lt_pk', 'Sprn6257_Lt_Pk_ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_lt_uq', 'sprn6257_lt_uq_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_lt', 'sprn6257_lt2', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_lt2') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_lt2') AND name IS NOT NULL ORDER BY 1;
GO

ALTER TABLE sprn6257_lt2 DROP CONSTRAINT sprn6257_lt_uq_abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz;
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_lt2') ORDER BY name;
GO

DROP TABLE sprn6257_lt2;
GO

-- name forms: brackets, double quotes, spaces, special and non-ASCII
-- characters, 1 and 128 characters (the most @newname takes), 63/64 bytes
EXEC sp_rename '[dbo].[sprn6257_ck]', 'sprn6257 ck', 'OBJECT';
GO

EXEC sp_rename '"dbo"."sprn6257 ck"', 'sprn6257_ck-1$#@!', 'OBJECT';
GO

EXEC sp_rename '[sprn6257_ck-1$#@!]', N'sprn6257_ck_é', 'OBJECT';
GO

SELECT CAST(name AS NVARCHAR(128)) AS name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

EXEC sp_rename N'sprn6257_ck_é', 'x', 'OBJECT';
GO

SELECT CAST(name AS NVARCHAR(128)) AS name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

EXEC sp_rename 'x', 'sprn6257_ck_kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk', 'OBJECT';
GO

SELECT LEN(name) FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_ck_kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk', 'sprn6257_ck', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_pk_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb_63', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_uq', 'sprn6257_uq_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb_64', 'OBJECT';
GO

SELECT name, type FROM sys.key_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p') AND name IS NOT NULL ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_pk_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb_63', 'sprn6257_pk', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_uq_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb_64', 'sprn6257_uq', 'OBJECT';
GO

-- 64 bytes of 2-byte characters, and two long names with the same first 63 bytes
EXEC sp_rename 'sprn6257_ck', N'éééééééééééééééééééééééééééééééé', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck2', 'sprn6257_qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqq_one', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_uq', 'sprn6257_qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqq_two', 'OBJECT';
GO

SELECT CAST(name AS NVARCHAR(128)) AS name, type FROM sys.objects WHERE parent_object_id IN (OBJECT_ID('sprn6257_p'), OBJECT_ID('sprn6257_f')) ORDER BY name;
GO

EXEC sp_rename N'éééééééééééééééééééééééééééééééé', 'sprn6257_ck', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqq_one', 'sprn6257_ck2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqq_two', 'sprn6257_uq', 'OBJECT';
GO

-- @objtype in other case, with trailing spaces, named parameters
EXEC sp_rename 'sprn6257_ck', 'sprn6257_ck_new', 'object';
GO

EXEC sp_rename 'sprn6257_ck_new', 'sprn6257_ck', 'OBJECT   ';
GO

EXEC sp_rename @newname = 'sprn6257_ck_new', @objtype = 'OBJECT', @objname = 'sprn6257_ck';
GO

EXEC sp_rename @objname = 'sprn6257_ck_new', @newname = 'sprn6257_ck', @objtype = 'OBJECT';
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

-- @objtype INDEX on the index of a PK/UQ renames the constraint as well
EXEC sp_rename 'sprn6257_p.sprn6257_pk', 'sprn6257_pk_ix', 'INDEX';
GO

EXEC sp_rename 'dbo.sprn6257_p.sprn6257_uq', 'sprn6257_uq_ix', 'INDEX';
GO

SELECT name, type FROM sys.key_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY name;
GO

SELECT name, is_primary_key, is_unique_constraint FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p') AND name IS NOT NULL ORDER BY name;
GO

-- the name check applies, and the index must be on the table given
EXEC sp_rename 'sprn6257_p.sprn6257_pk_ix', 'sprn6257_fk', 'INDEX';
GO

EXEC sp_rename 'sprn6257_f.sprn6257_pk_ix', 'sprn6257_pk', 'INDEX';
GO

EXEC sp_rename 'sprn6257_p.sprn6257_pk_ix', 'sprn6257_pk', 'INDEX';
GO

EXEC sp_rename 'sprn6257_p.sprn6257_uq_ix', 'sprn6257_uq', 'INDEX';
GO

-- a PK/UQ cannot take the name of another index of its table; a CHECK or
-- FOREIGN KEY can, and so can a PK/UQ with an index name of another table
CREATE INDEX sprn6257_ix ON sprn6257_p (c);
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_ix', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_uq', 'SPRN6257_IX', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_ix', 'OBJECT';
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_ix', 'sprn6257_ck', 'OBJECT';
GO

CREATE INDEX sprn6257_f_ix ON sprn6257_f (b);
GO

EXEC sp_rename 'sprn6257_uq', 'sprn6257_f_ix', 'OBJECT';
GO

SELECT name, is_unique_constraint FROM sys.indexes WHERE object_id IN (OBJECT_ID('sprn6257_p'), OBJECT_ID('sprn6257_f')) AND name IS NOT NULL ORDER BY name, is_unique_constraint;
GO

EXEC sp_rename 'sprn6257_f_ix', 'sprn6257_uq', 'OBJECT';
GO

DROP INDEX sprn6257_ix ON sprn6257_p;
GO

DROP INDEX sprn6257_f_ix ON sprn6257_f;
GO

-- more names in use: view, function, sequence, trigger, the table itself, and
-- a constraint name in other case; an alias type is not in sys.objects
CREATE VIEW sprn6257_v AS SELECT 1 AS a;
GO

CREATE FUNCTION sprn6257_fn () RETURNS INT AS BEGIN RETURN 1; END;
GO

CREATE SEQUENCE sprn6257_seq START WITH 1;
GO

CREATE TRIGGER sprn6257_trg ON sprn6257_f AFTER INSERT AS SELECT 1;
GO

CREATE TYPE sprn6257_typ FROM INT;
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_v', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_fn', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_seq', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_trg', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_p', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'SPRN6257_FK', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_typ', 'OBJECT';
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_typ', 'sprn6257_ck', 'OBJECT';
GO

DROP TRIGGER sprn6257_trg;
GO

DROP VIEW sprn6257_v;
GO

DROP FUNCTION sprn6257_fn;
GO

DROP SEQUENCE sprn6257_seq;
GO

DROP TYPE sprn6257_typ;
GO

-- a DEFAULT's name is in use too: 15335
CREATE TABLE sprn6257_df (a INT CONSTRAINT sprn6257_df_df DEFAULT 0);
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_df_df', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_df_df', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE name = 'sprn6257_df_df';
GO

DROP TABLE sprn6257_df;
GO

-- DROP CONSTRAINT by the old name fails, by the new name works
CREATE TABLE sprn6257_dr (a INT CONSTRAINT sprn6257_dr_ck CHECK (a > 0), b INT CONSTRAINT sprn6257_dr_uq UNIQUE);
GO

EXEC sp_rename 'sprn6257_dr_ck', 'sprn6257_dr_ck2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_dr_uq', 'sprn6257_dr_uq2', 'OBJECT';
GO

ALTER TABLE sprn6257_dr DROP CONSTRAINT sprn6257_dr_ck;
GO

ALTER TABLE sprn6257_dr DROP CONSTRAINT sprn6257_dr_ck2;
GO

ALTER TABLE sprn6257_dr DROP CONSTRAINT sprn6257_dr_uq2;
GO

SELECT COUNT(*) FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_dr');
GO

-- after DROP TABLE the old names can be used again
DROP TABLE sprn6257_dr;
GO

CREATE TABLE sprn6257_dr (a INT CONSTRAINT sprn6257_dr_ck CHECK (a > 0), b INT CONSTRAINT sprn6257_dr_ck2 UNIQUE);
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_dr') ORDER BY name;
GO

DROP TABLE sprn6257_dr;
GO

-- FOREIGN KEYs from another schema, self-referencing, composite; a
-- nonclustered PK and a clustered UQ
CREATE TABLE sprn6257_s.sprn6257_sf (a INT CONSTRAINT sprn6257_sf_fk REFERENCES sprn6257_p(a));
GO

CREATE TABLE sprn6257_self (id INT CONSTRAINT sprn6257_self_pk PRIMARY KEY NONCLUSTERED, parent INT CONSTRAINT sprn6257_self_fk REFERENCES sprn6257_self(id), u INT CONSTRAINT sprn6257_self_uq UNIQUE CLUSTERED);
GO

CREATE TABLE sprn6257_c (a INT NOT NULL, b INT NOT NULL, CONSTRAINT sprn6257_c_pk PRIMARY KEY (a, b));
GO

CREATE TABLE sprn6257_cf (a INT, b INT, CONSTRAINT sprn6257_cf_fk FOREIGN KEY (a, b) REFERENCES sprn6257_c (a, b));
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_pk2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_s.sprn6257_sf_fk', 'sprn6257_sf_fk2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_self_fk', 'sprn6257_self_fk2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_self_pk', 'sprn6257_self_pk2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_self_uq', 'sprn6257_self_uq2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_c_pk', 'sprn6257_c_pk2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_cf_fk', 'sprn6257_cf_fk2', 'OBJECT';
GO

SELECT name, OBJECT_SCHEMA_NAME(parent_object_id), OBJECT_NAME(parent_object_id), OBJECT_NAME(referenced_object_id) FROM sys.foreign_keys WHERE name LIKE 'sprn6257%' ORDER BY 1;
GO

SELECT OBJECT_NAME(constraint_object_id), COL_NAME(parent_object_id, parent_column_id), COL_NAME(referenced_object_id, referenced_column_id) FROM sys.foreign_key_columns WHERE OBJECT_NAME(constraint_object_id) = 'sprn6257_cf_fk2' ORDER BY 2;
GO

SELECT name, type_desc, is_primary_key, is_unique_constraint FROM sys.indexes WHERE object_id IN (OBJECT_ID('sprn6257_self'), OBJECT_ID('sprn6257_c')) AND name IS NOT NULL ORDER BY name;
GO

SELECT CONSTRAINT_SCHEMA, CONSTRAINT_NAME, TABLE_NAME, CONSTRAINT_TYPE FROM INFORMATION_SCHEMA.TABLE_CONSTRAINTS WHERE CONSTRAINT_NAME LIKE 'sprn6257%' ORDER BY 2;
GO

SELECT CONSTRAINT_NAME, TABLE_NAME, COLUMN_NAME, ORDINAL_POSITION FROM INFORMATION_SCHEMA.KEY_COLUMN_USAGE WHERE CONSTRAINT_NAME LIKE 'sprn6257%' ORDER BY 1, 4;
GO

SELECT CONSTRAINT_NAME, CHECK_CLAUSE FROM INFORMATION_SCHEMA.CHECK_CONSTRAINTS WHERE CONSTRAINT_NAME LIKE 'sprn6257%' ORDER BY 1;
GO

-- enforced, and the errors name the new constraints
INSERT INTO sprn6257_s.sprn6257_sf VALUES (99);
GO

INSERT INTO sprn6257_self VALUES (1, 7, 1);
GO

INSERT INTO sprn6257_cf VALUES (1, 1);
GO

DROP TABLE sprn6257_s.sprn6257_sf;
GO

DROP TABLE sprn6257_self;
GO

DROP TABLE sprn6257_cf;
GO

DROP TABLE sprn6257_c;
GO

EXEC sp_rename 'sprn6257_pk2', 'sprn6257_pk', 'OBJECT';
GO

-- the CHECK definition follows a column rename; constraint names survive a
-- table rename; a constraint can be renamed after its table was renamed
EXEC sp_rename 'sprn6257_ck', 'sprn6257_ck_t', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_p.c', 'c_new', 'COLUMN';
GO

EXEC sp_rename 'sprn6257_p', 'sprn6257_p_t', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_pk_t', 'OBJECT';
GO

SELECT name, definition FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p_t') ORDER BY 1;
GO

SELECT name, type FROM sys.key_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p_t') ORDER BY name;
GO

EXEC sp_rename 'sprn6257_p_t', 'sprn6257_p', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_p.c_new', 'c', 'COLUMN';
GO

EXEC sp_rename 'sprn6257_pk_t', 'sprn6257_pk', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck_t', 'sprn6257_ck', 'OBJECT';
GO

SELECT name, definition FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

-- transactions: ROLLBACK, COMMIT, savepoint
BEGIN TRAN;
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_ck_tx', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_pk', 'sprn6257_pk_tx', 'OBJECT';
GO

ROLLBACK;
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_p') AND name IS NOT NULL ORDER BY 1;
GO

BEGIN TRAN;
GO

EXEC sp_rename 'sprn6257_ck', 'sprn6257_ck_tx1', 'OBJECT';
GO

SAVE TRAN sprn6257_sp;
GO

EXEC sp_rename 'sprn6257_ck_tx1', 'sprn6257_ck_tx2', 'OBJECT';
GO

ROLLBACK TRAN sprn6257_sp;
GO

COMMIT;
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_p') ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_ck_tx1', 'sprn6257_ck', 'OBJECT';
GO

-- from a procedure run twice, sp_executesql, EXEC() and a prepared statement
CREATE PROCEDURE sprn6257_ren @o sys.sysname, @n sys.sysname AS EXEC sp_rename @o, @n, 'OBJECT';
GO

EXEC sprn6257_ren 'sprn6257_ck', 'sprn6257_ck_p';
GO

EXEC sprn6257_ren 'sprn6257_ck_p', 'sprn6257_ck';
GO

DROP PROCEDURE sprn6257_ren;
GO

EXEC sp_executesql N'EXEC sp_rename @a, @b, ''OBJECT''', N'@a sys.sysname, @b sys.sysname', N'sprn6257_uq', N'sprn6257_uq_e';
GO

EXEC ('EXEC sp_rename ''sprn6257_uq_e'', ''sprn6257_uq'', ''OBJECT''');
GO

DECLARE @h INT;
EXEC sp_prepare @h OUTPUT, N'@o sys.sysname, @n sys.sysname', N'EXEC sp_rename @o, @n, ''OBJECT''';
EXEC sp_execute @h, N'sprn6257_fk', N'sprn6257_fk_e';
EXEC sp_execute @h, N'sprn6257_fk_e', N'sprn6257_fk';
EXEC sp_unprepare @h;
GO

SELECT name, type FROM sys.objects WHERE parent_object_id IN (OBJECT_ID('sprn6257_p'), OBJECT_ID('sprn6257_f')) ORDER BY name;
GO

-- a named constraint of a table variable is not a schema object
DECLARE @sprn6257_tv TABLE (a INT CONSTRAINT sprn6257_tv_pk PRIMARY KEY);
EXEC sp_rename 'sprn6257_tv_pk', 'sprn6257_tv_pk2', 'OBJECT';
GO

-- missing @newname, and a missing @objname
EXEC sp_rename 'sprn6257_ck', NULL, 'OBJECT';
GO

EXEC sp_rename 'sprn6257_ck', '', 'OBJECT';
GO

EXEC sp_rename NULL, 'sprn6257_x', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE name LIKE 'sprn6257%' AND type IN ('C', 'F', 'PK', 'UQ') ORDER BY name;
GO

-- an ordinary index may share the name of a PK/UQ of its table (not possible
-- in T-SQL): @objtype INDEX does not pick one of them
CREATE TABLE sprn6257_amb (a INT CONSTRAINT sprn6257_amb_pk PRIMARY KEY, b INT);
GO

CREATE INDEX sprn6257_amb_pk ON sprn6257_amb (b);
GO

EXEC sp_rename 'sprn6257_amb.sprn6257_amb_pk', 'sprn6257_amb_x', 'INDEX';
GO

EXEC sp_rename 'sprn6257_amb_pk', 'sprn6257_amb_pk2', 'OBJECT';
GO

SELECT name, is_primary_key FROM sys.indexes WHERE object_id = OBJECT_ID('sprn6257_amb') AND name IS NOT NULL ORDER BY name, is_primary_key;
GO

DROP TABLE sprn6257_amb;
GO

-- the name clash is error 15335 (severity 11): TRY/CATCH catches it, and as
-- in T-SQL it ends only the statement, not the batch or the transaction
CREATE TABLE sprn6257_e1 (a INT CONSTRAINT sprn6257_e1_ck CHECK (a > 0));
GO

CREATE TABLE sprn6257_e2 (a INT CONSTRAINT sprn6257_e2_ck CHECK (a > 0));
GO

BEGIN TRY
    EXEC sp_rename 'sprn6257_e1_ck', 'sprn6257_e2_ck', 'OBJECT';
    SELECT 'not reached';
END TRY
BEGIN CATCH
    SELECT ERROR_NUMBER() AS num, ERROR_SEVERITY() AS sev, ERROR_MESSAGE() AS msg;
END CATCH
GO

BEGIN TRY
    EXEC sp_rename 'sprn6257_p.sprn6257_pk', 'sprn6257_e2_ck', 'INDEX';
END TRY
BEGIN CATCH
    SELECT ERROR_NUMBER() AS num, ERROR_MESSAGE() AS msg;
END CATCH
GO

BEGIN TRAN;
EXEC sp_rename 'sprn6257_e1_ck', 'sprn6257_e2_ck', 'OBJECT';
SELECT @@TRANCOUNT AS trancount, XACT_STATE() AS xact_state;
EXEC sp_rename 'sprn6257_e1_ck', 'sprn6257_e1_ck2', 'OBJECT';
COMMIT;
GO

SET XACT_ABORT ON;
GO

BEGIN TRAN;
EXEC sp_rename 'sprn6257_e1_ck2', 'sprn6257_e2_ck', 'OBJECT';
SELECT @@TRANCOUNT AS trancount, XACT_STATE() AS xact_state;
COMMIT;
GO

SET XACT_ABORT OFF;
GO

SELECT name FROM sys.objects WHERE name LIKE 'sprn6257_e%' ORDER BY name;
GO

DROP TABLE sprn6257_e1;
GO

DROP TABLE sprn6257_e2;
GO

-- @objtype NULL: an object, else a table.column; neither gives 15225
CREATE TABLE sprn6257_n (a INT CONSTRAINT sprn6257_n_ck CHECK (a > 0), b INT,
    CONSTRAINT sprn6257_n_pk PRIMARY KEY (b));
GO

EXEC sp_rename 'sprn6257_n_ck', 'sprn6257_n_ck2';
GO

EXEC sp_rename 'dbo.sprn6257_n_pk', 'sprn6257_n_pk2', NULL;
GO

EXEC sp_rename 'sprn6257_n.a', 'a2';
GO

SELECT name FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_n') ORDER BY name;
GO

SELECT name FROM sys.columns WHERE object_id = OBJECT_ID('sprn6257_n') ORDER BY name;
GO

EXEC sp_rename 'sprn6257_nosuch', 'sprn6257_x';
GO

EXEC sp_rename 'dbo.sprn6257_n.nosuch', 'sprn6257_x';
GO

-- not found (15248) and NULL @objname (15223) end only the statement, and
-- TRY/CATCH catches them
BEGIN TRY
    EXEC sp_rename 'sprn6257_nosuch', 'sprn6257_x', 'OBJECT';
END TRY
BEGIN CATCH
    SELECT ERROR_NUMBER() AS num, ERROR_SEVERITY() AS sev, ERROR_MESSAGE() AS msg;
END CATCH
GO

EXEC sp_rename 'sprn6257_nosuch', 'sprn6257_x', 'object';
SELECT 'batch continues' AS r, @@TRANCOUNT AS trancount;
GO

BEGIN TRAN;
EXEC sp_rename 'sprn6257_nosuch', 'sprn6257_x';
EXEC sp_rename NULL, 'sprn6257_x', 'OBJECT';
SELECT @@TRANCOUNT AS trancount, XACT_STATE() AS xact_state;
COMMIT;
GO

EXEC sp_rename 'sprn6257_n.nosuch', 'sprn6257_x', 'COLUMN';
GO

EXEC sp_rename 'sprn6257_n.nosuch', 'sprn6257_x', 'INDEX';
GO

-- a CHECK or FOREIGN KEY may take the name of a table type, as in T-SQL; a
-- PRIMARY KEY or UNIQUE may not, since its index would need that name too
CREATE TYPE sprn6257_tt AS TABLE (a INT);
GO

EXEC sp_rename 'sprn6257_n_ck2', 'sprn6257_tt';
GO

EXEC sp_rename 'sprn6257_n_pk2', 'sprn6257_tt';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_n') ORDER BY name;
GO

SELECT name FROM sys.table_types WHERE name = 'sprn6257_tt';
GO

EXEC sp_rename 'sprn6257_tt', 'sprn6257_n_ck';
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_n');
GO

DROP TABLE sprn6257_n;
GO

DROP TYPE sprn6257_tt;
GO

-- sp_rename returns 1 after an error it reports at statement level, as in T-SQL
CREATE TABLE sprn6257_rc (a INT CONSTRAINT sprn6257_rc_ck CHECK (a > 0), b INT CONSTRAINT sprn6257_rc_ck2 CHECK (b > 0));
GO

DECLARE @rc INT = -1;
EXEC @rc = sp_rename 'sprn6257_rc_ck', 'sprn6257_rc_ck2';
SELECT @rc AS clash_rc;
EXEC @rc = sp_rename 'sprn6257_rc_nosuch', 'sprn6257_rc_ck3', 'OBJECT';
SELECT @rc AS notfound_rc;
EXEC @rc = sp_rename 'sprn6257_rc_ck', 'sprn6257_rc_ck3';
SELECT @rc AS ok_rc;
GO

DROP TABLE sprn6257_rc;
GO

-- a FOREIGN KEY that references a partitioned table: PostgreSQL adds a copy
-- per partition, which the catalog views do not show
CREATE PARTITION FUNCTION sprn6257_fkpf (INT) AS RANGE RIGHT FOR VALUES (10, 20);
GO

CREATE PARTITION SCHEME sprn6257_fkps AS PARTITION sprn6257_fkpf ALL TO ([PRIMARY]);
GO

CREATE TABLE sprn6257_fkp (a INT NOT NULL, CONSTRAINT sprn6257_fkp_pk PRIMARY KEY (a)) ON sprn6257_fkps (a);
GO

CREATE TABLE sprn6257_fkr (x INT CONSTRAINT sprn6257_fkr_fk REFERENCES sprn6257_fkp (a), y INT CONSTRAINT sprn6257_fkr_ck CHECK (y > 0));
GO

EXEC sp_rename 'sprn6257_fkr_fk', 'sprn6257_fkr_fk2';
GO

SELECT 'foreign_keys' AS v, COUNT(*) AS n FROM sys.foreign_keys WHERE parent_object_id = OBJECT_ID('sprn6257_fkr')
UNION ALL SELECT 'foreign_key_columns', COUNT(*) FROM sys.foreign_key_columns WHERE parent_object_id = OBJECT_ID('sprn6257_fkr')
UNION ALL SELECT 'sysforeignkeys', COUNT(*) FROM sys.sysforeignkeys WHERE fkeyid = OBJECT_ID('sprn6257_fkr')
UNION ALL SELECT 'objects', COUNT(*) FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_fkr')
UNION ALL SELECT 'table_constraints', COUNT(*) FROM INFORMATION_SCHEMA.TABLE_CONSTRAINTS WHERE TABLE_NAME = 'sprn6257_fkr'
UNION ALL SELECT 'key_column_usage', COUNT(*) FROM INFORMATION_SCHEMA.KEY_COLUMN_USAGE WHERE TABLE_NAME = 'sprn6257_fkr'
UNION ALL SELECT 'constraint_column_usage', COUNT(*) FROM INFORMATION_SCHEMA.CONSTRAINT_COLUMN_USAGE WHERE TABLE_NAME = 'sprn6257_fkr';
GO

SELECT CONSTRAINT_NAME, CONSTRAINT_TYPE FROM INFORMATION_SCHEMA.TABLE_CONSTRAINTS WHERE TABLE_NAME = 'sprn6257_fkr' ORDER BY 1;
GO

INSERT INTO sprn6257_fkr VALUES (5, 1);
GO

DROP TABLE sprn6257_fkr;
GO

DROP TABLE sprn6257_fkp;
GO

DROP PARTITION SCHEME sprn6257_fkps;
GO

DROP PARTITION FUNCTION sprn6257_fkpf;
GO

-- DEFAULT constraints
CREATE TABLE sprn6257_d (
    a INT CONSTRAINT sprn6257_d_df DEFAULT 1,
    b INT DEFAULT 2,
    c INT CONSTRAINT sprn6257_d_ck CHECK (c > 0),
    d INT NOT NULL CONSTRAINT sprn6257_d_pk PRIMARY KEY);
CREATE TABLE sprn6257_d2 (a INT CONSTRAINT sprn6257_d2_df DEFAULT 5);
GO

-- @objtype OBJECT, NULL and omitted; schema-qualified and bracketed
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_df2', 'OBJECT';
GO

EXEC sp_rename 'dbo.sprn6257_d_df2', 'sprn6257_d_df3', NULL;
GO

EXEC sp_rename '[dbo].[sprn6257_d_df3]', 'sprn6257_d_df4';
GO

SELECT name, is_system_named, COL_NAME(parent_object_id, parent_column_id) AS col FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND is_system_named = 0;
GO

SELECT name, type FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND type = 'D' AND name LIKE 'sprn6257%';
GO

SELECT name, type FROM sys.all_objects WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND type = 'D' AND name LIKE 'sprn6257%';
GO

SELECT CASE WHEN OBJECT_ID('dbo.sprn6257_d_df4') IS NULL THEN 'null' ELSE 'found' END AS new_name, CASE WHEN OBJECT_ID('dbo.sprn6257_d_df') IS NULL THEN 'null' ELSE 'found' END AS old_name;
GO

-- still applied
INSERT INTO sprn6257_d (d) VALUES (1);
SELECT a, b FROM sprn6257_d;
GO

-- the old name is gone, the new one can be dropped and created again
ALTER TABLE sprn6257_d DROP CONSTRAINT sprn6257_d_df;
GO

ALTER TABLE sprn6257_d DROP CONSTRAINT sprn6257_d_df4;
GO

ALTER TABLE sprn6257_d ADD CONSTRAINT sprn6257_d_df DEFAULT 1 FOR a;
GO

-- a system-named DEFAULT, renamed by its shown name, is user-named afterwards
DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND COL_NAME(parent_object_id, parent_column_id) = 'b');
EXEC sp_rename @n, 'sprn6257_d_bdf';
GO

SELECT name, is_system_named FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') ORDER BY parent_column_id;
GO

-- names in use: CHECK, PRIMARY KEY, table, another DEFAULT, procedure
CREATE PROCEDURE sprn6257_d_proc AS SELECT 1;
GO

EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_ck', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_pk', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d2_df', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_proc', 'OBJECT';
GO

-- and the other way: CHECK and PRIMARY KEY to a DEFAULT's name
EXEC sp_rename 'sprn6257_d_ck', 'sprn6257_d2_df', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d_pk', 'sprn6257_d2_df', 'OBJECT';
GO

DROP PROCEDURE sprn6257_d_proc;
GO

-- not found
EXEC sp_rename 'sprn6257_nosuch_df', 'x', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_nosuch_df', 'x';
GO

EXEC sp_rename 'sprn6257_d_df', 'x', 'INDEX';
GO

-- return codes
DECLARE @rc INT;
EXEC @rc = sp_rename 'sprn6257_d_df', 'sprn6257_d_ck', 'OBJECT';
SELECT @rc AS rc_15335;
GO

DECLARE @rc INT;
EXEC @rc = sp_rename 'sprn6257_d_df', 'sprn6257_d_dfr', 'OBJECT';
SELECT @rc AS rc_ok;
GO

EXEC sp_rename 'sprn6257_d_dfr', 'sprn6257_d_df', 'OBJECT';
GO

-- case-only and same-name renames keep the name
EXEC sp_rename 'sprn6257_d_df', 'SPRN6257_D_Df', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_df', 'OBJECT';
GO

SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND COL_NAME(parent_object_id, parent_column_id) = 'a';
GO

-- 128-character names: short -> long -> long -> short; kept through a table rename
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_df_llllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllll', 'OBJECT';
GO

SELECT LEN(name) AS len, RIGHT(name, 6) AS tail FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND COL_NAME(parent_object_id, parent_column_id) = 'a';
GO

SELECT LEN(name) AS len FROM sys.all_objects WHERE name = 'sprn6257_d_df_llllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllll';
GO

SELECT CASE WHEN OBJECT_ID('dbo.sprn6257_d_df_llllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllll') IS NULL THEN 'null' ELSE 'found' END AS object_id_long;
GO

EXEC sp_rename 'sprn6257_d_df_llllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllll', 'sprn6257_d_df_mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm2', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d', 'sprn6257_dr';
GO

SELECT LEN(name) AS len, RIGHT(name, 6) AS tail FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_dr') AND COL_NAME(parent_object_id, parent_column_id) = 'a';
GO

EXEC sp_rename 'sprn6257_dr', 'sprn6257_d';
GO

-- the old long name is free again
SELECT COUNT(*) AS old_long FROM sys.objects WHERE name = 'sprn6257_d_df_llllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllllll';
GO

EXEC sp_rename 'sprn6257_d_df_mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm2', 'sprn6257_d_df', 'OBJECT';
GO

SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND COL_NAME(parent_object_id, parent_column_id) = 'a';
GO

-- a long name can be dropped by its full name
EXEC sp_rename 'sprn6257_d2_df', 'sprn6257_d2_df_kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk', 'OBJECT';
GO

ALTER TABLE sprn6257_d2 DROP CONSTRAINT sprn6257_d2_df_kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk;
GO

SELECT COUNT(*) AS d2_defaults FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d2');
GO

-- kept through column and table renames
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_dfn', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d.a', 'a2', 'COLUMN';
GO

SELECT name, COL_NAME(parent_object_id, parent_column_id) AS col FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND is_system_named = 0 ORDER BY 1;
GO

EXEC sp_rename 'sprn6257_d.a2', 'a', 'COLUMN';
GO

EXEC sp_rename 'sprn6257_d_dfn', 'sprn6257_d_df', 'OBJECT';
GO

-- transactions: ROLLBACK, savepoint, TRY/CATCH and XACT_ABORT
BEGIN TRAN;
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_dft', 'OBJECT';
ROLLBACK;
GO

BEGIN TRAN;
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_dft1', 'OBJECT';
SAVE TRAN sprn6257_dsp;
EXEC sp_rename 'sprn6257_d_dft1', 'sprn6257_d_dft2', 'OBJECT';
ROLLBACK TRAN sprn6257_dsp;
COMMIT;
GO

SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_d') AND COL_NAME(parent_object_id, parent_column_id) = 'a';
GO

EXEC sp_rename 'sprn6257_d_dft1', 'sprn6257_d_df', 'OBJECT';
GO

BEGIN TRY
    EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_ck', 'OBJECT';
END TRY
BEGIN CATCH
    SELECT ERROR_NUMBER() AS err, ERROR_SEVERITY() AS sev;
END CATCH
GO

SET XACT_ABORT ON;
GO

BEGIN TRAN;
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_ck', 'OBJECT';
SELECT XACT_STATE() AS xact_state_after_15335;
COMMIT;
GO

SET XACT_ABORT OFF;
GO

-- inside a procedure and dynamic SQL
CREATE PROCEDURE sprn6257_d_p AS EXEC sp_rename 'sprn6257_d_df', 'sprn6257_d_dfp', 'OBJECT';
GO

EXEC sprn6257_d_p;
GO

EXEC sp_executesql N'EXEC sp_rename ''sprn6257_d_dfp'', ''sprn6257_d_df'', ''OBJECT''';
GO

DROP PROCEDURE sprn6257_d_p;
GO

-- another schema: the name is per schema; unqualified means dbo
CREATE TABLE sprn6257_s.sprn6257_d (a INT CONSTRAINT sprn6257_d_df DEFAULT 3);
GO

EXEC sp_rename 'sprn6257_s.sprn6257_d_df', 'sprn6257_s_ddf', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_s.sprn6257_s_ddf', 'sprn6257_d2', 'OBJECT';
GO

SELECT SCHEMA_NAME(schema_id) AS sch, name FROM sys.default_constraints WHERE parent_object_id IN (OBJECT_ID('sprn6257_s.sprn6257_d'), OBJECT_ID('dbo.sprn6257_d')) AND is_system_named = 0 ORDER BY 1, 2;
GO

DROP TABLE sprn6257_s.sprn6257_d;
GO

-- ALTER TABLE ADD CONSTRAINT ... DEFAULT ... FOR: on its table, the new name
-- is taken, the old one free (a DEFAULT name is checked within its table)
ALTER TABLE sprn6257_d2 ADD CONSTRAINT sprn6257_d2_df2 DEFAULT 7 FOR a;
GO

EXEC sp_rename 'sprn6257_d2_df2', 'sprn6257_d2_df3';
GO

ALTER TABLE sprn6257_d2 ADD CONSTRAINT sprn6257_d2_df3 CHECK (a < 100);
GO

ALTER TABLE sprn6257_d2 ADD CONSTRAINT sprn6257_d2_df2 CHECK (a < 100);
GO

-- two DEFAULTs swap names through a third
EXEC sp_rename 'sprn6257_d_df', 'sprn6257_tmp_df', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_d2_df3', 'sprn6257_d_df', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_tmp_df', 'sprn6257_d2_df3', 'OBJECT';
GO

SELECT OBJECT_NAME(parent_object_id) AS tab, name FROM sys.default_constraints WHERE parent_object_id IN (OBJECT_ID('sprn6257_d'), OBJECT_ID('sprn6257_d2')) AND is_system_named = 0 ORDER BY 1, 2;
GO

-- special characters
EXEC sp_rename 'sprn6257_d2_df3', 'df 1$#@!', 'OBJECT';
GO

EXEC sp_rename '[df 1$#@!]', 'sprn6257_d2_df3', 'OBJECT';
GO

-- a partitioned table has one DEFAULT row
CREATE PARTITION FUNCTION sprn6257_dpf (INT) AS RANGE RIGHT FOR VALUES (10);
GO

CREATE PARTITION SCHEME sprn6257_dps AS PARTITION sprn6257_dpf ALL TO ([PRIMARY]);
GO

CREATE TABLE sprn6257_dp (a INT, b INT CONSTRAINT sprn6257_dp_df DEFAULT 4) ON sprn6257_dps(a);
GO

EXEC sp_rename 'sprn6257_dp_df', 'sprn6257_dp_df2', 'OBJECT';
GO

SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_dp');
GO

INSERT INTO sprn6257_dp (a) VALUES (15);
SELECT a, b FROM sprn6257_dp;
GO

DROP TABLE sprn6257_dp;
GO

DROP PARTITION SCHEME sprn6257_dps;
GO

DROP PARTITION FUNCTION sprn6257_dpf;
GO

DROP TABLE sprn6257_d2;
GO

DROP TABLE sprn6257_d;
GO

-- names are split as T-SQL does: ]] is unescaped, an empty schema
-- (db..name) is the default schema, and other databases and malformed names
-- get T-SQL's errors
CREATE TABLE sprn6257_n (a INT, b INT, c INT CONSTRAINT sprn6257_n_ck CHECK (c > 0));
GO

CREATE INDEX sprn6257_n_ix ON sprn6257_n (b);
GO

EXEC sp_rename 'sprn6257_n_ck', '[sprn6257_n_ckb]', 'OBJECT';
GO

EXEC sp_rename '[[sprn6257_n_ckb]]]', 'sprn6257_n_ck2', 'OBJECT';
GO

DECLARE @o sys.nvarchar(400) = DB_NAME() + '..sprn6257_n_ck2';
EXEC sp_rename @o, 'sprn6257_n_ck3', 'OBJECT';
GO

EXEC sp_rename '..sprn6257_n_ck3', 'sprn6257_n_ck4';
GO

EXEC sp_rename '.sprn6257_n_ck4', 'sprn6257_n_ck', 'OBJECT';
GO

DECLARE @o sys.nvarchar(400) = DB_NAME() + '..sprn6257_n.b';
EXEC sp_rename @o, 'b2', 'COLUMN';
GO

EXEC sp_rename '.sprn6257_n.b2', 'b', 'COLUMN';
GO

SELECT name FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_n') ORDER BY name;
SELECT name FROM sys.columns WHERE object_id = OBJECT_ID('sprn6257_n') ORDER BY name;
GO

-- another database: 15248 for an object, 15225 with no @objtype
EXEC sp_rename 'sprn6257_nodb.dbo.sprn6257_n_ck', 'sprn6257_x', 'OBJECT';
GO

EXEC sp_rename 'sprn6257_nodb.dbo.sprn6257_n_ck', 'sprn6257_x';
GO

-- and 15333 for a column or index
EXEC sp_rename 'sprn6257_nodb.dbo.sprn6257_n.b', 'sprn6257_x', 'COLUMN';
GO

EXEC sp_rename 'sprn6257_nodb..sprn6257_n.sprn6257_n_ix', 'sprn6257_x', 'INDEX';
GO

-- a four-part object name: 15225
EXEC sp_rename 'srv.sprn6257_nodb.dbo.sprn6257_n_ck', 'sprn6257_x', 'OBJECT';
GO

EXEC sp_rename 'srv.sprn6257_nodb.dbo.sprn6257_n_ck', 'sprn6257_x';
GO

-- with no @objtype, a name in another database gives 15225 in every form
EXEC sp_rename 'sprn6257_nodb..sprn6257_n_ck', 'sprn6257_x';
GO

EXEC sp_rename 'srv.sprn6257_nodb..sprn6257_n_ck', 'sprn6257_x';
GO

EXEC sp_rename 'srv...sprn6257_n_ck', 'sprn6257_x';
GO

EXEC sp_rename '...sprn6257_n_ck', 'sprn6257_x';
GO

-- a NULL name with a NULL new name keeps its earlier error
EXEC sp_rename NULL, NULL;
GO

-- five parts or an unclosed bracket: 15253
EXEC sp_rename 'a.b.c.d.sprn6257_n_ck', 'sprn6257_x', 'OBJECT';
GO

EXEC sp_rename 'srv.db.dbo.sprn6257_n.b', 'sprn6257_x', 'COLUMN';
GO

EXEC sp_rename '[sprn6257_n_ck', 'sprn6257_x';
GO

-- the errors are statement-level and caught
DECLARE @rc INT;
BEGIN TRY
	EXEC @rc = sp_rename 'a.b.c.d.sprn6257_n_ck', 'sprn6257_x', 'OBJECT';
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER() AS num, ERROR_SEVERITY() AS sev;
END CATCH
EXEC @rc = sp_rename 'sprn6257_nodb.dbo.sprn6257_n.b', 'sprn6257_x', 'COLUMN';
SELECT @rc AS rc;
GO

SELECT name FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_n') ORDER BY name;
GO

DROP TABLE sprn6257_n;
GO

-- the name of a FOREIGN KEY copy that PostgreSQL keeps for a referenced
-- partitioned table is not shown in sys.objects, so another table's CHECK may
-- take it
CREATE PARTITION FUNCTION sprn6257_cpf (INT) AS RANGE RIGHT FOR VALUES (10, 20);
GO

CREATE PARTITION SCHEME sprn6257_cps AS PARTITION sprn6257_cpf ALL TO ([PRIMARY]);
GO

CREATE TABLE sprn6257_cp (a INT NOT NULL, CONSTRAINT sprn6257_cp_pk PRIMARY KEY (a)) ON sprn6257_cps (a);
GO

CREATE TABLE sprn6257_cf (a INT CONSTRAINT sprn6257_cf_fk REFERENCES sprn6257_cp (a));
GO

CREATE TABLE sprn6257_cc (c INT CONSTRAINT sprn6257_cc_ck CHECK (c > 0));
GO

SELECT COUNT(*) AS hidden_copies FROM pg_catalog.pg_constraint WHERE conrelid = OBJECT_ID('sprn6257_cf') AND conname = 'sprn6257_cf_fk_1';
GO

-- on the copy's own table the name is taken: 15335
ALTER TABLE sprn6257_cf ADD CONSTRAINT sprn6257_cf_ck CHECK (a > 0);
GO

EXEC sp_rename 'sprn6257_cf_ck', 'sprn6257_cf_fk_2', 'OBJECT';
GO

SELECT name FROM sys.objects WHERE parent_object_id = OBJECT_ID('sprn6257_cf') ORDER BY name;
GO

EXEC sp_rename 'sprn6257_cc_ck', 'sprn6257_cf_fk_1', 'OBJECT';
GO

SELECT name FROM sys.objects WHERE parent_object_id IN (OBJECT_ID('sprn6257_cc'), OBJECT_ID('sprn6257_cf')) ORDER BY name;
GO

INSERT INTO sprn6257_cc VALUES (0);
GO

DROP TABLE sprn6257_cc;
GO

DROP TABLE sprn6257_cf;
GO

DROP TABLE sprn6257_cp;
GO

DROP PARTITION SCHEME sprn6257_cps;
GO

DROP PARTITION FUNCTION sprn6257_cpf;
GO

-- A new name used by a NOT NULL constraint of the same table gives 15335 and
-- ends only the statement, so the transaction stays open
CREATE TABLE sprn6257_nn (a int NOT NULL CONSTRAINT sprn6257_nn_ck CHECK (a > 0));
GO

BEGIN TRAN;
EXEC sp_rename 'sprn6257_nn_ck', 'sprn6257_nn_a_not_null', 'OBJECT';
SELECT @@TRANCOUNT AS trancount;
ROLLBACK;
GO

SELECT name FROM sys.check_constraints WHERE parent_object_id = OBJECT_ID('sprn6257_nn');
GO

DROP TABLE sprn6257_nn;
GO

-- The helper routines sys.sp_rename calls exist after an upgrade and work
-- from the TDS endpoint; the repair procedure cannot be run from T-SQL.
CREATE TABLE sprn6257_helper_t (a int CONSTRAINT sprn6257_helper_df DEFAULT 0);
GO

SELECT sys.babelfish_sp_rename_relation_visible(OBJECT_ID('sprn6257_helper_t')) AS relation_visible,
	sys.babelfish_sp_rename_default_visible(N'sprn6257_helper_df', N'dbo') AS default_visible,
	sys.babelfish_sp_rename_default_visible(N'sprn6257_no_such_df', N'dbo') AS missing_default_visible;
GO

EXEC sys.babelfish_sp_rename_check_endpoint;
GO

EXEC sys.babelfish_sp_rename_raise_not_found 'OBJECT', N'sprn6257_no_such_object';
GO

EXEC sys.babelfish_repair_constraint_index_names;
GO

DROP TABLE sprn6257_helper_t;
GO

-- Table and column names with an upper-case non-ASCII letter: identifiers
-- fold only A to Z, so the table is stored as sprn6257_tÉ_t.
CREATE TABLE dbo.[sprn6257_TÉ_t] (a INT, [ÉCOL] INT, [ÉD] INT, c INT);
GO
CREATE INDEX sprn6257_te_ix ON dbo.[sprn6257_TÉ_t] (a);
GO
EXEC sp_rename N'dbo.sprn6257_TÉ_t.sprn6257_te_ix', 'sprn6257_te_ix2', 'INDEX';
GO
EXEC sp_rename N'dbo.sprn6257_TÉ_t.c', 'c2', 'COLUMN';
GO
EXEC sp_rename N'dbo.sprn6257_TÉ_t.ÉD', 'ed2', 'COLUMN';
GO
-- a NULL @objtype finds the column too
EXEC sp_rename N'dbo.sprn6257_TÉ_t.a', 'a2';
GO
EXEC sp_rename N'dbo.sprn6257_TÉ_t.ÉCOL', 'ecol2';
GO
SELECT CAST(i.name AS NVARCHAR(100)) AS name FROM sys.indexes i INNER JOIN sys.tables t ON i.object_id = t.object_id
WHERE t.name = N'sprn6257_TÉ_t' AND i.index_id > 0;
GO
SELECT CAST(c.name AS NVARCHAR(100)) AS name FROM sys.columns c INNER JOIN sys.tables t ON c.object_id = t.object_id
WHERE t.name = N'sprn6257_TÉ_t' ORDER BY c.column_id;
GO
DROP TABLE dbo.[sprn6257_TÉ_t];
GO

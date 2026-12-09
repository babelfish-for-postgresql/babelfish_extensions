SELECT definition FROM sys.default_constraints where parent_object_id = OBJECT_ID('sys_default_constraints_vu_prepare_t1')
GO

SELECT COUNT(*) FROM sys.all_columns WHERE object_id = object_id('sys.default_constraints');
GO

SELECT definition FROM sys.default_constraints where parent_object_id = OBJECT_ID('sys_default_definitions_vu_prepare') ORDER BY definition;
GO

ALTER TABLE sys_default_definitions_vu_prepare ADD CONSTRAINT default_column_a_varchar DEFAULT 'ab' FOR column_a;
GO

SELECT COUNT(*) FROM sys.all_columns WHERE object_id = object_id('sys.default_constraints');
GO

-- Verify generated columns do not appear as default constraints (attgenerated filter working)
CREATE TABLE sys_default_constraints_vu_verify_generated (a INT DEFAULT 5, b AS (a + 1), c INT DEFAULT 10);
GO

-- Only columns with actual defaults (a, c) should appear, not generated column (b)
SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_generated');
GO

-- Verify same count in sys.all_objects for this table
SELECT COUNT(*) FROM sys.all_objects WHERE type = 'D' AND parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_generated');
GO

-- Verify default constraints appear correctly in sys.all_objects with correct type
SELECT type, type_desc FROM sys.all_objects
WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_generated') AND type = 'D'
ORDER BY name;
GO

-- Verify table with all columns having named defaults shows correct count
CREATE TABLE sys_default_constraints_vu_verify_alldef (a INT CONSTRAINT DF_alldef_a DEFAULT 1, b INT CONSTRAINT DF_alldef_b DEFAULT 2, c VARCHAR(10) CONSTRAINT DF_alldef_c DEFAULT 'abc');
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_alldef');
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type = 'D' AND parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_alldef');
GO

-- Verify table with NO defaults shows zero constraints
CREATE TABLE sys_default_constraints_vu_verify_nodef (a INT, b INT, c VARCHAR(10));
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_nodef');
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type = 'D' AND parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_nodef');
GO

-- Verify add default - constraint appears in both views
ALTER TABLE sys_default_constraints_vu_verify_nodef ADD CONSTRAINT DF_nodef_a DEFAULT 99 FOR a;
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_nodef');
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type = 'D' AND parent_object_id = OBJECT_ID('sys_default_constraints_vu_verify_nodef');
GO

-- ALTER TABLE ... DROP CONSTRAINT <name> of a DEFAULT constraint

-- A DEFAULT named in -vu-prepare may come from a version before the fix, which
-- kept no name; it can always be dropped by the name sys.default_constraints shows
DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_prepare_t1'))
EXEC('ALTER TABLE sys_default_constraints_vu_prepare_t1 DROP CONSTRAINT ' + @n)
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('sys_default_constraints_vu_prepare_t1');
GO

-- ALTER TABLE ... ADD CONSTRAINT <name> DEFAULT ... FOR, dropped by name
CREATE TABLE babel_6221_mytab (a INT PRIMARY KEY, b INT);
GO

ALTER TABLE babel_6221_mytab ADD CONSTRAINT DF_babel_6221_mytab DEFAULT (0) FOR b;
GO

INSERT INTO babel_6221_mytab (a) VALUES (1);
GO

ALTER TABLE babel_6221_mytab DROP CONSTRAINT DF_babel_6221_mytab;
GO

INSERT INTO babel_6221_mytab (a) VALUES (2);
GO

SELECT a, b FROM babel_6221_mytab ORDER BY a;
GO

-- a second drop fails with Msg 3728, as in T-SQL; IF EXISTS does not
ALTER TABLE babel_6221_mytab DROP CONSTRAINT DF_babel_6221_mytab;
GO

ALTER TABLE babel_6221_mytab DROP CONSTRAINT IF EXISTS DF_babel_6221_mytab;
GO

-- column-level CONSTRAINT <name> DEFAULT in CREATE TABLE
CREATE TABLE babel_6221_t1 (col1 INT CONSTRAINT babel_6221_c DEFAULT 0, col2 INT);
GO

ALTER TABLE babel_6221_t1 DROP CONSTRAINT babel_6221_c;
GO

INSERT INTO babel_6221_t1 (col2) VALUES (1);
GO

SELECT col1, col2 FROM babel_6221_t1;
GO

-- ALTER TABLE ... ADD <column> ... CONSTRAINT <name> DEFAULT; the name is case-insensitive
CREATE TABLE babel_6221_t2 (a INT);
GO

ALTER TABLE babel_6221_t2 ADD b INT NOT NULL CONSTRAINT babel_6221_df_t2b DEFAULT 1;
GO

ALTER TABLE babel_6221_t2 DROP CONSTRAINT [BABEL_6221_DF_T2B];
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t2');
GO

-- DROP CONSTRAINT IF EXISTS drops a named DEFAULT
CREATE TABLE babel_6221_t3 (a INT CONSTRAINT babel_6221_df_t3 DEFAULT 3);
GO

ALTER TABLE babel_6221_t3 DROP CONSTRAINT IF EXISTS babel_6221_df_t3;
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t3');
GO

-- a schema-qualified table; the same name may be used again in another schema
CREATE SCHEMA babel_6221_s;
GO

CREATE TABLE babel_6221_s.t4 (a INT CONSTRAINT babel_6221_df_t4 DEFAULT 4, b INT);
GO

CREATE TABLE babel_6221_t4 (a INT CONSTRAINT babel_6221_df_t4 DEFAULT 5);
GO

ALTER TABLE babel_6221_s.t4 DROP CONSTRAINT babel_6221_df_t4;
GO

INSERT INTO babel_6221_s.t4 (b) VALUES (1);
GO

SELECT a, b FROM babel_6221_s.t4;
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t4');
GO

-- the name is scoped to its table: another table of the schema does not find it
ALTER TABLE babel_6221_mytab DROP CONSTRAINT babel_6221_df_t4;
GO

-- the name follows a column rename and then a table rename
CREATE TABLE babel_6221_t5 (a INT, b INT);
GO

ALTER TABLE babel_6221_t5 ADD CONSTRAINT babel_6221_df_t5 DEFAULT 7 FOR b;
GO

EXEC sp_rename 'babel_6221_t5.b', 'b_renamed', 'COLUMN';
GO

EXEC sp_rename 'babel_6221_t5', 'babel_6221_t5_renamed', 'OBJECT';
GO

ALTER TABLE babel_6221_t5_renamed DROP CONSTRAINT babel_6221_df_t5;
GO

INSERT INTO babel_6221_t5_renamed (a) VALUES (1);
GO

SELECT a, b_renamed FROM babel_6221_t5_renamed;
GO

-- DEFAULT names are unique within a schema, as in T-SQL (Msg 2714)
CREATE TABLE babel_6221_t6 (a INT CONSTRAINT babel_6221_df_t6 DEFAULT 1, b INT, CONSTRAINT babel_6221_chk_t6 CHECK (a > 0));
GO

-- ... against another DEFAULT of the same table
ALTER TABLE babel_6221_t6 ADD CONSTRAINT babel_6221_df_t6 DEFAULT 2 FOR b;
GO

-- ... against a CHECK constraint of the same table
ALTER TABLE babel_6221_t6 ADD CONSTRAINT babel_6221_chk_t6 DEFAULT 2 FOR b;
GO

-- ... against a DEFAULT of another table of the schema
CREATE TABLE babel_6221_t7 (x INT CONSTRAINT babel_6221_df_t6 DEFAULT 1);
GO

-- ... within one CREATE TABLE
CREATE TABLE babel_6221_t7 (x INT CONSTRAINT babel_6221_df_t7 DEFAULT 1, y INT CONSTRAINT babel_6221_df_t7 DEFAULT 2);
GO

-- the failed statements left the existing default and its name in place
INSERT INTO babel_6221_t6 (b) VALUES (1);
GO

ALTER TABLE babel_6221_t6 DROP CONSTRAINT babel_6221_df_t6;
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t6');
GO

-- other constraint types are dropped by name as before
ALTER TABLE babel_6221_t6 DROP CONSTRAINT babel_6221_chk_t6;
GO

ALTER TABLE babel_6221_t6 DROP CONSTRAINT babel_6221_no_such_constraint;
GO

-- a failed ALTER inside a transaction does not record the name
BEGIN TRAN;
GO

ALTER TABLE babel_6221_t6 ADD CONSTRAINT babel_6221_df_bad DEFAULT 1 FOR no_such_column;
GO

IF @@TRANCOUNT > 0 COMMIT;
GO

SELECT COUNT(*) FROM sys.babelfish_identifier_mapping WHERE original_identifier_name = 'babel_6221_df_bad';
GO

-- DROP COLUMN and DROP TABLE remove the stored name; the name can then be used again
CREATE TABLE babel_6221_t8 (a INT, b INT CONSTRAINT babel_6221_df_t8b DEFAULT 1, c INT CONSTRAINT babel_6221_df_t8c DEFAULT 2);
GO

SELECT original_identifier_name FROM sys.babelfish_identifier_mapping WHERE parent_name = 'babel_6221_t8' ORDER BY original_identifier_name;
GO

ALTER TABLE babel_6221_t8 DROP COLUMN b;
GO

SELECT original_identifier_name FROM sys.babelfish_identifier_mapping WHERE parent_name = 'babel_6221_t8' ORDER BY original_identifier_name;
GO

CREATE TABLE babel_6221_t9 (a INT CONSTRAINT babel_6221_df_t8b DEFAULT 1);
GO

DROP TABLE babel_6221_t8;
GO

SELECT COUNT(*) FROM sys.babelfish_identifier_mapping WHERE parent_name = 'babel_6221_t8';
GO

CREATE TABLE babel_6221_t10 (a INT CONSTRAINT babel_6221_df_t8c DEFAULT 1);
GO

-- replacing a named default: a new named one takes over, an unnamed one forgets the name
-- (Babelfish still lets ADD DEFAULT overwrite an existing default: BABEL-4103)
CREATE TABLE babel_6221_t11 (a INT, b INT CONSTRAINT babel_6221_df_t11a DEFAULT 1, c INT CONSTRAINT babel_6221_df_t11c DEFAULT 1);
GO

ALTER TABLE babel_6221_t11 ADD CONSTRAINT babel_6221_df_t11b DEFAULT 2 FOR b;
GO

ALTER TABLE babel_6221_t11 DROP CONSTRAINT babel_6221_df_t11a;
GO

ALTER TABLE babel_6221_t11 ADD DEFAULT 3 FOR c;
GO

ALTER TABLE babel_6221_t11 DROP CONSTRAINT babel_6221_df_t11c;
GO

ALTER TABLE babel_6221_t11 DROP CONSTRAINT babel_6221_df_t11b;
GO

INSERT INTO babel_6221_t11 (a) VALUES (1);
GO

SELECT a, b, c FROM babel_6221_t11;
GO

-- unnamed defaults behave as before and are dropped by the name sys.default_constraints shows
CREATE TABLE babel_6221_t12 (a INT DEFAULT 5, b INT);
GO

ALTER TABLE babel_6221_t12 ADD DEFAULT 6 FOR b;
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t12') AND is_system_named = 1;
GO

DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t12') AND parent_column_id = 1)
EXEC('ALTER TABLE babel_6221_t12 DROP CONSTRAINT ' + @n)
GO

-- the system name is case-insensitive too
DECLARE @n sys.sysname = (SELECT UPPER(name) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t12'))
EXEC('ALTER TABLE babel_6221_t12 DROP CONSTRAINT ' + @n)
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t12');
GO

-- a system name of another table's default does not match (the name embeds an oid, so only the error number is shown)
CREATE TABLE babel_6221_t13 (a INT DEFAULT 3);
GO

DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t13'))
BEGIN TRY
	EXEC('ALTER TABLE babel_6221_t12 DROP CONSTRAINT ' + @n)
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER()
END CATCH
GO

-- a named default is also dropped by its system name
CREATE TABLE babel_6221_t14 (a INT CONSTRAINT babel_6221_df_t14 DEFAULT 3);
GO

DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t14'))
EXEC('ALTER TABLE babel_6221_t14 DROP CONSTRAINT ' + @n)
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t14');
GO

-- inside a procedure, executed twice (cached plan)
CREATE TABLE babel_6221_t15 (a INT);
GO

CREATE PROCEDURE babel_6221_p AS
BEGIN
	ALTER TABLE babel_6221_t15 ADD CONSTRAINT babel_6221_df_t15 DEFAULT 5 FOR a
	INSERT INTO babel_6221_t15 DEFAULT VALUES
	ALTER TABLE babel_6221_t15 DROP CONSTRAINT babel_6221_df_t15
	INSERT INTO babel_6221_t15 DEFAULT VALUES
	SELECT COUNT(*), COUNT(a) FROM babel_6221_t15
END
GO

EXEC babel_6221_p;
GO

EXEC babel_6221_p;
GO

-- a procedure that only adds the named default: after each run the name is dropped by name outside it
CREATE PROCEDURE babel_6221_p2 AS
	ALTER TABLE babel_6221_t15 ADD CONSTRAINT babel_6221_df2_t15 DEFAULT 6 FOR a
GO

EXEC babel_6221_p2;
GO

ALTER TABLE babel_6221_t15 DROP CONSTRAINT babel_6221_df2_t15;
GO

EXEC babel_6221_p2;
GO

SELECT name, is_system_named FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t15');
GO

ALTER TABLE babel_6221_t15 DROP CONSTRAINT babel_6221_df2_t15;
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t15');
GO

-- rowversion columns still reject a named default
EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore';
GO

CREATE TABLE babel_6221_t16 (a INT, rv ROWVERSION);
GO

ALTER TABLE babel_6221_t16 ADD CONSTRAINT babel_6221_df_t16 DEFAULT 1 FOR rv;
GO

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'strict';
GO

-- a DEFAULT name longer than 63 bytes is dropped by its full name, and its rows go too
CREATE TABLE babel_6221_t17 (a INT CONSTRAINT Babel_6221_A_Very_Long_Default_Constraint_Name_Exceeding_Sixty_Three_Bytes DEFAULT 1);
GO

SELECT COUNT(*) FROM sys.babelfish_identifier_mapping WHERE parent_name = 'babel_6221_t17';
GO

ALTER TABLE babel_6221_t17 DROP CONSTRAINT Babel_6221_A_Very_Long_Default_Constraint_Name_Exceeding_Sixty_Three_Bytes;
GO

SELECT COUNT(*) FROM sys.babelfish_identifier_mapping WHERE parent_name = 'babel_6221_t17';
GO

-- temp tables keep no DEFAULT name (they go away without a T-SQL DROP), so
-- unlike T-SQL their defaults cannot be dropped by the user-given name
CREATE TABLE #babel_6221_tmp (a INT CONSTRAINT babel_6221_df_tmp DEFAULT 5);
GO

ALTER TABLE #babel_6221_tmp DROP CONSTRAINT babel_6221_df_tmp;
GO

-- a named DEFAULT on a temp table gets the same checks as an unnamed one
CREATE FUNCTION babel_6221_f() RETURNS INT AS BEGIN RETURN 1 END;
GO

ALTER TABLE #babel_6221_tmp ADD DEFAULT babel_6221_f() FOR a;
GO

ALTER TABLE #babel_6221_tmp ADD CONSTRAINT babel_6221_df_tmp2 DEFAULT babel_6221_f() FOR a;
GO

DROP TABLE #babel_6221_tmp;
GO

-- a table variable with a named DEFAULT (T-SQL rejects the CONSTRAINT keyword there)
DECLARE @babel_6221_tv TABLE (a INT CONSTRAINT babel_6221_df_tv DEFAULT 0, b INT);
INSERT INTO @babel_6221_tv (b) VALUES (1);
SELECT a, b FROM @babel_6221_tv;
GO

SELECT COUNT(*) FROM sys.babelfish_identifier_mapping WHERE original_identifier_name = 'babel_6221_df_tv';
GO

-- a CHECK, PRIMARY KEY, UNIQUE or FOREIGN KEY may not take the name of a DEFAULT of the schema either
CREATE TABLE babel_6221_t18 (a INT CONSTRAINT babel_6221_df_t18 DEFAULT 1);
GO

ALTER TABLE babel_6221_t18 ADD CONSTRAINT babel_6221_df_t18 CHECK (a > 0);
GO

CREATE TABLE babel_6221_t19 (a INT CONSTRAINT babel_6221_df_t18 PRIMARY KEY);
GO

CREATE TABLE babel_6221_t19 (a INT, CONSTRAINT babel_6221_df_t18 UNIQUE (a));
GO

ALTER TABLE babel_6221_t18 ADD b INT CONSTRAINT babel_6221_df_t18 CHECK (b > 0);
GO

-- the system name of a default of a long-named table is accepted as sys.default_constraints shows it
CREATE TABLE babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars (a INT DEFAULT 1, b INT DEFAULT 2);
GO

-- the second column's default first, by its generated name, while the first one still exists:
-- the lookup takes the named column, not the first match, and column 1 keeps its default
DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars') AND parent_column_id = 2)
EXEC('ALTER TABLE babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars DROP CONSTRAINT ' + @n)
GO

SELECT parent_column_id FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars');
GO

DECLARE @n sys.sysname = (SELECT name FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars') AND parent_column_id = 1)
EXEC('ALTER TABLE babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars DROP CONSTRAINT ' + @n)
GO

SELECT parent_column_id FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t20_a_rather_long_table_name_of_fifty_five_chars');
GO

-- a table type keeps no DEFAULT name, so the name stays free after DROP TYPE
CREATE TYPE babel_6221_tt AS TABLE (a INT CONSTRAINT babel_6221_df_tt DEFAULT 1);
GO

DROP TYPE babel_6221_tt;
GO

CREATE TABLE babel_6221_t21 (a INT CONSTRAINT babel_6221_df_tt DEFAULT 1);
GO

ALTER TABLE babel_6221_t21 DROP CONSTRAINT babel_6221_df_tt;
GO

-- a named DEFAULT calling a system function on a temp table works as an unnamed one does
CREATE TABLE #babel_6221_tmp2 (a INT, b INT);
GO

ALTER TABLE #babel_6221_tmp2 ADD DEFAULT ISJSON('a') FOR a;
GO

ALTER TABLE #babel_6221_tmp2 ADD CONSTRAINT babel_6221_df_tmp3 DEFAULT ISJSON('b') FOR b;
GO

INSERT INTO #babel_6221_tmp2 DEFAULT VALUES;
SELECT a, b FROM #babel_6221_tmp2;
GO

DROP TABLE #babel_6221_tmp2;
GO

-- a name given twice in one ALTER TABLE, at least once to a DEFAULT, is a duplicate too
-- (Babelfish accepts only one ADD item per ALTER TABLE, so this is the reachable case)
CREATE TABLE babel_6221_t22 (a INT, b INT);
GO

ALTER TABLE babel_6221_t22 ADD c INT CONSTRAINT babel_6221_df_t22 DEFAULT 1 CONSTRAINT babel_6221_df_t22 CHECK (c > 0);
GO

SELECT COUNT(*) FROM sys.default_constraints WHERE parent_object_id = OBJECT_ID('babel_6221_t22');
GO

-- the name of a PostgreSQL NOT NULL constraint is taken too, as DROP CONSTRAINT would find it first
CREATE TABLE babel_6221_t23 (a INT NOT NULL, b INT);
GO

DECLARE @n sys.sysname = (SELECT conname FROM pg_catalog.pg_constraint WHERE conrelid = OBJECT_ID('babel_6221_t23') AND contype = 'n')
BEGIN TRY
	EXEC('ALTER TABLE babel_6221_t23 ADD CONSTRAINT ' + @n + ' DEFAULT 1 FOR b')
END TRY
BEGIN CATCH
	SELECT ERROR_NUMBER()
END CATCH
GO

-- constraints of a table type are not schema objects and may reuse a DEFAULT's name
CREATE TABLE babel_6221_t24 (a INT CONSTRAINT babel_6221_df_t24 DEFAULT 1);
GO

CREATE TYPE babel_6221_tt3 AS TABLE (a INT CONSTRAINT babel_6221_df_t24 CHECK (a > 0));
GO

DROP TYPE babel_6221_tt3;
GO

-- Unnamed defaults made in -vu-prepare, possibly by a version that stored no
-- names: each has a stored, system-generated name (backfilled by the upgrade
-- script when -vu-prepare ran on an older version)
SELECT parent_column_id, is_system_named,
	CASE WHEN name LIKE 'DF[_]sys[_]default[_]definitions[_]vu[_]prepare[_][0-9]%' THEN 'DF_<table>_<id>' ELSE name END
FROM sys.default_constraints
WHERE parent_object_id = OBJECT_ID('sys_default_definitions_vu_prepare') AND parent_column_id IN (2, 3, 4)
ORDER BY parent_column_id;
GO

SELECT truncated_identifier_name FROM sys.babelfish_identifier_mapping
WHERE pg_catalog_type = 2604 AND parent_name = 'sys_default_definitions_vu_prepare'
AND truncated_identifier_name IN ('column_b', 'column_c', 'column_d')
ORDER BY 1;
GO

SELECT COUNT(*) FROM sys.default_constraints d
WHERE d.parent_object_id = OBJECT_ID('sys_default_definitions_vu_prepare') AND OBJECT_ID(d.name, 'D') = d.object_id;
GO

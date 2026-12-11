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

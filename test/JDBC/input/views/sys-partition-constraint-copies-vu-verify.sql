USE sys_partition_constraint_copies_db;
GO

SELECT name, type FROM sys.objects WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' AND type IN ('C', 'F', 'PK', 'UQ') ORDER BY name;
GO

SELECT name, type FROM sys.all_objects WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' AND type IN ('C', 'F', 'PK', 'UQ') ORDER BY name;
GO

SELECT name, OBJECT_NAME(parent_object_id) AS parent, OBJECT_NAME(referenced_object_id) AS referenced FROM sys.foreign_keys WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT name, OBJECT_NAME(parent_object_id) AS parent FROM sys.check_constraints WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT name, type, OBJECT_NAME(parent_object_id) AS parent FROM sys.key_constraints WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

-- the partitions of a table are named after the MD5 of the table name; no
-- key constraint is listed on them
SELECT COUNT(*) AS partition_key_copies FROM sys.key_constraints WHERE name LIKE SUBSTRING(sys.fn_varbintohexstr(HASHBYTES('MD5', 'sys_partition_constraint_copies_pk')), 3, 32) + '[_]%';
GO

SELECT COUNT(*) AS partition_key_copies FROM sys.objects WHERE type IN ('PK', 'UQ') AND name LIKE SUBSTRING(sys.fn_varbintohexstr(HASHBYTES('MD5', 'sys_partition_constraint_copies_pk')), 3, 32) + '[_]%';
GO

SELECT COUNT(*) AS partition_key_copies FROM sys.all_objects WHERE type IN ('PK', 'UQ') AND name LIKE SUBSTRING(sys.fn_varbintohexstr(HASHBYTES('MD5', 'sys_partition_constraint_copies_pk')), 3, 32) + '[_]%';
GO

SELECT OBJECT_NAME(constraint_object_id) AS name, OBJECT_NAME(parent_object_id) AS parent, OBJECT_NAME(referenced_object_id) AS referenced FROM sys.foreign_key_columns WHERE OBJECT_NAME(constraint_object_id) LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT OBJECT_NAME(constid) AS name, OBJECT_NAME(fkeyid) AS parent, OBJECT_NAME(rkeyid) AS referenced FROM sys.sysforeignkeys WHERE OBJECT_NAME(constid) LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT CONSTRAINT_NAME, TABLE_NAME, CONSTRAINT_TYPE FROM information_schema.table_constraints WHERE CONSTRAINT_NAME LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY CONSTRAINT_NAME;
GO

SELECT CONSTRAINT_NAME, TABLE_NAME, COLUMN_NAME FROM information_schema.constraint_column_usage WHERE CONSTRAINT_NAME LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY CONSTRAINT_NAME, COLUMN_NAME;
GO

SELECT CONSTRAINT_NAME, TABLE_NAME, COLUMN_NAME, ORDINAL_POSITION FROM information_schema.key_column_usage WHERE CONSTRAINT_NAME LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY CONSTRAINT_NAME, ORDINAL_POSITION;
GO

EXEC sp_fkeys @fktable_name = 'sys_partition_constraint_copies_pt';
GO

EXEC sp_fkeys @fktable_name = 'sys_partition_constraint_copies_fr';
GO

EXEC sp_fkeys @pktable_name = 'sys_partition_constraint_copies_pk';
GO

USE master;
GO

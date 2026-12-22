SELECT name, type FROM sys.objects WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' AND type IN ('C', 'F') ORDER BY name;
GO

SELECT name, type FROM sys.all_objects WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' AND type IN ('C', 'F') ORDER BY name;
GO

SELECT name, OBJECT_NAME(parent_object_id) AS parent, OBJECT_NAME(referenced_object_id) AS referenced FROM sys.foreign_keys WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT name, OBJECT_NAME(parent_object_id) AS parent FROM sys.check_constraints WHERE name LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT OBJECT_NAME(constraint_object_id) AS name, OBJECT_NAME(parent_object_id) AS parent, OBJECT_NAME(referenced_object_id) AS referenced FROM sys.foreign_key_columns WHERE OBJECT_NAME(constraint_object_id) LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

SELECT OBJECT_NAME(constid) AS name, OBJECT_NAME(fkeyid) AS parent, OBJECT_NAME(rkeyid) AS referenced FROM sys.sysforeignkeys WHERE OBJECT_NAME(constid) LIKE 'sys[_]partition[_]constraint[_]copies[_]%' ORDER BY name;
GO

EXEC sp_fkeys @fktable_name = 'sys_partition_constraint_copies_pt';
GO

EXEC sp_fkeys @fktable_name = 'sys_partition_constraint_copies_fr';
GO

EXEC sp_fkeys @pktable_name = 'sys_partition_constraint_copies_pk';
GO

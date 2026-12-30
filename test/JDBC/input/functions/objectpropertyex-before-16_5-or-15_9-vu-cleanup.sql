-- =============== ACL tests ===============
DROP USER h092fe1_objectpropertyex_test_user
GO

DROP LOGIN h092fe1_objectpropertyex_test_login
GO

-- =============== Cross-database scoping ===============
DROP DATABASE h092fe1_objectpropertyex_otherdb
GO

-- =============== Properties test objects ===============

DROP INDEX h092fe1_objectpropertyex_idx ON h092fe1_objectpropertyex_indexed_table
GO

DROP TABLE h092fe1_objectpropertyex_indexed_table
GO

DROP TABLE h092fe1_objectpropertyex_noindex_table
GO

DROP TABLE h092fe1_objectpropertyex_default_table
GO

DROP TABLE h092fe1_objectpropertyex_notshipped_table
GO

DROP FUNCTION h092fe1_objectpropertyex_schemabound_fn
GO

DROP FUNCTION h092fe1_objectpropertyex_noschemabound_fn
GO

-- =============== IsSchemaBound - schema-bound view ===============

DROP VIEW h092fe1_objectpropertyex_schemabound_view
GO

-- =============== BaseType - additional object types ===============

DROP FUNCTION h092fe1_objectpropertyex_tvf
GO

DROP FUNCTION h092fe1_objectpropertyex_itvf
GO

DROP SEQUENCE h092fe1_objectpropertyex_test_seq
GO

DROP TABLE h092fe1_objectpropertyex_fk_table
GO

DROP TABLE h092fe1_objectpropertyex_constraint_table
GO

DROP TRIGGER h092fe1_objectpropertyex_test_trigger
GO

DROP TABLE h092fe1_objectpropertyex_trigger_table
GO

-- =============== Special Input Cases ===============

DROP TABLE h092fe1_objectpropertyex_specialinput_table
GO

-- =============== BaseType ===============

DROP TABLE h092fe1_objectpropertyex_basetype_table
GO

DROP TYPE h092fe1_objectpropertyex_basetype_tt
GO

DROP VIEW h092fe1_objectpropertyex_basetype_view
GO

DROP FUNCTION h092fe1_objectpropertyex_basetype_function
GO

DROP PROC h092fe1_objectpropertyex_basetype_proc
GO

-- =============== OwnerId ===============

DROP TABLE h092fe1_objectpropertyex_ownerid_schema.h092fe1_objectpropertyex_ownerid_table
GO

DROP SCHEMA h092fe1_objectpropertyex_ownerid_schema
GO

-- =============== Permission edge cases ===============
DROP TABLE h092fe1_objectpropertyex_oid_helper
GO

DROP TABLE h092fe1_objectpropertyex_perm_table
GO

DROP USER h092fe1_objectpropertyex_perm_user
GO

DROP LOGIN h092fe1_objectpropertyex_perm_login
GO

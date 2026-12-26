-- =============== ACL tests ===============
DROP USER h2e72ab_objectpropertyex_test_user
GO

DROP LOGIN h2e72ab_objectpropertyex_test_login
GO

-- =============== Cross-database scoping ===============
DROP DATABASE h2e72ab_objectpropertyex_otherdb
GO

-- =============== Properties test objects ===============

DROP INDEX h2e72ab_objectpropertyex_idx ON h2e72ab_objectpropertyex_indexed_table
GO

DROP TABLE h2e72ab_objectpropertyex_indexed_table
GO

DROP TABLE h2e72ab_objectpropertyex_noindex_table
GO

DROP TABLE h2e72ab_objectpropertyex_default_table
GO

DROP TABLE h2e72ab_objectpropertyex_notshipped_table
GO

DROP FUNCTION h2e72ab_objectpropertyex_schemabound_fn
GO

DROP FUNCTION h2e72ab_objectpropertyex_noschemabound_fn
GO

-- =============== IsSchemaBound - schema-bound view ===============

DROP VIEW h2e72ab_objectpropertyex_schemabound_view
GO

-- =============== BaseType - additional object types ===============

DROP FUNCTION h2e72ab_objectpropertyex_tvf
GO

DROP FUNCTION h2e72ab_objectpropertyex_itvf
GO

DROP SEQUENCE h2e72ab_objectpropertyex_test_seq
GO

DROP TABLE h2e72ab_objectpropertyex_fk_table
GO

DROP TABLE h2e72ab_objectpropertyex_constraint_table
GO

DROP TRIGGER h2e72ab_objectpropertyex_test_trigger
GO

DROP TABLE h2e72ab_objectpropertyex_trigger_table
GO

-- =============== Special Input Cases ===============

DROP TABLE h2e72ab_objectpropertyex_specialinput_table
GO

-- =============== BaseType ===============

DROP TABLE h2e72ab_objectpropertyex_basetype_table
GO

DROP TYPE h2e72ab_objectpropertyex_basetype_tt
GO

DROP VIEW h2e72ab_objectpropertyex_basetype_view
GO

DROP FUNCTION h2e72ab_objectpropertyex_basetype_function
GO

DROP PROC h2e72ab_objectpropertyex_basetype_proc
GO

-- =============== OwnerId ===============

DROP TABLE h2e72ab_objectpropertyex_ownerid_schema.h2e72ab_objectpropertyex_ownerid_table
GO

DROP SCHEMA h2e72ab_objectpropertyex_ownerid_schema
GO

-- =============== Permission edge cases ===============
DROP TABLE h2e72ab_objectpropertyex_oid_helper
GO

DROP TABLE h2e72ab_objectpropertyex_perm_table
GO

DROP USER h2e72ab_objectpropertyex_perm_user
GO

DROP LOGIN h2e72ab_objectpropertyex_perm_login
GO

-- Setup
CREATE SCHEMA h2e72ab_objectpropertyex_ownerid_schema
GO

CREATE TABLE h2e72ab_objectpropertyex_ownerid_schema.h2e72ab_objectpropertyex_ownerid_table(a int) 
GO

-- =============== BaseType ===============
-- Setup
CREATE TABLE h2e72ab_objectpropertyex_basetype_table(a int)
GO

CREATE TYPE h2e72ab_objectpropertyex_basetype_tt AS TABLE(a int)
GO

CREATE VIEW h2e72ab_objectpropertyex_basetype_view AS
SELECT 1
GO

CREATE FUNCTION h2e72ab_objectpropertyex_basetype_function()
RETURNS INTEGER
AS
BEGIN
RETURN 1;
END
GO

CREATE PROC h2e72ab_objectpropertyex_basetype_proc
AS
SELECT 1
GO

-- =============== Special Input Cases ===============

-- Setup
CREATE TABLE h2e72ab_objectpropertyex_specialinput_table(a int)
GO

-- =============== BaseType - additional object types ===============

-- Trigger
CREATE TABLE h2e72ab_objectpropertyex_trigger_table(a int)
GO

CREATE TRIGGER h2e72ab_objectpropertyex_test_trigger ON h2e72ab_objectpropertyex_trigger_table
AFTER INSERT AS
BEGIN
    SELECT 1
END
GO

-- Constraints: PK, FK, CHECK, DEFAULT
CREATE TABLE h2e72ab_objectpropertyex_constraint_table(
    a int,
    b int DEFAULT 42,
    c int CHECK (c > 0),
    CONSTRAINT h2e72ab_objectpropertyex_pk PRIMARY KEY (a)
)
GO

CREATE TABLE h2e72ab_objectpropertyex_fk_table(
    x int,
    CONSTRAINT h2e72ab_objectpropertyex_fk FOREIGN KEY (x) REFERENCES h2e72ab_objectpropertyex_constraint_table(a)
)
GO

-- Sequence
CREATE SEQUENCE h2e72ab_objectpropertyex_test_seq START WITH 1
GO

-- Inline table-valued function
CREATE FUNCTION h2e72ab_objectpropertyex_itvf()
RETURNS TABLE
AS
RETURN (SELECT 1 AS col1)
GO

-- Multi-statement table-valued function
CREATE FUNCTION h2e72ab_objectpropertyex_tvf()
RETURNS @result TABLE (col1 int)
AS
BEGIN
    INSERT @result VALUES (1)
    RETURN
END
GO

-- =============== Properties test objects ===============

-- IsSchemaBound
CREATE FUNCTION h2e72ab_objectpropertyex_schemabound_fn()
RETURNS int
WITH SCHEMABINDING
BEGIN
    RETURN 1
END
GO

CREATE FUNCTION h2e72ab_objectpropertyex_noschemabound_fn()
RETURNS int
BEGIN
    RETURN 1
END
GO

-- IsIndexed
CREATE TABLE h2e72ab_objectpropertyex_indexed_table(a int)
GO

CREATE INDEX h2e72ab_objectpropertyex_idx ON h2e72ab_objectpropertyex_indexed_table(a)
GO

CREATE TABLE h2e72ab_objectpropertyex_noindex_table(a int)
GO

-- IsDefaultCnst
CREATE TABLE h2e72ab_objectpropertyex_default_table(a int DEFAULT 10)
GO

-- IsMSShipped
CREATE TABLE h2e72ab_objectpropertyex_notshipped_table(a int)
GO

-- =============== IsSchemaBound - schema-bound view ===============

CREATE VIEW h2e72ab_objectpropertyex_schemabound_view
WITH SCHEMABINDING
AS
SELECT 1 AS col1
GO

-- =============== Cross-database scoping ===============
CREATE DATABASE h2e72ab_objectpropertyex_otherdb
GO

USE h2e72ab_objectpropertyex_otherdb
GO

CREATE TABLE h2e72ab_objectpropertyex_otherdb_table(a int)
GO

USE master
GO

-- =============== Permission edge cases (OID helper) ===============
CREATE TABLE h2e72ab_objectpropertyex_perm_table(a int)
GO

CREATE TRIGGER h2e72ab_objectpropertyex_perm_trigger ON h2e72ab_objectpropertyex_perm_table INSTEAD OF INSERT
AS
BEGIN
    SELECT * FROM h2e72ab_objectpropertyex_perm_table
END
GO
-- Store OIDs so restricted users can bypass OBJECT_ID() limitation
CREATE TABLE h2e72ab_objectpropertyex_oid_helper(name varchar(100), oid_val int)
GO

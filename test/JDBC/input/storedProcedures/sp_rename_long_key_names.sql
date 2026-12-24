-- PRIMARY KEY and UNIQUE names of 64 bytes or more keep their name after the
-- table is renamed, whether given at CREATE or by sp_rename
CREATE SCHEMA sprnlk_s;
GO

CREATE TABLE sprnlk_t1 (
    a INT CONSTRAINT sprnlk_t1_pk_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa PRIMARY KEY,
    b INT CONSTRAINT sprnlk_t1_uq_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa UNIQUE,
    c INT CONSTRAINT sprnlk_t1_ck_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa CHECK (c > 0));
GO

CREATE TABLE sprnlk_s.sprnlk_t2 (
    a INT CONSTRAINT sprnlk_t2_pk PRIMARY KEY,
    b INT CONSTRAINT sprnlk_t2_uq UNIQUE,
    c INT);
GO

CREATE INDEX sprnlk_t2_ix_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa ON sprnlk_s.sprnlk_t2 (c);
GO

EXEC sp_rename 'sprnlk_s.sprnlk_t2_pk', 'sprnlk_t2_pk_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb', 'OBJECT';
GO

EXEC sp_rename 'sprnlk_s.sprnlk_t2.sprnlk_t2_uq', 'sprnlk_t2_uq_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb', 'INDEX';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id IN (OBJECT_ID('sprnlk_t1'), OBJECT_ID('sprnlk_s.sprnlk_t2')) ORDER BY name;
GO

-- rename the tables
EXEC sp_rename 'sprnlk_t1', 'sprnlk_t1_new', 'OBJECT';
GO

EXEC sp_rename 'sprnlk_s.sprnlk_t2', 'sprnlk_t2_new', 'OBJECT';
GO

SELECT name, type FROM sys.objects WHERE parent_object_id IN (OBJECT_ID('sprnlk_t1_new'), OBJECT_ID('sprnlk_s.sprnlk_t2_new')) ORDER BY name;
GO

SELECT name, type FROM sys.key_constraints WHERE parent_object_id IN (OBJECT_ID('sprnlk_t1_new'), OBJECT_ID('sprnlk_s.sprnlk_t2_new')) ORDER BY name;
GO

SELECT name, type_desc FROM sys.indexes WHERE object_id IN (OBJECT_ID('sprnlk_t1_new'), OBJECT_ID('sprnlk_s.sprnlk_t2_new')) AND name IS NOT NULL ORDER BY name;
GO

-- the keys can still be renamed and dropped by their long names
EXEC sp_rename 'sprnlk_t1_pk_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'sprnlk_t1_pk', 'OBJECT';
GO

ALTER TABLE sprnlk_s.sprnlk_t2_new DROP CONSTRAINT sprnlk_t2_uq_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb;
GO

-- the ordinary index is still found by its name on the new table
DROP INDEX sprnlk_t2_ix_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa ON sprnlk_s.sprnlk_t2_new;
GO

SELECT name, type FROM sys.objects WHERE parent_object_id IN (OBJECT_ID('sprnlk_t1_new'), OBJECT_ID('sprnlk_s.sprnlk_t2_new')) ORDER BY name;
GO

SELECT name FROM sys.indexes WHERE object_id IN (OBJECT_ID('sprnlk_t1_new'), OBJECT_ID('sprnlk_s.sprnlk_t2_new')) AND name IS NOT NULL ORDER BY name;
GO

DROP TABLE sprnlk_t1_new;
GO

DROP TABLE sprnlk_s.sprnlk_t2_new;
GO

DROP SCHEMA sprnlk_s;
GO

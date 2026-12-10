-- ALTER TABLE ... ALTER COLUMN ... COLLATE on columns that other objects depend on.
-- SQL Server rejects ALTER COLUMN on a column that a key, a constraint, a computed
-- column or a schema-bound view depends on. Babelfish rebuilds indexes and
-- constraints as for any ALTER COLUMN, and raises an error where they cannot be
-- rebuilt.

-- Primary key: rebuilt, the key compares with the new collation
CREATE TABLE alter_col_collate_pk (c varchar(10) COLLATE Latin1_General_CS_AS NOT NULL PRIMARY KEY);
GO

INSERT INTO alter_col_collate_pk VALUES ('a');
GO

ALTER TABLE alter_col_collate_pk ALTER COLUMN c varchar(20) COLLATE Latin1_General_CI_AS NOT NULL;
GO

SELECT collation_name, max_length FROM sys.columns WHERE object_id = OBJECT_ID('alter_col_collate_pk');
GO

-- 'A' equals 'a' now
INSERT INTO alter_col_collate_pk VALUES ('A');
GO

-- Unique constraint: 'a' and 'A' are equal in the new collation, so the unique
-- index cannot be rebuilt and the column keeps its collation
CREATE TABLE alter_col_collate_uq (c varchar(10) COLLATE Latin1_General_CS_AS UNIQUE);
GO

INSERT INTO alter_col_collate_uq VALUES ('a'), ('A');
GO

ALTER TABLE alter_col_collate_uq ALTER COLUMN c varchar(10) COLLATE Latin1_General_CI_AS;
GO

SELECT collation_name FROM sys.columns WHERE object_id = OBJECT_ID('alter_col_collate_uq');
GO

DELETE FROM alter_col_collate_uq WHERE c = 'A';
GO

ALTER TABLE alter_col_collate_uq ALTER COLUMN c varchar(10) COLLATE Latin1_General_CI_AS;
GO

SELECT collation_name FROM sys.columns WHERE object_id = OBJECT_ID('alter_col_collate_uq');
GO

-- Index: rebuilt in the new collation. BIN2 sorts 'B' and 'D' before 'a' and 'c',
-- CI_AS sorts a, B, c, D, so a scan of an index kept in the old order would miss
-- rows and return them in the old order. Index scans are forced and shown.
CREATE TABLE alter_col_collate_ix_bin (c varchar(10) COLLATE Latin1_General_BIN2);
GO

CREATE INDEX alter_col_collate_ix_bin_c ON alter_col_collate_ix_bin (c);
GO

INSERT INTO alter_col_collate_ix_bin VALUES ('A'), ('a'), ('B'), ('c'), ('D');
GO

INSERT INTO alter_col_collate_ix_bin SELECT 'x' + d1.d + d2.d + d3.d
FROM (VALUES ('0'), ('1'), ('2'), ('3'), ('4'), ('5'), ('6'), ('7'), ('8'), ('9')) d1(d)
CROSS JOIN (VALUES ('0'), ('1'), ('2'), ('3'), ('4'), ('5'), ('6'), ('7'), ('8'), ('9')) d2(d)
CROSS JOIN (VALUES ('0'), ('1'), ('2'), ('3'), ('4'), ('5'), ('6'), ('7'), ('8'), ('9')) d3(d);
GO

CREATE TABLE alter_col_collate_ix_ci (c varchar(10) COLLATE Latin1_General_CI_AS);
GO

CREATE INDEX alter_col_collate_ix_ci_c ON alter_col_collate_ix_ci (c);
GO

INSERT INTO alter_col_collate_ix_ci SELECT c FROM alter_col_collate_ix_bin;
GO

ALTER TABLE alter_col_collate_ix_bin ALTER COLUMN c varchar(10) COLLATE Latin1_General_CI_AS;
GO

ALTER TABLE alter_col_collate_ix_ci ALTER COLUMN c varchar(10) COLLATE Latin1_General_BIN2;
GO

SELECT set_config('enable_seqscan', 'off', false);
GO

SELECT set_config('enable_bitmapscan', 'off', false);
GO

-- BIN2 to CI_AS: 'A' and 'a' are equal, range in CI_AS order
SELECT COUNT(*) AS eq_a FROM alter_col_collate_ix_bin WHERE c = 'a';
GO

SELECT c FROM alter_col_collate_ix_bin WHERE c BETWEEN 'b' AND 'd' ORDER BY c;
GO

-- CI_AS to BIN2: only 'a' equals 'a', range in binary order
SELECT COUNT(*) AS eq_a FROM alter_col_collate_ix_ci WHERE c = 'a';
GO

SELECT c FROM alter_col_collate_ix_ci WHERE c BETWEEN 'B' AND 'c' ORDER BY c;
GO

SELECT set_config('babelfishpg_tsql.explain_costs', 'off', false);
GO

SET BABELFISH_SHOWPLAN_ALL ON;
GO

SELECT COUNT(*) AS eq_a FROM alter_col_collate_ix_bin WHERE c = 'a';
GO

SELECT c FROM alter_col_collate_ix_bin WHERE c BETWEEN 'b' AND 'd' ORDER BY c;
GO

SELECT COUNT(*) AS eq_a FROM alter_col_collate_ix_ci WHERE c = 'a';
GO

SELECT c FROM alter_col_collate_ix_ci WHERE c BETWEEN 'B' AND 'c' ORDER BY c;
GO

SET BABELFISH_SHOWPLAN_ALL OFF;
GO

SELECT set_config('babelfishpg_tsql.explain_costs', 'on', false);
GO

SELECT set_config('enable_seqscan', 'on', false);
GO

SELECT set_config('enable_bitmapscan', 'on', false);
GO

-- Foreign key: the same collation as the referenced column works, another one is rejected
CREATE TABLE alter_col_collate_ref (c varchar(10) COLLATE Latin1_General_CI_AS NOT NULL PRIMARY KEY);
GO

CREATE TABLE alter_col_collate_fk (c varchar(10) COLLATE Latin1_General_CI_AS REFERENCES alter_col_collate_ref (c));
GO

ALTER TABLE alter_col_collate_fk ALTER COLUMN c varchar(20) COLLATE Latin1_General_CI_AS;
GO

ALTER TABLE alter_col_collate_fk ALTER COLUMN c varchar(20) COLLATE Latin1_General_CS_AS;
GO

SELECT collation_name, max_length FROM sys.columns WHERE object_id = OBJECT_ID('alter_col_collate_fk');
GO

-- CHECK constraint: rebuilt, the check compares with the new collation
CREATE TABLE alter_col_collate_ck (c varchar(10) COLLATE Latin1_General_CS_AS CHECK (c <> 'x'));
GO

ALTER TABLE alter_col_collate_ck ALTER COLUMN c varchar(20) COLLATE Latin1_General_CI_AS;
GO

INSERT INTO alter_col_collate_ck VALUES ('X');
GO

-- Computed column: rejected
CREATE TABLE alter_col_collate_cc (c varchar(10) COLLATE Latin1_General_CS_AS, u AS UPPER(c));
GO

ALTER TABLE alter_col_collate_cc ALTER COLUMN c varchar(20) COLLATE Latin1_General_CI_AS;
GO

-- Schema-bound view: rejected
CREATE TABLE alter_col_collate_v (c varchar(10) COLLATE Latin1_General_CS_AS);
GO

CREATE VIEW alter_col_collate_vw WITH SCHEMABINDING AS SELECT c FROM dbo.alter_col_collate_v;
GO

ALTER TABLE alter_col_collate_v ALTER COLUMN c varchar(20) COLLATE Latin1_General_CI_AS;
GO

-- User-defined type: accepted, as COLLATE on a user-defined type in CREATE TABLE
-- (SQL Server rejects both)
CREATE TYPE alter_col_collate_udt FROM varchar(10);
GO

CREATE TABLE alter_col_collate_u (c alter_col_collate_udt COLLATE Latin1_General_CI_AS);
GO

ALTER TABLE alter_col_collate_u ALTER COLUMN c alter_col_collate_udt COLLATE Latin1_General_CS_AS;
GO

SELECT collation_name FROM sys.columns WHERE object_id = OBJECT_ID('alter_col_collate_u');
GO

DROP VIEW alter_col_collate_vw;
GO

DROP TABLE alter_col_collate_v, alter_col_collate_cc, alter_col_collate_ck, alter_col_collate_fk,
    alter_col_collate_ref, alter_col_collate_uq, alter_col_collate_pk, alter_col_collate_u,
    alter_col_collate_ix_bin, alter_col_collate_ix_ci;
GO

DROP TYPE alter_col_collate_udt;
GO

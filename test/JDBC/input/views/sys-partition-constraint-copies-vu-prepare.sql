-- PostgreSQL keeps a copy of each CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE
-- constraint per partition; the catalog views list the constraint once, as
-- T-SQL does. The objects live in their own database, so that the partition
-- scheme does not show in master's sys.data_spaces while the other tests'
-- verify steps run after an upgrade or a restore.
CREATE DATABASE sys_partition_constraint_copies_db;
GO

USE sys_partition_constraint_copies_db;
GO

CREATE TABLE sys_partition_constraint_copies_ref (a INT CONSTRAINT sys_partition_constraint_copies_ref_pk PRIMARY KEY);
GO

CREATE PARTITION FUNCTION sys_partition_constraint_copies_pf (INT) AS RANGE RIGHT FOR VALUES (10, 20);
GO

CREATE PARTITION SCHEME sys_partition_constraint_copies_ps AS PARTITION sys_partition_constraint_copies_pf ALL TO ([PRIMARY]);
GO

-- a partitioned table with a CHECK and a FOREIGN KEY
CREATE TABLE sys_partition_constraint_copies_pt (
    a INT, b INT CONSTRAINT sys_partition_constraint_copies_pt_ck CHECK (b > 0),
    c INT CONSTRAINT sys_partition_constraint_copies_pt_fk REFERENCES sys_partition_constraint_copies_ref (a))
    ON sys_partition_constraint_copies_ps (a);
GO

-- a partitioned table with a PRIMARY KEY and a UNIQUE constraint, referenced
-- by a FOREIGN KEY
CREATE TABLE sys_partition_constraint_copies_pk (
    a INT NOT NULL, b INT,
    CONSTRAINT sys_partition_constraint_copies_pk_pk PRIMARY KEY (a),
    CONSTRAINT sys_partition_constraint_copies_pk_uq UNIQUE (a, b))
    ON sys_partition_constraint_copies_ps (a);
GO

CREATE TABLE sys_partition_constraint_copies_fr (
    x INT CONSTRAINT sys_partition_constraint_copies_fr_fk REFERENCES sys_partition_constraint_copies_pk (a));
GO

USE master;
GO

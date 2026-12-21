-- PostgreSQL keeps a copy of each CHECK and FOREIGN KEY per partition; the
-- catalog views list the constraint once, as T-SQL does
CREATE TABLE sys_pcc_ref (a INT PRIMARY KEY);
GO

CREATE PARTITION FUNCTION sys_pcc_pf (INT) AS RANGE RIGHT FOR VALUES (10, 20);
GO

CREATE PARTITION SCHEME sys_pcc_ps AS PARTITION sys_pcc_pf ALL TO ([PRIMARY]);
GO

-- a partitioned table with a CHECK and a FOREIGN KEY
CREATE TABLE sys_pcc_pt (
    a INT, b INT CONSTRAINT sys_pcc_pt_ck CHECK (b > 0),
    c INT CONSTRAINT sys_pcc_pt_fk REFERENCES sys_pcc_ref (a)) ON sys_pcc_ps (a);
GO

-- a FOREIGN KEY that references a partitioned table
CREATE TABLE sys_pcc_pk (a INT NOT NULL, CONSTRAINT sys_pcc_pk_pk PRIMARY KEY (a)) ON sys_pcc_ps (a);
GO

CREATE TABLE sys_pcc_fr (x INT CONSTRAINT sys_pcc_fr_fk REFERENCES sys_pcc_pk (a));
GO

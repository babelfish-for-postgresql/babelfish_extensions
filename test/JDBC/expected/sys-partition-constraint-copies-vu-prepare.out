-- PostgreSQL keeps a copy of each CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE
-- constraint per partition; the catalog views list the constraint once, as
-- T-SQL does. The partitioned objects are created in the verify step: a
-- partition scheme left in place here would show in sys.data_spaces while
-- the other tests' verify steps run after an upgrade or a restore.
CREATE TABLE sys_partition_constraint_copies_ref (a INT CONSTRAINT sys_partition_constraint_copies_ref_pk PRIMARY KEY);
GO

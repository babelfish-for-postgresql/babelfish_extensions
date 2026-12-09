# Constraint names are schema-scoped, and DEFAULT names are kept in a catalog
# of their own. Two sessions must not both find a name free and both take it:
# the second session waits for the first one's name lock, then sees its
# committed name (Msg 2714) or, after a rollback, takes the name itself.
# s2 reports the error number as a result (TRY/CATCH), because the harness
# prints a raised error as soon as it arrives, racing the next step's line.

setup
{
  CREATE TABLE default_name_lock_t1 (a INT, b INT);
  CREATE TABLE default_name_lock_t2 (a INT, b INT);
}

teardown
{
  DROP TABLE default_name_lock_t1, default_name_lock_t2;
}

session s1
setup		{ BEGIN TRAN; }
step s1d	{ ALTER TABLE default_name_lock_t1 ADD CONSTRAINT default_name_lock_n DEFAULT 1 FOR a; }
step s1k	{ ALTER TABLE default_name_lock_t1 ADD CONSTRAINT default_name_lock_n CHECK (b > 0); }
step s1c	{ COMMIT; }
step s1r	{ ROLLBACK; }

session s2
step s2d	{
  BEGIN TRY
    ALTER TABLE default_name_lock_t2 ADD CONSTRAINT default_name_lock_n DEFAULT 2 FOR a;
    SELECT 0 AS error_number;
  END TRY
  BEGIN CATCH
    SELECT ERROR_NUMBER() AS error_number;
  END CATCH
}
step s2k	{
  BEGIN TRY
    ALTER TABLE default_name_lock_t2 ADD CONSTRAINT default_name_lock_n CHECK (b > 0);
    SELECT 0 AS error_number;
  END TRY
  BEGIN CATCH
    SELECT ERROR_NUMBER() AS error_number;
  END CATCH
}
step s2s	{
  SELECT OBJECT_NAME(parent_object_id), name, type FROM sys.default_constraints WHERE name = 'default_name_lock_n'
  UNION ALL
  SELECT OBJECT_NAME(parent_object_id), name, type FROM sys.check_constraints WHERE name = 'default_name_lock_n'
  ORDER BY 1, 3;
}

# the same DEFAULT name on two tables: s2 waits, then fails with Msg 2714
permutation s1d s2d s1c s2s

# a CHECK takes the name first: s2's DEFAULT waits, then fails with Msg 2714
permutation s1k s2d s1c s2s

# a DEFAULT takes the name first: s2's CHECK waits, then fails with Msg 2714
permutation s1d s2k s1c s2s

# s1 rolls back: s2 waits, then takes the name
permutation s1d s2d s1r s2s

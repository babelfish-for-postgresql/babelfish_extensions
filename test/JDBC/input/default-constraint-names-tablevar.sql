-- a table variable outlives a ROLLBACK of the transaction that created its
-- temp schema; dropping it at the end of the procedure must not touch the
-- DEFAULT name catalog
CREATE TYPE dcn_tv_type AS TABLE (i INT, j INT);
GO

CREATE TYPE dcn_tv_type2 AS TABLE (i INT CONSTRAINT dcn_tv_df DEFAULT 1, j INT);
GO

CREATE PROCEDURE dcn_tv_p1 AS
BEGIN
	DECLARE @tv dcn_tv_type;
	BEGIN TRAN INSERT @tv VALUES (1, 2);
	ROLLBACK;
	SELECT * FROM @tv;
END
GO

EXEC dcn_tv_p1;
GO

CREATE PROCEDURE dcn_tv_p2 AS
BEGIN
	DECLARE @tv dcn_tv_type2;
	BEGIN TRAN INSERT @tv (j) VALUES (2);
	ROLLBACK;
	SELECT * FROM @tv;
END
GO

EXEC dcn_tv_p2;
GO

-- with temp_table_xact_support off a #temp table outlives the ROLLBACK of
-- the temp schema it was created in; ALTER TABLE on it must not touch the
-- DEFAULT name catalog either
SELECT set_config('babelfishpg_tsql.temp_table_xact_support', 'off', false);
GO
BEGIN TRAN;
CREATE TABLE #dcn_tv_t (a INT, b INT);
ROLLBACK;
GO
CREATE TABLE #dcn_tv_u (x INT);
GO
ALTER TABLE #dcn_tv_t ADD DEFAULT 1 FOR b;
GO
SELECT set_config('babelfishpg_tsql.temp_table_xact_support', 'on', false);
GO

-- the session still works
SELECT 1;
GO

DROP PROCEDURE dcn_tv_p1;
GO
DROP PROCEDURE dcn_tv_p2;
GO
DROP TYPE dcn_tv_type;
GO
DROP TYPE dcn_tv_type2;
GO

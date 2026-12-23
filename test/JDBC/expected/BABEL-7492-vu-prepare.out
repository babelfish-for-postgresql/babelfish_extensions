SET NOCOUNT ON
GO

-- Objects with a COALESCE that the planner reduces to one argument. The
-- verify reads them after an upgrade. CHAR and BINARY values have full
-- length so that every source version stores the same data.
CREATE TABLE babel_7492_vu_t (c5 CHAR(5), b5 BINARY(5))
GO
INSERT INTO babel_7492_vu_t VALUES ('abcde', 0x0102030405)
GO

CREATE VIEW babel_7492_vu_v1 AS SELECT COALESCE(NULL, c5) AS r FROM babel_7492_vu_t
GO
CREATE VIEW babel_7492_vu_v2 AS SELECT COALESCE(NULL, b5) AS r FROM babel_7492_vu_t
GO

CREATE PROCEDURE babel_7492_vu_p @p CHAR(5) AS
SELECT COALESCE(NULL, @p) AS r
GO

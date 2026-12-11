-- default constraint: one new value per row, evaluated for every row of a multi-row INSERT
CREATE TABLE uuidv7_vu_prepare_t1 (id INT IDENTITY, i INT, u UNIQUEIDENTIFIER DEFAULT uuidv7() NOT NULL PRIMARY KEY)
GO

WITH n AS (SELECT 1 AS i UNION ALL SELECT i + 1 FROM n WHERE i < 50)
INSERT INTO uuidv7_vu_prepare_t1 (i) SELECT i FROM n
GO

CREATE PROCEDURE uuidv7_vu_prepare_p1 AS SELECT CASE WHEN uuidv7() IS NOT NULL THEN 'ok' END
GO

CREATE FUNCTION uuidv7_vu_prepare_f1() RETURNS UNIQUEIDENTIFIER AS BEGIN RETURN uuidv7() END
GO

CREATE VIEW uuidv7_vu_prepare_v1 AS SELECT uuidv7() AS u
GO

SELECT uuidv7() AS u INTO uuidv7_vu_prepare_t2
GO

-- Views and a procedure over UNION/INTERSECT/EXCEPT branches that group, remove
-- duplicates or sort on a column whose type differs from the result type
CREATE TABLE babel_6446_vu_s (vc varchar(100), nvc nvarchar(100), c char(10))
GO
INSERT INTO babel_6446_vu_s VALUES ('30','30','30'), ('030','030','030'), ('7','7','7'),
  ('10','10','10'), ('30','30','30'), (NULL,NULL,NULL)
GO
CREATE TABLE babel_6446_vu_n (i int)
GO
INSERT INTO babel_6446_vu_n VALUES (1), (1), (2), (NULL)
GO

CREATE VIEW babel_6446_vu_v1 AS
SELECT vc AS k FROM babel_6446_vu_s GROUP BY vc UNION ALL SELECT 40 AS k
GO
CREATE VIEW babel_6446_vu_v2 AS
SELECT DISTINCT nvc AS k FROM babel_6446_vu_s UNION ALL SELECT 40
GO
CREATE VIEW babel_6446_vu_v3 AS
SELECT c AS k, COUNT(*) AS n FROM babel_6446_vu_s GROUP BY c UNION ALL SELECT 40, 0
GO
CREATE VIEW babel_6446_vu_v4 AS
SELECT 40 AS k UNION ALL (SELECT TOP 3 vc FROM babel_6446_vu_s ORDER BY vc)
GO
CREATE VIEW babel_6446_vu_v5 AS
SELECT i AS k, COUNT(*) AS n FROM babel_6446_vu_n GROUP BY i UNION SELECT CAST(3.5 AS numeric(4,1)), 1
GO
CREATE VIEW babel_6446_vu_v6 AS
SELECT vc AS k FROM babel_6446_vu_s GROUP BY vc UNION ALL SELECT CAST(40.5 AS float)
GO
-- nested: each inner node removes duplicates in its own type
CREATE VIEW babel_6446_vu_v7 AS
SELECT vc AS k FROM babel_6446_vu_s GROUP BY vc UNION SELECT nvc FROM babel_6446_vu_s GROUP BY nvc UNION ALL SELECT 40
GO
CREATE VIEW babel_6446_vu_v8 AS
SELECT 40 AS k UNION ALL (SELECT DISTINCT vc FROM babel_6446_vu_s INTERSECT SELECT DISTINCT c FROM babel_6446_vu_s)
GO
CREATE PROCEDURE babel_6446_vu_p1 AS
SELECT vc AS k FROM babel_6446_vu_s GROUP BY vc UNION ALL SELECT 40 ORDER BY 1
GO

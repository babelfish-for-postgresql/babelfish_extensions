-- Views created before the fix keep the column types saved at that time,
-- so recreate them to pick up the ABS typmod resolution.
DROP VIEW abs_typmod_v1
GO

DROP VIEW abs_typmod_v2
GO

DROP VIEW abs_typmod_v3
GO

CREATE VIEW abs_typmod_v1 AS
SELECT b, abs(a) AS abs_a, abs(a) * abs(b) AS abs_mul, abs(a) + abs(b) AS abs_add
FROM abs_typmod_t
GO

CREATE VIEW abs_typmod_v2 AS
SELECT b, case when 1=1 then abs(a) else 0 end AS abs_case
FROM abs_typmod_t
GO

CREATE VIEW abs_typmod_v3 AS
SELECT sum(case when 1=1 then abs(a) else 0 end) AS abs_sum
FROM abs_typmod_t
GO

SELECT abs_a, abs_mul, abs_add FROM abs_typmod_v1 ORDER BY b
GO

SELECT abs_case FROM abs_typmod_v2 ORDER BY b
GO

SELECT abs_sum FROM abs_typmod_v3
GO

EXEC abs_typmod_p1
GO

EXEC abs_typmod_p2
GO

SELECT dbo.abs_typmod_f1()
GO

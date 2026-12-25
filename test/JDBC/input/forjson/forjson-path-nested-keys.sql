-- FOR JSON PATH with several columns in the same nested object (BABEL-7500)
CREATE TABLE forjson_nested_t (i int, a decimal(5, 2), b nvarchar(5), d date, f bit)
GO

INSERT forjson_nested_t VALUES (NULL, 1.50, N'p', '2024-01-02', 1), (2, 3.00, N'', NULL, NULL)
GO

-- Siblings around a deeper object, branches at several depths, all options
SELECT i AS [x.i], a AS [x.y.a], b AS [x.y.b], f AS [x.y.z.f], i AS [x.y.z.i], d AS [x.d], b AS [w]
FROM forjson_nested_t ORDER BY a FOR JSON PATH
GO

SELECT i AS [x.i], a AS [x.y.a], b AS [x.y.b], f AS [x.y.z.f], i AS [x.y.z.i], d AS [x.d], b AS [w]
FROM forjson_nested_t ORDER BY a FOR JSON PATH, INCLUDE_NULL_VALUES, ROOT('r')
GO

SELECT a AS [k1.k2.k3.k4], b AS [k1.k2.k3.k5], d AS [k1.k2.k6], N'é' AS [k1.k2.ü], i AS [k1.k7]
FROM forjson_nested_t WHERE a = 1.50 FOR JSON PATH, WITHOUT_ARRAY_WRAPPER
GO

-- Nested keys inside a subquery and over a join
SELECT t.i AS [o.i], JSON_QUERY((SELECT u.a AS [p.a], u.d AS [p.d], u.b AS [p.q.b] FROM forjson_nested_t u WHERE u.a = t.a FOR JSON PATH)) AS [o.sub]
FROM forjson_nested_t t ORDER BY t.a FOR JSON PATH
GO

SELECT t.a AS [x.a], u.b AS [x.y.b], u.i AS [x.y.i], t.d AS [x.d]
FROM forjson_nested_t t JOIN forjson_nested_t u ON u.a = t.a ORDER BY t.a FOR JSON PATH, INCLUDE_NULL_VALUES
GO

-- Conflicts: a repeated path, and a path through a value
SELECT a AS [x.y], b AS [x.y] FROM forjson_nested_t FOR JSON PATH
GO

SELECT a AS [x.y], b AS [x.y.z] FROM forjson_nested_t FOR JSON PATH
GO

DROP TABLE forjson_nested_t
GO

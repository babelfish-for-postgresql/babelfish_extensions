-- FOR JSON PATH with several columns in the same nested object
CREATE TABLE forjson_nested_t (i int, a int, b varchar(5), s varchar(5))
GO

INSERT forjson_nested_t VALUES (NULL, 1, 'p', 'xy'), (2, 3, '', NULL)
GO

-- Keys at the second level after a third-level object
SELECT i AS [x.i], a AS [x.y.a], b AS [x.y.b], s AS [x.s] FROM forjson_nested_t ORDER BY a FOR JSON PATH, INCLUDE_NULL_VALUES
GO

SELECT s AS [x.s], a AS [x.y.a], b AS [x.y.b] FROM forjson_nested_t ORDER BY a FOR JSON PATH
GO

-- Several branches at several levels
SELECT a AS [p.q.r], b AS [p.q.s], i AS [p.t], s AS [p.u.v], a AS [p.u.w.x], b AS [p.u.w.y], i AS [z]
FROM forjson_nested_t ORDER BY a FOR JSON PATH, INCLUDE_NULL_VALUES, ROOT('root')
GO

SELECT a AS [k1.k2.k3.k4], b AS [k1.k2.k3.k5], s AS [k1.k2.k6], i AS [k1.k7]
FROM forjson_nested_t WHERE a = 1 FOR JSON PATH, WITHOUT_ARRAY_WRAPPER
GO

-- NULLs left out
SELECT i AS [x.y.i], s AS [x.y.s], a AS [x.a] FROM forjson_nested_t ORDER BY a FOR JSON PATH
GO

-- The same path twice is a conflict
SELECT a AS [x.y], b AS [x.y] FROM forjson_nested_t FOR JSON PATH
GO

SELECT a AS [x.y], b AS [x.y.z] FROM forjson_nested_t FOR JSON PATH
GO

DROP TABLE forjson_nested_t
GO

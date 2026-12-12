-- direct use stored in a view, an inline function or a procedure
SELECT * FROM xml_nodes_column_view_v1
go

SELECT * FROM xml_nodes_column_view_v2
go

SELECT COUNT(*) FROM xml_nodes_column_view_v1
go

SELECT * FROM xml_nodes_column_view_f1()
go

EXEC xml_nodes_column_view_p1
go

-- an old view used through another old view or a procedure
SELECT * FROM xml_nodes_column_view_v4
go

EXEC xml_nodes_column_view_p2
go

-- DML through an old updatable view whose filter uses the column
SELECT * FROM xml_nodes_column_view_v6
go

UPDATE xml_nodes_column_view_v6 SET id = id
go

DELETE FROM xml_nodes_column_view_v6 WHERE id = 0
go

-- a new view over an old one is checked when it is used
CREATE VIEW xml_nodes_column_view_v5 AS SELECT * FROM xml_nodes_column_view_v1
go

SELECT * FROM xml_nodes_column_view_v5
go

DROP VIEW xml_nodes_column_view_v5
go

-- TRY_CAST in an old view reports its target type
SELECT * FROM xml_nodes_column_view_v7
go

-- EXISTS (SELECT * ...) over nodes() is not a use of the column
SELECT * FROM xml_nodes_column_view_v8
go

-- a view that uses the column only through value() keeps working
SELECT * FROM xml_nodes_column_view_v3 ORDER BY v
go

-- Objects created by a version that did not yet reject direct use of the
-- column returned by nodes(); after the upgrade they must raise the direct-use error
CREATE TABLE xml_nodes_column_view_t (id INT, x XML)
go

INSERT INTO xml_nodes_column_view_t VALUES (1, '<a><b>1</b><b>2</b></a>')
go

CREATE VIEW xml_nodes_column_view_v1 AS
SELECT T.C FROM xml_nodes_column_view_t s CROSS APPLY s.x.nodes('/a/b') AS T(C)
go

CREATE VIEW xml_nodes_column_view_v2 AS
SELECT * FROM xml_nodes_column_view_t s CROSS APPLY s.x.nodes('/a/b') AS T(C)
go

CREATE VIEW xml_nodes_column_view_v3 AS
SELECT s.id, T.C.value('.', 'int') AS v FROM xml_nodes_column_view_t s CROSS APPLY s.x.nodes('/a/b') AS T(C)
go

CREATE FUNCTION xml_nodes_column_view_f1() RETURNS TABLE AS
RETURN (SELECT T.C FROM xml_nodes_column_view_t s CROSS APPLY s.x.nodes('/a/b') AS T(C))
go

CREATE PROCEDURE xml_nodes_column_view_p1 AS
SELECT T.C FROM xml_nodes_column_view_t s CROSS APPLY s.x.nodes('/a/b') AS T(C)
go

CREATE VIEW xml_nodes_column_view_v4 AS
SELECT * FROM xml_nodes_column_view_v1
go

CREATE PROCEDURE xml_nodes_column_view_p2 AS
SELECT COUNT(*) AS cnt FROM xml_nodes_column_view_v1
go

CREATE VIEW xml_nodes_column_view_v6 AS
SELECT id FROM xml_nodes_column_view_t
WHERE EXISTS (SELECT 1 FROM xml_nodes_column_view_t s2 CROSS APPLY s2.x.nodes('/a/b') AS T(C) WHERE CAST(T.C AS VARCHAR(100)) <> '')
go

CREATE VIEW xml_nodes_column_view_v7 AS
SELECT TRY_CAST(T.C AS DECIMAL(5,1)) AS d FROM xml_nodes_column_view_t s CROSS APPLY s.x.nodes('/a/b') AS T(C)
go

CREATE VIEW xml_nodes_column_view_v8 AS
SELECT id FROM xml_nodes_column_view_t s WHERE EXISTS (SELECT * FROM s.x.nodes('/a/b') AS T(C))
go

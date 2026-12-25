-- OPENJSON WITH columns without a path match property names with case
-- (BABEL-4099)
SELECT StudentID, RollNo FROM OPENJSON(N'[{"studentid": 1601, "rollno": 189}, {"STUDENTID": 5064, "ROLLNO": 1}, {"StudentID": 5065, "RollNo": 2}, {"Studentid": 5066, "RollNo": 3}]')
WITH (StudentID int, RollNo int)
GO

-- Bracket and double-quoted names keep their case
SELECT * FROM OPENJSON(N'{"Abc": 1, "abc": 2, "xyz": 3, "XyZ": 4}')
WITH ([Abc] int, "XyZ" int)
GO

-- Names with quotes, brackets and backslashes
SELECT * FROM OPENJSON(N'{"O''Brien": 1, "a\"b": 2, "x]y": 3, "c\\d": 4}')
WITH ([O'Brien] int, [a"b] int, "x]y" int, [c\d] int)
GO

-- Doubled delimiters, a dot, a $ and keyword names
SELECT * FROM OPENJSON(N'{"a\"b": 1, "a.b": 2, "a": {"b": 3}, "$x": 4}')
WITH ("a""b" int, [a.b] int, [$x] int)
GO

SELECT * FROM OPENJSON(N'{"Value": 1, "Type": 2, "value": 3}')
WITH (Value int, Type int)
GO

-- An explicit path is used as written
SELECT * FROM OPENJSON(N'{"Name": "n1", "name": "n2"}')
WITH (Name varchar(10) '$.name', other varchar(10) '$.Name')
GO

-- AS JSON without a path
SELECT * FROM OPENJSON(N'{"Obj": {"a": 1}, "obj": {"a": 2}}')
WITH (Obj nvarchar(max) AS JSON)
GO

-- No match gives NULL
SELECT * FROM OPENJSON(N'{"name": 1}')
WITH (NAME int)
GO

-- Inside a procedure and with a variable
CREATE PROCEDURE babel_4099_p @j nvarchar(max) AS
SELECT Id FROM OPENJSON(@j) WITH (Id int)
GO

EXEC babel_4099_p N'[{"Id": 1}, {"id": 2}, {"ID": 3}]'
GO

DROP PROCEDURE babel_4099_p
GO

-- In a view, an inline function and CROSS APPLY
CREATE VIEW babel_4099_v AS SELECT * FROM OPENJSON(N'[{"Id": 1}, {"id": 2}]') WITH (Id int)
GO

SELECT * FROM babel_4099_v
GO

CREATE FUNCTION babel_4099_f(@j nvarchar(max)) RETURNS TABLE AS RETURN (SELECT * FROM OPENJSON(@j) WITH (Id int))
GO

SELECT * FROM babel_4099_f(N'[{"Id": 1}, {"id": 2}]')
GO

CREATE TABLE babel_4099_t (k int, j nvarchar(100))
INSERT babel_4099_t VALUES (1, N'{"Id": 10}'), (2, N'{"id": 20}')
GO

SELECT t.k, o.Id FROM babel_4099_t t CROSS APPLY OPENJSON(t.j) WITH (Id int) o ORDER BY t.k
GO

DROP VIEW babel_4099_v
GO

DROP FUNCTION babel_4099_f
GO

DROP TABLE babel_4099_t
GO

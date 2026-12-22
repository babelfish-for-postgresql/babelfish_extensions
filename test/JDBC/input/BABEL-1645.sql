CREATE TABLE ha23205_test(c1 int)
go
CREATE VIEW vt
AS
SELECT * FROM ha23205_test
go

-- Below should fail
CREATE TABLE #t(c1 int)
go
CREATE VIEW ha23205_v
AS
SELECT * FROM #t
go

-- clean up
DROP VIEW vt
go

DROP TABLE ha23205_test
go

DROP TABLE #t
go

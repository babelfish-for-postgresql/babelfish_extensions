CREATE TABLE hc526ce_t(c1 int)
GO

CREATE TRIGGER trfjk ON hc526ce_t
instead of INSERT
AS
DECLARE @a int
CREATE TABLE #t2(c1 int) --This one is causing the problem
GO

INSERT INTO hc526ce_t(c1) VALUES(1) 
GO

CREATE TABLE hc526ce_t2(c1 int)
GO

CREATE TRIGGER trfjk2 ON hc526ce_t2
instead of UPDATE
AS
DECLARE @a int
CREATE TABLE #t2(c1 int) --This one is causing the problem
GO

INSERT INTO hc526ce_t2(c1) VALUES(1) 
GO

drop trigger trfjk
go

drop trigger trfjk2
go

drop table hc526ce_t
GO

drop table hc526ce_t2
GO

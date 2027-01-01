CREATE TABLE hcb6b10_t2218(c1 INT)
INSERT INTO hcb6b10_t2218 VALUES (2218)
go

CREATE FUNCTION hcb6b10_f2218() RETURNS INT AS BEGIN DECLARE @return INT SET @return = 0 SELECT @return=c1 from hcb6b10_t2218 RETURN @return END
go

select hcb6b10_f2218()
go

drop function hcb6b10_f2218
go

CREATE PROCEDURE p2655
AS
BEGIN
   DECLARE @return INT SET @return = 0 SELECT @return=c1 from hcb6b10_t2218
END
GO

exec p2655
go

drop procedure p2655
drop table hcb6b10_t2218
go
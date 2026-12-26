USE master
go

-- create user defined type
create type dbo.h6deba1_inttype from int;
GO

-- create stored procedure with arg & default referencing UDT
create proc h6deba1_p4 @v dbo.h6deba1_inttype = cast (1 as dbo.h6deba1_inttype) as SELECT @v;
GO

-- execute default value
EXEC h6deba1_p4
GO

-- execute non-default value
EXEC h6deba1_p4 10
GO

-- test select case
select cast (1 as dbo.h6deba1_inttype);
GO

DROP PROCEDURE h6deba1_p4
GO

DROP TYPE dbo.h6deba1_inttype;
GO

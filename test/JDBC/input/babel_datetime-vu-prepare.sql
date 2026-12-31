-- Test datetime default value
create table h10f22d_babel_datetime_vu_prepare_testing_1 (a datetime, b int)
go
insert into h10f22d_babel_datetime_vu_prepare_testing_1 (b) values (1)
go

-- Testing inserting into the table
create table h10f22d_babel_datetime_vu_prepare_testing ( dt DATETIME )
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('1753-1-1 00:00:00.000')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('9999-12-31 23:59:59.998')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('1992-05-23 23:40:29.999')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('1992-05-23 23:40:30.000')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('1999-12-31 23:59:59.998')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('1999-12-31 23:59:59.999')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('23:40:29.999')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('23:40:30.000')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES('2020-03-14')
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0x0000B022)
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0x0000B02200EF28C0)
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0x00008EE700C5C100)
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0xFFFF2E4600000000)
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0x0000B02200EF28C1)
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0x002D247F018B81FF)
go
INSERT INTO h10f22d_babel_datetime_vu_prepare_testing VALUES(0x002D247F018B8200)
go

create view h10f22d_babel_datetime_vu_view1
as
	select cast(0x0000B02200EF28C1 as datetime)
go

create view h10f22d_babel_datetime_vu_view2
as
	select cast(0x00008EE700C5C100 as datetime)
go

CREATE PROCEDURE h10f22d_babel_datetime_vu_procedure
AS
BEGIN
	select cast(0x00008EE700C5C100 as datetime)
END;
GO

CREATE FUNCTION h10f22d_babel_datetime_vu_function1 (@inputdate DATETIME)
RETURNS varchar(50)
AS
BEGIN
	RETURN @inputdate
END
GO

-- Views for datetime to varbinary conversion
create view h10f22d_babel_datetime_varbinary_vu_view1
as
	select cast(cast('2023-06-15 23:59:59.997' as datetime) as varbinary)
go

create view h10f22d_babel_datetime_varbinary_vu_view2
as
	select cast(cast('1900-01-01 00:00:00.003' as datetime) as varbinary)
go

create view h10f22d_babel_datetime_varbinary_vu_view3
as
	select cast(cast('9999-12-31 23:59:59.997' as datetime) as varbinary)
go

create view h10f22d_babel_datetime_varbinary_vu_view4
as
	select cast(cast('1753-01-01 00:12:00.145' as datetime) as varbinary)
go

-- Procedure for datetime to varbinary conversion
CREATE PROCEDURE h10f22d_babel_datetime_varbinary_vu_procedure
AS
BEGIN
	select cast(cast('2023-06-15 14:30:45.123' as datetime) as varbinary)
	select cast(cast('2000-02-29 12:30:45.000' as datetime) as varbinary)
	select cast(cast('1999-12-31 23:59:59.997' as datetime) as varbinary)
END;
GO

-- Function that takes datetime and returns varbinary
CREATE FUNCTION h10f22d_babel_datetime_varbinary_vu_function1 (@inputdate VARBINARY)
RETURNS VARBINARY
AS
BEGIN
	RETURN @inputdate
END
GO

create table h10f22d_babel_datetime_varbinary_vu_prepare_testing_2 (a varbinary)
GO

insert into h10f22d_babel_datetime_varbinary_vu_prepare_testing_2 values (cast('2023-06-15 14:30:45.123' as datetime))
GO

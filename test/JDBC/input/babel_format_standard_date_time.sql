--DATE standard formatting
CREATE TABLE h89ffeb_date_testing(d DATE);
INSERT INTO h89ffeb_date_testing VALUES('');
go
INSERT INTO h89ffeb_date_testing VALUES('1753-1-1');
go
INSERT INTO h89ffeb_date_testing VALUES('9999-12-31');
go
INSERT INTO h89ffeb_date_testing VALUES('1992-05-23');
go

select * from h89ffeb_date_testing;
go
select FORMAT(d, 'd','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'D','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'f','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'F','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'g','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'G','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'R','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'r','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 's','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 't','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'T','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'u','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'U','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'Y','en-us') from h89ffeb_date_testing;
GO
select FORMAT(d, 'y','en-us') from h89ffeb_date_testing;
GO

--DateTime standard formatting
create table h89ffeb_datetime_testing ( dt DATETIME );
go
INSERT INTO h89ffeb_datetime_testing VALUES('1753-1-1 00:00:00.000');
go
INSERT INTO h89ffeb_datetime_testing VALUES('9999-12-31 23:59:59.456');
go
INSERT INTO h89ffeb_datetime_testing VALUES('1992-05-23 23:40:30.000');
go
INSERT INTO h89ffeb_datetime_testing VALUES('1999-12-31 23:59:59.123');
go
INSERT INTO h89ffeb_datetime_testing VALUES('23:40:29.456');
go
INSERT INTO h89ffeb_datetime_testing VALUES('23:40:30.000');
go
INSERT INTO h89ffeb_datetime_testing VALUES('2020-03-14');
go

select * from h89ffeb_datetime_testing;
go
select FORMAT(dt, 'd','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'D','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'f','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'F','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'g','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'G','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'R','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'r','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 's','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 't','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'T','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'u','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'U','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'Y','en-us') from h89ffeb_datetime_testing;
GO
select FORMAT(dt, 'y','en-us') from h89ffeb_datetime_testing;
GO

--DATETIME2 standard formatting
create table h89ffeb_datetime2_testing ( dt2 DATETIME2 );
INSERT INTO h89ffeb_datetime2_testing VALUES('0001-1-1 00:00:00');
INSERT INTO h89ffeb_datetime2_testing VALUES('9999-12-31 23:59:59');
INSERT INTO h89ffeb_datetime2_testing VALUES('1992-05-23 23:40:29');
INSERT INTO h89ffeb_datetime2_testing VALUES('1992-05-23 23:40:30');
INSERT INTO h89ffeb_datetime2_testing VALUES('1999-12-31 23:59:59');
INSERT INTO h89ffeb_datetime2_testing VALUES('1999-12-31 23:59:59');
INSERT INTO h89ffeb_datetime2_testing VALUES('23:40:29.236');
INSERT INTO h89ffeb_datetime2_testing VALUES('23:40:30.000');
INSERT INTO h89ffeb_datetime2_testing VALUES('2020-03-14');
select * from h89ffeb_datetime2_testing;
go
select FORMAT(dt2, 'd','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'D','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'f','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'F','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'g','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'G','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'R','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'r','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 's','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 't','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'T','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'u','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'U','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'Y','en-us') from h89ffeb_datetime2_testing;
GO
select FORMAT(dt2, 'y','en-us') from h89ffeb_datetime2_testing;
GO

--SMALLDATETIME standard formatting
create table h89ffeb_smalldatetime_testing ( sdt smalldatetime );
INSERT INTO h89ffeb_smalldatetime_testing VALUES('1990-05-23 23:40:29');
INSERT INTO h89ffeb_smalldatetime_testing VALUES('2022-12-31 23:59:59');
INSERT INTO h89ffeb_smalldatetime_testing VALUES('2079-06-06 22:59:59');
select * from h89ffeb_smalldatetime_testing;
go
select FORMAT(sdt, 'd','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'D','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'f','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'F','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'g','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'G','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'R','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'r','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 's','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 't','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'T','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'u','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'U','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'Y','en-us') from h89ffeb_smalldatetime_testing;
GO
select FORMAT(sdt, 'y','en-us') from h89ffeb_smalldatetime_testing;
GO

--TIME standard formatting
create table h89ffeb_time_testing ( ti TIME );
INSERT INTO h89ffeb_time_testing VALUES('');
INSERT INTO h89ffeb_time_testing VALUES('00:00:00.12345');
INSERT INTO h89ffeb_time_testing VALUES('3:53:59');
INSERT INTO h89ffeb_time_testing VALUES('15:5:45.0000');
INSERT INTO h89ffeb_time_testing VALUES('23:59:59.12345');
select * from h89ffeb_time_testing;
go
select FORMAT(ti, 'c','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'd','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'D','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'f','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'F','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'g','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'R','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'r','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 's','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 't','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'T','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'u','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'U','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'Y','en-us') from h89ffeb_time_testing;
GO
select FORMAT(ti, 'y','en-us') from h89ffeb_time_testing;
GO

-- Clean up
drop table h89ffeb_date_testing;
go
drop table h89ffeb_datetime_testing;
go
drop table h89ffeb_datetime2_testing;
go
drop table h89ffeb_smalldatetime_testing;
go
drop table h89ffeb_time_testing;
go


CREATE TABLE h472ea8_alter_proc_users ([Id] int, [firstname] varchar(50), [lastname] varchar(50), [email] varchar(50));
CREATE TABLE h472ea8_alter_proc_orders ([Id] int, [userid] int, [productid] int, [quantity] int, [orderdate] Date);

INSERT INTO h472ea8_alter_proc_users VALUES (1, 'j', 'o', 'testemail'), (1, 'e', 'l', 'testemail2');
INSERT INTO h472ea8_alter_proc_orders VALUES (1, 1, 1, 5, '2023-06-25'), (2, 1, 1, 6, '2023-06-25');
GO

CREATE PROCEDURE h472ea8_alter_proc_p1 
AS
    select * from h472ea8_alter_proc_users
GO

create procedure h472ea8_alter_proc_p2
AS
    exec h472ea8_alter_proc_p1
go

create procedure h472ea8_alter_proc_p3 as select 1
go

create procedure h472ea8_alter_proc_p4 as select 1
go

create procedure h472ea8_alter_proc_p5 as select 10
go

alter procedure h472ea8_alter_proc_p5 @dateParam date as select @dateParam
go
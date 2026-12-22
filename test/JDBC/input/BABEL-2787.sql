CREATE TABLE h014c82_employeeData( ID INT IDENTITY (1,1) PRIMARY KEY,Emp_First_name VARCHAR (50));
GO

CREATE TRIGGER h014c82_updEmployeeData  ON h014c82_employeeData  INSTEAD OF INSERT AS  
BEGIN  
   select count(*) from inserted;
END
GO

insert into h014c82_employeeData values ('a'),('b'),('c');
GO

select count(*) from h014c82_employeeData;
GO

drop trigger h014c82_updEmployeeData;
GO

insert into h014c82_employeeData values ('a'),('b'),('c'),('d');
GO

CREATE TRIGGER h014c82_updEmployeeData  ON h014c82_employeeData  INSTEAD OF DELETE AS    
BEGIN
   select count(*) from deleted;
END
GO

delete from h014c82_employeeData where id = 1;
GO

delete from h014c82_employeeData;
GO

select * from h014c82_employeeData;
GO

drop trigger h014c82_updEmployeeData
GO

delete from h014c82_employeeData;
GO

CREATE TRIGGER h014c82_updEmployeeData  ON h014c82_employeeData  INSTEAD OF UPDATE AS
BEGIN
   select * from inserted;
   select * from deleted;
END
GO

insert into h014c82_employeeData values ('a'),('b'),('c'),('d');
GO

update h014c82_employeeData set Emp_First_name = 'ppp' where Emp_First_name = 'a'
GO

update h014c82_employeeData set Emp_First_name = 'kkk' where Emp_First_name = 'a'
GO

update h014c82_employeeData set Emp_First_name = 'ddd'
GO

drop trigger h014c82_updEmployeeData
GO

drop table h014c82_employeeData
GO
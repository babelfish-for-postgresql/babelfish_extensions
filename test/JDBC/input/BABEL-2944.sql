CREATE TABLE hfbd03f_employeeData( ID INT IDENTITY (1,1) PRIMARY KEY,Emp_First_name VARCHAR (50))
GO

CREATE TRIGGER hfbd03f_updEmployeeData  ON hfbd03f_employeeData  AFTER INSERT AS    
   select count(*) from deleted;
GO

insert into hfbd03f_employeeData values ('a'),('b'),('c'),('d');
GO

drop trigger hfbd03f_updEmployeeData;
GO

insert into hfbd03f_employeeData values ('a'),('b'),('c'),('d');
GO

CREATE TRIGGER hfbd03f_updEmployeeData  ON hfbd03f_employeeData  AFTER DELETE AS    
   select count(*) from inserted;
GO

delete from hfbd03f_employeeData where Emp_First_name = 'a';
GO

drop trigger hfbd03f_updEmployeeData;
GO

CREATE TRIGGER hfbd03f_updEmployeeData  ON hfbd03f_employeeData  INSTEAD OF INSERT AS    
   select count(*) from deleted;
GO

insert into hfbd03f_employeeData values ('bbb');
GO

drop trigger hfbd03f_updEmployeeData;
GO

drop table hfbd03f_employeeData
GO

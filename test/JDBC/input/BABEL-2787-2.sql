CREATE TABLE haa0d63_employeeData( ID INT IDENTITY (1,1) PRIMARY KEY,Emp_First_name VARCHAR (50));
GO

insert into haa0d63_employeeData values ('a'),('b'),('c'),('d');
GO

CREATE TRIGGER haa0d63_updEmployeeData  ON haa0d63_employeeData  INSTEAD OF INSERT AS  
BEGIN  
   BEGIN TRAN;
    update haa0d63_employeeData set Emp_First_name = 'dddd';
   Rollback tran;
END
GO

insert into haa0d63_employeeData values ('e')
GO

select * from haa0d63_employeeData
GO

drop trigger haa0d63_updEmployeeData;
GO

CREATE TRIGGER haa0d63_updEmployeeData  ON haa0d63_employeeData  INSTEAD OF UPDATE AS  
BEGIN  
   BEGIN TRAN;
    insert into haa0d63_employeeData values ('e')
   Rollback tran;
END
GO

update haa0d63_employeeData set Emp_First_name = 'dddd';
GO

select * from haa0d63_employeeData
GO

drop trigger haa0d63_updEmployeeData;
GO

CREATE TRIGGER haa0d63_updEmployeeData  ON haa0d63_employeeData  INSTEAD OF DELETE AS  
BEGIN  
   BEGIN TRAN;
    update haa0d63_employeeData set Emp_First_name = 'dddd';
   Rollback tran;
END
GO

delete from haa0d63_employeeData where Emp_First_name = 'a';
GO

select * from haa0d63_employeeData
GO

drop trigger haa0d63_updEmployeeData;
GO

drop table haa0d63_employeeData
GO
CREATE TABLE h8f9cf3_employeeData(
     ID INT IDENTITY (1,1) PRIMARY KEY,Emp_First_name VARCHAR (50),Emp_Last_name VARCHAR (50),Emp_Salary INT)
GO

CREATE TRIGGER h8f9cf3_updEmployeeDatas ON h8f9cf3_employeeData  AFTER UPDATE,INSERT AS   
    select * from inserted;
GO

insert into h8f9cf3_employeeData values ('a','b',234);
GO

update h8f9cf3_employeeData set Emp_Last_name = 'ccc' where id = 1;
GO

drop trigger h8f9cf3_updEmployeeDatas
GO

drop table h8f9cf3_employeeData
GO

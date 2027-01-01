CREATE TABLE h4a81a8_employeeData( ID INT IDENTITY (1,1) PRIMARY KEY,Emp_First_name VARCHAR (50),Emp_Last_name VARCHAR (50),Emp_Salary INT,
a varchar (50), b varchar(50), c varchar(50), d varchar(50), e varchar(50), f varchar(50))
GO

CREATE TRIGGER h4a81a8_updEmployeeDatas ON h4a81a8_employeeData  AFTER UPDATE AS   
	IF (UPDATE(emp_first_name))
	BEGIN
		select * from h4a81a8_employeeData;
	END
GO

insert into h4a81a8_employeeData values ('d','b',123, 'a','a','a','a','a','a');
go

update h4a81a8_employeeData set Emp_Last_name = 'sss', f = 'ddd' where id = 1;
go

update h4a81a8_employeeData set Emp_First_name = 'sss' where id = 1;
go

update h4a81a8_employeeData set f= 'ddd' where id = 1;
go

drop trigger h4a81a8_updEmployeeDatas;
go

drop table h4a81a8_employeeData;
go


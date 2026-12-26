CREATE TABLE h24fe93_employeeData( ID INT IDENTITY (1,1) PRIMARY KEY,Emp_First_name VARCHAR (50),Emp_Last_name VARCHAR (50),Emp_Salary INT)
GO

CREATE TRIGGER h24fe93_updEmployeeData  ON h24fe93_employeeData  AFTER UPDATE AS    
   IF (COLUMNS_UPDATED() & 14) > 0  
   BEGIN  
     PRINT 'Columns 3, 5 and 9 updated';     
   END;  
GO

drop trigger h24fe93_updEmployeeData
GO

drop table h24fe93_employeeData
GO

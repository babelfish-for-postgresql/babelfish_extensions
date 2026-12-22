use master
go

create schema [h5146ee_Babelfish];
go

create type [h5146ee_Babelfish].[temp_type] from int;
go

declare @tint [h5146ee_Babelfish].[temp_type];
set @tint = 3;
print 'Value of variable is: ' + cast(@tint as varchar(5));
go

create type [h5146ee_Babelfish].[EmployeesType] as TABLE (first_name NVARCHAR(10), last_name NVARCHAR(10), emp_sal money);
go

declare @emps [h5146ee_Babelfish].[EmployeesType];
go

drop type [h5146ee_Babelfish].[temp_type];
go
drop type [h5146ee_Babelfish].[EmployeesType];
go
drop schema [h5146ee_Babelfish];
go

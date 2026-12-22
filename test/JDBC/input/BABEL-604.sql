create table h733079_employees(@pers_id int, @fname nvarchar(20), @lname nvarchar(30), sal money)
GO

create procedure h733079_p_employee_select as begin select * from h733079_employees end
GO

call h733079_p_employee_select
GO

call h733079_p_employee_select
GO

create procedure h733079_p as select 2; select 1;
go
execute h733079_p;
go

drop procedure h733079_p_employee_select, h733079_p;
drop table h733079_employees;
go

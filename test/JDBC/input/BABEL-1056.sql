CREATE SCHEMA [Babelfish_1056];
GO

CREATE TABLE [Babelfish_1056].[h51e22f_employees]
(person_id int IDENTITY PRIMARY KEY, firstname nvarchar(20), lastname nvarchar(30), salary money)
GO

CREATE PROCEDURE h51e22f_p_employee_insert @fname nvarchar(20), @lname nvarchar(30), @sal money
AS BEGIN
DECLARE @next_pers_id INT;
SELECT @next_pers_id = MAX(person_id) FROM [Babelfish_1056].[h51e22f_employees];
IF (@next_pers_id IS NULL)
	SET @next_pers_id = 0
	INSERT INTO [Babelfish_1056].[h51e22f_employees]
	(person_id, firstname, lastname, salary)
	VALUES
	(@next_pers_id+1, @fname, @lname, @sal);
END
GO

SET IDENTITY_INSERT [Babelfish_1056].[h51e22f_employees] ON
GO
EXEC h51e22f_p_employee_insert @fname='First', @lname='Employee', @sal=123.1231;
GO
SET IDENTITY_INSERT [Babelfish_1056].[h51e22f_employees] OFF
GO

SET IDENTITY_INSERT [Babelfish_1056].[h51e22f_employees] ON
GO
EXEC h51e22f_p_employee_insert @fname='Second', @lname='Employee', @sal=123.1232;
GO
SET IDENTITY_INSERT [Babelfish_1056].[h51e22f_employees] OFF
GO

SET IDENTITY_INSERT [Babelfish_1056].[h51e22f_employees] ON
GO
EXEC h51e22f_p_employee_insert @fname='Third', @lname='Employee', @sal=123.1233;
GO
SET IDENTITY_INSERT [Babelfish_1056].[h51e22f_employees] OFF
GO

SELECT * FROM [Babelfish_1056].[h51e22f_employees]
GO

DROP PROCEDURE h51e22f_p_employee_insert
DROP TABLE [Babelfish_1056].[h51e22f_employees]
DROP SCHEMA [Babelfish_1056];
GO

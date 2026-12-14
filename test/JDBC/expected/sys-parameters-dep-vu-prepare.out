CREATE PROCEDURE sys_parameters_dep_vu_prepare_addTwo @num1 INT, @num2 INT OUTPUT
AS
SELECT (@num1 + @num2)
GO

CREATE VIEW sys_parameters_dep_vu_prepare_view
AS
    SELECT p.name, p.parameter_id, p.max_length, p.precision, p.scale, p.is_output,
           p.is_cursor_ref, p.is_readonly, p.is_nullable
    FROM sys.parameters AS p
    WHERE p.object_id = OBJECT_ID('sys_parameters_dep_vu_prepare_addTwo')
GO

CREATE PROCEDURE sys_parameters_dep_vu_prepare_proc
AS
    SELECT p.name, p.parameter_id, p.is_output
    FROM sys.parameters AS p
    WHERE p.object_id = OBJECT_ID('sys_parameters_dep_vu_prepare_addTwo')
    ORDER BY p.parameter_id
GO

CREATE FUNCTION sys_parameters_dep_vu_prepare_func()
RETURNS INT
AS
BEGIN
    RETURN (SELECT COUNT(*) FROM sys.parameters AS p
            WHERE p.object_id = OBJECT_ID('sys_parameters_dep_vu_prepare_addTwo'))
END
GO

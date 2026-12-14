SELECT v.name, v.parameter_id, v.max_length, v.precision, v.scale, v.is_output,
       v.is_cursor_ref, v.is_readonly, v.is_nullable
FROM sys_parameters_dep_vu_prepare_view AS v
ORDER BY v.parameter_id
GO

EXEC sys_parameters_dep_vu_prepare_proc
GO

SELECT dbo.sys_parameters_dep_vu_prepare_func() AS param_count
GO



execute he91c4d_forxml_vu_p_employee_select;
go

execute he91c4d_forxml_vu_p_employee_select2 150, 300;
go

select * from he91c4d_forxml_vu_view1;
go

-- Test for xml on view with xml column
select * from he91c4d_forxml_vu_view1 for xml path;
go

select * from he91c4d_forxml_vu_view2 for xml path;
go

SELECT * FROM he91c4d_forxml_vu_v_cte1;
GO

SELECT * FROM he91c4d_forxml_vu_v_with_where
GO

SELECT * FROM he91c4d_forxml_vu_v_with
GO

exec he91c4d_forxml_vu_p_datalength 1;
go

exec he91c4d_forxml_vu_p_strvar 1, 't1_a1';
go
-- test NULL parameter
exec he91c4d_forxml_vu_p_strvar 1, NULL;
go

exec he91c4d_forxml_vu_p_nullval1
go

exec he91c4d_forxml_vu_p_nullval2
go

exec he91c4d_forxml_vu_p_nullval3
go

exec he91c4d_forxml_vu_p_nullval4
go
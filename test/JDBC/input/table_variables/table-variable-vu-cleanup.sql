--babel-1149
drop function table_variable_vu_prepareitvf_1;
GO
drop function table_variable_vu_preparemstvf_1;
GO
drop function table_variable_vu_preparefunc_1;
GO
drop procedure table_variable_vu_prepareproc_1;
GO

--babel-2647
DROP FUNCTION dbo.table_variable_vu_preparemstvf_2;
go

--babel-2903
use master
go

drop procedure if exists table_variable_vu_prepareouter_proc;
go
drop procedure if exists table_variable_vu_prepareinner_proc;
go
drop table if exists table_variable_vu_preparet1;
go

--babel-3101
DROP FUNCTION table_variable_vu_preparemy_splitstring
GO

--babel-3088
use master
go

drop database table_variable_vu_preparedb
go

--babel-2034
DROP FUNCTION table_variable_vu_prepareCalculateEasDateTime;
GO
DROP TABLE table_variable_vu_prepareEasDateTime;
GO
drop function table_variable_vu_preparemstvf_3;
go

--babel-2676
drop function table_variable_vu_preparemstvf_conditional
go

-- BABEL-3967 - table variable in sp_executesql
drop procedure h9878b5_table_variable_vu_proc1
go
drop function table_variable_vu_tvp_function
go
drop type h9878b5_table_variable_vu_type
go
drop type table_variable_vu_schema.h9878b5_table_variable_vu_type
go
drop schema table_variable_vu_schema
go
drop function table_variable_vu_func2
go

-- BABEL-4337 - nested tv
DROP FUNCTION tv_nested_func2
GO

DROP FUNCTION tv_nested_func1
GO

DROP TYPE tv_nested_type
GO

DROP PROC p_tv_basic
GO

DROP PROC p_tv_delete
GO

DROP PROC p_tv_nested_outer
GO

DROP PROC p_tv_nested_inner
GO

DROP PROC p_tv_transaction
GO

DROP PROC p_tv_multiple
GO

DROP PROC p_tv_error_handling
GO

DROP PROC p_tv_conditional
GO

DROP PROC p_tv_mixed_with_temp
GO

DROP PROC p_tv_scope_outer
GO

DROP PROC p_tv_scope_inner
GO
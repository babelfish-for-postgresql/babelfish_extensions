DROP VIEW h6da299_enr_view
GO

DROP TYPE temp_table_type
GO

DROP PROCEDURE test_rollback_in_proc
GO

DROP PROCEDURE h6da299_implicit_rollback_in_proc
GO

DROP PROCEDURE tv_base_rollback
GO

DROP PROCEDURE tv_tt_no_error
GO

DROP PROCEDURE tv_mapped_error
GO

DROP PROCEDURE tv_unmapped_error
GO

DROP FUNCTION func_get_sum_temp
GO

DROP FUNCTION func_get_count_temp
GO

DROP FUNCTION func_get_min_max_temp
GO

DROP PROCEDURE test_temp_table_drop_intermediate_idx
GO

DROP PROCEDURE test_alter_index_truncate_cache_fix
GO


DROP PROC h6da299_p_drop
GO

DROP PROC p_drop_multi
GO

DROP PROC h6da299_p_outer
GO

DROP PROC h6da299_p_inner
GO

DROP PROC p_trans_drop
GO

DROP PROC p_create_insert
GO

DROP PROC p_update_delete
GO

DROP PROC p_nested_inner
GO

DROP PROC p_nested_outer
GO

DROP PROC p_rollback_ops
GO

DROP PROC p_multi_temp_ops
GO

DROP PROC p_error_ops
GO

DROP PROC p_truncate_ops
GO

DROP PROC p_conditional_ops
GO

DROP PROC p_insert_exec_basic
GO

DROP PROC p_insert_exec_nested_inner
GO

DROP PROC p_insert_exec_nested_outer
GO

DROP PROC p_insert_exec_temp_ops
GO

DROP PROC p_insert_exec_transaction
GO

DROP PROC p_insert_exec_multi_results
GO

DROP PROC p_insert_exec_error_handling
GO

DROP PROC p_insert_exec_table_var
GO

DROP PROC p_insert_exec_drop_table
GO

DROP PROC p_drop_if_exists_create
GO

DROP PROC p_multi_drop_create
GO

DROP PROC p_drop_create_schema_change
GO

DROP PROC p_trans_drop_create
GO

DROP PROC p_rollback_drop_create
GO

DROP PROC p_multi_tables_drop_create
GO

DROP PROC p_drop_create_with_index
GO

DROP PROC p_drop_create_constraints
GO

DROP PROC p_drop_create_alter
GO

DROP PROC p_conditional_drop_create
GO

DROP PROC p_drop_create_truncate
GO

DROP PROC p_error_drop_create
GO

-- FOR JSON AUTO clause not supported
SELECT * FROM hfdfad3_forjson_subquery_vu_v_auto
GO

-- Alias/colname is not present
SELECT * FROM hfdfad3_forjson_subquery_vu_v_no_alias
GO

SELECT * FROM hfdfad3_forjson_subquery_vu_v_with
GO

SELECT * FROM hfdfad3_forjson_subquery_vu_v_with_order_by
GO

-- Binary strings
SELECT * FROM hfdfad3_forjson_subquery_vu_v_binary_strings
GO

SELECT * FROM hfdfad3_forjson_subquery_vu_v_varbinary_strings
GO

-- Rowversion and timestamp
SELECT * FROM hfdfad3_forjson_subquery_vu_v_rowversion
GO

SELECT * FROM hfdfad3_forjson_subquery_vu_v_timestamp
GO

-- BABEL-3569/BABEL-3690 return 0 rows for empty rowset
EXEC hfdfad3_forjson_subquery_vu_p_empty
GO

SELECT @@rowcount
GO

-- exercise tsql_select_for_json_result internal function
SELECT * FROM hfdfad3_forjson_subquery_vu_v_internal
GO
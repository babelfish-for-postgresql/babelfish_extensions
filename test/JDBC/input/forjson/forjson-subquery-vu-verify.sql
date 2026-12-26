-- FOR JSON AUTO clause not supported
SELECT * FROM forjson_subquery_vu_v_auto
GO

-- Alias/colname is not present
SELECT * FROM forjson_subquery_vu_v_no_alias
GO

SELECT * FROM forjson_subquery_vu_v_with
GO

SELECT * FROM forjson_subquery_vu_v_with_order_by
GO

-- Binary strings
SELECT * FROM forjson_subquery_vu_v_binary_strings
GO

SELECT * FROM forjson_subquery_vu_v_varbinary_strings
GO

-- Rowversion and timestamp: the value changes from run to run, so check the
-- output length (the 8 bytes always give 12 base64 characters) instead
SELECT LEN(c1) AS len_c1 FROM forjson_subquery_vu_v_rowversion
GO

SELECT LEN(c1) AS len_c1 FROM forjson_subquery_vu_v_timestamp
GO

-- BABEL-3569/BABEL-3690 return 0 rows for empty rowset
EXEC forjson_subquery_vu_p_empty
GO

SELECT @@rowcount
GO

-- exercise tsql_select_for_json_result internal function
SELECT * FROM forjson_subquery_vu_v_internal
GO
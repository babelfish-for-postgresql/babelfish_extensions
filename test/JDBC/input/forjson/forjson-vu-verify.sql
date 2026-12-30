-- Display Table Contents
SELECT * FROM h018ff3_forjson_vu_t_people
GO

SELECT * FROM h018ff3_forjson_vu_t_countries
GO

SELECT * FROM h018ff3_forjson_vu_t_values
GO

-- FOR JSON PATH clause with nested support
SELECT * FROM h018ff3_forjson_vu_v_people
GO

SELECT * FROM h018ff3_forjson_vu_v_countries
GO

-- Multiple tables with nested support
SELECT * FROM h018ff3_forjson_vu_v_join
GO

-- ROOT directive without specifying value
SELECT * FROM h018ff3_forjson_vu_v_root
GO

-- ROOT directive with specifying ROOT value
SELECT * FROM h018ff3_forjson_vu_v_root_value
GO

-- ROOT directive with specifying ROOT value with empty string
SELECT * FROM h018ff3_forjson_vu_v_empty_root
GO

-- WITHOUT_ARRAY_WRAPPERS directive
SELECT * FROM h018ff3_forjson_vu_v_without_array_wrapper
GO

-- INCLUDE_NULL_VALUES directive
SELECT * FROM h018ff3_forjson_vu_v_include_null_values
GO

-- Multiple Directives
SELECT * FROM h018ff3_forjson_vu_v_root_include_null_values
GO

SELECT * FROM h018ff3_forjson_vu_v_without_array_wrapper_include_null_values
GO


-- Test case with parameters
EXECUTE h018ff3_forjson_vu_p_params1 @id = 2
GO

EXECUTE h018ff3_forjson_vu_p_params2 @id = 3
GO

-- All null values test
SELECT * FROM h018ff3_forjson_vu_v_nulls
GO

-- Test for all parser rules
SELECT * FROM h018ff3_forjson_vu_v_order_by
GO

/* 
 * Found a crash in FOR JSON PATH 
 * If the colname is empty, then system is crashing which needs handling
 */
--Empty column test
select id as '', firstname as '' from h018ff3_forjson_vu_t_people for json path
GO
select id as '' from h018ff3_forjson_vu_t_people for json path, INCLUDE_NULL_VALUES
GO
select id as '', firstname as '' from h018ff3_forjson_vu_t_people for json auto
GO
select id as '' from h018ff3_forjson_vu_t_people for json auto, INCLUDE_NULL_VALUES
GO
select 1+1 as '' from h018ff3_forjson_vu_t_people for json path
GO
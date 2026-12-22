CREATE SCHEMA obj_funcs;
GO

CREATE TABLE obj_funcs.hd4479f_t1(id INT, c1 NVARCHAR);
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'obj_funcs.hd4479f_t1 ', N'U')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'  hd4479f_t1', N'U')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'  hd4479f_t1  ')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'[obj_funcs].[hd4479f_t1] ', N'U')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'   [obj_funcs].[hd4479f_t1]  ', N'U')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'"obj_funcs"."hd4479f_t1" ', N'U')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_NAME(OBJECT_ID(N'   "obj_funcs"."hd4479f_t1"  ', N'U')) = 'hd4479f_t1' THEN 'true' ELSE 'false' END) result;
GO

SELECT (CASE WHEN OBJECT_ID(N'non_existent_schema.hd4479f_t1') IS NULL THEN 'true' ELSE 'false' END) result;
GO

DROP TABLE obj_funcs.hd4479f_t1;
GO
DROP SCHEMA obj_funcs;
GO

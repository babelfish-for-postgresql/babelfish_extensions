select name from sys.types where system_type_id = 
(
  select system_type_id from sys.columns where 
    name = 'my_computed_column' and 
	object_id = 
	(
	  select object_id from sys.tables where name = 'test_isnull_table'
	)
) and is_user_defined = 0;
GO

select * from [dbo].[test_isnull_table]
GO

select
  ISNULL(NULL, NULL),
  ISNULL(NULL, 'Unassigned'),
  ISNULL([my_varchar_data], 'Unassigned'),
  ISNULL('Unassigned', 1),
  ISNULL ('', 5)
from [dbo].[test_isnull_table];
GO

select * from [dbo].[test_isnull_view];
GO

select * from [dbo].[test_isnull_view1];
GO

select * from [dbo].[test_isnull_view2];
GO

select * from [dbo].[test_isnull_view3];
GO

select * from [dbo].[test_isnull_view4];
GO

select * from [dbo].[test_isnull_view5];
GO

select * from [dbo].[test_isnull_view6];
GO

select * from [dbo].[test_isnull_view7];
GO

select name from sys.types where system_type_id = 
(
  select system_type_id from sys.columns where 
	object_id = 
	(
	  select object_id from sys.views where name = 'test_isnull_view3'
	)
) and is_user_defined = 0;
GO

select name from sys.types where system_type_id = 
(
  select system_type_id from sys.columns where 
	object_id = 
	(
	  select object_id from sys.views where name = 'test_isnull_view4'
	)
) and is_user_defined = 0;
GO

select name from sys.types where system_type_id = 
(
  select system_type_id from sys.columns where 
	object_id = 
	(
	  select object_id from sys.views where name = 'test_isnull_view5'
	)
) and is_user_defined = 0;
GO

select name from sys.types where system_type_id = 
(
  select system_type_id from sys.columns where 
	object_id = 
	(
	  select object_id from sys.views where name = 'test_isnull_view6'
	)
) and is_user_defined = 0;
GO

select name from sys.types where system_type_id = 
(
  select system_type_id from sys.columns where 
	object_id = 
	(
	  select object_id from sys.views where name = 'test_isnull_view7'
	)
) and is_user_defined = 0;
GO

select [dbo].[test_isnull_func1]();
GO

select [dbo].[test_isnull_func2]('1', 1);
GO

exec [dbo].[test_isnull_proc1];
GO

select * from [dbo].[test_isnull_view8];
GO

select name, max_length from sys.columns where object_id = object_id('test_isnull_view8') order by name;
GO

select * from [dbo].[test_isnull_table2];
GO

select name, max_length from sys.columns where object_id = object_id('test_isnull_table2') order by name;
GO

exec [dbo].[test_isnull_proc2];
GO

SELECT ISNULL(NULL, CAST(N'ΘЖऌฒ' AS NCHAR(15)));
GO

SELECT ISNULL(NULL, CAST('abc' AS CHAR(10)));
GO

SELECT ISNULL(NULL, CAST('abc' AS VARCHAR(10)));
GO

SELECT ISNULL(NULL, CAST(N'abc' AS NVARCHAR(10)));
GO

SELECT ISNULL(NULL, CAST(0xfe AS BINARY(4)));
GO

SELECT ISNULL(NULL, CAST(0xfe AS VARBINARY(4)));
GO

SELECT ISNULL(NULL, NULL);
GO

SELECT ISNULL(CAST(NULL AS NCHAR(5)), N'abcdefgh');
GO

SELECT ISNULL(NULL, c) FROM [dbo].[test_isnull_nchar_t] ORDER BY 1;
GO

SELECT * FROM [dbo].[test_isnull_view9] ORDER BY 1;
GO

SELECT ISNULL(NULL, CAST(N'abc' AS NCHAR(15)))
UNION ALL
SELECT CAST(N'xyz' AS NCHAR(15))
ORDER BY 1;
GO

SELECT ISNULL(NULL, CAST(N'abc' AS NCHAR(15)))
UNION ALL
SELECT ISNULL(NULL, CAST(N'xyz' AS NCHAR(15)))
ORDER BY 1;
GO

select c1, c2, c3, c4, c5, c6, c8 from [dbo].[test_isnull_table3] order by c8;
GO

select name, max_length from sys.columns where object_id = object_id('test_isnull_table3') order by name;
GO

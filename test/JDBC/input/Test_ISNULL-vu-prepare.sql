CREATE TABLE [dbo].[test_isnull_table](
       [id] [bigint] IDENTITY(1,1) NOT NULL,
       [my_varchar_data] [varchar](20) NULL,
       [my_computed_column] AS isnull([my_varchar_data],[id])) 
GO

INSERT INTO [dbo].[test_isnull_table]([my_varchar_data])VALUES ('1')
INSERT INTO [dbo].[test_isnull_table]([my_varchar_data])VALUES (NULL)
GO

create view [dbo].[test_isnull_view] as select isnull([my_varchar_data],[id]) from [dbo].[test_isnull_table];
GO

create view [dbo].[test_isnull_view1] as select * from [dbo].[test_isnull_table] where isnull([my_varchar_data],[id]) = 1;
GO

create view [dbo].[test_isnull_view2] as select * from [dbo].[test_isnull_table] where isnull(NULL,[id]) = 1;
GO

create view [dbo].[test_isnull_view3] as
select ISNULL(NULL, NULL);
GO

create view [dbo].[test_isnull_view4] as
select ISNULL(NULL, 'Unassigned');
GO

create view [dbo].[test_isnull_view5] as
select
  ISNULL([my_varchar_data], 'Unassigned')
from [dbo].[test_isnull_table];
GO

create view [dbo].[test_isnull_view6] as
select ISNULL('Unassigned', 1);
GO

create view [dbo].[test_isnull_view7] as
select ISNULL ('', 5);
GO

CREATE FUNCTION [dbo].[test_isnull_func1]()
RETURNS BIGINT AS
BEGIN
    DECLARE @ans BIGINT
    SELECT @ans= isnull([my_varchar_data],[id]) from [dbo].[test_isnull_table] where isnull([my_varchar_data],[id]) = 1
    RETURN @ans
END
GO

CREATE FUNCTION [dbo].[test_isnull_func2](@in1 varchar(20), @in2 bigint)
RETURNS BIGINT AS
BEGIN
    DECLARE @ans BIGINT = isnull(@in1, @in2) 
	RETURN @ans
END
GO

CREATE PROCEDURE [dbo].[test_isnull_proc1]
AS
select
  ISNULL(NULL, NULL),
  ISNULL(NULL, 'Unassigned'),
  ISNULL([my_varchar_data], 'Unassigned'),
  ISNULL('Unassigned', 1),
  ISNULL ('', 5)
from [dbo].[test_isnull_table] where isnull([my_varchar_data],[id]) = 1;
GO

create view [dbo].[test_isnull_view8] as
select
  ISNULL(NULL, CAST(N'abc' AS NCHAR(15))) AS c1,
  ISNULL(NULL, CAST('abc' AS VARCHAR(10))) AS c2,
  ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c3;
GO

select
  ISNULL(NULL, CAST(N'abc' AS NCHAR(15))) AS c1,
  ISNULL(NULL, CAST('abc' AS VARCHAR(10))) AS c2,
  ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c3
into [dbo].[test_isnull_table2];
GO

CREATE PROCEDURE [dbo].[test_isnull_proc2]
AS
select
  ISNULL(NULL, CAST(N'abc' AS NCHAR(15))),
  ISNULL(NULL, CAST('abc' AS VARCHAR(10))),
  ISNULL(NULL, CAST(0xfe AS BINARY(4)));
GO

create table [dbo].[test_isnull_nchar_t] (c NCHAR(15));
GO

insert into [dbo].[test_isnull_nchar_t] values (N'abc'), (NULL);
GO

create view [dbo].[test_isnull_view9] as
select ISNULL(NULL, c) AS c1 from [dbo].[test_isnull_nchar_t];
GO

select
  ISNULL(NULL, CAST(N'abc' AS NCHAR(15))) AS c1,
  ISNULL(NULL, CAST('abc' AS CHAR(10))) AS c2,
  ISNULL(NULL, CAST('abc' AS VARCHAR(10))) AS c3,
  ISNULL(NULL, CAST(N'abc' AS NVARCHAR(10))) AS c4,
  ISNULL(NULL, CAST(0xfe AS BINARY(4))) AS c5,
  ISNULL(NULL, CAST(0xfe AS VARBINARY(4))) AS c6,
  ISNULL(CAST(NULL AS NCHAR(5)), N'abcdefgh') AS c7,
  ISNULL(NULL, c) AS c8
into [dbo].[test_isnull_table3] from [dbo].[test_isnull_nchar_t];
GO

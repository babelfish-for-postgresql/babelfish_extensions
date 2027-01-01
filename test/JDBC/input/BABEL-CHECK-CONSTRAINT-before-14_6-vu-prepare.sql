CREATE TABLE [dbo].[had559a_alter_table_check_constraint](
     [col1] [nvarchar](4) NULL
     )
GO
INSERT [dbo].[had559a_alter_table_check_constraint] VALUES ('abc')
GO

ALTER TABLE [dbo].[had559a_alter_table_check_constraint] ADD CONSTRAINT [had559a_check_col1] CHECK ([col1] like N'%TP')
GO

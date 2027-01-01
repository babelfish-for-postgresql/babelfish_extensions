create table h9218b6_babel_3300 (a varchar(5) collate catalog_default, b char(5) collate catalog_default);
GO

insert into h9218b6_babel_3300 values ('abcd', 'abcd');
GO

insert into h9218b6_babel_3300 values ('abcdef', 'abcdef');
GO

select * from h9218b6_babel_3300;
GO

drop table h9218b6_babel_3300;
GO

SELECT CAST( N'Name' AS NVARCHAR(10) ) collate database_default as name;
GO
CREATE SCHEMA [Babelfish_COLCONST];
GO

create table [Babelfish_COLCONST].[h029f6a_a] (
  id int identity primary key,
  texto varchar(50) NOT NULL
);

create table [Babelfish_COLCONST].[h029f6a_b] (
  id int identity primary key,
  foreign_id int not null references [Babelfish_COLCONST].[h029f6a_a],
  texto varchar(50) NOT NULL
);
GO

create table [Babelfish_COLCONST].[h029f6a_c] (
    id int identity primary key,
    foreign_id int not null,
    foreign key(foreign_id) references [Babelfish_COLCONST].[h029f6a_a](id),
    texto varchar(50) NOT NULL
);
GO

SET IDENTITY_INSERT [Babelfish_COLCONST].[h029f6a_a] ON;
GO

insert into [Babelfish_COLCONST].[h029f6a_a](id,texto) values(1, 'some text');
GO

insert into [Babelfish_COLCONST].[h029f6a_b](foreign_id, texto) values(1,'insert text');
GO

insert into [Babelfish_COLCONST].[h029f6a_c](foreign_id, texto) values(1,'insert text');
GO

select * from [Babelfish_COLCONST].[h029f6a_a];
GO

select * from [Babelfish_COLCONST].[h029f6a_b];
GO

select * from [Babelfish_COLCONST].[h029f6a_c];
GO

-- test invalid data insert
insert into [Babelfish_COLCONST].[h029f6a_b](foreign_id, texto) values(2,'insert text');
GO

-- test invalid data insert
insert into [Babelfish_COLCONST].[h029f6a_c](foreign_id, texto) values(2,'insert text');
GO

DROP TABLE [Babelfish_COLCONST].[h029f6a_c];
DROP TABLE [Babelfish_COLCONST].[h029f6a_b];
DROP TABLE [Babelfish_COLCONST].[h029f6a_a];
DROP SCHEMA [Babelfish_COLCONST];
GO

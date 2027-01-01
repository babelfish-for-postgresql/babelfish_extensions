Create Table h0565c5_cities (name varchar(250));
GO

alter table h0565c5_cities add region varchar(50) constraint defRegion default 'NEW ENGLAND';
GO

insert into h0565c5_cities (name) VALUES ('Boston');
GO
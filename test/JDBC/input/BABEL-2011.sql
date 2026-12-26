USE master;
GO

-- test volatility of functions in multi-row insert
-- newsequentialid()
CREATE TABLE h3c5f03_myTable (ColumnA uniqueidentifier DEFAULT NEWSEQUENTIALID(), a int);
go
insert h3c5f03_myTable (a) values (1), (2)
go
-- should be equal to 2
select count(distinct a) from h3c5f03_myTable
go

-- newid()
CREATE TABLE t1_2011 (a int);
CREATE TABLE h3c5f03_myTable2 (ColumnA uniqueidentifier, a int);
go
insert t1_2011 (a) values (1), (2)
go
insert h3c5f03_myTable2 select newid(), a from t1_2011
go
-- should be equal to 2
select count(distinct a) from h3c5f03_myTable2
go

drop table h3c5f03_myTable2;
drop table h3c5f03_myTable;
drop table t1_2011;
go
select cast(databasepropertyex('master','collation') as varchar(50))
go
create database hc32ea1_mydb
go
use hc32ea1_mydb
go
SELECT DB_NAME()
go
SELECT DATABASEPROPERTYEX('hc32ea1_mydb', 'Collation')
go
SELECT CONVERT(VARCHAR(100), DATABASEPROPERTYEX(DB_NAME(), 'Collation'))
go
use master
go
drop database hc32ea1_mydb
go

create database hc32ea1_mydb COLLATE BBF_Unicode_CP1_CI_AI
go
use hc32ea1_mydb
go
SELECT DB_NAME()
go
SELECT DATABASEPROPERTYEX('hc32ea1_mydb', 'Collation')
go
SELECT CONVERT(VARCHAR(100), DATABASEPROPERTYEX(DB_NAME(), 'Collation'))
go
use master
go
drop database hc32ea1_mydb
go

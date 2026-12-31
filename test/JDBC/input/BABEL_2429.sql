create login newlogin with password = '12345678' , default_database=master;
go

select db_name(), user_name()
go

create database h88b909_zzz
go

drop database h88b909_zzz
go

create login newlogin2 with password = '12345678' , default_database=master;
go

create login newlogin3 with password = '12345678' , default_database=master;
go

create database h88b909_zzz
go

drop database h88b909_zzz
go

drop login newlogin
go
drop login newlogin2
go
drop login newlogin3
go

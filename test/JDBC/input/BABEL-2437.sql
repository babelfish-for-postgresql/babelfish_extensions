use master;
go

create schema babel_2437_schema;
go

create table babel_2437_schema.h2ae401_t1 (a int primary key);
go

create table babel_2437_schema.h2ae401_t2 (b int, FOREIGN KEY (b) REFERENCES babel_2437_schema.h2ae401_t1 (a) ON DELETE CASCADE ON UPDATE CASCADE);
go

drop table if exists babel_2437_schema.h2ae401_t2;
drop table if exists babel_2437_schema.h2ae401_t1;
drop schema babel_2437_schema;
go
EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore';
go

-- Test casting functions
-- (var)binary <-> rowversion
SELECT CAST(CAST(0xfe AS binary(8)) AS rowversion),
       CAST(CAST(0xfe AS varbinary(8)) AS rowversion),
       CAST(CAST(0xfe AS rowversion) AS binary(8)),
       CAST(CAST(0xfe AS rowversion) AS varbinary(8));
GO

-- varchar -> rowversion
SELECT CAST(CAST('abc' AS varchar) AS rowversion),
       CAST(CAST('abc' AS char(3)) AS rowversion);
GO

-- int <-> rowversion
SELECT CAST(CAST(20 AS tinyint) AS rowversion),
       CAST(CAST(20 AS smallint) AS rowversion),
       CAST(CAST(20 AS int) AS rowversion),
       CAST(CAST(20 AS bigint) AS rowversion),
       CAST(CAST(20 AS rowversion) AS tinyint),
       CAST(CAST(20 AS rowversion) AS smallint),
       CAST(CAST(20 AS rowversion) AS int),
       CAST(CAST(20 AS rowversion) AS bigint);
GO

-- Create table with rowversion column
create table hc0a870_t1(id int, rv rowversion);
go

-- A table can only have one rowversion column
create table hc0a870_t2(id int, rv1 rowversion, rv2 rowversion);
go

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'strict';
go

-- Insert into a rowversion column is not allowed
insert into hc0a870_t1(id, rv) values(1,2);
go

-- Valid insert
insert into hc0a870_t1(id) values(1);
insert into hc0a870_t1(id) values(2);
go

-- Varify that rowversion column value is not null
select IIF(rv = NULL, 'null', 'not-null') from hc0a870_t1;
go

-- Test with CTE
with mycte (a, b)
as (select hc0a870_t1.* from hc0a870_t1)
select case when x.b = y.rv then 'equal' else 'not-equal' end
				from mycte x inner join hc0a870_t1 y on x.a = y.id;
go

-- Test view
create view hc0a870_v1 as select id, rv from hc0a870_t1;
go
select case when x.rv = y.rv then 'equal' else 'not-equal' end
				from hc0a870_v1 x inner join hc0a870_t1 y on x.id = y.id;
go

drop view hc0a870_v1;
go

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore';
go

-- Test with tvf
create function hc0a870_tvf(@x int) returns table as return select id, rv from hc0a870_t1;
go

select case when f.rv = t.rv then 'equal' else 'not-equal' end
                from hc0a870_tvf(1) f inner join hc0a870_t1 t on f.id = t.id;
go

drop function hc0a870_tvf;
go

-- function return type can not be rowversion
create function hc0a870_tvf(@x int) returns rowversion as begin return cast(@x as rowversion) end;
go

-- function parameter types can not be rowversion
create function hc0a870_tvf(@x int, @y rowversion) returns int as begin return @x end;
go

-- Updating a rowversion column is not allowed
update hc0a870_t1 set rv = 2 where id = 1;
go

-- Updating a row should result in a new value for the rowversion column
declare @prev_rv rowversion;
select @prev_rv = rv from hc0a870_t1 where id = 2;
update hc0a870_t1 set id = 3 where id = 2;
select case when rv > @prev_rv then 'ok' else 'not-ok' end from hc0a870_t1 where id = 3;
go

-- Test SELECT-INTO
select * into hc0a870_t2 from hc0a870_t1;
go
select case when x.rv = y.rv then 'equal' else 'not-equal' end
                from hc0a870_t1 x inner join hc0a870_t2 y on x.id = y.id;
go

-- SELECT INTO should not result in multiple rowversion columns in new table
select * into hc0a870_t3 from hc0a870_t1, hc0a870_t2;
go

-- Cleanup
drop table hc0a870_t1;
drop table hc0a870_t2;
go

-- NULL, NOT-NULL, check constraints are allowed on rowversion column
create table hc0a870_t1(id int, rv rowversion null);
go
drop table hc0a870_t1;
go

create table hc0a870_t1(id int, rv rowversion not null);
go
drop table hc0a870_t1;
go

create table hc0a870_t1(id int, rv rowversion check(rv > 50));
go
drop table hc0a870_t1;
go

-- All other constraints should not be allowed
create table hc0a870_t1(id int, rv rowversion default 50);
go

create table hc0a870_t1(id int, rv rowversion primary key);
go

create table hc0a870_t1(a int primary key);
go

create table hc0a870_t2(id int, [RV] rowversion, foreign key(rv) references hc0a870_t1(a));
go

drop table hc0a870_t1;
go

create table hc0a870_t1(id int, rv rowversion not null unique);
go

create table hc0a870_t1(id int, rv rowversion);
go

-- Can't add default constraint on rowversion column.
alter table hc0a870_t1 add constraint hc0a870_df DEFAULT 2 for rv;
go

drop table hc0a870_t1;
go

-- creating computed column from rowversion column is allowed
create table hc0a870_t1(id int, rv rowversion, rv2 as (rv+2));
go
drop table hc0a870_t1;
go

create table hc0a870_t1([ID] int, [RV] rowversion);
go

-- Changing type of a column to rowversion should not be allowed
alter table hc0a870_t1 alter column id rowversion;
go

-- Changing type of a rowversion column is not allowed
alter table hc0a870_t1 alter column rv int;
go

drop table hc0a870_t1;
go

-- Test dbts
create table hc0a870_t1(id int, rv rowversion);
go
declare @last_dbts rowversion, @cur_dbts rowversion;
set @last_dbts = @@dbts;
insert into hc0a870_t1(id) values(1);
set @cur_dbts = @@dbts;
select case when (rv >= @last_dbts) and (@cur_dbts > rv) then 'ok'
                else 'not-ok' end from hc0a870_t1 where id = 1;
go

drop table hc0a870_t1;
go

-- dbts value should not be constant inside a transaction
create table hc0a870_babel_3139_t(c1 int, rv rowversion, dbts_after_insert binary(8));
go

begin tran;
insert into hc0a870_babel_3139_t(c1) values(1);
update hc0a870_babel_3139_t set dbts_after_insert = @@dbts where c1 = 1;

insert into hc0a870_babel_3139_t(c1) values(2);
update hc0a870_babel_3139_t set dbts_after_insert = @@dbts where c1 = 2;

insert into hc0a870_babel_3139_t(c1) values(3);
update hc0a870_babel_3139_t set dbts_after_insert = @@dbts where c1 = 3;
commit;
go

select case when dbts_after_insert > prev_dbts then 'increasing' else 'not increasing' end
    from (select dbts_after_insert, lag(dbts_after_insert) over (order by c1) as prev_dbts from hc0a870_babel_3139_t) t
    where prev_dbts is not null;
go

drop table hc0a870_babel_3139_t;
go

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'strict';
go

-- parallel_query_expected
-- nvarchar is not supported in PG
create table h24522d_testing1(col nvarchar(60)); -- expect this to fail in the Postgres dialect
GO

-- check the babelfish version
select cast(
    case
        when cast(sys.SERVERPROPERTY('BabelfishVersion') as varchar(20)) LIKE '_._._'
             THEN 'valid'
    else 'invalid'
    end as sys.varchar(20));
GO
-- nvarchar is supported in tsql dialect
insert into h24522d_testing1 (col) select N'Muffler';
insert into h24522d_testing1 (col) select N'Mülle';
insert into h24522d_testing1 (col) select N'MX Systems';
insert into h24522d_testing1 (col) select N'Magic';
select * from h24522d_testing1 order by col;
GO

-- test case insensitive collation
create table h24522d_testing2 (col varchar(20) collate SQL_Latin1_General_CP1_CI_AS);
GO

insert into h24522d_testing2 values ('JONES');
insert into h24522d_testing2 values ('jones');
insert into h24522d_testing2 values ('Jones');
insert into h24522d_testing2 values ('JoNes');
insert into h24522d_testing2 values ('JoNés');
GO

select * from h24522d_testing2 where col collate BBF_Unicode_General_CS_AS = 'JoNes';
GO
select * from h24522d_testing2 where col collate BBF_Unicode_General_CI_AS = 'JoNes';
GO
select * from h24522d_testing2 where col collate BBF_Unicode_General_CI_AI = 'JoNes';
GO
select * from h24522d_testing2 where col collate BBF_Unicode_General_CS_AI = 'JoNes';
GO

-- test case insensitivity for default collation
create table h24522d_testing3 (c1 varchar(20), c2 char(20), c3 nvarchar(20));
GO

insert into h24522d_testing3 values ('JONES','JONES','JONES');
insert into h24522d_testing3 values ('JoneS','JoneS','JoneS');
insert into h24522d_testing3 values ('jOnes','jOnes','jOnes');
GO

select c1 from h24522d_testing3 where c1='jones';
GO
select c2 from h24522d_testing3 where c2='jones';
GO
select c3 from h24522d_testing3 where c3='jones';
GO

-- test LIKE to ILIKE transformation
create table h24522d_testing4 (c1 varchar(20), c2 char(20), c3 nvarchar(20));
create index c1_idx on h24522d_testing4 (c1);
GO

insert into h24522d_testing4 values ('JONES','JONES','JONES');
insert into h24522d_testing4 values ('JoneS','JoneS','JoneS');
insert into h24522d_testing4 values ('jOnes','jOnes','jOnes');
insert into h24522d_testing4 values ('abcD','AbcD','ABCd');
insert into h24522d_testing4 values ('äbĆD','äḃcD','äƀCd');
GO

-- set enable_seqscan doesn't work from the TSQL dialect, so switch
-- dialects, disable sequential scan so we see some index-based plans,
-- then switch back to the TSQL dialect
--
select set_config('enable_seqscan','off','false');
GO


SET babelfish_showplan_all ON;
GO
-- test that like is case-insenstive
select c1 from h24522d_testing4 where c1 LIKE 'jones'; -- this gets converted to '='
GO

select c1 from h24522d_testing4 where c1 LIKE 'Jon%';
GO

select c1 from h24522d_testing4 where c1 LIKE 'jone_';
GO

select c1 from h24522d_testing4 where c1 LIKE '_one_';
GO

select c1 from h24522d_testing4 where c1 LIKE '%on%s';
GO

-- test that like is accent-senstive for CI_AS collation
select c1 from h24522d_testing4 where c1 LIKE 'ab%';
GO
select c1 from h24522d_testing4 where c1 LIKE 'äb%';
GO
select c1 from h24522d_testing4 where c1 LIKE 'äḃĆ_';
GO

-- test not like
select c1 from h24522d_testing4 where c1 NOT LIKE 'jones';
GO

select c1 from h24522d_testing4 where c1 NOT LIKE 'jone%';
GO

select c1 from h24522d_testing4 where c1 NOT LIKE 'ä%';
GO


-- wild card literals are transformed to equal
select c1 from h24522d_testing4 where c1 LIKE '\%ones';
GO

select c1 from h24522d_testing4 where c1 LIKE '\_ones';
GO

SET babelfish_showplan_all OFF;
GO
-- test combining with other string functions
select c1 from h24522d_testing4 where c1 LIKE lower('_ones');
GO
select c1 from h24522d_testing4 where c1 LIKE upper('_ones');
GO
select c1 from h24522d_testing4 where c1 LIKE concat('_on','_s');
GO
select c1 from h24522d_testing4 where c1 LIKE concat('a','%d');
GO
select c1 from h24522d_testing4 where c1 NOT LIKE lower('%s') COLLATE sql_latin1_general_cp1_ci_as;
GO
-- test sub-queries
Select * from h24522d_testing4 where c1 LIKE (select c1 from h24522d_testing4 where c1 LIKE 'AbcD');
GO
Select * from h24522d_testing4 where c2 NOT LIKE (select c2 from h24522d_testing4 where c2 NOT LIKE 'jo%' AND c2 NOT LIKE 'ä%');
GO
Select * from h24522d_testing4 where c3 LIKE (select c3 from h24522d_testing4 where c3 NOT LIKE'jo%' AND c3 NOT LIKE 'ä%');
GO
with p1 as (select c1 from h24522d_testing4 where c1 LIKE '__Ć_'),
p2 as (select c3 from h24522d_testing4 where c3 LIKE 'äƀ__')
select * from p1 union all select * from p2;
GO
-- test case expression
select c2,(case when c2 LIKE '_bc%' then 1 when c2 LIKE 'jon%' then 2 when c3 LIKE 'ä%' then 3 end) from h24522d_testing4;
GO
-- test that LIKE transformation is applied only for CI_AS column
create table h24522d_testing5(c1 varchar(20) COLLATE SQL_Latin1_General_CP1_CS_AS);
GO
insert into h24522d_testing5 values ('JONES');
insert into h24522d_testing5 values ('JoneS');
insert into h24522d_testing5 values ('abcD');
insert into h24522d_testing5 values ('äbĆD');
GO

select * from h24522d_testing5 where c1 LIKE 'jo%'; -- does not use the transformation
GO
SET babelfish_showplan_all ON;
GO
select * from h24522d_testing5 where c1 LIKE 'jo%';
GO
SET babelfish_showplan_all OFF;
GO
select * from h24522d_testing5 where c1 NOT LIKE 'j%';
GO
select * from h24522d_testing5 where c1 LIKE 'AB%';
GO

SELECT * from h24522d_testing5 where c1 like '';
GO
SET babelfish_showplan_all ON;
GO
SELECT * from h24522d_testing5 where c1 like '';
GO
SET babelfish_showplan_all OFF;
GO
SELECT * from h24522d_testing5 where c1 like NULL;
GO
SET babelfish_showplan_all ON;
GO
SELECT * from h24522d_testing5 where c1 like NULL;
GO
SET babelfish_showplan_all OFF;
GO

SELECT * FROM h24522d_testing5 where c1 COLLATE French_CI_AS like 'jo%' ;
GO
SET babelfish_showplan_all ON;
GO
SELECT * FROM h24522d_testing5 where c1 COLLATE French_CI_AS like 'jo%' ;
GO
SET babelfish_showplan_all OFF;
GO
SELECT * FROM h24522d_testing5 where c1 COLLATE Chinese_PRC_CI_AS like 'jo%' ;
GO
SET babelfish_showplan_all ON;
GO
SELECT * FROM h24522d_testing5 where c1 COLLATE Chinese_PRC_CI_AS like 'jo%' ;
GO
SET babelfish_showplan_all OFF;
GO

-- expect different result order from previous select
select * from h24522d_testing1 order by col;
GO
-- test expression level collate, expect the same result order
select * from h24522d_testing1 order by col collate Finnish_Swedish_CS_AS;
GO
-- test catalog
select * from sys.fn_helpcollations() order by name;
GO

SELECT set_config('babelfishpg_tsql.sql_dialect', 'tsql', false);
GO
-- test collation list sys table
SELECT collation_name, l1_priority, l2_priority, l3_priority, l4_priority, l5_priority FROM sys.babelfish_collation_list() order by collation_name;
GO
-- clean up
drop table h24522d_testing1;
GO
drop table h24522d_testing2;
GO
drop table h24522d_testing3;
GO
drop table h24522d_testing4;
GO
drop table h24522d_testing5;
GO
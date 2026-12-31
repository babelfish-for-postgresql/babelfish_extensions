-- This test should be run without installing the babelfishpg_tsql extension
-- BABEL-219 test a domain named varchar in schema other than sys
-- is not affected by the fix of BABEL-219
select cast('' as varchar);
GO
select cast('a' as varchar); -- pg_catalog.varchar should work
GO

-- Explicitly add pg_catalog to tail of search_path,
-- to force varchar default to public.varchar
select set_config('search_path', current_setting('search_path') + ', pg_catalog', false);
GO
-- Set tsql dialet so the fix for BABEL-219 can kick in
select cast('a' as varchar); -- varchar default to public.varchar. should fail exactly the same way as explicitly specifying public.varchar
GO
select cast('' as varchar); -- varchar default to public.varchar. should pass
GO
create table hbb7a5f_t1(col varchar);
insert into hbb7a5f_t1 (col) select 'a'; -- fail
insert into hbb7a5f_t1 (col) select ''; -- pass
select * from hbb7a5f_t1 ORDER BY col;
GO

-- verify behavior of public.varchar is unchanged in tsql dialect
create table hbb7a5f_t2(col varchar);
GO
insert into hbb7a5f_t2 (col) select 'a'; -- fail
insert into hbb7a5f_t2 (col) select ''; -- pass
select * from hbb7a5f_t2 ORDER BY col;
GO

-- Clean up
drop table hbb7a5f_t1;
GO
drop table hbb7a5f_t2;
GO

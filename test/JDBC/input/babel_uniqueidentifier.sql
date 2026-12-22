create table h39d30d_t1 (a uniqueidentifier, b uniqueidentifier, c uniqueidentifier, primary key(a));
GO

insert into h39d30d_t1(a) values ('6F9619FF-8B86-D011-B42D-00C04FC964FF');
GO

insert into h39d30d_t1(a) values ('6F9619FF-8B86-D011-B42D-00C04FC964FF');  -- trigger error
GO

select * from h39d30d_t1;
GO

insert into h39d30d_t1 values ('a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11', newid(), newid());
GO

select * from h39d30d_t1 where a = '6F9619FF-8B86-D011-B42D-00C04FC964FF'; -- test PK
GO

select count(*) from h39d30d_t1 where a = '6F9619FF-8B86-D011-B42D-00C04FC964FF';
GO
select count(*) from h39d30d_t1 where a > '6F9619FF-8B86-D011-B42D-00C04FC964FF';
GO
select count(*) from h39d30d_t1 where a >= '6F9619FF-8B86-D011-B42D-00C04FC964FF';
GO
select count(*) from h39d30d_t1 where a < 'a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11';
GO
select count(*) from h39d30d_t1 where a <= 'a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11';
GO
select count(*) from h39d30d_t1 where a <> 'a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11';
GO

-- newid's value could not be verified
insert into h39d30d_t1 values (newid(), newid(), newid());
insert into h39d30d_t1 values (newid(), newid(), newid());
insert into h39d30d_t1 values (newid(), newid(), newid());
select count(a) from h39d30d_t1;
GO

create table h39d30d_t2 (a uniqueidentifier, b uniqueidentifier, c uniqueidentifier, primary key(a));
insert into h39d30d_t2 select * from h39d30d_t1 order by a;
select count(distinct a) from h39d30d_t2;
GO

-- test index (need more data)
create table h39d30d_t3 ( a uniqueidentifier, b uniqueidentifier);
GO
-- create inital distinct values
insert into h39d30d_t3 values (newid(), newid());
insert into h39d30d_t3 values (newid(), newid());
insert into h39d30d_t3 values (newid(), newid());
insert into h39d30d_t3 values (newid(), newid());
GO

create index t3_a on h39d30d_t3 (a);
GO

create index t3_b on h39d30d_t3 (b);
GO

-- test truncate feature of uniqueidentifier_in
create table h39d30d_t4 ( a uniqueidentifier);
GO

insert into h39d30d_t4 values ('6F9619FF-8B86-D011-B42D-00C04FC964FF');
GO

insert into h39d30d_t4 values ('6F9619FF-8B86-D011-B42D-00C04FC964FFwrong'); -- characters exceeding are truncated
GO

insert into h39d30d_t4 values ('{6F9619FF-8B86-D011-B42D-00C04FC964FF}'); -- with braces
GO

insert into h39d30d_t4 values ('{6F9619FF-8B86-D011-B42D-00C04FC964FFwrong'); -- error due to no matching brace
GO

insert into h39d30d_t4 values ('6F9619FF-8B86-D011-B42D-00C04FC964FF}'); -- single brace at the end are truncated
GO

select * from h39d30d_t4;
GO

select set_config('enable_seqscan','off','false');
GO

select set_config('enable_bitmapscan','off','false');
GO

select set_config('search_path','sys, public','true');
GO

select name, setting from pg_settings where name in ('enable_seqscan', 'enable_bitmapscan');
GO
select * from h39d30d_t3 where a = 'a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11'; -- test btree index
GO
select * from h39d30d_t3 where b = 'a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11'; -- test hash index
GO

-- assignment cast, should have same behavior as normal insert
create table h39d30d_t5 ( a uniqueidentifier);
insert into h39d30d_t5 values (cast('6F9619FF-8B86-D011-B42D-00C04FC964FF' as varchar(50)));
GO
insert into h39d30d_t5 values (cast('6F9619FF-8B86-D011-B42D-00C04FC964FFwrong' as varchar(50))); -- characters exceeding are truncated
GO
insert into h39d30d_t5 values (cast('{6F9619FF-8B86-D011-B42D-00C04FC964FF}' as varchar(50))); -- with braces
GO
insert into h39d30d_t5 values (cast('{6F9619FF-8B86-D011-B42D-00C04FC964FFwrong' as varchar(50))); -- error due to no matching brace
GO
insert into h39d30d_t5 values (cast('6F9619FF-8B86-D011-B42D-00C04FC964FF}' as varchar(50))); -- single brace at the end are truncated
GO
insert into h39d30d_t5 values (cast('6F9619FF-8B86-D011-B42D-00C04FC964FF' as nvarchar(50)));
GO
insert into h39d30d_t5 values (cast('6F9619FF-8B86-D011-B42D-00C04FC964FFwrong' as nvarchar(50))); -- characters exceeding are truncated
GO
insert into h39d30d_t5 values (cast('{6F9619FF-8B86-D011-B42D-00C04FC964FF}' as nvarchar(50))); -- with braces
GO
insert into h39d30d_t5 values (cast('{6F9619FF-8B86-D011-B42D-00C04FC964FFwrong' as nvarchar(50))); -- error due to no matching brace
GO
insert into h39d30d_t5 values (cast('6F9619FF-8B86-D011-B42D-00C04FC964FF}' as nvarchar(50))); -- single brace at the end are truncated
GO

-- error cases, implicit cast not supported
select * from h39d30d_t5 where a = cast('6F9619FF-8B86-D011-B42D-00C04FC964FF' as varchar(50));
GO
select * from h39d30d_t5 where a = cast('6F9619FF-8B86-D011-B42D-00C04FC964FF' as nvarchar(50));
GO

select set_config('enable_seqscan','on','false');
GO

select set_config('enable_bitmapscan','on','false');
GO

drop table h39d30d_t1;
GO
drop table h39d30d_t2;
GO
drop table h39d30d_t3;
GO
drop table h39d30d_t4;
GO
drop table h39d30d_t5;
GO
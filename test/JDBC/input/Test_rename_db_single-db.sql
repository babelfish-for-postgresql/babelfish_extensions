-- single_db_mode_expected
-- Basic rename db testing for single-db
Create database hd75625_rename_db_database1;
go
use hd75625_rename_db_database1
go
Create role rename_db_role1;
go
Create schema rename_db_schema1;
go
use master
go
Create login hd75625_rename_db_login1 with password = '1234', default_database = hd75625_rename_db_database1;
go

-- sanity checks for metadata stored in babelfish catalog
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database1') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- Test Alter Database
alter database hd75625_rename_db_database1 modify name = hd75625_rename_db_database2;
go

-- sanity check
use hd75625_rename_db_database1;
go
use hd75625_rename_db_database2;
go
use master;
go

-- should return updated rows
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database2') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- Test sp_renamedb
exec sp_renamedb 'hd75625_rename_db_database2', 'hd75625_rename_db_database1';
go

-- sanity check
use hd75625_rename_db_database1;
go
use hd75625_rename_db_database2;
go
use master;
go

-- should return updated rows
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database1') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- Test sp_rename
exec sp_rename 'hd75625_rename_db_database1', 'hd75625_rename_db_database2', 'Database';
go

-- sanity check
use hd75625_rename_db_database1;
go
use hd75625_rename_db_database2;
go
use master;
go

-- should return updated rows
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database2') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- cleanup
Use hd75625_rename_db_database2
go
Drop role rename_db_role1;
go
Drop schema rename_db_schema1;
go
use master
go
Drop database hd75625_rename_db_database2
go
Drop Login hd75625_rename_db_login1;
go
-- Using Collation BBF_Unicode_CP1_CI_AI
-- Basic rename db testing for single-db
Create database hd75625_rename_db_database1 collate BBF_Unicode_CP1_CI_AI;
go
use hd75625_rename_db_database1
go
Create role rename_db_role1;
go
Create schema rename_db_schema1;
go
use master
go
Create login hd75625_rename_db_login1 with password = '1234', default_database = hd75625_rename_db_database1;
go

-- sanity checks for metadata stored in babelfish catalog
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database1') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- Test Alter Database
alter database hd75625_rename_db_database1 modify name = hd75625_rename_db_database2;
go

-- sanity check
use hd75625_rename_db_database1;
go
use hd75625_rename_db_database2;
go
use master;
go

-- should return updated rows
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database2') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- Test sp_renamedb
exec sp_renamedb 'hd75625_rename_db_database2', 'hd75625_rename_db_database1';
go

-- sanity check
use hd75625_rename_db_database1;
go
use hd75625_rename_db_database2;
go
use master;
go

-- should return updated rows
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database1') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- Test sp_rename
exec sp_rename 'hd75625_rename_db_database1', 'hd75625_rename_db_database2', 'Database';
go

-- sanity check
use hd75625_rename_db_database1;
go
use hd75625_rename_db_database2;
go
use master;
go

-- should return updated rows
select owner, name from sys.babelfish_sysdatabases where name LIKE 'hd75625_rename_db_database%' ORDER BY name;
select nspname, orig_name from sys.babelfish_namespace_ext where dbid = sys.db_id('hd75625_rename_db_database2') ORDER BY nspname;
select rolname, login_name, orig_username, database_name from sys.babelfish_authid_user_ext where database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
select rolname, default_database_name from sys.babelfish_authid_login_ext where default_database_name LIKE 'hd75625_rename_db_database%' ORDER BY rolname;
go

-- cleanup
Use hd75625_rename_db_database2
go
Drop role rename_db_role1;
go
Drop schema rename_db_schema1;
go
use master
go
Drop database hd75625_rename_db_database2
go
Drop Login hd75625_rename_db_login1;
go

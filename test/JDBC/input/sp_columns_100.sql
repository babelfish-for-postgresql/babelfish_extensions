-- sla_for_parallel_query_enforced 300000
-- create tables with most of the datatypes
create table h932ceb_var(a char(10), b nchar(9), c nvarchar(8), d varchar(7), e text, f ntext, g varbinary(10), h binary(9), i image, j xml)
go

create table h932ceb_dates(a date, b time(5), c datetime, d datetime2(5), e smalldatetime, f sql_variant)
go

create table h932ceb_nums(a int, b smallint, c tinyint, d bigint, e bit, f float, g real, h numeric(5,3), i money, j smallmoney)
go

create table maxx(a varchar(max), b nvarchar(max), c varbinary(max))
go

-- testing sp_columns_100
EXEC [sys].sp_columns_100 'h932ceb_var', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

EXEC [sys].sp_columns_100 'h932ceb_dates', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

EXEC [sys].sp_columns_100 'h932ceb_nums', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

-- Testing with rowversion/timestamp column
EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'ignore';
go

create table tbl_rv(id int, rv rowversion);
go

create table tbl_tm(id int, tm timestamp);
go

EXEC [sys].sp_columns_100 'tbl_rv', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

EXEC [sys].sp_columns_100 'tbl_tm', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

drop table tbl_rv;
drop table tbl_tm;
go

EXEC sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_rowversion', 'strict';
go

EXEC [sys].sp_columns_100 'maxx', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

-- Testing with UDTS
create type h932ceb_char_t from char(10)
go

create type h932ceb_nchar_t from char(9)
go

create type h932ceb_varchar_t from nvarchar(8)
go

create type h932ceb_nvarchar_t from nvarchar(8)
go

create type h932ceb_text_t from text
go

create type h932ceb_ntext_t from ntext
go

create type h932ceb_varbinary_t from varbinary(10)
go

create type h932ceb_binary_t from binary(8)
go

create type h932ceb_image_t from image
go

create table vart (a h932ceb_char_t, b h932ceb_nchar_t, c h932ceb_nvarchar_t, d h932ceb_varchar_t, e h932ceb_text_t, f h932ceb_ntext_t, g h932ceb_varbinary_t, h h932ceb_binary_t, i h932ceb_image_t)
go

EXEC [sys].sp_columns_100 'vart', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

-- Testing cross db references
Create database sp_cols
go

Use sp_cols
go

EXEC [sys].sp_columns_100 'vart', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

create table h932ceb_nums(a int, b smallint, c tinyint, d bigint, e bit, f float, g real, h numeric(5,3), i money, j smallmoney)
go

create table test_escape_chars_sp_columns_100(a int);
go

CREATE SCHEMA source_test;
CREATE TABLE source_test.testtable (id int primary key);
CREATE TABLE source_test.test_table (id int primary key);
CREATE TABLE source_test.test0table (id int primary key);
GO

EXEC [sys].sp_columns_100 'vart', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

-- TODO: Should NOT return any row once the dependencies on sp_columns_100 has been fixed (added '\' as ESCAPE character as temporary fix for now)
EXEC sys.sp_columns_100 'test\_escape_chars\_sp_columns_100', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

EXEC sys.sp_columns_100 'test\_escape\_chars\_sp\_columns\_100', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

EXEC sys.sp_columns_100 'test_escape_chars_sp_columns_100', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

EXEC sys.sp_columns_100 'test\_escape\_chars\_sp\_columns\_100', 'dbo', NULL, NULL
GO

EXEC sys.sp_columns_100 'test_escape_chars_sp_columns_100', 'dbo', NULL, NULL
GO

EXEC sys.sp_columns_100 'test\_escape_chars\_sp_columns_100', 'dbo', NULL, NULL
GO

EXEC sys.sp_columns_100 @table_name='test_table', @table_owner='source_test';
GO

EXEC sys.sp_columns_100 @table_name='test\_table', @table_owner='source_test';
GO

EXEC sys.sp_columns_100 @table_name='test\_table', @table_owner='source\_test';
GO

drop table h932ceb_nums
go

drop table test_escape_chars_sp_columns_100;
go

drop table source_test.testtable;
go
drop table source_test.test_table;
go
drop table source_test.test0table;
go
drop schema source_test;
go

Use master
go

CREATE TABLE dbo.tidentityintbigwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63 (
	data_type_test CHAR(50) NULL
	, test_scenario CHAR(60) NULL
	, value_test BIGINT IDENTITY (202202081842, 100 ) NOT NULL
	, inserted_dt DATETIME DEFAULT GETDATE()
	, user_login CHAR(255) DEFAULT CURRENT_USER
)
GO

EXEC [sys].sp_columns_100 'tidentityintbigwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

-- test with identity columns
create table tiny_int_identity ( i_col tinyint identity(1,1), tinyint_col tinyint );
go
create table small_int_identity ( i_col smallint identity(1,1), smallint_col smallint );
go
create table int_identity ( i_col int identity(1,1), int_col int );
go
create table big_int_identity ( i_col bigint identity(1,1), bigint_col bigint );
go
create table decimal_int_identity ( i_col decimal(5,0) identity(1,1), dec5int_col decimal(5,0) );
go
create table numeric_int_identity ( i_col numeric(5,0) identity(1,1), num5int_col numeric(5,0) );
go
create table numeric13_int_identity ( i_col numeric(13,0) identity(1,1), num13int_col numeric(13,0) );
go

exec [sys].sp_columns_100 N'tiny_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'tiny_int_identity',N'dbo',NULL,NULL,@ODBCVer=3;
go

exec [sys].sp_columns_100 N'small_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'small_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go

exec [sys].sp_columns_100 N'int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go

exec [sys].sp_columns_100 N'big_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'big_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go

exec [sys].sp_columns_100 N'decimal_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'decimal_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go

exec [sys].sp_columns_100 N'numeric_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'numeric_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go

exec [sys].sp_columns_100 N'numeric13_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go
exec [sys].sp_columns N'numeric13_int_identity',N'dbo',NULL,NULL,@ODBCVer=3,@fUsePattern=1;
go

-- Cleanup
drop table h932ceb_var;
drop table h932ceb_dates;
drop table h932ceb_nums;
drop table vart;
drop table maxx;
drop table tidentityintbigwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63;
drop table tiny_int_identity;
drop table small_int_identity;
drop table int_identity;
drop table big_int_identity;
drop table decimal_int_identity;
drop table numeric_int_identity;
drop table numeric13_int_identity;
drop type h932ceb_char_t;
drop type h932ceb_nchar_t;
drop type h932ceb_varchar_t;
drop type h932ceb_nvarchar_t;
drop type h932ceb_text_t;
drop type h932ceb_ntext_t;
drop type h932ceb_varbinary_t;
drop type h932ceb_binary_t;
drop type h932ceb_image_t;
drop database sp_cols;
go

--Collation using BBF_Unicode_CP1_CI_AI
Create database sp_cols collate BBF_Unicode_CP1_CI_AI
go

Use sp_cols
go

EXEC [sys].sp_columns_100 'vart', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

create table h932ceb_nums(a int, b smallint, c tinyint, d bigint, e bit, f float, g real, h numeric(5,3), i money, j smallmoney)
go

create table test_escape_chars_sp_columns_100(a int);
go

CREATE SCHEMA source_test;
CREATE TABLE source_test.testtable (id int primary key);
CREATE TABLE source_test.test_table (id int primary key);
CREATE TABLE source_test.test0table (id int primary key);
GO

EXEC [sys].sp_columns_100 'vart', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
go

-- TODO: Should NOT return any row once the dependencies on sp_columns_100 has been fixed (added '\' as ESCAPE character as temporary fix for now)
EXEC sys.sp_columns_100 'test\_escape_chars\_sp_columns_100', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

EXEC sys.sp_columns_100 'test\_escape\_chars\_sp\_columns\_100', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

EXEC sys.sp_columns_100 'test_escape_chars_sp_columns_100', 'dbo', NULL, NULL, @ODBCVer = 3, @fUsePattern = 1
GO

EXEC sys.sp_columns_100 'test\_escape\_chars\_sp\_columns\_100', 'dbo', NULL, NULL
GO

EXEC sys.sp_columns_100 'test_escape_chars_sp_columns_100', 'dbo', NULL, NULL
GO

EXEC sys.sp_columns_100 'test\_escape_chars\_sp_columns_100', 'dbo', NULL, NULL
GO

EXEC sys.sp_columns_100 @table_name='test_table', @table_owner='source_test';
GO

EXEC sys.sp_columns_100 @table_name='test\_table', @table_owner='source_test';
GO

EXEC sys.sp_columns_100 @table_name='test\_table', @table_owner='source\_test';
GO

drop table h932ceb_nums
go

drop table source_test.testtable;
go
drop table source_test.test_table;
go
drop table source_test.test0table;
go
drop schema source_test;
go

drop table test_escape_chars_sp_columns_100;
go

use master
go

drop database sp_cols
go

-- regular identifier
CREATE TABLE RegularTable (RegularColumn int, Name varchar(50))
GO

EXEC sys.sp_columns_100 'RegularTable%'
GO

EXEC sys.sp_columns_100 '%regulartable'
GO

EXEC sys.sp_columns_100 'regulartable', @column_name = 'RegularColumn'
GO

EXEC sys.sp_columns_100 'regulartable', @column_name = 'regularColumn'
GO

EXEC sys.sp_columns_100 'RegularTable', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 'regulartable', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 'regulartable', @column_name = 'RegularColumn', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 'regulartable', @column_name = 'regularColumn', @fUsePattern = 0
GO


EXEC sys.sp_columns_100 'regulartable%', @column_name = 'regularColumn', @fUsePattern = 0
GO

DROP TABLE RegularTable
GO

-- quoted identifiers 
CREATE TABLE [Quoted Table] (ID int, Name varchar(50))
GO

EXEC sys.sp_columns_100 'Quoted Table'
GO

EXEC sys.sp_columns_100 'Quoted[ ]Table%'
GO

EXEC sys.sp_columns_100 'Quoted table'
GO

EXEC sys.sp_columns_100 'Quoted table', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 'Quoted table', @column_name = 'id'
GO

EXEC sys.sp_columns_100 'Quoted table', @column_name = 'i[d]'
GO

EXEC sys.sp_columns_100 'Quoted table', @column_name = 'id', @fUsePattern = 0
GO

DROP TABLE [Quoted Table]
GO

-- regular identifier with chinese chars
CREATE TABLE [テーブル] (ID int, [名前] nvarchar(50), [年齢] int)
GO

EXEC sys.sp_columns_100 N'テーブル'
GO

EXEC sys.sp_columns_100 N'テーブル%'
GO

EXEC sys.sp_columns_100 N'テーブル', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 N'テーブル', 'dbo'
GO

EXEC sys.sp_columns_100 N'テーブル', @column_name = N'年齢'
GO

EXEC sys.sp_columns_100 N'テーブル', @column_name = N'年齢%'
GO

EXEC sys.sp_columns_100 N'テーブル', @column_name = N'年齢%', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 N'テーブル', @column_name = N'年齢', @fUsePattern = 0
GO

DROP TABLE [テーブル]
GO

-- quoted identifiers with chinese chars

CREATE TABLE [テーブル 名前] ([名前] int)
GO

EXEC sys.sp_columns_100 N'テーブル 名前'
GO

EXEC sys.sp_columns_100  N'テーブル 名前', @column_name = N'名前'
GO

EXEC sys.sp_columns_100  N'%テーブル 名前', @column_name = N'名前%'
GO

EXEC sys.sp_columns_100  N'%テーブル[ ]名前', @column_name = N'名前%'
GO

EXEC sys.sp_columns_100  N'テーブル 名前', @column_name = N'名前', @fUsePattern = 0
GO

DROP TABLE [テーブル 名前] 
GO

-- regular identifiers with length > 63
CREATE TABLE dbo.tidentityintbiddgwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63(a int)
GO

EXEC sys.sp_columns_100 'tidentityintbiddgwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63'
GO

EXEC sys.sp_columns_100 'tidentityintbiddgwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63', @fUsePattern = 0
GO

-- should be fixed with BABEL-5416
EXEC sys.sp_columns_100 '%tidentityintbiddgwithareallylongtablenamewhickcausesbabelfish%'
GO

drop table tidentityintbiddgwithareallylongtablenamewhickcausesbabelfishtoaddahashcodetothenamebecauseofdefault63
GO

create table long_colname(xnffrfrfrfrfjvndjknvjkdfnvjnxfjnvjkxnvjnxfjknvjfnvjkxnfjkvbxjkvjkxfbnvjkbxfkjvbxfkjbvkxfjbvkjxfbvjkfxb int)
GO

EXEC sys.sp_columns_100 'long_colname'
GO

EXEC sys.sp_columns_100 'long_colname', @column_name = 'xnffrfrfrfrfjvndjknvjkdfnvjnxfjnvjkxnvjnxfjknvjfnvjkxnfjkvbxjkvjkxfbnvjkbxfkjvbxfkjbvkxfjbvkjxfbvjkfxb'
GO

EXEC sys.sp_columns_100 'long_colname', @column_name = 'xnffrfrfrfrfjvndjknvjkdfnvjnxfjnvjkxnvjnxfjknvjfnvjkxnfjkvbxjkvjkxfbnvjkbxfkjvbxfkjbvkxfjbvkjxfbvjkfxb', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 'long_colname', @column_name = 'xnffrfrfrfrfjvndjknvjkdfnvjnxfjnvjkxnvjnxfjknvjfnvjkxnfjkvbxjkvjkxfbnvjkbxfkjvbxfkjbvkxfjbvkjxfbvjkfxb'
GO

drop table long_colname
GO

-- quoted identifiers with length > 63

CREATE TABLE [tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63](a int)
GO

EXEC sys.sp_columns_100 N'tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63'
GO

EXEC sys.sp_columns_100 N'tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63', @fUsePattern = 0
GO

-- should be fixed with BABEL-5416
EXEC sys.sp_columns_100 N'tide[ ]Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63'
GO

DROP TABLE [tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63]
GO

create table long_col_name ([tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63] int)
GO

EXEC sys.sp_columns_100 N'long_col_name', @column_name = 'tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63'
GO

EXEC sys.sp_columns_100 N'long_col_name', @column_name = 'tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63', @fUsePattern = 0
GO

EXEC sys.sp_columns_100 N'long_col_name', @column_name = 'tide[ ]Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63'
GO

EXEC sys.sp_columns_100 N'long_col_name', @column_name = 'Tide Ntityintbiddgwithareallyl ongtablenamewhickcausesbabelfishtoaddahadddededjnfjsnjfbsd bbfjdhft63'
GO

DROP table long_col_name
GO

CREATE SCHEMA [abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema]
GO

CREATE TABLE [abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema].[abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongTable] (ID int)
GO

EXEC sys.sp_columns_100 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongTable', 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema'
GO

EXEC sys.sp_columns_100 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongTable', 'ABCdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema'
GO

EXEC sys.sp_columns_100 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongTable', 'ABCdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789[_]LongSchema'
GO

EXEC sys.sp_columns_100 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongTable', 'ABCdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema', @fUsePattern = 0
GO

DROP TABLE [abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema].[abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongTable]
GO

DROP SCHEMA [abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_LongSchema]
GO

-- parallel_query_expected
-- simple vars
declare @i int
declare @j int
set @i = 10
set @j = @i + 10
select @i, @j
GO

declare @i int
declare @j int
select @i = 10, @j = @i + 10
select @i, @j
GO

declare @i int
declare @j int = 0;
select @i = 10, @j = @i + @j * 2
select @i, @j
GO

declare @i int
declare @j int
select @i = 10, @j = @i + 10
select @j += 10
select @i, @j
GO

-- should throw an error
declare @i int 
select @i = 0, @i += 2
select @i
GO

declare @i int
select @i = 10, @i += 10
select @i
GO

-- sub-expr
declare @i int
set @i = 10
select @i += (5 - 1)
select @i
GO

DECLARE @a int
select @a = (select ~cast('1' as int))
select @a
go

DECLARE @Counter INT = 1;
DECLARE @MaxValue INT = 10;

WHILE @Counter <= @MaxValue
BEGIN
    DECLARE @IsEven BIT;
    
    IF @Counter % 2 = 0
        SET @IsEven = 1;
    ELSE
        SET @IsEven = 0;
    
    IF @IsEven = 1
        SELECT CAST(@Counter AS VARCHAR(2)) + ' is even';
    ELSE
        SELECT CAST(@Counter AS VARCHAR(2)) + ' is odd';
    
    SET @Counter = @Counter + 1;
END;
GO

declare @a numeric (10, 4);
declare @b numeric (10, 4);
SET @a=100.41;
SET @b=200.82;
SELECT @a, @b
select @a+@b as r;
GO

declare @a numeric;
declare @b numeric (10, 4);
SET @a=100.41;
SET @b=200.82;
SELECT @a, @b
select @a+@b as r;
GO

declare @a varbinary
set @a = cast('test_bin' as varbinary)
select @a
GO

declare @a varbinary(max)
set @a = cast('test_bin' as varbinary)
select @a
GO

declare @a varbinary(10)
set @a = cast('test_bin' as varbinary)
select @a
GO

declare @a varbinary
declare @b varbinary
select @a = cast('test_bin' as varbinary), @b = @a
select @a, @b
GO

declare @a varbinary(max)
select @a = cast('test_bin' as varbinary)
select @a
GO

DECLARE @a varchar
set @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @v varchar(20);
SELECT @v = NULL;
SELECT ISNUMERIC(@v), LEN(@v), DATALENGTH(@v)
GO

DECLARE @a varchar(max)
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

-- collate can not be used with local variables
DECLARE @v varchar(20) collate BBF_Unicode_CP1_CI_As = 'ci_as';
GO

declare @source int;
declare @target sql_variant;
select @source = 1.0
select @target = cast(@source as varchar(10));
SELECT sql_variant_property(@target, 'basetype');
select @target
GO

declare @source int;
declare @target varchar(10);
select @source = 1.0
select cast(@source as varchar(10))
select @target = cast(@source as varchar(10));
select @target
GO

DECLARE @a pg_catalog.varchar
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @a pg_catalog.varchar(100)
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @a pg_catalog.varchar(10)
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @a varchar
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @a varchar(100)
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @a varchar(10)
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DECLARE @a int
set @a = 0
select @a ^= 1
select @a
go

DECLARE @a int
set @a = 0
select @a += ~@a
select @a
go

SET QUOTED_IDENTIFIER OFF
GO

-- quoted identifiers
declare @v varchar(20) = "ABC", @v2 varchar(20)="XYZ";
select @v += "a""b''c'd", @v2 += "x""y''z";
select @v, @v2
GO

declare @v varchar(20) = "ABC", @v2 varchar(20)="XYZ";
select @v += "a""b''c'd", @v2 += @v + "x""y''z";
select @v, @v2
GO

declare @v varchar(20) = "ABC", @v2 varchar(20)="XYZ";
select @v += reverse("a""b''c'd"), @v2 += @v + "x""y''z";
select @v, @v2
GO

declare @v varchar(20) = "ABC", @v2 varchar(20)="XYZ";
select @v += reverse("a""b''c'd"), @v2 += @v + reverse("x""y''z");
select @v, @v2
GO

declare @v varchar(20) = "ABC", @v2 varchar(20)="XYZ";
select @v += reverse("a""b''c'd"), @v2 += REVERSE( @v + reverse("x""y''z"));
select @v, @v2
GO

SET QUOTED_IDENTIFIER ON
GO

declare @v varchar(20) = 'ABC', @v2 varchar(20)='XYZ';
select @v += 'abc', @v2 += 'xyz';
select @v, @v2
GO

declare @a int = 1, @b int = 2;
select @a = 2, @b = @a + 2
select @a, @b
GO

declare @a int = 1, @b int = 2;
select @a += 2, @b -= @a + 2
select @a, @b
GO

-- xml methods
DECLARE @a bit = 1
DECLARE @xml XML = '<artists> <artist name="John Doe"/> <artist name="Edward Poe"/> <artist name="Mark The Great"/> </artists>'
SELECT @a |= @xml.exist('/artists/artist/@name')
select @a
GO

DECLARE @a bit = 1
DECLARE @xml XML;
SELECT @xml  = '<artists> <artist name="John Doe"/> <artist name="Edward Poe"/> <artist name="Mark The Great"/> </artists>', @a |= @xml.exist('/artists/artist/@name')
select @a
GO

-- test all kind of udts
create type h798a3b_udt from NCHAR
go

declare @a h798a3b_udt
select @a = 'anc'
select @a
GO

DROP type h798a3b_udt 
GO

create type h798a3b_varchar_max from varchar(max)
GO

DECLARE @a h798a3b_varchar_max
SELECT @a = '12345678901234567890123456789012345';
SELECT LEN(@a), DATALENGTH(@a)
SELECT @a
GO

DROP type h798a3b_varchar_max
GO

create type h798a3b_num_def from numeric
GO

declare @a numeric;
declare @b h798a3b_num_def;
SET @a=100.41;
SET @b=200.82;
SELECT @a, @b
select @a+@b as r;
GO

drop type h798a3b_num_def
GO

/*
 * select/update test
 */
create table h798a3b_local_var_tst (id int) 
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
insert into h798a3b_local_var_tst values (6)
GO

-- txn does not affect local variables
begin tran
declare @i int 
update h798a3b_local_var_tst set id = 5, @i = id * 5
select @i
ROLLBACK tran
select @i
GO

select * from h798a3b_local_var_tst;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

-- should return 4
declare @i int 
select @i = 1
select @i = id * 2 from h798a3b_local_var_tst where id = @i
select @i
GO

declare @i int 
select @i = 1
select @i = @i + id * 2 from h798a3b_local_var_tst
select @i
GO

declare @i int 
select @i = 1
select @i = id * 2 + @i from h798a3b_local_var_tst
select @i
GO

declare @i int 
select @i = 1
select @i += id * 2 from h798a3b_local_var_tst
select @i
GO

-- 3 parts name 
declare @i int 
select @i = 1
select @i += master.dbo.h798a3b_local_var_tst.id * 2 from h798a3b_local_var_tst
select @i
GO

-- local var name same as column
declare @id int = 1
select @id += master.dbo.h798a3b_local_var_tst.id * 2 from h798a3b_local_var_tst
select @id
GO

-- should throw an error
declare @i int
declare @j int
set @i = 10
set @j = 0;
select @i += (select @j = @j + id from h798a3b_local_var_tst)
select @i
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

DECLARE @ans INT
SELECT @ans = AVG(id) FROM h798a3b_local_var_tst
select @ans
GO

-- local variable inside functions
CREATE FUNCTION h798a3b_var_inside_func()
RETURNS INT AS
BEGIN
    DECLARE @ans INT
    SELECT @ans = AVG(id) FROM h798a3b_local_var_tst
    RETURN @ans
END
GO

select h798a3b_var_inside_func();
GO

DROP FUNCTION h798a3b_var_inside_func();
GO

-- show throw an error
CREATE FUNCTION h798a3b_var_inside_func()
RETURNS @tab table (a int) as
BEGIN
    DECLARE @ans INT
    SELECT @ans += id from h798a3b_local_var_tst
    select @ans
END
GO

drop function if exists h798a3b_var_inside_func
go

CREATE FUNCTION h798a3b_var_inside_func()
RETURNS INT AS
BEGIN
    DECLARE @ans INT
    SELECT @ans += id FROM h798a3b_local_var_tst
    RETURN @ans
END
GO

select h798a3b_var_inside_func()
go

drop function if exists h798a3b_var_inside_func
go

CREATE FUNCTION h798a3b_var_inside_func(@def int)
RETURNS INT AS
BEGIN
    DECLARE @ans INT;
    select @ans = @def;
    SELECT @ans += id FROM h798a3b_local_var_tst
    RETURN @ans
END
GO

select h798a3b_var_inside_func(0)
go

declare @def int = 1;
select h798a3b_var_inside_func(@def)
go

drop function if exists h798a3b_var_inside_func
go

CREATE FUNCTION h798a3b_var_inside_func()
RETURNS INT AS
BEGIN
    DECLARE @ans INT
    select @ans = 0
    SELECT @ans += id + @ans FROM h798a3b_local_var_tst
    RETURN @ans
END
GO

select h798a3b_var_inside_func()
go

drop function if exists h798a3b_var_inside_func
go

-- variable with procedure
CREATE PROCEDURE h798a3b_var_with_procedure (@a numeric(10,4) OUTPUT) AS
BEGIN
  SET @a=100.41;
  select @a as a;
END;
GO

exec h798a3b_var_with_procedure 2.000;
GO

-- value of @out should remain 2.000
declare @out numeric(10,4);
set @out = 2.000;
exec h798a3b_var_with_procedure 2.000;
select @out
GO

drop procedure h798a3b_var_with_procedure;
GO

CREATE PROCEDURE h798a3b_var_with_procedure_1 (@a numeric(10,4) OUTPUT, @b numeric(10,4) OUTPUT) AS
BEGIN
  SET @a=100.41;
  SET @b=200.82;
  select @a+@b as r;
END;
GO

EXEC h798a3b_var_with_procedure_1 2.000, 3.000;
GO

-- value of @a should be 100
DECLARE @a INT;
EXEC h798a3b_var_with_procedure_1 @a OUT, 3.000;
SELECT @a;
GO

drop procedure h798a3b_var_with_procedure_1;
GO

CREATE PROCEDURE h798a3b_var_with_procedure_2
AS
BEGIN
  declare @a int
  declare @b int
  set @a = 1
  return
  select @b=@a+1
END
GO

exec h798a3b_var_with_procedure_2
GO

DROP PROCEDURE h798a3b_var_with_procedure_2
GO

-- insert testing with local variables
truncate table dbo.h798a3b_local_var_tst
go

-- should throw an error
declare @a int = 1
insert into h798a3b_local_var_tst select @a = @a + 1
GO

-- syntax error
declare @a int = 1
insert into h798a3b_local_var_tst values (@a = @a + 1)
GO

declare @a int = 1
insert into h798a3b_local_var_tst values (@a + 1)
GO

-- output clause with insert
declare @a int = 1
declare @mytbl table(a int)
insert h798a3b_local_var_tst output inserted.id into @mytbl values (@a + 1) 
select * from @mytbl
GO

-- output clause with delete
declare @a int = 1
declare @mytbl table(a int)
delete h798a3b_local_var_tst output deleted.id into @mytbl where id = @a + 1
select * from @mytbl
GO

drop table dbo.h798a3b_local_var_tst
go

create table h798a3b_local_var_tst_1 (a int, b int)
GO

insert into h798a3b_local_var_tst_1 values (1,3), (2, 4)
go

-- select test with multi-variable assignment

declare @a int = 0
declare @b int = 0
select @a += a, @b += b from h798a3b_local_var_tst_1
select @a, @b
go

declare @a int = 0
declare @b int = 0
select @a += a, @b += @a + b from h798a3b_local_var_tst_1
select @a, @b
go

declare @a int = 0
declare @b int = 0
select @a += a, @b += @a + ~b from h798a3b_local_var_tst_1
select @a, @b
go

drop table h798a3b_local_var_tst_1
go

create table h798a3b_local_var_str_tst (id varchar(100))
GO

insert into h798a3b_local_var_str_tst values ('abc'), (' '), ('def')
GO

declare @i varchar(1000)
set @i = ''
select @i = @i + id from h798a3b_local_var_str_tst
select @i
go

declare @i varchar(1000)
set @i = ''
select @i = id + @i from h798a3b_local_var_str_tst
select @i
go

declare @i varchar(1000)
set @i = ''
select @i += id from h798a3b_local_var_str_tst
select @i
go

declare @i varchar(1000)
set @i = ''
select @i = reverse(@i + 'id') from h798a3b_local_var_str_tst
select @i
go

declare @i varchar(1000)
set @i = ''
select @i += reverse(id) from h798a3b_local_var_str_tst
select @i
go

declare @i varchar(1000)
set @i = 'abc'
select @i = reverse(@i)
select @i
go

-- function call like trim, ltrim, etc will be rewritten by ANTLR
declare @i varchar(1000)
set @i = ' '
select @i += id from h798a3b_local_var_str_tst
select len(@i), @i
select @i = trim(@i)
select len(@i), @i
go

drop table h798a3b_local_var_str_tst;
go

-- $PARTITION is rewritten by ANTLR
CREATE PARTITION FUNCTION h798a3b_RangePF1 ( INT )  
AS RANGE RIGHT FOR VALUES (10, 100, 1000) ;  
GO

declare @res int = -1;
SELECT @res = $PARTITION.h798a3b_RangePF1 (10);
select @res
select 1 where @res = $PARTITION.h798a3b_RangePF1 (10);
SELECT @res = $PARTITION.h798a3b_RangePF1 (@res);
select @res
GO

DROP PARTITION FUNCTION h798a3b_RangePF1 
GO

CREATE SEQUENCE h798a3b_CountBy1  
    START WITH 1  
    INCREMENT BY 1 ;
GO

-- NEXT VALUE FOR gets re-written by ANTLR
DECLARE @myvar1 BIGINT = NEXT VALUE FOR h798a3b_CountBy1 ;
DECLARE @myvar2 BIGINT ;  
DECLARE @myvar3 BIGINT ;  
select @myvar2 = NEXT VALUE FOR h798a3b_CountBy1 ;  
SELECT @myvar3 = NEXT VALUE FOR h798a3b_CountBy1 ;  
SELECT @myvar1 AS myvar1, @myvar2 AS myvar2, @myvar3 AS myvar3 ;  
GO

DROP SEQUENCE h798a3b_CountBy1
GO

-- any @@ is also re-written by ANTLR
declare @pid int = 0
select @pid += @@spid
select 1 where @pid = @@spid
go

-- float point notation also gets rewritten by ANTLR e.g., 2.1E, -.2e+, -2.e-
declare @a float = 0
select @a = 2.1E
select @a
select @a = -.2e+
select @a 
select @a = -2.e-
select @a
go

-- variables only in select target list shows dynamic behavior
create table h798a3b_local_var_tst (id int) 
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
insert into h798a3b_local_var_tst values (1)
GO

declare @i int = 1
declare @j int = 0
select @j += id, @i = id + 1  from h798a3b_local_var_tst where id = @i
select @i, @j
go

declare @i int = 1
select @i = id * 2 from h798a3b_local_var_tst where id = @i
select @i
GO

select set_config('babelfishpg_tsql.explain_timing', 'off', false);
GO

select set_config('babelfishpg_tsql.explain_summary', 'off', false);
GO

set babelfish_statistics profile On;
GO

declare @i int = 1
declare @j int = 0
select @j += id, @i = id + 1  from h798a3b_local_var_tst where id = @i
select @i, @j
go

declare @i int = 1
select @i = @i * 2 from h798a3b_local_var_tst where id = @i
select @i
GO

set babelfish_statistics profile OFF
GO

select set_config('babelfishpg_tsql.explain_timing', 'on', false);
GO

select set_config('babelfishpg_tsql.explain_summary', 'on', false);
GO

-- declared variable name with length > 63
declare @abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr int = 1
select @abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr += 1
select @abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr
GO

-- variable names starting with @@
declare @@a int = 1;
select @@a = @@a + 1
select @@a 
GO

declare @@a int = 1;
select @@a += 1
select @@a 
GO

declare @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr int = 1
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr = @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr + 1
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr
GO

truncate table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
insert into h798a3b_local_var_tst values (1)
GO

declare @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr int = 1
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr = @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr + id from h798a3b_local_var_tst
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr
GO

declare @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr int = 1
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr = id + @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr from h798a3b_local_var_tst
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr
GO

declare @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr int = 1
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr += id from h798a3b_local_var_tst
select @@abcbjbnjfbjrnfjrnfkrelnfksnrfenjkfrfrfrfrfrfnknslkrnflkernklfnkmklfr
GO

truncate table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
GO

select set_config('babelfishpg_tsql.explain_timing', 'off', false);
GO

select set_config('babelfishpg_tsql.explain_summary', 'off', false);
GO

set babelfish_statistics profile On;
GO

-- error while evaluating const expression
declare @a int = 1;
select @a = 1 / 0 from h798a3b_local_var_tst
select * from h798a3b_local_var_tst where id = @a
GO

set babelfish_statistics profile OFF
GO

select set_config('babelfishpg_tsql.explain_timing', 'on', false);
GO

select set_config('babelfishpg_tsql.explain_summary', 'on', false);
GO

drop table h798a3b_local_var_tst
GO

create table h798a3b_ident_tst(id_num INT IDENTITY(1, 1), b varchar(10))
GO

insert into h798a3b_ident_tst values ('test')
GO

declare @a int = 1
select @a = @@IDENTITY
select @a
select 1 where @a = @@IDENTITY
GO

-- additional testing for update with dynamic variables
GO

create table h798a3b_local_var_tst (id int) 
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO


set QUOTED_IDENTIFIER on
GO

declare @i varchar(100)
update h798a3b_local_var_tst set id = id + 10, @i = cast("xmax" as varchar(100))
select 1 where @i IS NOT NULL
GO

set QUOTED_IDENTIFIER off
GO

select * from h798a3b_local_var_tst order by id;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

-- long identifier with update
declare @incnjkdncjknxdjnkxnknvjkdfjvbdfbvjbdfhjbvjdbfvkjbdnjnlkanjfnvjnjfdlsahdnuejncdiebnjcnjksndjnjxndjcx int
update h798a3b_local_var_tst set id =10, @incnjkdncjknxdjnkxnknvjkdfjvbdfbvjbdfhjbvjdbfvkjbdnjnlkanjfnvjnjfdlsahdnuejncdiebnjcnjksndjnjxndjcx = id
select @incnjkdncjknxdjnkxnknvjkdfjvbdfbvjbdfhjbvjdbfvkjbdnjnlkanjfnvjnjfdlsahdnuejncdiebnjcnjksndjnjxndjcx
GO

select * from h798a3b_local_var_tst
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

-- @@ variables
declare @@incnjkdnc int
update h798a3b_local_var_tst set id =10, @@incnjkdnc = id
select @@incnjkdnc
GO

select * from h798a3b_local_var_tst
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int 
update h798a3b_local_var_tst set id = id + 2, @i = id * 5;
select @i
GO

select * from h798a3b_local_var_tst order by id;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int, @j int;
update h798a3b_local_var_tst set id =10, @i = case when @j =0 then 1 else 0 end;
select @i, @j
go

select * from h798a3b_local_var_tst;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int, @j int;
update h798a3b_local_var_tst set id = 10, @j = id, @i = case when @j =0 then 1 else 0 end;
select @i, @j
go

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int, @j int = 0
update h798a3b_local_var_tst set id =10, @i = charindex('a','a',@j)
select @i
GO

select * from h798a3b_local_var_tst;
GO

declare @i int, @j int = 0
update h798a3b_local_var_tst set id =10, @i = charindex('a','a',@j);
select @i
GO

select * from h798a3b_local_var_tst;
GO

declare @i int, @j int;
update h798a3b_local_var_tst set id = 10, @j = id, @i = @j * 2
select @i, @j
go

select * from h798a3b_local_var_tst;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int = 1
update h798a3b_local_var_tst set id = @i, @i = id * 2 where id = @i
select @i
GO

select * from h798a3b_local_var_tst
go

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int = 1
update h798a3b_local_var_tst set id = @i, @i += id * 2 where id = @i
select @i
GO

select * from h798a3b_local_var_tst
go

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i VARCHAR(200) = ''
update h798a3b_local_var_tst set id = id * 2, @i = @i + cast(id as varchar(20))
select @i
GO

select * from h798a3b_local_var_tst order by id
go

-- @i should be NULL as no row passes the qual condition
declare @i int 
update h798a3b_local_var_tst set id =10, @i = id * 5 where id = 1
select @i
GO

select * from h798a3b_local_var_tst order by id
go

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO


declare @i int = 1
update h798a3b_local_var_tst set id = @i, @i = id * 5 where id = @i
select @i
GO

select * from h798a3b_local_var_tst order by id
go

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int 
set @i = 0
update h798a3b_local_var_tst set id = @i, @i = id * 5
select @i
GO

select * from h798a3b_local_var_tst;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

-- trim is re-written by antlr
declare @i varchar(200) 
select @i = ''
update h798a3b_local_var_tst set id = @i, @i = TRIM(@i + cast(id as varchar(10)));
select @i
GO

select * from h798a3b_local_var_tst;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

-- variables in the where clause should be treated as const

declare @i int = 1;
update h798a3b_local_var_tst set id = @i * 100, @i = id * 2 where id = @i
select @i
GO

select * from h798a3b_local_var_tst order by id;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int = 1;
update h798a3b_local_var_tst set id = @i * 100, @i = @@IDENTITY
select @i
select 1 where @i = @@IDENTITY
GO

select * from h798a3b_local_var_tst
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

CREATE PARTITION FUNCTION h798a3b_RangePF1 ( INT )  
AS RANGE RIGHT FOR VALUES (10, 100, 1000) ;  
GO

declare @i int = -1;
SELECT @i = $PARTITION.h798a3b_RangePF1 (10);
select @i
update h798a3b_local_var_tst set id = @i, @i = $PARTITION.h798a3b_RangePF1 (10);
select @i
GO

select * from h798a3b_local_var_tst;
GO

DROP PARTITION FUNCTION h798a3b_RangePF1 
GO

CREATE PROCEDURE h798a3b_var_with_procedure (@i int, @a numeric(10,4) OUTPUT) AS
BEGIN
  update h798a3b_local_var_tst set id = @i * 2, @a = id * 5 where id = @i
  select @a
END;
GO

TRUNCATE table h798a3b_local_var_tst
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @input int = 1, @res int;
exec h798a3b_var_with_procedure @input, @res
select @res
GO

select * from h798a3b_local_var_tst
go

declare @input int = 2, @a int;
exec h798a3b_var_with_procedure @input, @a
select @a
GO

DROP PROCEDURE h798a3b_var_with_procedure;
GO

DROP TABLE h798a3b_local_var_tst
GO

create table h798a3b_local_var_tst_1 (id int) 
GO

insert into h798a3b_local_var_tst_1 values (1)
insert into h798a3b_local_var_tst_1 values (2)
GO

create unique index h798a3b_idx_local_var_tst_1 on h798a3b_local_var_tst_1(id)
GO


SELECT set_config('enable_indexscan', '1', false);
SELECT set_config('enable_indexonlyscan', '0', false);
SELECT set_config('enable_seqscan', '0', false);
GO

declare @i int = 1
update h798a3b_local_var_tst_1 set id = @i, @i = id * 5 where id = 1
select @i
GO

declare @i int = 1
update h798a3b_local_var_tst_1 set id = 10 output deleted.id where id = 1
select @i
GO

SELECT set_config('enable_indexscan', '1', false);
SELECT set_config('enable_indexonlyscan', '1', false);
SELECT set_config('enable_seqscan', '1', false);
GO

DROP TABLE h798a3b_local_var_tst_1
GO

CREATE TABLE h798a3b_update_test_tbl (
    age int,
    fname char(10),
    lname char(10),
    city nchar(20)
)
GO

TRUNCATE TABLE h798a3b_update_test_tbl
GO

INSERT INTO h798a3b_update_test_tbl(age, fname, lname, city) 
VALUES  (50, 'fname1', 'lname1', 'london'),
        (34, 'fname2', 'lname2', 'paris'),
        (35, 'fname3', 'lname3', 'brussels'),
        (90, 'fname4', 'lname4', 'new york'),
        (26, 'fname5', 'lname5', 'los angeles'),
        (74, 'fname6', 'lname6', 'tokyo'),
        (44, 'fname7', 'lname7', 'oslo'),
        (19, 'fname8', 'lname8', 'hong kong'),
        (61, 'fname9', 'lname9', 'shanghai'),
        (29, 'fname10', 'lname10', 'mumbai')
GO

CREATE TABLE h798a3b_update_test_tbl2 (
    year int,
    lname char(10),
)
GO

TRUNCATE TABLE h798a3b_update_test_tbl2
GO

INSERT INTO h798a3b_update_test_tbl2(year, lname) 
VALUES  (51, 'lname1'),
        (34, 'lname3'),
        (25, 'lname8'),
        (95, 'lname9'),
        (36, 'lname10')
GO

UPDATE h798a3b_update_test_tbl SET fname = 'fname13'
FROM h798a3b_update_test_tbl t1
INNER JOIN h798a3b_update_test_tbl2 t2
ON t1.lname = t2.lname
WHERE year > 50
GO

declare @a varchar(4000) = '';
UPDATE h798a3b_update_test_tbl SET fname = 'fname13', @a = @a + fname
FROM h798a3b_update_test_tbl t1
INNER JOIN h798a3b_update_test_tbl2 t2
ON t1.lname = t2.lname
WHERE year > 50
select @a
GO

DROP TABLE h798a3b_update_test_tbl2;
GO

DROP TABLE h798a3b_update_test_tbl
GO

drop table h798a3b_ident_tst
GO

create table h798a3b_local_var_tst (id int) 
GO

insert into h798a3b_local_var_tst values (1)
insert into h798a3b_local_var_tst values (2)
GO

declare @i int = 0, @j int
update h798a3b_local_var_tst set id = id + 2, @i = id, @j = @i * 2, @i = @j
select @i, @j
GO

declare @i int = 0, @j int
update h798a3b_local_var_tst set id = id + 2, @i += id, @j = @i * 2
select @i, @j
GO

select * from h798a3b_local_var_tst order by id
GO

drop table h798a3b_local_var_tst
GO

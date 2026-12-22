create database hb2fb26_db_routines_vu_prepare;
go

use hb2fb26_db_routines_vu_prepare;
go

create procedure routines_vu_prepare_test_nvar(@test_nvar_a nvarchar , @test_nvar_b int = 8)
AS
BEGIN
        SELECT @test_nvar_b=8;
END
go

create schema routines_vu_prepare_sc1;
go

CREATE FUNCTION routines_vu_prepare_sc1.routines_vu_prepare_test_dec(
    @test_dec_a INT,
    @test_dec_b DEC(10,2),
    @test_dec_c DEC(4,2)
)
RETURNS DEC(10,2)
AS
BEGIN
    RETURN @test_dec_a * @test_dec_b * (1 - @test_dec_c);
END;
go

create function routines_vu_prepare_fc1(@fc1_a nvarchar) RETURNS nvarchar AS BEGIN return @fc1_a END;
go

CREATE FUNCTION routines_vu_prepare_test_func_opt (@test_func_opt_a varchar(10))
RETURNS INT
 WITH RETURNS NULL ON NULL INPUT
AS
BEGIN
        RETURN 2;
END;
go

-- Multi statement Table valued Function
CREATE FUNCTION routines_vu_prepare_test_func_tvf ()
RETURNS @testFuncTvf table (tvf int PRIMARY KEY)
AS
BEGIN
INSERT INTO @testFuncTvf VALUES (1)
RETURN
END;
go

-- Inline Table valued Function
CREATE FUNCTION routines_vu_prepare_test_func_itvf ()
RETURNS table
AS
RETURN (SELECT 42 AS VALUE)
go

-- Same routine name in two schemas
create schema routines_vu_extra_sc1;
go

create schema routines_vu_extra_sc2;
go

create procedure routines_vu_extra_sc1.routines_vu_extra_dup AS SELECT 1;
go

create procedure routines_vu_extra_sc2.routines_vu_extra_dup AS SELECT 2;
go

-- Trigger, view and table are not routines
create table routines_vu_extra_sc1.routines_vu_extra_t (a int);
go

create view routines_vu_extra_sc1.routines_vu_extra_v AS SELECT a FROM routines_vu_extra_sc1.routines_vu_extra_t;
go

create trigger routines_vu_extra_sc1.routines_vu_extra_trg ON routines_vu_extra_sc1.routines_vu_extra_t AFTER INSERT AS SELECT 1;
go

-- Routine altered and dropped in verify
create procedure routines_vu_extra_sc1.routines_vu_extra_alt (@a int) AS SELECT @a;
go

-- User that can execute only one of two procedures
create login routines_vu_extra_login with password = '12345678';
go

create user routines_vu_extra_user for login routines_vu_extra_login;
go

create schema routines_vu_extra_sc3;
go

create procedure routines_vu_extra_sc3.routines_vu_extra_noexec AS SELECT 1;
go

create procedure routines_vu_extra_sc3.routines_vu_extra_exec AS SELECT 1;
go

grant execute on routines_vu_extra_sc3.routines_vu_extra_exec to routines_vu_extra_user;
go

-- BABEL-7328: objects for the tests that follow, up to the end of the BABEL-7328 tests
create schema babel_7328_vu_prepare_sch;
go

create procedure babel_7328_vu_prepare_sch.babel_7328_vu_prepare_p1 @a int AS SELECT @a;
go

create function babel_7328_vu_prepare_sch.babel_7328_vu_prepare_f1 (@a int) RETURNS int AS BEGIN RETURN @a; END;
go

create function babel_7328_vu_prepare_sch.babel_7328_vu_prepare_itvf (@a int) RETURNS TABLE AS RETURN SELECT @a AS c;
go

create function babel_7328_vu_prepare_sch.babel_7328_vu_prepare_mstvf (@a int) RETURNS @t TABLE (c int) AS BEGIN INSERT @t VALUES (@a); RETURN; END;
go

-- a trigger is not a routine
create table babel_7328_vu_prepare_sch.babel_7328_vu_prepare_t1 (a int);
go

create trigger babel_7328_vu_prepare_sch.babel_7328_vu_prepare_trg ON babel_7328_vu_prepare_sch.babel_7328_vu_prepare_t1 AFTER INSERT AS SELECT 1;
go

-- same names as shipped routines, but in a non-shipped schema
create procedure babel_7328_vu_prepare_sch.xp_qv AS SELECT 1;
go

create procedure babel_7328_vu_prepare_sch.sp_addlinkedserver AS SELECT 1;
go

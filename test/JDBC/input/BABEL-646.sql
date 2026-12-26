create table h683ddd_t1 ( a int )
GO

create procedure h683ddd_my_proc as
PRINT 'OK'
GO

create procedure h683ddd_test_proc1 as
execute h683ddd_my_proc
execute [h683ddd_my_proc]
GO

create procedure h683ddd_test_proc2 as
execute h683ddd_my_proc
execute [h683ddd_my_proc]
GO

create procedure h683ddd_test_proc3 as
execute h683ddd_my_proc
execute [h683ddd_my_proc]
select 123
GO

create procedure h683ddd_test_proc4 as
execute h683ddd_my_proc
execute [h683ddd_my_proc]
insert into h683ddd_t1 values (1)
GO

create procedure h683ddd_test_proc5 as
execute h683ddd_my_proc
execute [h683ddd_my_proc]
update h683ddd_t1 set a = 2
GO

EXEC h683ddd_test_proc1;
GO

EXEC h683ddd_test_proc2;
GO

EXEC h683ddd_test_proc3;
GO

EXEC h683ddd_test_proc4;
GO

select * from h683ddd_t1;
GO

EXEC h683ddd_test_proc5;
GO

select * from h683ddd_t1;
GO

drop procedure h683ddd_test_proc1
GO

drop procedure h683ddd_test_proc2
GO

drop procedure h683ddd_test_proc3
GO

drop procedure h683ddd_test_proc4
GO

drop procedure h683ddd_test_proc5
GO

drop procedure h683ddd_my_proc
GO

drop table h683ddd_t1
GO


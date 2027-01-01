create schema h516fe0_error_mapping;
GO

CREATE TABLE h516fe0_t3616(id int);
GO

CREATE TABLE t3617(id int);
GO

CREATE TRIGGER h516fe0_t3616Trigger
ON              h516fe0_t3616
AFTER           INSERT  
AS
BEGIN
    BEGIN TRY
        BEGIN TRAN
        INSERT INTO h516fe0_t3616 VALUES (2)
        COMMIT TRAN
    END TRY
    BEGIN CATCH
        SELECT ERROR_MESSAGE();
    END CATCH
END
GO


CREATE TRIGGER t3617Trigger
ON              t3617
AFTER           INSERT  
AS
BEGIN
    BEGIN TRY
        BEGIN TRAN
        INSERT INTO h516fe0_t3616 VALUES (1)
        COMMIT TRAN
    END TRY
    BEGIN CATCH
        SELECT ERROR_MESSAGE();
    END CATCH
END
GO

create procedure h516fe0_error_mapping.h516fe0_ErrorHandling1 as
begin
INSERT INTO t3617 values (1)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end
GO

exec h516fe0_error_mapping.h516fe0_ErrorHandling1;
GO

select * from h516fe0_t3616
GO

select * from t3617
GO

drop trigger t3617Trigger;
GO

drop trigger h516fe0_t3616Trigger;
GO

drop table h516fe0_t3616;
GO

drop table t3617;
GO

drop procedure h516fe0_error_mapping.h516fe0_ErrorHandling1;
GO

drop schema h516fe0_error_mapping;
GO
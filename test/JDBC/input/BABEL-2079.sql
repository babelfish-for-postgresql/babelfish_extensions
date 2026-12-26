create schema h1035ee_error_mapping;
GO

CREATE TABLE h1035ee_t3616(id int);
GO
CREATE TRIGGER h1035ee_t3616Trigger
ON              h1035ee_t3616
AFTER           INSERT  
AS
BEGIN
    BEGIN TRY
        BEGIN TRAN
        INSERT INTO h1035ee_t3616 VALUES (2)
        COMMIT TRAN
    END TRY
    BEGIN CATCH
    END CATCH
END
GO

create procedure h1035ee_error_mapping.h1035ee_ErrorHandling1 as
begin
INSERT INTO h1035ee_t3616 values (1)
if @@error > 0 select cast('STATEMENT TERMINATING ERROR' as text);
end
GO

SET NOCOUNT ON
GO

exec h1035ee_error_mapping.h1035ee_ErrorHandling1;
GO

select * from h1035ee_t3616;
GO

drop table h1035ee_t3616;
GO

drop procedure h1035ee_error_mapping.h1035ee_ErrorHandling1;
GO

drop schema h1035ee_error_mapping;
GO

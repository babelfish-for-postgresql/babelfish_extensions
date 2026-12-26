CREATE TABLE t8134 (a INT)
GO
CREATE TABLE hcaeb5c_tmp (a INT)
GO

CREATE TRIGGER hcaeb5c_tr1 ON t8134
AFTER INSERT AS
    BEGIN TRY
		INSERT INTO hcaeb5c_tmp VALUES (1);
        SELECT 1/0;
		INSERT INTO hcaeb5c_tmp VALUES (2);
    END TRY
    BEGIN CATCH
        SELECT XACT_STATE() AS "XACT_STATE"
    END CATCH
GO

INSERT INTO t8134 VALUES (1);
GO

SELECT * FROM hcaeb5c_tmp;
GO

CREATE TABLE t8134_1 (a INT)
GO
CREATE TABLE hcaeb5c_tmp_1 (a INT)
GO

CREATE TRIGGER hcaeb5c_tr2 ON t8134_1
AFTER INSERT AS
    INSERT INTO hcaeb5c_tmp_1 VALUES (555);
GO

INSERT INTO t8134_1 VALUES (1);
INSERT INTO t8134 VALUES (1);
GO

SELECT * FROM hcaeb5c_tmp_1;
GO

SELECT * FROM hcaeb5c_tmp;
GO

SELECT * FROM t8134_1;
GO

TRUNCATE TABLE hcaeb5c_tmp_1;
GO

BEGIN TRAN;
GO

INSERT INTO t8134_1 VALUES (1);
INSERT INTO t8134 VALUES (1);
GO

SELECT * FROM hcaeb5c_tmp_1;
GO

SELECT * FROM hcaeb5c_tmp;
GO

SELECT @@trancount;
GO

SELECT * FROM t8134_1;
GO

TRUNCATE TABLE hcaeb5c_tmp;
GO

DROP TRIGGER hcaeb5c_tr1;
GO

CREATE TRIGGER hcaeb5c_tr1 ON t8134
AFTER INSERT AS
    SELECT 1/0;
GO

INSERT INTO hcaeb5c_tmp VALUES (666);
INSERT INTO t8134 VALUES (1);
INSERT INTO hcaeb5c_tmp VALUES (777);
GO

SELECT * FROM hcaeb5c_tmp;
GO

DROP TRIGGER hcaeb5c_tr1;
GO

DROP TRIGGER hcaeb5c_tr2;
GO

CREATE TABLE hcaeb5c_t1 (a INT);
GO

CREATE TABLE hcaeb5c_t2 (a INT);
GO

create trigger hcaeb5c_tr2 on hcaeb5c_t2 
after insert as 
begin try 
	insert into hcaeb5c_t1 values(1); 
end try 
begin catch 
	print 'hcaeb5c_tr2'; 
	select @@trancount; 
end catch;
GO

create trigger hcaeb5c_tr1 on hcaeb5c_t1 
after insert as 
begin try 
	select 1/0; 
end try 
begin catch 
	print 'hcaeb5c_tr1'; 
	select @@trancount; 
	rollback tran; 
end catch
GO

INSERT INTO hcaeb5c_t2 VALUES (1);
GO

DROP TRIGGER hcaeb5c_tr1;
GO

CREATE TRIGGER hcaeb5c_tr1 ON hcaeb5c_t1
AFTER INSERT AS
    BEGIN TRY
        SELECT 1/0
    END TRY
    BEGIN CATCH
        SELECT XACT_STATE() AS "XACT_STATE" --Should be -1
        COMMIT
    END CATCH
go
INSERT INTO hcaeb5c_t1 VALUES(1)
go
SELECT @@TRANCOUNT AS "TRANCOUNT" --Should be 0
go

DROP TRIGGER hcaeb5c_tr1;
GO

CREATE TRIGGER hcaeb5c_tr1 ON hcaeb5c_t1
AFTER INSERT AS
    BEGIN TRY
        SELECT 1/0
    END TRY
    BEGIN CATCH
        SELECT XACT_STATE() AS "XACT_STATE" --Should be -1
        ROLLBACK
    END CATCH
go
INSERT INTO hcaeb5c_t1 VALUES(1)
go
SELECT @@TRANCOUNT AS "TRANCOUNT" --Should be 0
go

DROP TRIGGER hcaeb5c_tr1;
GO
DROP TRIGGER hcaeb5c_tr2;
GO
DROP TABLE hcaeb5c_t2;
GO
DROP TABLE hcaeb5c_t1;
GO
DROP TABLE t8134;
GO
DROP TABLE t8134_1;
GO
DROP TABLE hcaeb5c_tmp;
GO
DROP TABLE hcaeb5c_tmp_1;
GO

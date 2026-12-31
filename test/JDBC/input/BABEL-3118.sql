CREATE TABLE hb2980e_t
(
c1 int IDENTITY(1,1) PRIMARY KEY,
c2 varchar(20),
);
GO

INSERT INTO hb2980e_t(c2) VALUES ('Joe'), ('Steve');
GO

SELECT * FROM hb2980e_t
GO

CREATE TRIGGER tr_txz ON hb2980e_t
INSTEAD OF DELETE
AS
DELETE FROM hb2980e_t WHERE c2 IN(SELECT c2 FROM deleted)
SELECT '@@ROWCOUNT from the DELETE trigger, the value should be 1', @@ROWCOUNT
GO

DELETE FROM hb2980e_t WHERE c2 = 'Steve'
GO

SELECT  * FROM hb2980e_t
GO

drop trigger tr_txz;
GO

drop table hb2980e_t
GO
CREATE TABLE h9988e7_t
(
c1 int IDENTITY(1,1) PRIMARY KEY,
c2 varchar(20) UNIQUE not null
);
GO

INSERT INTO h9988e7_t(c2) VALUES ('Joe'), ('Steve');
GO

SELECT * FROM h9988e7_t
go

CREATE TRIGGER TR_t ON h9988e7_t INSTEAD OF INSERT
AS
DECLARE @c1 int, @c2 varchar(20);
SELECT @c1 = c1, @c2 = c2 FROM inserted;
INSERT INTO h9988e7_t (c2) VALUES(@c2 + '2') --BUG: This INSERT disappears
GO

INSERT INTO h9988e7_t(c2) VALUES ('Joe')
GO

SELECT * FROM h9988e7_t
GO

drop trigger TR_t
GO

drop table h9988e7_t
GO
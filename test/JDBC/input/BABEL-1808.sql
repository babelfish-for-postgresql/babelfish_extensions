-- Test DDL
CREATE TABLE h1a266b_t1 ( a [Decimal], b [DeCimal](18,0));
GO

-- Test Default value
CREATE TABLE h1a266b_t2 ( a Decimal, b [DeCimal]);
GO

INSERT INTO h1a266b_t2 values (3.14, 3.14);
SELECT * FROM h1a266b_t2;
GO

-- Test Identity column

CREATE TABLE h1a266b_t3 ( a Decimal IDENTITY, b INT);
GO

INSERT INTO h1a266b_t3 (b) VALUES (10);
SELECT * FROM h1a266b_t3;
GO

CREATE TABLE h1a266b_t4 ( a [Decimal] IDENTITY, b INT);
GO

INSERT INTO h1a266b_t4 (b) VALUES (10);
SELECT * FROM h1a266b_t4;
GO

-- test error
CREATE TABLE h1a266b_t5 ( a Decimal(18,2) IDENTITY, b int);
GO

DROP TABLE h1a266b_t1;
GO
DROP TABLE h1a266b_t2;
GO
DROP TABLE h1a266b_t3;
GO
DROP TABLE h1a266b_t4;
GO

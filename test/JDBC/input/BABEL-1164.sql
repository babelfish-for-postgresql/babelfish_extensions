-- Test inserting less values than columns
CREATE TABLE hf9d251_t1(c1 int, c2 numeric, c3 varchar(32));
GO

INSERT INTO hf9d251_t1 VALUES (1, 2.0, 'hello');
GO

-- Expect error
INSERT INTO hf9d251_t1 VALUES (1, 2.0);
GO

SELECT * FROM hf9d251_t1;
GO

CREATE TABLE hf9d251_t2(id int IDENTITY, c1 int, c2 numeric, c3 AS c1 * c2);
GO

INSERT INTO hf9d251_t2 VALUES (1, 2.0);
GO

-- Expect error
INSERT INTO hf9d251_t2 VALUES (5);
GO

SELECT * FROM hf9d251_t2;
GO

INSERT INTO hf9d251_t1 SELECT c1, c2, c3 FROM hf9d251_t2;
GO

SELECT * FROM hf9d251_t1;
GO

-- Expect error
INSERT INTO hf9d251_t1 SELECT id, c2 FROM hf9d251_t2;
GO

SELECT * FROM hf9d251_t1;
GO

CREATE TABLE hf9d251_t3(c1 int, c2 numeric);
GO

INSERT INTO hf9d251_t3 VALUES (2, 4);
GO

-- Expect error
INSERT INTO hf9d251_t1 SELECT * FROM hf9d251_t3;
GO

DROP TABLE hf9d251_t1, hf9d251_t2, hf9d251_t3;
GO

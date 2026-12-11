-- OBJECT_ID and the duplicate-name check find a DEFAULT by name through the
-- name index. The lookup must use the index's own collation and equality:
-- in a database whose collation sorts differently (Estonian sorts z
-- between s and t), or for names that differ only in trailing spaces, a
-- mismatched key ended the index scan before the match.
CREATE DATABASE babel_6221_c_db COLLATE Estonian_CI_AS
GO

USE babel_6221_c_db
GO

CREATE TABLE babel_6221_c_t1 (a INT CONSTRAINT df_t DEFAULT 1, b INT CONSTRAINT df_z DEFAULT 2, c INT CONSTRAINT df_s DEFAULT 3)
GO

SELECT CASE WHEN OBJECT_ID('df_z', 'D') IS NULL THEN 'NULL' ELSE 'found' END AS typed_z,
	CASE WHEN OBJECT_ID('df_z') IS NULL THEN 'NULL' ELSE 'found' END AS untyped_z,
	CASE WHEN OBJECT_ID('DF_Z', 'D') IS NULL THEN 'NULL' ELSE 'found' END AS upper_z,
	CASE WHEN OBJECT_ID('df_t', 'D') IS NULL THEN 'NULL' ELSE 'found' END AS typed_t,
	CASE WHEN OBJECT_ID('df_s', 'D') IS NULL THEN 'NULL' ELSE 'found' END AS typed_s
GO

CREATE TABLE babel_6221_c_t2 (x INT)
GO

-- still taken
ALTER TABLE babel_6221_c_t2 ADD CONSTRAINT df_z DEFAULT 9 FOR x
GO

USE master
GO

-- from another database
SELECT CASE WHEN OBJECT_ID('babel_6221_c_db.dbo.df_z', 'D') IS NULL THEN 'NULL' ELSE 'found' END AS cross_db_z
GO

CREATE TABLE babel_6221_c_a (x INT CONSTRAINT [babel_6221_c_d1 ] DEFAULT 1)
GO

CREATE TABLE babel_6221_c_b (x INT CONSTRAINT [babel_6221_c_d1] DEFAULT 1)
GO

SELECT CASE WHEN OBJECT_ID('babel_6221_c_d1', 'D') IS NULL THEN 'NULL' ELSE 'found' END AS trailing_space
GO

DROP TABLE babel_6221_c_a
GO

DROP TABLE babel_6221_c_b
GO

DROP DATABASE babel_6221_c_db
GO

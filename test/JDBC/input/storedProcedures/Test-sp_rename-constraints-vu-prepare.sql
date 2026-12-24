-- tsql
USE master
GO

-- CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE constraints created here (before
-- an upgrade) are renamed in the verify step. Column-level names are used
-- because no older version hashed them; names of 64 bytes or more are created
-- in the verify step, as older versions stored them truncated. The UNIQUE
-- column is NOT NULL because older versions reject a nullable UNIQUE column.
CREATE SCHEMA sprn6257_s;
GO

CREATE TABLE sprn6257_p (
    a INT CONSTRAINT sprn6257_pk PRIMARY KEY,
    b INT NOT NULL CONSTRAINT sprn6257_uq UNIQUE,
    c INT CONSTRAINT sprn6257_ck CHECK (c > 0));
GO

CREATE TABLE sprn6257_f (
    a INT CONSTRAINT sprn6257_fk REFERENCES sprn6257_p(a),
    b INT CONSTRAINT sprn6257_ck2 CHECK (b > 0));
GO

CREATE TABLE sprn6257_s.sprn6257_st (
    a INT CONSTRAINT sprn6257_s_pk PRIMARY KEY,
    b INT CONSTRAINT sprn6257_s_ck CHECK (b > 0),
    c INT CONSTRAINT sprn6257_s_df DEFAULT 0);
GO

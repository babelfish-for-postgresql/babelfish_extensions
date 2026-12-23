-- ALTER TABLE ... ALTER COLUMN ... COLLATE without a change of the type or size.
-- With NULL or NOT NULL, only the nullability changes when the collation is the
-- same. Another collation must still be applied.
CREATE TABLE alter_col_collate_st (
    nn varchar(10) COLLATE Latin1_General_CS_AS,
    nl varchar(10) COLLATE Latin1_General_CS_AS NOT NULL,
    plain varchar(10) COLLATE Latin1_General_CS_AS,
    same varchar(10) COLLATE Latin1_General_CS_AS,
    nv nvarchar(10) COLLATE Latin1_General_CI_AS,
    num int
);
GO

INSERT INTO alter_col_collate_st VALUES ('a', 'a', 'a', 'a', N'a', 1);
GO

-- Another collation and NOT NULL
ALTER TABLE alter_col_collate_st ALTER COLUMN nn varchar(10) COLLATE Latin1_General_CI_AS NOT NULL;
GO

-- Another collation and NULL
ALTER TABLE alter_col_collate_st ALTER COLUMN nl varchar(10) COLLATE Latin1_General_CI_AS NULL;
GO

-- Another collation, without NULL or NOT NULL
ALTER TABLE alter_col_collate_st ALTER COLUMN plain varchar(10) COLLATE Latin1_General_CI_AS;
GO

-- The same collation and NOT NULL: only the nullability changes
ALTER TABLE alter_col_collate_st ALTER COLUMN same varchar(10) COLLATE Latin1_General_CS_AS NOT NULL;
GO

-- nvarchar, another collation and NOT NULL
ALTER TABLE alter_col_collate_st ALTER COLUMN nv nvarchar(10) COLLATE Latin1_General_CS_AS NOT NULL;
GO

-- COLLATE on a non-character column with NOT NULL gets the error of the type change
ALTER TABLE alter_col_collate_st ALTER COLUMN num int COLLATE Latin1_General_CI_AS NOT NULL;
GO

SELECT name, collation_name, max_length, is_nullable FROM sys.columns
WHERE object_id = OBJECT_ID('alter_col_collate_st') AND name <> 'num'
ORDER BY column_id;
GO

-- Comparisons use the new collations
SELECT CASE WHEN nn = 'A' THEN 'case-insensitive' ELSE 'case-sensitive' END AS nn,
       CASE WHEN nl = 'A' THEN 'case-insensitive' ELSE 'case-sensitive' END AS nl,
       CASE WHEN plain = 'A' THEN 'case-insensitive' ELSE 'case-sensitive' END AS plain,
       CASE WHEN same = 'A' THEN 'case-insensitive' ELSE 'case-sensitive' END AS same,
       CASE WHEN nv = N'A' THEN 'case-insensitive' ELSE 'case-sensitive' END AS nv
FROM alter_col_collate_st;
GO

-- NOT NULL is enforced on nn, and NULL is allowed on nl
INSERT INTO alter_col_collate_st (nn, nl, plain, same, nv) VALUES (NULL, 'b', 'b', 'b', N'b');
GO

INSERT INTO alter_col_collate_st (nn, nl, plain, same, nv) VALUES ('b', NULL, 'b', 'b', N'b');
GO

SELECT COUNT(*) AS rows_with_null_nl FROM alter_col_collate_st WHERE nl IS NULL;
GO

DROP TABLE alter_col_collate_st;
GO

-- Without COLLATE, the same type with NULL or NOT NULL resets the collation to
-- the database default, as it does without NULL or NOT NULL
CREATE TABLE alter_col_collate_st2 (
    nn varchar(10) COLLATE Latin1_General_CS_AS,
    nl varchar(10) COLLATE Latin1_General_CS_AS NOT NULL,
    dflt varchar(10) NOT NULL,
    num int,
    ref varchar(10)
);
GO

INSERT INTO alter_col_collate_st2 VALUES ('abc', 'abc', 'abc', 1, 'abc');
GO

ALTER TABLE alter_col_collate_st2 ALTER COLUMN nn varchar(10) NOT NULL;
GO

ALTER TABLE alter_col_collate_st2 ALTER COLUMN nl varchar(10) NULL;
GO

-- Column already has the database default collation: only the nullability changes
ALTER TABLE alter_col_collate_st2 ALTER COLUMN dflt varchar(10) NULL;
GO

-- Non-character column: only the nullability changes
ALTER TABLE alter_col_collate_st2 ALTER COLUMN num int NOT NULL;
GO

-- ref has no COLLATE, so it has the database default collation
SELECT c.name,
       CASE WHEN c.collation_name = r.collation_name THEN 'database default' ELSE c.collation_name END AS collation_name,
       c.is_nullable
FROM sys.columns c JOIN sys.columns r ON r.object_id = c.object_id AND r.name = 'ref'
WHERE c.object_id = OBJECT_ID('alter_col_collate_st2') AND c.name <> 'ref'
ORDER BY c.column_id;
GO

SELECT (SELECT COUNT(*) FROM alter_col_collate_st2 WHERE nn = 'ABC') AS nn_matches,
       (SELECT COUNT(*) FROM alter_col_collate_st2 WHERE nl = 'ABC') AS nl_matches;
GO

INSERT INTO alter_col_collate_st2 VALUES ('d', NULL, NULL, 2, 'd');
GO

SELECT COUNT(*) AS row_count FROM alter_col_collate_st2;
GO

DROP TABLE alter_col_collate_st2;
GO

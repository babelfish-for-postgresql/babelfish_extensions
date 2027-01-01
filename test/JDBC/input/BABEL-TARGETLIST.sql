CREATE SCHEMA h7535ce_ts;
CREATE TABLE h7535ce_ts.h7535ce_t1 (ABC text, b varchar(20), c char(4), Xyz int, [Delimited] int, [Square Brackets] bigint);
GO

SELECT * from h7535ce_ts.h7535ce_t1;
SELECT xyz, XYZ, xYz, xyz ColName, xYz AS ColName, [Square Brackets], [Delimited], [DeLIMITed] from h7535ce_ts.h7535ce_t1;
GO

SELECT xyz AS [WOW! This is a very very long identifier that will get truncated with a uniquifying suffix by Babelfish] from h7535ce_ts.h7535ce_t1;
GO
SELECT xyz AS [WOW! This is a very very long identifier that will get truncated with a uniquifying suffix by Babelfish - with extra stuff] from h7535ce_ts.h7535ce_t1;
GO

DROP TABLE h7535ce_ts.h7535ce_t1;
DROP SCHEMA h7535ce_ts;
GO

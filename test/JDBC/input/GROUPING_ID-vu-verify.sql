-- GROUPING_ID with CUBE (GitHub issue 4433)
SELECT Region, Product, SUM(SalesAmount) AS TotalSales, GROUPING(Region) AS G_Region,
	GROUPING(Product) AS G_Product, GROUPING_ID(Region, Product) AS G_ID
FROM grouping_id_vu_prepare_sales GROUP BY CUBE(Region, Product) ORDER BY G_ID, Region, Product
GO

-- ROLLUP over three columns
SELECT Region, City, Product, GROUPING_ID(Region, City, Product) AS gid, COUNT(*) AS cnt
FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region, City, Product) ORDER BY gid, Region, City, Product
GO

-- GROUPING SETS; the rightmost argument is the least significant bit
SELECT Region, Product, GROUPING_ID(Product, Region) AS gid_rev, GROUPING_ID(Region, Product) AS gid
FROM grouping_id_vu_prepare_sales GROUP BY GROUPING SETS ((Region), (Product), ()) ORDER BY gid, Region, Product
GO

-- plain GROUP BY returns 0
SELECT Region, GROUPING_ID(Region) AS gid FROM grouping_id_vu_prepare_sales GROUP BY Region ORDER BY Region
GO

-- HAVING and ORDER BY
SELECT Region, Product, SUM(SalesAmount) AS s FROM grouping_id_vu_prepare_sales
GROUP BY CUBE(Region, Product) HAVING GROUPING_ID(Region, Product) IN (1, 3)
ORDER BY GROUPING_ID(Region, Product) DESC, Region, Product
GO

-- inside expressions, lower case, extra whitespace
SELECT Region, grouping_id ( Region, City ) * 10 + 1 AS e,
	CASE GROUPING_ID(Region, City) WHEN 3 THEN 'grand total' WHEN 1 THEN 'region total' ELSE 'detail' END AS label
FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region, City) ORDER BY e, Region, City
GO

-- expressions as arguments
SELECT UPPER(Region) AS ur, YEAR(SalesDate) AS y, GROUPING_ID(UPPER(Region), YEAR(SalesDate)) AS gid
FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(UPPER(Region), YEAR(SalesDate)) ORDER BY gid, ur
GO

-- repeated argument; single argument matches GROUPING
SELECT Region, GROUPING_ID(Region, Region) AS gid2, GROUPING_ID(Region) AS gid1, GROUPING(Region) AS g
FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region) ORDER BY gid2, Region
GO

-- result type is int
SELECT CAST(SQL_VARIANT_PROPERTY(GROUPING_ID(Region), 'BaseType') AS VARCHAR(20)) AS t, GROUPING_ID(Region) AS gid
FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region) ORDER BY gid, Region
GO

-- derived table, scalar subquery and window function
SELECT gid, COUNT(*) AS n FROM (SELECT GROUPING_ID(Region, Product) AS gid FROM grouping_id_vu_prepare_sales GROUP BY CUBE(Region, Product)) d
GROUP BY gid ORDER BY gid
GO

SELECT Region, (SELECT GROUPING_ID(Region)) AS sub, RANK() OVER (ORDER BY GROUPING_ID(Region), Region) AS rk
FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region) ORDER BY rk
GO

-- 31 arguments
SELECT GROUPING_ID(c1,c2,c3,c4,c5,c6,c7,c8,c9,c10,c11,c12,c13,c14,c15,c16,c17,c18,c19,c20,c21,c22,c23,c24,c25,c26,c27,c28,c29,c30,c31) AS gid
FROM grouping_id_vu_prepare_wide
GROUP BY GROUPING SETS ((c1,c2,c3,c4,c5,c6,c7,c8,c9,c10,c11,c12,c13,c14,c15,c16,c17,c18,c19,c20,c21,c22,c23,c24,c25,c26,c27,c28,c29,c30,c31), (c31), ())
ORDER BY gid
GO

-- 32 arguments work in SQL Server but PostgreSQL allows at most 31
SELECT GROUPING_ID(c1,c2,c3,c4,c5,c6,c7,c8,c9,c10,c11,c12,c13,c14,c15,c16,c17,c18,c19,c20,c21,c22,c23,c24,c25,c26,c27,c28,c29,c30,c31,c32) AS gid
FROM grouping_id_vu_prepare_wide
GROUP BY GROUPING SETS ((c1,c2,c3,c4,c5,c6,c7,c8,c9,c10,c11,c12,c13,c14,c15,c16,c17,c18,c19,c20,c21,c22,c23,c24,c25,c26,c27,c28,c29,c30,c31,c32), ())
GO

-- column named grouping_id
SELECT grouping_id, GROUPING_ID(grouping_id) AS g, SUM(v) AS s FROM grouping_id_vu_prepare_t
GROUP BY ROLLUP(grouping_id) ORDER BY g, grouping_id
GO

-- errors: argument not in GROUP BY, no GROUP BY, WHERE
SELECT Region, GROUPING_ID(Region, City) AS gid FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region)
GO

SELECT GROUPING_ID(Region) AS gid FROM grouping_id_vu_prepare_sales
GO

SELECT Region FROM grouping_id_vu_prepare_sales WHERE GROUPING_ID(Region) = 0 GROUP BY Region
GO

-- dynamic SQL
EXEC sp_executesql N'SELECT Region, GROUPING_ID(Region, City) AS gid FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region, City) HAVING GROUPING_ID(Region, City) > 0 ORDER BY gid, Region'
GO

-- cursor
DECLARE @g INT, @s INT = 0
DECLARE grouping_id_cur CURSOR FOR SELECT GROUPING_ID(Region, City) FROM grouping_id_vu_prepare_sales GROUP BY CUBE(Region, City)
OPEN grouping_id_cur
FETCH NEXT FROM grouping_id_cur INTO @g
WHILE @@FETCH_STATUS = 0
BEGIN
	SET @s = @s + @g
	FETCH NEXT FROM grouping_id_cur INTO @g
END
CLOSE grouping_id_cur
DEALLOCATE grouping_id_cur
SELECT @s AS total
GO

-- objects created in prepare
SELECT * FROM grouping_id_vu_prepare_v ORDER BY gid, Region, Product
GO

SELECT definition FROM sys.sql_modules WHERE object_id = OBJECT_ID('grouping_id_vu_prepare_v')
GO

EXEC grouping_id_vu_prepare_p 1
GO

EXEC grouping_id_vu_prepare_p 3
GO

SELECT * FROM grouping_id_vu_prepare_itvf() ORDER BY gid, Region
GO

SELECT * FROM grouping_id_vu_prepare_mstvf() ORDER BY gid, Region
GO

SELECT dbo.grouping_id_vu_prepare_sfn() AS total
GO

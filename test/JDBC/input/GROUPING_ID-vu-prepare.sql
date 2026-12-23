CREATE TABLE grouping_id_vu_prepare_sales (Region NVARCHAR(50), City NVARCHAR(50), Product NVARCHAR(50), SalesDate DATE, SalesAmount DECIMAL(10, 2))
GO

INSERT INTO grouping_id_vu_prepare_sales VALUES
('North', 'Beijing', 'Laptop', '2024-01-10', 5000.00),
('North', 'Beijing', 'Phone', '2024-01-10', 3000.00),
('North', 'Beijing', 'Laptop', '2024-01-11', 4500.00),
('North', 'Shanghai', 'Phone', '2024-01-10', 3500.00),
('North', 'Shanghai', 'Tablet', '2024-01-11', 2500.00),
('South', 'Guangzhou', 'Laptop', '2024-01-10', 6000.00),
('South', 'Guangzhou', 'Phone', '2024-01-11', 3200.00),
('South', 'Shenzhen', 'Tablet', '2024-01-10', 2800.00),
('South', 'Shenzhen', 'Laptop', '2024-01-11', 5500.00),
('South', NULL, 'Accessory', '2024-01-10', 800.00)
GO

CREATE TABLE grouping_id_vu_prepare_region (Region NVARCHAR(50), Manager NVARCHAR(50))
GO

INSERT INTO grouping_id_vu_prepare_region VALUES ('North', 'Ann'), ('South', 'Bob')
GO

CREATE SCHEMA grouping_id_vu_prepare_s
GO

CREATE TABLE grouping_id_vu_prepare_s.t (k INT, v INT)
GO

INSERT INTO grouping_id_vu_prepare_s.t VALUES (1, 10), (1, 5), (2, 20)
GO

CREATE VIEW grouping_id_vu_prepare_s.v AS
SELECT k, GROUPING_ID(k) AS gid, SUM(v) AS s FROM grouping_id_vu_prepare_s.t GROUP BY ROLLUP(k)
GO

CREATE TABLE grouping_id_vu_prepare_wide (c1 INT, c2 INT, c3 INT, c4 INT, c5 INT, c6 INT, c7 INT, c8 INT, c9 INT, c10 INT, c11 INT, c12 INT, c13 INT, c14 INT, c15 INT, c16 INT, c17 INT, c18 INT, c19 INT, c20 INT, c21 INT, c22 INT, c23 INT, c24 INT, c25 INT, c26 INT, c27 INT, c28 INT, c29 INT, c30 INT, c31 INT, c32 INT)
GO

INSERT INTO grouping_id_vu_prepare_wide VALUES (1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32)
GO

CREATE TABLE grouping_id_vu_prepare_t (grouping_id INT, v INT)
GO

INSERT INTO grouping_id_vu_prepare_t VALUES (1, 10), (2, 20)
GO

CREATE VIEW grouping_id_vu_prepare_v AS
SELECT Region, Product, GROUPING_ID(Region, Product) AS gid, SUM(SalesAmount) AS s
FROM grouping_id_vu_prepare_sales GROUP BY CUBE(Region, Product)
GO

CREATE PROCEDURE grouping_id_vu_prepare_p @lvl INT AS
SELECT Region, City, GROUPING_ID(Region, City) AS gid FROM grouping_id_vu_prepare_sales
GROUP BY ROLLUP(Region, City) HAVING GROUPING_ID(Region, City) = @lvl ORDER BY Region, City
GO

CREATE FUNCTION grouping_id_vu_prepare_itvf() RETURNS TABLE AS
RETURN (SELECT Region, GROUPING_ID(Region) AS gid FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region))
GO

CREATE FUNCTION grouping_id_vu_prepare_mstvf() RETURNS @r TABLE (Region NVARCHAR(50), gid INT) AS
BEGIN
	INSERT INTO @r SELECT Region, GROUPING_ID(Region) FROM grouping_id_vu_prepare_sales GROUP BY ROLLUP(Region)
	RETURN
END
GO

CREATE FUNCTION grouping_id_vu_prepare_sfn() RETURNS INT AS
BEGIN
	DECLARE @n INT
	SELECT @n = SUM(gid) FROM (SELECT GROUPING_ID(Region, City) AS gid FROM grouping_id_vu_prepare_sales GROUP BY CUBE(Region, City)) d
	RETURN @n
END
GO

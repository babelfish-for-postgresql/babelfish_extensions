-- Several FOR JSON AUTO and FOR XML AUTO subqueries in one query
-- (BABEL-6028, BABEL-6231)
CREATE TABLE babel_6231_cust (CustomerID varchar(5), CompanyName varchar(20))
CREATE TABLE babel_6231_ord (OrderID int, CustomerID varchar(5), TotalAmount decimal(10, 2))
GO

INSERT babel_6231_cust VALUES ('ALFKI', 'Alfreds'), ('BERGS', 'Berglunds')
INSERT babel_6231_ord VALUES (10249, 'BERGS', 100.50), (10250, 'ALFKI', 20.00)
GO

-- Two subqueries in the select list
SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.CustomerID = 'BERGS' FOR JSON AUTO) AS a,
       (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'BERGS' FOR JSON AUTO) AS b
GO

-- With a CTE
WITH totals AS (SELECT CustomerID, SUM(TotalAmount) AS TotalSpent FROM babel_6231_ord GROUP BY CustomerID),
cust AS (SELECT c.CustomerID, c.CompanyName, t.TotalSpent FROM babel_6231_cust c JOIN totals t ON c.CustomerID = t.CustomerID)
SELECT (SELECT cs.* FROM cust cs WHERE cs.CustomerID = 'BERGS' FOR JSON AUTO) AS CustomerJSON,
       (SELECT o.OrderID, o.TotalAmount FROM babel_6231_ord o WHERE o.CustomerID = 'BERGS' FOR JSON AUTO) AS OrdersJSON
GO

-- In INSERT ... VALUES
CREATE TABLE babel_6231_json (ID int IDENTITY(1, 1), JsonData nvarchar(max))
GO

INSERT babel_6231_json (JsonData) VALUES
  ((SELECT CustomerID, CompanyName FROM babel_6231_cust WHERE CustomerID = 'ALFKI' FOR JSON AUTO)),
  ((SELECT CustomerID, CompanyName FROM babel_6231_cust WHERE CustomerID = 'BERGS' FOR JSON AUTO))
GO

SELECT * FROM babel_6231_json ORDER BY ID
GO

-- Correlated subqueries in a FOR JSON AUTO query
SELECT c.CustomerID,
       (SELECT o.OrderID FROM babel_6231_ord o WHERE o.CustomerID = c.CustomerID FOR JSON AUTO) AS o1,
       (SELECT o.TotalAmount FROM babel_6231_ord o WHERE o.CustomerID = c.CustomerID FOR JSON AUTO) AS o2
FROM babel_6231_cust c WHERE c.CustomerID = 'BERGS' FOR JSON AUTO
GO

-- In WHERE and UNION ALL
SELECT 1 AS k WHERE EXISTS (SELECT o.OrderID FROM babel_6231_ord o FOR JSON AUTO)
  AND EXISTS (SELECT c.CustomerID FROM babel_6231_cust c FOR JSON AUTO)
GO

SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR JSON AUTO) AS j
UNION ALL
SELECT (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'ALFKI' FOR JSON AUTO)
GO

-- FOR XML AUTO, alone and next to FOR JSON AUTO
SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR XML AUTO) AS x1,
       (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'ALFKI' FOR XML AUTO) AS x2
GO

SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR JSON AUTO) AS j,
       (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'ALFKI' FOR XML AUTO) AS x
GO

-- Next to a derived table
SELECT d.k, (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR JSON AUTO) AS j1,
       (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'ALFKI' FOR JSON AUTO) AS j2
FROM (SELECT 1 AS k) d
GO

-- In a view and a procedure
CREATE VIEW babel_6231_v AS
SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR JSON AUTO) AS a,
       (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'ALFKI' FOR JSON AUTO) AS b
GO

SELECT * FROM babel_6231_v
GO

CREATE PROCEDURE babel_6231_p AS
SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR JSON AUTO) AS a,
       (SELECT c.CustomerID FROM babel_6231_cust c WHERE c.CustomerID = 'ALFKI' FOR JSON AUTO) AS b
GO

EXEC babel_6231_p
GO

-- The second subquery has no table
SELECT (SELECT o.OrderID FROM babel_6231_ord o WHERE o.OrderID = 10249 FOR JSON AUTO) AS a,
       (SELECT 1 AS k FOR JSON AUTO) AS b
GO

DROP PROCEDURE babel_6231_p
GO

DROP VIEW babel_6231_v
GO

DROP TABLE babel_6231_json
GO

DROP TABLE babel_6231_ord
GO

DROP TABLE babel_6231_cust
GO

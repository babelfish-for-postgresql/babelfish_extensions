
-- ============================================
-- SECTION 1: Basic Queries
-- ============================================
-- 1.1 Single table — attribute mode (default)
SELECT c.CustomerID, c.CompanyName, c.Country
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 1.2 Single table — no alias (uses table name)
SELECT CustomerID, CompanyName, Country
FROM hb743f2_forxmlauto_t_customers
WHERE CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 1.3 Two tables — attribute mode
SELECT c.CustomerID, c.CompanyName, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 1.4 Three tables — attribute mode
SELECT c.CustomerID, o.OrderID, od.ProductID, od.Quantity
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
JOIN hb743f2_forxmlauto_t_order_details od ON o.OrderID = od.OrderID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID, o.OrderID
FOR XML AUTO;
GO


-- 1.5 Two tables — interleaved columns
SELECT c.CustomerID, o.OrderID, c.CompanyName, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 1.6 Two tables — child columns first in SELECT (reversed nesting)
SELECT o.OrderID, o.TotalAmount, c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 1.7 Implicit join (comma syntax)
SELECT c.CustomerID, c.CompanyName, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c, hb743f2_forxmlauto_t_orders o
WHERE c.CustomerID = o.CustomerID
AND c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 1.8 Single row result
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 1.9 Empty result set
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ZZZZZ'
FOR XML AUTO;
GO


-- 1.10 TOP clause
SELECT TOP 2 c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO;
GO


-- 1.11 DISTINCT
SELECT DISTINCT c.Country
FROM hb743f2_forxmlauto_t_customers c
ORDER BY c.Country
FOR XML AUTO;
GO


-- 1.12 WHERE on child table
SELECT c.CustomerID, c.CompanyName, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE o.TotalAmount > 1000
FOR XML AUTO;
GO



-- ============================================
-- SECTION 2: Directives
-- ============================================
-- 2.1 ELEMENTS mode — single table
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO, ELEMENTS;
GO


-- 2.2 ELEMENTS mode — two tables
SELECT c.CustomerID, c.CompanyName, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO, ELEMENTS;
GO


-- 2.3 ELEMENTS mode — three tables
SELECT c.CustomerID, o.OrderID, od.ProductID, od.Quantity
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
JOIN hb743f2_forxmlauto_t_order_details od ON o.OrderID = od.OrderID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID, o.OrderID
FOR XML AUTO, ELEMENTS;
GO


-- 2.4 ROOT — with custom name
SELECT c.CustomerID, c.CompanyName, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID
FOR XML AUTO, ROOT('CustomerOrders');
GO


-- 2.5 ROOT — without name (defaults to 'root')
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO, ROOT;
GO


-- 2.6 ROOT + ELEMENTS
SELECT c.CustomerID, c.CompanyName, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO, ROOT('Data'), ELEMENTS;
GO


-- 2.7 ELEMENTS XSINIL — without ROOT
SELECT c.CustomerID, c.Region, c.Phone
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO, ELEMENTS XSINIL;
GO


-- 2.8 ELEMENTS XSINIL — with ROOT
SELECT c.CustomerID, c.Region, c.Phone
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO, ROOT('Data'), ELEMENTS XSINIL;
GO


-- 2.9 ELEMENTS XSINIL — all non-null values
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO, ELEMENTS XSINIL;
GO


-- 2.10 ELEMENTS XSINIL — two tables with NULLs at child level
SELECT c.CustomerID, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO, ELEMENTS XSINIL;
GO


-- 2.11 ELEMENTS ABSENT (explicit, same as default)
SELECT c.CustomerID, c.Region, c.Phone
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO, ELEMENTS ABSENT;
GO


-- 2.12 ROOT + ELEMENTS XSINIL (all directives combined)
SELECT c.CustomerID, c.Region, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID
FOR XML AUTO, ROOT('AllData'), ELEMENTS XSINIL;
GO



-- ============================================
-- SECTION 3: NULL Handling
-- ============================================
-- 3.1 NULL in attribute mode — omitted by default
SELECT c.CustomerID, c.Region, c.Phone
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO;
GO


-- 3.2 NULL at child level — attribute mode
SELECT c.CustomerID, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
LEFT JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 3.3 All columns NULL at a level
SELECT c.CustomerID, c.Region
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'BERGS'
FOR XML AUTO;
GO


-- 3.4 ELEMENTS mode — NULL omitted
SELECT c.CustomerID, c.Region, c.Phone
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO, ELEMENTS;
GO


-- 3.5 ELEMENTS XSINIL — NULL included
SELECT c.CustomerID, c.Region, c.Phone
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO, ELEMENTS XSINIL;
GO



-- ============================================
-- SECTION 4: JOIN Types
-- ============================================
-- 4.1 INNER JOIN
SELECT p.ProductName, c.CategoryName, p.UnitPrice
FROM hb743f2_forxmlauto_t_products p
INNER JOIN hb743f2_forxmlauto_t_categories c ON p.CategoryID = c.CategoryID
FOR XML AUTO;
GO


-- 4.2 LEFT JOIN
SELECT c.CompanyName, c.ContactName, o.OrderID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
LEFT JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
FOR XML AUTO;
GO


-- 4.3 RIGHT JOIN
SELECT c.CompanyName, o.OrderID, o.Status
FROM hb743f2_forxmlauto_t_customers c
RIGHT JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
FOR XML AUTO;
GO


-- 4.4 FULL OUTER JOIN
SELECT c.CategoryName, p.ProductName, p.UnitPrice
FROM hb743f2_forxmlauto_t_categories c
FULL OUTER JOIN hb743f2_forxmlauto_t_products p ON c.CategoryID = p.CategoryID
ORDER BY c.CategoryName, p.ProductName
FOR XML AUTO;
GO


-- 4.5 CROSS JOIN
SELECT c.CompanyName, cat.CategoryName
FROM hb743f2_forxmlauto_t_customers c
CROSS JOIN hb743f2_forxmlauto_t_categories cat
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 4.6 Self-join
SELECT c1.CustomerID AS ParentID, c2.CustomerID AS ChildID
FROM hb743f2_forxmlauto_t_customers c1
JOIN hb743f2_forxmlauto_t_customers c2 ON c1.Country = c2.Country AND c1.CustomerID < c2.CustomerID
FOR XML AUTO;
GO


-- 4.7 LEFT JOIN — all-NULL child level
SELECT c.CustomerID, c.CompanyName, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
LEFT JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID AND o.TotalAmount > 99999
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 4.8 LEFT JOIN with NULL intermediate levels
SELECT c.CustomerID, o.OrderID, p.ProductName, od.OrderDetailID
FROM hb743f2_forxmlauto_t_customers c
LEFT JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
LEFT JOIN hb743f2_forxmlauto_t_order_details od ON o.OrderID = od.OrderID
LEFT JOIN hb743f2_forxmlauto_t_products p ON od.ProductID = p.ProductID AND p.UnitPrice > 100
WHERE c.CustomerID = 'ALFKI' AND od.OrderDetailID = 1
FOR XML AUTO;
GO


-- 4.9 CROSS APPLY (lateral join)
SELECT c.CustomerID, c.CompanyName, oa.OrderID, oa.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
CROSS APPLY (
    SELECT TOP 1 o.OrderID, o.TotalAmount
    FROM hb743f2_forxmlauto_t_orders o
    WHERE o.CustomerID = c.CustomerID
    ORDER BY o.OrderID
) oa
FOR XML AUTO;
GO


-- 4.10 OUTER APPLY (lateral left join, no matching rows)
SELECT c.CustomerID, c.CompanyName, oa.OrderID, oa.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
OUTER APPLY (
    SELECT TOP 1 o.OrderID, o.TotalAmount
    FROM hb743f2_forxmlauto_t_orders o
    WHERE o.CustomerID = c.CustomerID AND o.TotalAmount > 99999
    ORDER BY o.OrderID
) oa
FOR XML AUTO;
GO



-- ============================================
-- SECTION 5: Ordering and Duplicate Parents
-- ============================================
-- 5.1 Ordered — parents appear once
SELECT c.CustomerID, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 5.2 Unordered — parents may repeat
SELECT c.CategoryName, p.ProductName
FROM hb743f2_forxmlauto_t_categories c
JOIN hb743f2_forxmlauto_t_products p ON c.CategoryID = p.CategoryID
FOR XML AUTO;
GO


-- 5.3 Reverse order
SELECT c.CustomerID, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID DESC
FOR XML AUTO;
GO


-- 5.4 ORDER BY on child column
SELECT c.CustomerID, c.CompanyName, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY o.OrderID
FOR XML AUTO;
GO


-- 5.5 Case-insensitive collation on parent column
-- CI-equal values (ABC and abc) must merge into one parent element
-- to match T-SQL grouping behavior.
SELECT p.pid, c.cid
FROM hb743f2_forxmlauto_t_ci_parent p, hb743f2_forxmlauto_t_ci_child c
ORDER BY p.pid, c.seq
FOR XML AUTO;
GO



-- ============================================
-- SECTION 6: CTEs
-- ============================================
-- 6.1 Single CTE — base table reference
;WITH usa_customers AS (
    SELECT CustomerID, CompanyName, Country
    FROM hb743f2_forxmlauto_t_customers
    WHERE Country = 'USA'
)
SELECT c.CustomerID, c.CompanyName, o.OrderID
FROM usa_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 6.2 CTE with alias
;WITH CustomerCTE AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers
)
SELECT c.CustomerID, c.CompanyName
FROM CustomerCTE c
FOR XML AUTO;
GO


-- 6.3 CTE without alias (uses CTE name)
;WITH CustomerCTE AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers
)
SELECT CustomerCTE.CustomerID, CustomerCTE.CompanyName
FROM CustomerCTE
FOR XML AUTO;
GO


-- 6.4 Multiple CTEs
;WITH cte1 AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers
),
cte2 AS (
    SELECT CustomerID, OrderID FROM hb743f2_forxmlauto_t_orders
)
SELECT C.CustomerID, O.OrderID
FROM cte1 C
JOIN cte2 O ON C.CustomerID = O.CustomerID
WHERE C.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 6.5 CTE with subquery inside
;WITH cte AS (
    SELECT CustomerID, CompanyName
    FROM (
        SELECT CustomerID, CompanyName, Country
        FROM hb743f2_forxmlauto_t_customers
        WHERE Country = 'USA'
    ) AS usa_customers
)
SELECT C.CustomerID, C.CompanyName, O.OrderID
FROM cte C
JOIN hb743f2_forxmlauto_t_orders O ON C.CustomerID = O.CustomerID
WHERE C.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 6.6 Recursive CTE
;WITH category_hierarchy AS (
    SELECT CategoryID, CategoryName, 0 AS Level
    FROM hb743f2_forxmlauto_t_categories
    WHERE ParentCategoryID IS NULL
    UNION ALL
    SELECT c.CategoryID, c.CategoryName, ch.Level + 1
    FROM hb743f2_forxmlauto_t_categories c
    INNER JOIN category_hierarchy ch ON c.ParentCategoryID = ch.CategoryID
)
SELECT ch.CategoryName, ch.Level
FROM category_hierarchy ch
ORDER BY ch.Level, ch.CategoryName
FOR XML AUTO;
GO


-- 6.7 CTE + ELEMENTS
;WITH CustomerCTE AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers
)
SELECT c.CustomerID, c.CompanyName, o.OrderID
FROM CustomerCTE c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO, ELEMENTS;
GO


-- 6.8 CTE + ROOT + ELEMENTS XSINIL
;WITH CustomerCTE AS (
    SELECT CustomerID, CompanyName, Region FROM hb743f2_forxmlauto_t_customers
)
SELECT c.CustomerID, c.Region, o.OrderID
FROM CustomerCTE c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
ORDER BY c.CustomerID
FOR XML AUTO, ROOT('Data'), ELEMENTS XSINIL;
GO


-- 6.9 Three levels with mixed sources (CTE + table + subquery)
;WITH CustomerCTE AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers
)
SELECT c.CustomerID, c.CompanyName, o.OrderID, d.ProductID, d.Quantity
FROM CustomerCTE c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
JOIN (SELECT OrderDetailID, OrderID, ProductID, Quantity FROM hb743f2_forxmlauto_t_order_details) d
  ON o.OrderID = d.OrderID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID, o.OrderID
FOR XML AUTO;
GO

-- 6.10 Recursive CTE without alias (uses CTE name)
;WITH category_hierarchy AS (
    SELECT CategoryID, CategoryName, 0 AS Level
    FROM hb743f2_forxmlauto_t_categories
    WHERE ParentCategoryID IS NULL
    UNION ALL
    SELECT c.CategoryID, c.CategoryName, ch.Level + 1
    FROM hb743f2_forxmlauto_t_categories c
    INNER JOIN category_hierarchy ch ON c.ParentCategoryID = ch.CategoryID
)
SELECT category_hierarchy.CategoryName, category_hierarchy.Level
FROM category_hierarchy
ORDER BY category_hierarchy.Level, category_hierarchy.CategoryName
FOR XML AUTO;
GO

-- 6.11 Recursive CTE joined with base table
;WITH category_hierarchy AS (
    SELECT CategoryID, CategoryName, 0 AS Level
    FROM hb743f2_forxmlauto_t_categories
    WHERE ParentCategoryID IS NULL
    UNION ALL
    SELECT c.CategoryID, c.CategoryName, ch.Level + 1
    FROM hb743f2_forxmlauto_t_categories c
    INNER JOIN category_hierarchy ch ON c.ParentCategoryID = ch.CategoryID
)
SELECT p.ProductName, p.UnitPrice, ch.CategoryName, ch.Level
FROM category_hierarchy ch
JOIN hb743f2_forxmlauto_t_products p ON ch.CategoryID = p.CategoryID
ORDER BY p.ProductName
FOR XML AUTO;
GO

-- 6.12 Nested CTE: outer non-recursive + inner recursive
;WITH order_cte AS (
    SELECT OrderID, CustomerID, TotalAmount
    FROM hb743f2_forxmlauto_t_orders
),
category_hierarchy AS (
    SELECT CategoryID, CategoryName, 0 AS Level
    FROM hb743f2_forxmlauto_t_categories
    WHERE ParentCategoryID IS NULL
    UNION ALL
    SELECT c.CategoryID, c.CategoryName, ch.Level + 1
    FROM hb743f2_forxmlauto_t_categories c
    INNER JOIN category_hierarchy ch ON c.ParentCategoryID = ch.CategoryID
),
combined AS (
    SELECT ch.CategoryName, ch.Level, p.ProductName
    FROM category_hierarchy ch
    JOIN hb743f2_forxmlauto_t_products p ON ch.CategoryID = p.CategoryID
)
SELECT cb.CategoryName, cb.ProductName
FROM combined cb
WHERE cb.ProductName = 'Laptop'
FOR XML AUTO;
GO

-- 6.13 Nested CTE with long alias names
;WITH cte_inner AS (
    SELECT c.CustomerID, c.CompanyName, o.OrderID
    FROM hb743f2_forxmlauto_t_customers c
    JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
),
cte_outer AS (
    SELECT ci.CustomerID, ci.CompanyName, ci.OrderID
    FROM cte_inner ci
)
SELECT long_alias_name.CustomerID, long_alias_name.CompanyName, long_alias_name.OrderID
FROM cte_outer long_alias_name
WHERE long_alias_name.CustomerID = 'ALFKI'
FOR XML AUTO;
GO

-- 6.14 CTE with name longer than 63 characters (truncated by parser)
;WITH this_is_a_very_long_cte_name_that_exceeds_sixty_three_characters_in_length AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers
)
SELECT c.CustomerID, c.CompanyName
FROM this_is_a_very_long_cte_name_that_exceeds_sixty_three_characters_in_length c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 6.15 Two CTEs with same first 63 chars but different suffix (hash collision test)
;WITH aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa_first AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers WHERE CustomerID = 'ALFKI'
),
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa_second AS (
    SELECT OrderID, CustomerID FROM hb743f2_forxmlauto_t_orders WHERE CustomerID = 'ALFKI'
)
SELECT a.CustomerID, a.CompanyName, b.OrderID
FROM aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa_first a
JOIN aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa_second b ON a.CustomerID = b.CustomerID
FOR XML AUTO;
GO


-- 6.16 Nested FOR XML AUTO with CTE at outer level (CTE context save/restore)
;WITH outer_cte AS (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers WHERE CustomerID = 'ALFKI'
)
SELECT * FROM (
    SELECT oc.CustomerID, oc.CompanyName FROM outer_cte oc FOR XML AUTO
) sub(result)
FOR XML AUTO;
GO



-- ============================================
-- SECTION 7: Subqueries
-- ============================================
-- 7.1 Subquery in FROM (derived table)
SELECT sub.CustomerID, sub.CompanyName, o.OrderID
FROM (
    SELECT CustomerID, CompanyName
    FROM hb743f2_forxmlauto_t_customers
    WHERE Country = 'USA'
) AS sub
JOIN hb743f2_forxmlauto_t_orders o ON sub.CustomerID = o.CustomerID
ORDER BY sub.CustomerID
FOR XML AUTO;
GO


-- 7.2 Multiple subqueries in FROM
SELECT sub1.CustomerID, sub1.CompanyName, sub2.TotalAmount
FROM (
    SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers WHERE Country = 'USA'
) AS sub1
JOIN (
    SELECT CustomerID, TotalAmount FROM hb743f2_forxmlauto_t_orders WHERE TotalAmount > 500
) AS sub2 ON sub1.CustomerID = sub2.CustomerID
FOR XML AUTO;
GO


-- 7.3 Nested subqueries
SELECT outer_q.CustomerID, outer_q.CompanyName, o.OrderID
FROM (
    SELECT inner_q.CustomerID, inner_q.CompanyName
    FROM (SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers) inner_q
) outer_q
JOIN hb743f2_forxmlauto_t_orders o ON outer_q.CustomerID = o.CustomerID
WHERE outer_q.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 7.4 Scalar subquery in SELECT
SELECT c.CustomerID, c.CompanyName,
       (SELECT COUNT(*) FROM hb743f2_forxmlauto_t_orders o2 WHERE o2.CustomerID = c.CustomerID) AS OrderCount,
       o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 7.5 UNION subquery in FROM
SELECT combined.CustomerID, combined.Source
FROM (
    SELECT CustomerID, 'Active' AS Source FROM hb743f2_forxmlauto_t_customers WHERE Country = 'USA'
    UNION ALL
    SELECT CustomerID, 'International' AS Source FROM hb743f2_forxmlauto_t_customers WHERE Country != 'USA'
) AS combined
WHERE combined.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 7.6 Subquery in WHERE clause
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID IN (SELECT CustomerID FROM hb743f2_forxmlauto_t_orders WHERE TotalAmount > 1000)
FOR XML AUTO;
GO


-- 7.7 SELECT * FROM joined derived tables
SELECT *
FROM (SELECT CustomerID, CompanyName FROM hb743f2_forxmlauto_t_customers WHERE Country = 'USA') AS o
JOIN (SELECT CustomerID, TotalAmount FROM hb743f2_forxmlauto_t_orders WHERE TotalAmount > 500) AS c
ON o.CustomerID = c.CustomerID
FOR XML AUTO;
GO


-- 7.8 VALUES clause as source
SELECT * FROM (VALUES (1,2)) AS z(x,y) FOR XML AUTO;
GO



-- ============================================
-- SECTION 8: SELECT Clause Expressions
-- ============================================
-- 8.1 Operator expression
SELECT c.CategoryName, p.ProductName, p.UnitPrice * 2 AS DoubledPrice
FROM hb743f2_forxmlauto_t_categories c
JOIN hb743f2_forxmlauto_t_products p ON c.CategoryID = p.CategoryID
WHERE c.CategoryID = 2
FOR XML AUTO;
GO


-- 8.2 Constant expression
SELECT c.CategoryName, p.ProductName, 'Premium' AS Tier, 2024 AS CatalogYear
FROM hb743f2_forxmlauto_t_categories c
JOIN hb743f2_forxmlauto_t_products p ON c.CategoryID = p.CategoryID
WHERE c.CategoryID = 2
FOR XML AUTO;
GO


-- 8.3 Function expression (CAST)
SELECT c.CompanyName, o.TotalAmount, CAST('2023-01-01 12:00:00' AS DATETIME) AS FixedDate
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 8.4 COALESCE expression
SELECT c.CustomerID, c.CompanyName,
       COALESCE(c.Region, 'Unknown') AS Region
FROM hb743f2_forxmlauto_t_customers c
FOR XML AUTO;
GO


-- 8.5 CASE WHEN expression
SELECT c.CompanyName, o.TotalAmount,
       CASE WHEN o.TotalAmount > 1500 THEN 'High'
            WHEN o.TotalAmount > 500 THEN 'Medium'
            ELSE 'Low' END AS ValueTier
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 8.6 GROUP BY with aggregates
SELECT c.CustomerID, c.CompanyName,
       COUNT(o.OrderID) AS OrderCount, SUM(o.TotalAmount) AS TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
GROUP BY c.CustomerID, c.CompanyName
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 8.7 HAVING clause
SELECT c.CustomerID, c.CompanyName, COUNT(o.OrderID) AS OrderCount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
GROUP BY c.CustomerID, c.CompanyName
HAVING COUNT(o.OrderID) >= 1
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 8.8 GROUP BY across multiple sources via CTE (RTE_GROUP resolution)
WITH cte_inner AS (
    SELECT t1.Country as Country1,
           t2.Region as Country2,
           COUNT(*) as order_count
    FROM (SELECT 'USA' as Country) t1
    JOIN (SELECT 'North' as Region) t2
        ON t1.Country = t1.Country
    GROUP BY t1.Country, t2.Region
),
cte1 AS (
    SELECT cin.Country1 as c1C,
           cin.Country2 as c2C,
           cin.order_count,
           p.ProductName
    FROM cte_inner cin
    JOIN hb743f2_forxmlauto_t_products p
        ON p.ProductID = 2
)
SELECT c.CompanyName,
       c1.c1C,
       c1.c2C,
       c1.ProductName,
       c1.order_count
FROM hb743f2_forxmlauto_t_customers c
JOIN cte1 c1
    ON c.Country = c1.c1C
WHERE c.CompanyName = 'Alfreds Inc'
FOR XML AUTO;
GO



-- ============================================
-- SECTION 9: Data Types
-- ============================================
-- 9.1 DATETIME formatting
SELECT c.CustomerID, o.OrderDate
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 9.2 MONEY type
SELECT c.CustomerID, o.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 9.3 BIT type
SELECT p.ProductName, p.Discontinued
FROM hb743f2_forxmlauto_t_products p
FOR XML AUTO;
GO


-- 9.4 DECIMAL type
SELECT od.OrderDetailID, od.Discount
FROM hb743f2_forxmlauto_t_order_details od
WHERE od.OrderDetailID IN (1, 2)
FOR XML AUTO;
GO


-- 9.5 NCHAR with trailing spaces
SELECT c.CustomerID
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO



-- ============================================
-- SECTION 10: Multibyte Characters
-- ============================================
-- 10.1 Multibyte in attribute values
SELECT m.ID, m.JapaneseName, m.ChineseName
FROM hb743f2_forxmlauto_t_multibyte m
WHERE m.ID = 1
FOR XML AUTO;
GO


-- 10.2 Multibyte in ELEMENTS mode
SELECT m.ID, m.JapaneseName, m.ChineseName, m.KoreanName
FROM hb743f2_forxmlauto_t_multibyte m
WHERE m.ID = 1
FOR XML AUTO, ELEMENTS;
GO


-- 10.3 Multibyte with ROOT
SELECT m.ID, m.JapaneseName
FROM hb743f2_forxmlauto_t_multibyte m
FOR XML AUTO, ROOT('データ');
GO


-- 10.4 Emoji content
SELECT m.ID, m.EmojiCol
FROM hb743f2_forxmlauto_t_multibyte m
WHERE m.ID = 1
FOR XML AUTO;
GO


-- 10.5 Mixed multibyte content
SELECT m.ID, m.MixedContent
FROM hb743f2_forxmlauto_t_multibyte m
FOR XML AUTO;
GO


-- 10.6 Multibyte in table alias
SELECT 東京.ID, 東京.JapaneseName
FROM hb743f2_forxmlauto_t_multibyte 東京
WHERE 東京.ID = 1
FOR XML AUTO;
GO


-- 10.7 Multibyte column alias
SELECT m.ID, m.JapaneseName AS [名前]
FROM hb743f2_forxmlauto_t_multibyte m
WHERE m.ID = 1
FOR XML AUTO;
GO


-- 10.8 Multibyte with two tables
SELECT m.ID, m.JapaneseName, c.CompanyName
FROM hb743f2_forxmlauto_t_multibyte m
CROSS JOIN hb743f2_forxmlauto_t_customers c
WHERE m.ID = 1 AND c.CustomerID = 'BERGS'
FOR XML AUTO;
GO


-- 10.9 Multibyte with ELEMENTS XSINIL
SELECT m.ID, m.JapaneseName, m.ChineseName
FROM hb743f2_forxmlauto_t_multibyte m
WHERE m.ID = 1
FOR XML AUTO, ELEMENTS XSINIL;
GO


-- 10.10 Existing multibyte data in regular tables
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'BERGS'
FOR XML AUTO;
GO



-- ============================================
-- SECTION 11: XML Special Characters (Escaping)
-- ============================================
-- 11.1 Ampersand, less-than, greater-than in values
SELECT 1 AS ID, 'Tom & Jerry' AS Name, '5 < 10' AS Comparison, '10 > 5' AS ReverseComp
FOR XML AUTO;
GO



-- 11.2 Quotes in attribute values
SELECT 1 AS ID, 'He said "hello"' AS Quote
FOR XML AUTO;
GO



-- 11.3 Special characters in ELEMENTS mode
SELECT 1 AS ID, 'Tom & Jerry' AS Name, '5 < 10' AS Comparison
FOR XML AUTO, ELEMENTS;
GO




-- ============================================
-- SECTION 12: Views
-- ============================================
-- 12.1 View with alias
SELECT v.CompanyName, v.OrderID, v.TotalAmount
FROM hb743f2_forxmlauto_v_customer_orders v
WHERE v.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 12.2 View without alias (uses view name as element)
SELECT hb743f2_forxmlauto_v_customer_orders.CompanyName, hb743f2_forxmlauto_v_customer_orders.OrderID
FROM hb743f2_forxmlauto_v_customer_orders
WHERE hb743f2_forxmlauto_v_customer_orders.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 12.3 View joined with table
SELECT o.OrderID, cv.CompanyName, cv.TotalAmount
FROM hb743f2_forxmlauto_t_orders o
JOIN hb743f2_forxmlauto_v_customer_orders cv ON o.OrderID = cv.OrderID
WHERE cv.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 12.4 Nested view (view built on view) — with alias
SELECT vs.CompanyName, vs.OrderID, vs.ProductID, vs.Quantity
FROM hb743f2_forxmlauto_v_order_summary vs
WHERE vs.CompanyName = 'Alfreds Inc'
FOR XML AUTO;
GO


-- 12.5 Nested view — without alias
SELECT hb743f2_forxmlauto_v_order_summary.CompanyName, hb743f2_forxmlauto_v_order_summary.OrderID, hb743f2_forxmlauto_v_order_summary.ProductID
FROM hb743f2_forxmlauto_v_order_summary
WHERE hb743f2_forxmlauto_v_order_summary.CompanyName = 'Alfreds Inc'
FOR XML AUTO;
GO


-- 12.6 Nested view joined with table
SELECT c.CustomerID, vs.CompanyName, vs.OrderID, vs.ProductID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_v_order_summary vs ON c.CompanyName = vs.CompanyName
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 12.7 Two views joined together
SELECT v1.CompanyName, v1.OrderID, v2.ProductID, v2.Quantity
FROM hb743f2_forxmlauto_v_customer_orders v1
JOIN hb743f2_forxmlauto_v_order_summary v2 ON v1.OrderID = v2.OrderID
WHERE v1.CustomerID = 'ALFKI'
ORDER BY v2.ProductID
FOR XML AUTO;
GO


-- 12.8 View vs CTE — same data, different behavior
-- CTE unwraps to base tables (two nesting levels)
;WITH customer_orders_cte AS (
    SELECT c.CompanyName, o.OrderID, o.TotalAmount
    FROM hb743f2_forxmlauto_t_customers c
    JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
)
SELECT cte.CompanyName, cte.OrderID, cte.TotalAmount
FROM customer_orders_cte cte
WHERE cte.CompanyName = 'Alfreds Inc'
FOR XML AUTO;
GO


-- View stays flat (one level)
SELECT v.CompanyName, v.OrderID, v.TotalAmount
FROM hb743f2_forxmlauto_v_customer_orders v
WHERE v.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 12.9 Same table accessed directly AND through view
SELECT c.CustomerID, v.OrderID, v.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_v_customer_orders v ON c.CustomerID = v.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 12.10 View with ELEMENTS mode
SELECT vs.CompanyName, vs.OrderID, vs.ProductID
FROM hb743f2_forxmlauto_v_order_summary vs
WHERE vs.CompanyName = 'Alfreds Inc'
FOR XML AUTO, ELEMENTS;
GO

-- 12.11 View with FOR XML AUTO, TYPE inside (tsql_select_for_xml_agg)
SELECT * FROM hb743f2_forxmlauto_v_xml_type;
GO

-- 12.12 View with FOR XML AUTO without TYPE inside (tsql_select_for_xml_text_agg)
SELECT * FROM hb743f2_forxmlauto_v_xml_text;
GO



-- ============================================
-- SECTION 13: Functions and Procedures
-- ============================================
-- 13.1 Table-valued function as source
SELECT f.CustomerID, f.CompanyName, f.OrderID, f.TotalAmount
FROM dbo.hb743f2_GetXmlCustomerOrders() f
WHERE f.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 13.2 Table-valued function with parameter
SELECT f.CustomerID, f.CompanyName, f.OrderID, f.TotalAmount
FROM dbo.hb743f2_GetXmlSingleCustomerOrders('ALFKI') f
FOR XML AUTO;
GO


-- 13.3 Function joined with table
SELECT c.CompanyName, f.OrderID, f.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN dbo.hb743f2_GetXmlCustomerOrders() f ON c.CustomerID = f.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 13.4 Procedure returning FOR XML AUTO
EXEC dbo.hb743f2_GetXmlAutoResult @CustID = 'ALFKI';
GO

-- 13.5 Procedure with JOIN returning FOR XML AUTO
EXEC dbo.hb743f2_GetXmlAutoJoin;
GO

-- 13.6 Procedure with ELEMENTS returning FOR XML AUTO
EXEC dbo.hb743f2_GetXmlAutoElements;
GO

-- 13.7 Scalar function returning FOR XML AUTO, TYPE
SELECT dbo.hb743f2_GetXmlAutoScalar('ALFKI');
GO

-- 13.8 Function with ELEMENTS mode
SELECT f.CustomerID, f.CompanyName, f.OrderID, f.TotalAmount
FROM dbo.hb743f2_GetXmlSingleCustomerOrders('ALFKI') f
FOR XML AUTO, ELEMENTS;
GO

-- 13.9 CTE wrapping a table-valued function
;WITH cte_func AS (SELECT * FROM dbo.hb743f2_GetXmlCustomerOrders())
SELECT CustomerID, CompanyName FROM cte_func WHERE CustomerID = 'ALFKI' FOR XML AUTO;
GO



-- ============================================
-- SECTION 14: SELECT INTO and INSERT
-- ============================================
-- 14.1 FOR XML AUTO inside INSERT
CREATE TABLE #XmlResults (ID INT IDENTITY(1,1) PRIMARY KEY, XmlData NVARCHAR(MAX));
INSERT INTO #XmlResults (XmlData)
VALUES (
    (SELECT c.CustomerID, c.CompanyName, o.OrderID
     FROM hb743f2_forxmlauto_t_customers c
     JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
     WHERE c.CustomerID = 'ALFKI'
     ORDER BY c.CustomerID
     FOR XML AUTO, ROOT('Result'))
);
SELECT * FROM #XmlResults;
DROP TABLE #XmlResults;
GO



-- 14.2 FOR XML AUTO result into variable
DECLARE @xml NVARCHAR(MAX);
SET @xml = (
    SELECT c.CustomerID, c.CompanyName
    FROM hb743f2_forxmlauto_t_customers c
    WHERE c.CustomerID = 'ALFKI'
    FOR XML AUTO
);
SELECT @xml;
GO



-- ============================================
-- SECTION 15: XML Methods on Result
-- ============================================
-- 15.1 .value() on FOR XML AUTO result
DECLARE @xml XML;
SET @xml = (
    SELECT c.CustomerID, c.CompanyName, o.OrderID
    FROM hb743f2_forxmlauto_t_customers c
    JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
    WHERE c.CustomerID = 'ALFKI'
    ORDER BY c.CustomerID
    FOR XML AUTO, ROOT('Result')
);
SELECT @xml.value('(/Result/c/@CustomerID)[1]', 'NCHAR(5)') AS CustID;
GO


-- 15.2 ELEMENTS mode with .value()
DECLARE @xml XML;
SET @xml = (
    SELECT c.CustomerID, c.CompanyName
    FROM hb743f2_forxmlauto_t_customers c
    WHERE c.CustomerID = 'ALFKI'
    FOR XML AUTO, ROOT('Result'), ELEMENTS
);
SELECT @xml.value('(/Result/c/CustomerID)[1]', 'NCHAR(5)') AS CustID;
GO




-- ============================================
-- SECTION 16: Error Cases
-- ============================================
-- 16.1 FOR XML AUTO without any table
SELECT 1 AS ID, 'test' AS Name
FOR XML AUTO;
GO



-- 16.2 FOR XML AUTO with only system function as source
SELECT s.value
FROM STRING_SPLIT('apple,banana,cherry', ',') AS s
FOR XML AUTO;
GO




-- ============================================
-- SECTION 17: Boundary Cases for Element Names
-- ============================================
-- 17.1 Single character alias
SELECT x.CustomerID, x.CompanyName
FROM hb743f2_forxmlauto_t_customers x
WHERE x.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 17.2 Very long alias
SELECT VeryLongAliasNameForCustomerTable.CustomerID,
       VeryLongAliasNameForCustomerTable.CompanyName
FROM hb743f2_forxmlauto_t_customers VeryLongAliasNameForCustomerTable
WHERE VeryLongAliasNameForCustomerTable.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 17.3 Numeric-starting alias (quoted)
SELECT [1stTable].CustomerID, [1stTable].CompanyName
FROM hb743f2_forxmlauto_t_customers [1stTable]
WHERE [1stTable].CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 17.4 Alias with spaces (quoted)
SELECT [Customer Table].CustomerID, [Customer Table].CompanyName
FROM hb743f2_forxmlauto_t_customers [Customer Table]
WHERE [Customer Table].CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 17.5 Alias with special characters
SELECT [cust-data].CustomerID, [cust-data].CompanyName
FROM hb743f2_forxmlauto_t_customers [cust-data]
WHERE [cust-data].CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 17.6 Column alias that conflicts with table alias
SELECT c.CustomerID, c.CompanyName AS o, o.OrderID
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO


-- 17.7 SELECT * with AUTO
SELECT *
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
ORDER BY c.CustomerID
FOR XML AUTO;
GO



-- ============================================
-- SECTION 18: Long Column and Alias Names (> 64 characters)
-- ============================================
-- 18.1 Long column name — single table
SELECT t.ThisIsAnExtremelyLongColumnNameThatGoesOnAndOnToTestTheLimitsOfNameLength,
       t.ShortCol
FROM hb743f2_forxmlauto_t_longnames t
FOR XML AUTO;
GO


-- 18.2 Long column name — ELEMENTS mode
SELECT t.ThisIsAnExtremelyLongColumnNameThatGoesOnAndOnToTestTheLimitsOfNameLength,
       t.ShortCol
FROM hb743f2_forxmlauto_t_longnames t
FOR XML AUTO, ELEMENTS;
GO


-- 18.3 Long column name — two tables
SELECT c.CustomerID, c.CompanyName,
       t.ThisIsAnExtremelyLongColumnNameThatGoesOnAndOnToTestTheLimitsOfNameLength,
       t.ShortCol
FROM hb743f2_forxmlauto_t_customers c
CROSS JOIN hb743f2_forxmlauto_t_longnames t
WHERE c.CustomerID = 'ALFKI' AND t.ShortCol = 100
FOR XML AUTO;
GO


-- 18.4 Long column alias
SELECT c.CustomerID,
       o.OrderID AS ThisIsAVeryLongColumnAliasThatMightExceedSixtyThreeCharacterLimit
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders o ON c.CustomerID = o.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 18.5 Long table alias
SELECT VeryLongTableAliasNameThatExceedsSixtyThreeCharacters.CustomerID,
       VeryLongTableAliasNameThatExceedsSixtyThreeCharacters.CompanyName
FROM hb743f2_forxmlauto_t_customers VeryLongTableAliasNameThatExceedsSixtyThreeCharacters
WHERE VeryLongTableAliasNameThatExceedsSixtyThreeCharacters.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 18.6 Long table alias on child table
SELECT c.CustomerID,
       VeryLongOrderAliasNameThatMightCauseTruncation.OrderID,
       VeryLongOrderAliasNameThatMightCauseTruncation.TotalAmount
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders VeryLongOrderAliasNameThatMightCauseTruncation
  ON c.CustomerID = VeryLongOrderAliasNameThatMightCauseTruncation.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 18.7 Long table alias + long column alias combined
SELECT c.CustomerID,
       ThisIsAThirtyCharacterAliasNam.OrderID AS ThisIsAlsoAThirtyCharColumnName
FROM hb743f2_forxmlauto_t_customers c
JOIN hb743f2_forxmlauto_t_orders ThisIsAThirtyCharacterAliasNam
  ON c.CustomerID = ThisIsAThirtyCharacterAliasNam.CustomerID
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
GO


-- 18.8 Multiple long column names from different tables
SELECT c.CustomerID,
       t.ThisIsAnExtremelyLongColumnNameThatGoesOnAndOnToTestTheLimitsOfNameLength,
       t.AnotherVeryLongColumnNameThatExceedsSixtyThreeCharactersForTesting
FROM hb743f2_forxmlauto_t_customers c
CROSS JOIN hb743f2_forxmlauto_t_longnames t
WHERE c.CustomerID = 'ALFKI' AND t.ShortCol = 100
FOR XML AUTO;
GO


-- 18.9 Long column name with ELEMENTS XSINIL
SELECT t.ThisIsAnExtremelyLongColumnNameThatGoesOnAndOnToTestTheLimitsOfNameLength,
       t.ShortCol
FROM hb743f2_forxmlauto_t_longnames t
FOR XML AUTO, ELEMENTS XSINIL;
GO



-- ============================================
-- SECTION 19: Quoted Identifiers and Special Characters in Names
-- ============================================
-- 19.1 Table name with comma — with alias
SELECT t.ID, t.Val
FROM [forxmlauto_t_comma,table] t
FOR XML AUTO;
GO


-- 19.2 Table name with comma — without alias
SELECT ID, Val
FROM [forxmlauto_t_comma,table]
FOR XML AUTO;
GO


-- 19.3 Table name with dot — with alias
SELECT t.ID, t.Val
FROM [forxmlauto_t_dot.table] t
FOR XML AUTO;
GO


-- 19.4 Table name with dot — without alias
SELECT ID, Val
FROM [forxmlauto_t_dot.table]
FOR XML AUTO;
GO


-- 19.5 Column name with comma
SELECT q.[col,one], q.[col,two]
FROM hb743f2_forxmlauto_t_comma_cols q
FOR XML AUTO;
GO


-- 19.6 Column name with dot
SELECT q.[col.one], q.[col.two]
FROM hb743f2_forxmlauto_t_dot_cols q
FOR XML AUTO;
GO


-- 19.7 Column name with space
SELECT q.[first name], q.[last name]
FROM hb743f2_forxmlauto_t_space_cols q
FOR XML AUTO;
GO


-- 19.8 Table and column both with special characters
SELECT t.[col.one], t.[val,two]
FROM [forxmlauto_t_mixed,special.table] t
FOR XML AUTO;
GO


-- 19.9 Two tables with special characters — nesting
SELECT p.ID, p.Val, c.[col,one], c.[col,two]
FROM [forxmlauto_t_comma,table] p
JOIN hb743f2_forxmlauto_t_comma_cols c ON p.ID = c.[col,one]
FOR XML AUTO;
GO


-- 19.10 Special characters with ELEMENTS
SELECT q.[col,one], q.[col.two]
FROM hb743f2_forxmlauto_t_dot_cols q
WHERE q.[col.one] = 1
FOR XML AUTO, ELEMENTS;
GO



-- 19.11 Special characters with ELEMENTS XSINIL
SELECT q.[col,one], q.[col,two]
FROM hb743f2_forxmlauto_t_comma_cols q
WHERE q.[col,one] = 2
FOR XML AUTO, ELEMENTS XSINIL;
GO


-- 19.12 Special characters with ROOT
SELECT q.[col.one], q.[col.two]
FROM hb743f2_forxmlauto_t_dot_cols q
FOR XML AUTO, ROOT('Data');
GO

-- 19.13 Identifier containing literal _x002E_ (tests double-escaping)
SELECT * FROM [_x002E_tbl] FOR XML AUTO;
GO

-- 19.14 Column name containing literal _x002E_ (tests double-escaping at column level)
SELECT id, [a_x002E_b] FROM forxmlauto_t_x002E_col FOR XML AUTO;
GO

-- 19.15 Column name containing literal _x002E_ — ELEMENTS mode
SELECT id, [a_x002E_b] FROM forxmlauto_t_x002E_col FOR XML AUTO, ELEMENTS;
GO


-- ============================================
-- SECTION 20: Transaction Boundary
-- ============================================
-- 20.1 FOR XML AUTO inside explicit transaction
BEGIN TRAN;
SELECT c.CustomerID, c.CompanyName
FROM hb743f2_forxmlauto_t_customers c
WHERE c.CustomerID = 'ALFKI'
FOR XML AUTO;
COMMIT;
GO



-- ============================================
-- SECTION 21: NAMEDTUPLESTORE (Triggers with INSERTED/DELETED)
-- ============================================
-- 21.1 FOR XML AUTO with INSERTED in AFTER INSERT trigger
INSERT INTO forxmlauto_t_trigger_test VALUES (1, 'Alice', 100);
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.2 FOR XML AUTO with INSERTED — multiple rows
INSERT INTO forxmlauto_t_trigger_test VALUES (2, 'Bob', 200), (3, 'Charlie', 300);
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.3 FOR XML AUTO with DELETED in AFTER DELETE trigger
DELETE FROM forxmlauto_t_trigger_test WHERE ID = 1;
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.4 FOR XML AUTO with DELETED — multiple rows
DELETE FROM forxmlauto_t_trigger_test WHERE ID IN (2, 3);
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.5 FOR XML AUTO with INSERTED and column subset
DISABLE TRIGGER forxmlauto_trg_insert ON forxmlauto_t_trigger_test;
GO
ENABLE TRIGGER forxmlauto_trg_insert_subset ON forxmlauto_t_trigger_test;
GO

INSERT INTO forxmlauto_t_trigger_test VALUES (4, 'Diana', 400);
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.6 FOR XML AUTO with INSERTED joined with base table
DISABLE TRIGGER forxmlauto_trg_insert_subset ON forxmlauto_t_trigger_test;
GO
ENABLE TRIGGER forxmlauto_trg_insert_join ON forxmlauto_t_trigger_test;
GO

INSERT INTO forxmlauto_t_trigger_test VALUES (5, 'Eve', 500);
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.7 FOR XML AUTO with UPDATE trigger (both inserted and deleted)
DISABLE TRIGGER forxmlauto_trg_insert_join ON forxmlauto_t_trigger_test;
GO
DISABLE TRIGGER forxmlauto_trg_delete ON forxmlauto_t_trigger_test;
GO
ENABLE TRIGGER forxmlauto_trg_update_both ON forxmlauto_t_trigger_test;
GO

UPDATE forxmlauto_t_trigger_test SET Value = 999 WHERE ID = 4;
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.8 FOR XML AUTO with inserted JOIN deleted in UPDATE trigger (nesting behavior)
DISABLE TRIGGER forxmlauto_trg_update_both ON forxmlauto_t_trigger_test;
GO
ENABLE TRIGGER forxmlauto_trg_update_join ON forxmlauto_t_trigger_test;
GO

UPDATE forxmlauto_t_trigger_test SET Value = 888, Name = 'Updated' WHERE ID = 5;
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.9 FOR XML AUTO with NULL values in transition table columns
DISABLE TRIGGER forxmlauto_trg_update_join ON forxmlauto_t_trigger_test;
GO
ENABLE TRIGGER forxmlauto_trg_insert_null ON forxmlauto_t_trigger_test;
GO

INSERT INTO forxmlauto_t_trigger_test VALUES (6, NULL, NULL);
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO

-- 21.10 FOR XML AUTO with DELETED joined with base table
DISABLE TRIGGER forxmlauto_trg_insert_null ON forxmlauto_t_trigger_test;
GO
ENABLE TRIGGER forxmlauto_trg_delete_join ON forxmlauto_t_trigger_test;
GO

DELETE FROM forxmlauto_t_trigger_test WHERE ID = 6;
GO

SELECT ResultXml FROM forxmlauto_t_trigger_xml_result;
GO

DELETE FROM forxmlauto_t_trigger_xml_result;
GO


-- ============================================
-- SECTION 22: Recursive CTE fallback alias with trigger transition tables
-- ============================================
-- 22.1 Recursive CTE joined with base table (RTE_RELATION as fallback alias)
ENABLE TRIGGER forxmlauto_trg_rcte_base_only ON forxmlauto_t_rcte;
GO

INSERT INTO forxmlauto_t_rcte VALUES (1, NULL, 'New');
GO

SELECT result_xml FROM forxmlauto_t_rcte_result;
GO

DELETE FROM forxmlauto_t_rcte_result;
DELETE FROM forxmlauto_t_rcte WHERE val = 'New';
GO

DISABLE TRIGGER forxmlauto_trg_rcte_base_only ON forxmlauto_t_rcte;
GO

-- 22.2 Recursive CTE joined with inserted only (RTE_NAMEDTUPLESTORE as fallback alias)
ENABLE TRIGGER forxmlauto_trg_rcte_ins_only ON forxmlauto_t_rcte;
GO

INSERT INTO forxmlauto_t_rcte VALUES (1, NULL, 'New');
GO

SELECT result_xml FROM forxmlauto_t_rcte_result;
GO

DELETE FROM forxmlauto_t_rcte_result;
DELETE FROM forxmlauto_t_rcte WHERE val = 'New';
GO

DISABLE TRIGGER forxmlauto_trg_rcte_ins_only ON forxmlauto_t_rcte;
GO

-- 22.3 Recursive CTE with base table FIRST, then inserted
ENABLE TRIGGER forxmlauto_trg_rcte_base_first ON forxmlauto_t_rcte;
GO

INSERT INTO forxmlauto_t_rcte VALUES (1, NULL, 'New');
GO

SELECT result_xml FROM forxmlauto_t_rcte_result;
GO

DELETE FROM forxmlauto_t_rcte_result;
DELETE FROM forxmlauto_t_rcte WHERE val = 'New';
GO

DISABLE TRIGGER forxmlauto_trg_rcte_base_first ON forxmlauto_t_rcte;
GO

-- 22.4 Recursive CTE with inserted FIRST, then base table
ENABLE TRIGGER forxmlauto_trg_rcte_ins_first ON forxmlauto_t_rcte;
GO

INSERT INTO forxmlauto_t_rcte VALUES (1, NULL, 'New');
GO

SELECT result_xml FROM forxmlauto_t_rcte_result;
GO

DELETE FROM forxmlauto_t_rcte_result;
DELETE FROM forxmlauto_t_rcte WHERE val = 'New';
GO

DISABLE TRIGGER forxmlauto_trg_rcte_ins_first ON forxmlauto_t_rcte;
GO


-- ============================================
-- SECTION 23: XML-typed column (no default btree equality operator)
-- ============================================
-- 23.1 xml column as the only outer-level column
SELECT p.Doc, c.ChildName
FROM hb743f2_forxmlauto_t_xmlcol_parent p
JOIN hb743f2_forxmlauto_t_xmlcol_child c ON c.ParentID = p.ParentID
ORDER BY p.ParentID, c.ChildID
FOR XML AUTO;
GO

-- 23.2 outer level keyed on ParentID with the xml column alongside
SELECT p.ParentID, p.Doc, c.ChildName
FROM hb743f2_forxmlauto_t_xmlcol_parent p
JOIN hb743f2_forxmlauto_t_xmlcol_child c ON c.ParentID = p.ParentID
ORDER BY p.ParentID, c.ChildID
FOR XML AUTO;
GO

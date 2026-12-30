-- ============================================
-- WITH XMLNAMESPACES + FOR XML (RAW, PATH, AUTO)
--
-- Scope: WITH XMLNAMESPACES declares prefix-to-URI mappings for one
-- statement. T-SQL emits xmlns:prefix="uri" attributes on the appropriate
-- elements:
--   - FOR XML RAW: on each row element
--   - FOR XML PATH: on the outermost row element
--   - FOR XML AUTO: on the outermost (table-named) element
-- DEFAULT 'uri' emits xmlns="uri" 
-- ============================================

-- ============================================
-- SECTION 1: FOR XML RAW
-- ============================================

-- 1.1 Basic single-prefix RAW with no prefix used in row/cols
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW;
GO

-- 1.2 RAW with named row, no prefix in row/cols
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Emp');
GO

-- 1.3 RAW with prefixed row name, no prefix in cols
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp');
GO

-- 1.4 RAW with prefixed column aliases
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp');
GO

-- 1.5 Multiple prefixes, each used in different columns
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1, 'http://example.com/ns2' AS ns2)
SELECT EmpID AS [ns1:ID], EmpName AS [ns2:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp');
GO

-- 1.6 DEFAULT namespace
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW;
GO

-- 1.7 DEFAULT + prefix combined
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default', 'http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp');
GO

-- 1.8 RAW + ELEMENTS
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp'), ELEMENTS;
GO

-- 1.9 RAW + ELEMENTS XSINIL with NULL value
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name], Dept AS [ns1:Dept]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3 FOR XML RAW('ns1:Emp'), ELEMENTS XSINIL;
GO

-- 1.10 RAW + ELEMENTS ABSENT (NULLs dropped)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name], Dept AS [ns1:Dept]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3 FOR XML RAW('ns1:Emp'), ELEMENTS ABSENT;
GO

-- 1.11 RAW + ROOT (unprefixed root)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp'), ROOT('Doc');
GO

-- 1.12 RAW + ROOT (prefixed root)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp'), ROOT('ns1:Doc');
GO

-- 1.13 RAW + TYPE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp'), TYPE;
GO

-- 1.14 RAW + ROOT + TYPE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp'), ROOT('ns1:Doc'), TYPE;
GO

-- 1.15 RAW multi-row with namespaces
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees FOR XML RAW('ns1:Emp');
GO

-- 1.16 RAW with view as the source
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_view1 WHERE EmpID = 1 FOR XML RAW('ns1:Emp');
GO

-- 1.17 RAW with computed expression and prefixed alias
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID + 100 AS [ns1:OffsetID], UPPER(EmpName) AS [ns1:UpperName]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('ns1:Emp');
GO

-- ============================================
-- SECTION 2: FOR XML PATH
-- ============================================

-- 2.1 PATH with prefix on row and column elements
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH('ns1:Emp');
GO

-- 2.2 PATH default row name with prefix on cols only
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH;
GO

-- 2.3 PATH with attribute-centric prefix (@)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [@ns1:id], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH('ns1:Emp');
GO

-- 2.4 PATH + ROOT prefixed
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH('ns1:Emp'), ROOT('ns1:Doc');
GO

-- 2.5 PATH + ELEMENTS XSINIL with NULL
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name], Dept AS [ns1:Dept]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3 FOR XML PATH('ns1:Emp'), ELEMENTS XSINIL;
GO

-- 2.6 PATH + DEFAULT namespace
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
SELECT EmpID AS ID, EmpName AS Name
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH('Emp');
GO

-- 2.7 PATH + DEFAULT + prefix
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default', 'http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH('ns1:Emp');
GO

-- 2.8 PATH + multiple prefixes
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1, 'http://example.com/ns2' AS ns2)
SELECT EmpID AS [ns1:ID], EmpName AS [ns2:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML PATH('ns1:Emp');
GO

-- 2.9 PATH + ROOT + TYPE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('ns1:Emp'), ROOT('ns1:Doc'), TYPE;
GO

-- 2.10 PATH multi-row
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees FOR XML PATH('ns1:Emp');
GO

-- ============================================
-- SECTION 3: FOR XML AUTO
-- ============================================

-- 3.1 AUTO with prefixed table name
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML AUTO;
GO

-- 3.2 AUTO + ELEMENTS
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML AUTO, ELEMENTS;
GO

-- 3.3 AUTO + ROOT
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML AUTO, ROOT('Doc');
GO

-- 3.4 AUTO + DEFAULT + prefix
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default', 'http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML AUTO;
GO

-- 3.5 AUTO + TYPE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML AUTO, TYPE;
GO

-- 3.6 AUTO + ELEMENTS XSINIL + NULL row
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName, hcc2a85_forxml_ns_employees.Dept
FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3 FOR XML AUTO, ELEMENTS XSINIL;
GO

-- 3.7 AUTO multi-row
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT hcc2a85_forxml_ns_employees.EmpID, hcc2a85_forxml_ns_employees.EmpName
FROM hcc2a85_forxml_ns_employees FOR XML AUTO;
GO

-- 3.8 AUTO with JOIN (parent-child nesting)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, o.OrderID, o.Amount
FROM hcc2a85_forxml_ns_employees e
JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID, o.OrderID
FOR XML AUTO;
GO

-- 3.9 AUTO with JOIN + ELEMENTS
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, o.OrderID, o.Amount
FROM hcc2a85_forxml_ns_employees e
JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID, o.OrderID
FOR XML AUTO, ELEMENTS;
GO

-- 3.10 AUTO with JOIN + ROOT
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, o.OrderID, o.Amount
FROM hcc2a85_forxml_ns_employees e
JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID, o.OrderID
FOR XML AUTO, ROOT('Doc');
GO

-- 3.11 AUTO with LEFT JOIN, NULL children
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, o.OrderID, o.Amount
FROM hcc2a85_forxml_ns_employees e
LEFT JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID
FOR XML AUTO;
GO

-- 3.12 AUTO with CTE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
ActiveEmps AS (SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE Dept IS NOT NULL)
SELECT a.EmpID, a.EmpName
FROM ActiveEmps a
FOR XML AUTO;
GO

-- 3.13 AUTO with subquery in FROM
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT sub.EmpID, sub.EmpName
FROM (SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID <= 2) sub
FOR XML AUTO;
GO

-- 3.14 AUTO multi-table JOIN with ELEMENTS XSINIL
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, e.Dept, o.OrderID, o.Amount
FROM hcc2a85_forxml_ns_employees e
LEFT JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID, o.OrderID
FOR XML AUTO, ELEMENTS XSINIL;
GO

-- 3.15 AUTO + DEFAULT ns + JOIN
WITH XMLNAMESPACES(DEFAULT 'http://default.com', 'http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, o.OrderID
FROM hcc2a85_forxml_ns_employees e
JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID
FOR XML AUTO;
GO

-- 3.16 AUTO with JOIN + TYPE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID, e.EmpName, o.OrderID
FROM hcc2a85_forxml_ns_employees e
JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID
FOR XML AUTO, TYPE;
GO

-- ============================================
-- SECTION 4: Validation / Error cases
-- ============================================

-- 4.1 Duplicate prefix declaration
WITH XMLNAMESPACES('http://example.com/u1' AS ns1, 'http://example.com/u2' AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW('ns1:Row');
GO

-- 4.2 Multiple DEFAULT declarations
WITH XMLNAMESPACES(DEFAULT 'http://a', DEFAULT 'http://b')
SELECT 1 AS a FOR XML RAW;
GO

-- 4.3 Reserved 'xmlns' prefix
WITH XMLNAMESPACES('http://example.com' AS xmlns)
SELECT 1 AS [xmlns:a] FOR XML RAW;
GO

-- 4.4 Empty URI
WITH XMLNAMESPACES('' AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW;
GO

-- 4.5 Reserved 'xml' prefix re-bound to wrong URI
WITH XMLNAMESPACES('http://wrong.uri' AS xml)
SELECT 1 AS [xml:a] FOR XML RAW;
GO

-- 4.6 The XML namespace URI bound to a non-xml prefix
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS notxml)
SELECT 1 AS a FOR XML RAW;
GO

-- 4.7 xsi prefix bound to xsi URI without XSINIL — alias should resolve
WITH XMLNAMESPACES('http://www.w3.org/2001/XMLSchema-instance' AS xsi)
SELECT 1 AS [xsi:a] FOR XML RAW;
GO

-- 4.8 xsi prefix bound to xsi URI with XSINIL — must not duplicate xmlns:xsi
WITH XMLNAMESPACES('http://www.w3.org/2001/XMLSchema-instance' AS xsi)
SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL;
GO

-- ============================================
-- SECTION 5: CTE / subquery combinations
-- ============================================

-- 5.1 WITH XMLNAMESPACES followed by CTE (must come before CTE)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
ns_cte AS (SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM ns_cte FOR XML RAW('ns1:Emp');
GO

-- 5.2 Outer query with subquery that doesn't use namespaces
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM (SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1) sub
FOR XML RAW('ns1:Emp');
GO

-- ============================================
-- SECTION 6: Mixed scalar types
-- ============================================

-- 6.1 numeric columns
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT OrderID AS [ns1:ID], Amount AS [ns1:Amt]
FROM hcc2a85_forxml_ns_orders WHERE OrderID = 101 FOR XML RAW('ns1:Order');
GO

-- 6.2 NULL numeric with XSINIL
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT OrderID AS [ns1:ID], Amount AS [ns1:Amt]
FROM hcc2a85_forxml_ns_orders WHERE OrderID = 103 FOR XML RAW('ns1:Order'), ELEMENTS XSINIL;
GO

-- ============================================
-- SECTION 7: All-NULL rows with XSINIL + namespaces
-- ============================================

-- 7.1 RAW
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT a AS [ns1:a], b AS [ns1:b] FROM hcc2a85_forxml_ns_nullable WHERE a IS NULL AND b IS NULL
FOR XML RAW('ns1:Row'), ELEMENTS XSINIL;
GO

-- 7.2 PATH
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT a AS [ns1:a], b AS [ns1:b] FROM hcc2a85_forxml_ns_nullable WHERE a IS NULL AND b IS NULL
FOR XML PATH('ns1:Row'), ELEMENTS XSINIL;
GO

-- ============================================
-- SECTION 8: View-based queries
-- ============================================

-- 8.1 SELECT FROM view with RAW
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT a AS [ns1:a], b AS [ns1:b] FROM hcc2a85_forxml_ns_view2 FOR XML RAW('ns1:Row');
GO

-- 8.2 SELECT FROM view with PATH
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT a AS [ns1:a], b AS [ns1:b] FROM hcc2a85_forxml_ns_view2 FOR XML PATH('ns1:Row');
GO

-- ============================================
-- SECTION 9: Special characters / unicode in URIs and values
-- ============================================

-- 9.1 URI with hash and percent characters
WITH XMLNAMESPACES('http://example.com/path#section%20path' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO

-- 9.1b URI with ampersand (must be XML-escaped to &amp; in attribute value)
WITH XMLNAMESPACES('http://example.com/path?q=v&more' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO

-- 9.1c URI with less-than (must be XML-escaped)
WITH XMLNAMESPACES('http://example.com/<x>' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO

-- 9.1d URI with a single quote, written doubled in the literal. The doubling is
-- source syntax and must not reach the output: the array literal has to re-double
-- it for the PostgreSQL string literal it sits in, while the xmlns declaration
-- needs the bare character.
WITH XMLNAMESPACES('http://example.com/it''s' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO
-- 9.1e Same in PATH mode
WITH XMLNAMESPACES('http://example.com/it''s' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('ns1:Emp');
GO
-- 9.1f Same as a DEFAULT declaration
WITH XMLNAMESPACES(DEFAULT 'http://example.com/it''s')
SELECT EmpID AS ID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('Emp');
GO
-- 9.1g URI with a backslash. The array literal backslash-escapes it, otherwise
-- the array parser drops it.
WITH XMLNAMESPACES('http://example.com/a\b' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO
-- 9.1h URI with a double quote: backslash-escaped for the array literal, emitted
-- as &quot; in the attribute value
WITH XMLNAMESPACES('http://example.com/a"b' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO
-- 9.1i A URI shaped like an attempt to break out of the generated SQL. The
-- array literal is spliced into the rewritten statement inside a single-quoted
-- PostgreSQL literal, so the quote has to be doubled on the way in. If it were
-- not, the rest of the URI would be parsed as SQL instead of being data. It has
-- to come back out as an ordinary xmlns value.
WITH XMLNAMESPACES('a'')||pg_sleep(10)||(''b' AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
-- 9.1j The same idea against both escaping layers at once: the double quote and
-- brace close the array element, the quote closes the enclosing literal, and the
-- trailing comment marker would swallow what follows.
WITH XMLNAMESPACES('a"}}''::_text, pg_sleep(10)) --' AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
-- 9.1k Same payload with QUOTED_IDENTIFIER OFF, where a double-quoted literal
-- may hold an undoubled quote. The URI is kept as text and never runs as SQL.
-- T-SQL returns <Row xmlns:ns1="a')||pg_sleep(10)||('b" ns1:a="1"/>
SET QUOTED_IDENTIFIER OFF;
GO
WITH XMLNAMESPACES("a')||pg_sleep(10)||('b" AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
SET QUOTED_IDENTIFIER ON;
GO
-- 9.2 Long URI
WITH XMLNAMESPACES('http://example.com/very/long/path/with/many/segments/that/goes/on/and/on/for/testing/purposes/only' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO

-- ============================================
-- SECTION 10: Different data types
-- ============================================

-- 10.1 RAW with all data types prefixed
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT IntCol AS [ns1:Int], VarcharCol AS [ns1:Str], BitCol AS [ns1:Bit],
       DecimalCol AS [ns1:Dec], DateCol AS [ns1:Dt]
FROM hcc2a85_forxml_ns_types WHERE IntCol = 100 FOR XML RAW('ns1:Row');
GO

-- 10.2 PATH with all data types and ELEMENTS XSINIL on NULL row
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT IntCol AS [ns1:Int], VarcharCol AS [ns1:Str], BitCol AS [ns1:Bit]
FROM hcc2a85_forxml_ns_types WHERE IntCol IS NULL AND VarcharCol IS NULL
FOR XML PATH('ns1:Row'), ELEMENTS XSINIL;
GO

-- ============================================
-- SECTION 11: Special characters in values
-- ============================================

-- 11.1 Ampersand, less-than, quotes — RAW
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT ID AS [ns1:ID], Value AS [ns1:Value]
FROM hcc2a85_forxml_ns_special FOR XML RAW('ns1:Row');
GO

-- 11.2 Embedded XML markup — PATH
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT ID AS [ns1:ID], Value AS [ns1:Value]
FROM hcc2a85_forxml_ns_special WHERE ID = 4 FOR XML PATH('ns1:Row');
GO

-- ============================================
-- SECTION 12: Unicode/multibyte values
-- ============================================

-- 12.1 Multibyte values in column with prefixed alias
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT ID AS [ns1:ID], Name AS [ns1:Name]
FROM hcc2a85_forxml_ns_unicode FOR XML RAW('ns1:Row');
GO

-- 12.2 Multibyte values with PATH ELEMENTS
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT ID AS [ns1:ID], Name AS [ns1:Name]
FROM hcc2a85_forxml_ns_unicode FOR XML PATH('ns1:Row'), ELEMENTS;
GO

-- ============================================
-- SECTION 13: ORDER BY / TOP / GROUP BY
-- ============================================

-- 13.1 ORDER BY prefixed alias
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees ORDER BY EmpID DESC FOR XML RAW('ns1:Emp');
GO

-- 13.2 TOP with namespaces
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT TOP 2 EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees ORDER BY EmpID FOR XML RAW('ns1:Emp');
GO

-- 13.3 GROUP BY with COUNT and namespace
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT Dept AS [ns1:Dept], COUNT(*) AS [ns1:N]
FROM hcc2a85_forxml_ns_employees GROUP BY Dept ORDER BY Dept FOR XML RAW('ns1:Group');
GO

-- ============================================
-- SECTION 14: WHERE clause variations
-- ============================================

-- 14.1 WHERE with IN
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpID IN (1, 3) FOR XML RAW('ns1:Emp');
GO

-- 14.2 WHERE with LIKE
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE EmpName LIKE 'A%' FOR XML RAW('ns1:Emp');
GO

-- 14.3 WHERE with IS NULL
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
FROM hcc2a85_forxml_ns_employees WHERE Dept IS NULL FOR XML RAW('ns1:Emp');
GO

-- ============================================
-- SECTION 15: UNION queries
-- ============================================

-- 15.1 UNION ALL with namespaces
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
UNION ALL
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
FOR XML RAW('ns1:Emp');
GO

-- 15.2 UNION (distinct) with namespaces
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
UNION
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp');
GO

-- ============================================
-- SECTION 16: Subqueries (correlated, in SELECT list)
-- ============================================

-- 16.1 Scalar subquery in SELECT list
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID AS [ns1:ID],
       (SELECT COUNT(*) FROM hcc2a85_forxml_ns_orders o WHERE o.EmpID = e.EmpID) AS [ns1:OrderCount]
FROM hcc2a85_forxml_ns_employees e WHERE e.EmpID <= 2 FOR XML RAW('ns1:Emp');
GO

-- 16.2 Subquery FOR XML returning XML inline (no TYPE — string concatenation)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID AS [ns1:ID], e.EmpName AS [ns1:Name],
       (SELECT TOP 1 o.OrderID FROM hcc2a85_forxml_ns_orders o WHERE o.EmpID = e.EmpID ORDER BY o.OrderID) AS [ns1:FirstOrderID]
FROM hcc2a85_forxml_ns_employees e WHERE e.EmpID = 1
FOR XML RAW('ns1:Emp');
GO

-- ============================================
-- SECTION 17: SELECT INTO variable / SET assignment
-- ============================================

-- 17.1 SELECT INTO @var with namespaces
DECLARE @x XML;
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT @x = (SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
             FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
             FOR XML RAW('ns1:Emp'), TYPE);
SELECT @x;
GO

-- 17.2 NVARCHAR variable with namespaces
DECLARE @s NVARCHAR(MAX);
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT @s = (SELECT EmpID AS [ns1:ID]
             FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
             FOR XML RAW('ns1:Emp'));
SELECT @s;
GO

-- ============================================
-- SECTION 18: XML methods on FOR XML result
-- ============================================

-- 18.1 .query() on FOR XML TYPE result
DECLARE @x XML;
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT @x = (SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
             FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
             FOR XML RAW('ns1:Emp'), TYPE);
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT @x.query('/ns1:Emp');
GO

-- 18.2 .value() on FOR XML TYPE result
DECLARE @x XML;
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT @x = (SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name]
             FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
             FOR XML PATH('ns1:Emp'), TYPE);
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT @x.value('(/ns1:Emp/ns1:Name)[1]', 'varchar(50)');
GO

-- ============================================
-- SECTION 19: JOIN queries with namespaces (extended)
-- ============================================

-- 19.1 INNER JOIN with prefixed columns from both tables — RAW
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID AS [ns1:EmpID], e.EmpName AS [ns1:EmpName],
       o.OrderID AS [ns1:OrderID], o.Amount AS [ns1:Amount]
FROM hcc2a85_forxml_ns_employees e
JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID, o.OrderID FOR XML RAW('ns1:Row');
GO

-- 19.2 LEFT JOIN PATH with ELEMENTS XSINIL
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID AS [ns1:EmpID], o.OrderID AS [ns1:OrderID]
FROM hcc2a85_forxml_ns_employees e
LEFT JOIN hcc2a85_forxml_ns_orders o ON e.EmpID = o.EmpID
ORDER BY e.EmpID FOR XML PATH('ns1:Row'), ELEMENTS XSINIL;
GO

-- ============================================
-- SECTION 20: Custom row element name variations
-- ============================================

-- 20.1 RAW name with hyphens (NCName allows '-')
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp-Record');
GO

-- 20.2 RAW name with underscores
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('ns1:Emp_Record');
GO

-- 20.3 PATH long element name
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('ns1:VeryLongElementNameUsedToTestBoundaryConditions');
GO

-- ============================================
-- SECTION 21: Empty result set
-- ============================================

-- 21.1 RAW with no rows returned
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 999
FOR XML RAW('ns1:Emp');
GO

-- 21.2 PATH with no rows + ROOT
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 999
FOR XML PATH('ns1:Emp'), ROOT('ns1:Doc');
GO

-- ============================================
-- SECTION 22: Undeclared prefix in column alias (colon restoration)
-- ============================================

-- 22.1 RAW attribute mode - undeclared prefix
SELECT 1 AS [ns:a] FOR XML RAW;
GO

-- 22.2 RAW ELEMENTS mode - undeclared prefix
SELECT 1 AS [ns:a] FOR XML RAW, ELEMENTS;
GO
-- ============================================
-- SECTION 23: Invalid prefix character validation in WITH XMLNAMESPACES
-- ============================================

-- 23.1 Special character in prefix - errors
WITH XMLNAMESPACES('http://test.com' AS [n@s1]) SELECT 'val' AS x FOR XML RAW;
GO

-- 23.2 Numeric first character - errors
WITH XMLNAMESPACES('http://test.com' AS [1ns]) SELECT 'val' AS x FOR XML RAW;
GO

-- 23.3 Hyphen first character - errors
WITH XMLNAMESPACES('http://test.com' AS [-ns]) SELECT 'val' AS x FOR XML RAW;
GO

-- 23.4 Hyphen mid-prefix - valid, passes
WITH XMLNAMESPACES('http://test.com' AS [n-s1]) SELECT 'val' AS x FOR XML RAW;
GO

-- 23.5 Digit mid-prefix - valid, passes
WITH XMLNAMESPACES('http://test.com' AS [ns123]) SELECT 'val' AS x FOR XML RAW;
GO

-- ============================================
-- SECTION 24: ns_decls_has_xsi must not false-match a URI substring
-- ============================================

-- 24.1 Declared URI contains "xmlns:xsi=" substring, with ELEMENTS XSINIL.
WITH XMLNAMESPACES('http://x/?xmlns:xsi=fake' AS n)
SELECT 1 AS a, CAST(NULL AS VARCHAR(10)) AS b
FOR XML RAW, ELEMENTS XSINIL;
GO

-- 24.2 Same false-match guard in PATH mode
WITH XMLNAMESPACES('http://x/?xmlns:xsi=fake' AS n)
SELECT 1 AS a, CAST(NULL AS VARCHAR(10)) AS b
FOR XML PATH('Row'), ELEMENTS XSINIL;
GO
-- ============================================
-- SECTION 25: Namespace context does not leak across statement boundaries
-- The WITH XMLNAMESPACES context is per-statement. A following statement in
-- the same batch (and a statement that runs after one errored during
-- validation) must not inherit any stale namespace declaration.
-- ============================================
-- 25.1 Statement 1 declares ns1; statement 2 has no WITH XMLNAMESPACES.
-- Statement 2 must emit no xmlns:ns1 and treat its aliases as plain names.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Row');
SELECT EmpID AS ID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Row');
GO
-- 25.2 Statement 1 errors on a duplicate prefix; the clear must still run so
-- the next statement starts with empty namespace context.
WITH XMLNAMESPACES('http://a' AS ns1, 'http://b' AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
SELECT 1 AS a FOR XML RAW('Row');
GO
-- 25.3 Both propagation paths in one statement: the FOR XML decls-string path
-- (ns1 on the row/aliases) and the method array-literal path (a .value() in
-- the SELECT list using the same declared prefix). Both must resolve ns1.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID AS [ns1:ID],
       CAST('<r xmlns:ns1="http://example.com/ns1"><ns1:v>hit</ns1:v></r>' AS XML)
         .value('(/r/ns1:v)[1]', 'varchar(10)') AS [ns1:Probe]
FROM hcc2a85_forxml_ns_employees e WHERE e.EmpID = 1
FOR XML RAW('ns1:Emp');
GO
-- ============================================
-- SECTION 26: WITH XMLNAMESPACES inside a subquery is rejected
-- T-SQL allows WITH XMLNAMESPACES only as a statement-level prefix, not inside
-- a nested subquery expression. Both SQL Server and Babelfish reject this as a
-- syntax error (the error text differs between the two).
-- ============================================
-- 26.1 Outer statement declares ns1; an inner correlated subquery tries to
-- declare its own ns2. Rejected as a syntax error.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT e.EmpID AS [ns1:ID],
       (WITH XMLNAMESPACES('http://example.com/ns2' AS ns2)
        SELECT o.OrderID AS [ns2:OID]
        FROM hcc2a85_forxml_ns_orders o WHERE o.EmpID = e.EmpID
        FOR XML RAW('ns2:Ord'), TYPE) AS [ns1:Orders]
FROM hcc2a85_forxml_ns_employees e WHERE e.EmpID = 1
FOR XML RAW('ns1:Emp'), TYPE;
GO
-- 26.2 Outer statement has no namespaces; an inner subquery tries to declare
-- ns2. Rejected as a syntax error.
SELECT e.EmpID AS ID,
       (WITH XMLNAMESPACES('http://example.com/ns2' AS ns2)
        SELECT o.OrderID AS [ns2:OID]
        FROM hcc2a85_forxml_ns_orders o WHERE o.EmpID = e.EmpID
        FOR XML RAW('ns2:Ord'), TYPE) AS Orders
FROM hcc2a85_forxml_ns_employees e WHERE e.EmpID = 1
FOR XML RAW('Emp'), TYPE;
GO
-- ============================================
-- SECTION 27: DEFAULT keyword vs a prefix literally named 'default'
-- DEFAULT 'uri' declares the default namespace (empty prefix), while
-- 'uri' AS [default] declares an ordinary prefix whose name happens to be
-- "default" (bracketed because it is a reserved word). They are independent,
-- so both may appear in the same clause; only a repeat of either is an error.
-- ============================================
-- 27.1 DEFAULT and a prefix named [default] coexist: the row carries both a
-- default xmlns and an xmlns:default declaration.
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default', 'http://example.com/dflt' AS [default])
SELECT 1 AS [default:x], 2 AS y FOR XML RAW('Row');
GO
-- 27.2 Same two declarations in the opposite order
WITH XMLNAMESPACES('http://example.com/dflt' AS [default], DEFAULT 'http://example.com/default')
SELECT 1 AS [default:x], 2 AS y FOR XML RAW('Row');
GO
-- 27.3 Declaring the [default] prefix twice is a duplicate prefix error
WITH XMLNAMESPACES('http://a' AS [default], 'http://b' AS [default])
SELECT 1 AS y FOR XML RAW('Row');
GO
-- ============================================
-- SECTION 28: National-character (N'...') URI literals
-- The STRING lexer rule allows an optional N prefix, so a URI may be written
-- as N'uri'. The prefix is literal decoration and must not end up in the
-- emitted xmlns declaration.
-- ============================================
-- 28.1 DEFAULT with an N-prefixed URI
WITH XMLNAMESPACES(DEFAULT N'http://example.com/d')
SELECT 1 AS y FOR XML RAW('Row');
GO
-- 28.2 N-prefixed URI bound to a prefix
WITH XMLNAMESPACES(N'http://example.com/ns1' AS ns1)
SELECT 1 AS [ns1:y] FOR XML RAW('Row');
GO
-- 28.3 N-prefixed and plain URIs in the same clause
WITH XMLNAMESPACES(N'http://example.com/a' AS a, 'http://example.com/b' AS b)
SELECT 1 AS [a:x], 2 AS [b:y] FOR XML RAW('Row');
GO
-- 28.4 N-prefixed URI in the CTE form of the clause (WITH XMLNAMESPACES(...), cte AS ...),
-- which is a separate parse path from the statement-level form above.
WITH XMLNAMESPACES(N'http://example.com/ns1' AS ns1),
     cte AS (SELECT 1 AS a)
SELECT a AS [ns1:x] FROM cte FOR XML RAW('ns1:Row');
GO
-- ============================================
-- SECTION 29: Prefix validation for PATH attribute aliases
-- In PATH mode a leading '@' marks the column as an attribute and is not part
-- of the prefix, so the prefix that follows it is still validated.
-- ============================================
-- 29.1 Attribute alias with an undeclared prefix: missing-prefix error naming
-- the prefix without the '@', and the column name as written.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [@ns2:id] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('Emp');
GO
-- 29.2 Same shape with a declared prefix: emitted as a prefixed attribute.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [@ns1:id] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('Emp');
GO
-- ============================================
-- SECTION 30: Prefix validation for the FOR XML row name and ROOT name
-- A prefix used in RAW('ns:Row') / PATH('ns:Row') or in ROOT('ns:Doc') must be
-- declared too, and T-SQL checks these two even when the statement carries no
-- WITH XMLNAMESPACES clause at all. When more than one name is undeclared the
-- row name is reported first, then the ROOT name, then the column.
-- ============================================
-- 30.1 RAW row name with an undeclared prefix
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns1:y] FOR XML RAW('ns2:Row');
GO
-- 30.2 PATH row name with an undeclared prefix
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns1:y] FOR XML PATH('ns2:Row');
GO
-- 30.3 Prefixed row name with no WITH XMLNAMESPACES clause at all: the check is
-- not conditional on declarations being present.
SELECT 1 AS y FOR XML RAW('ns2:Row');
GO
-- 30.4 ROOT name with an undeclared prefix, row name declared
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns1:y] FOR XML RAW('ns1:Row'), ROOT('ns2:Doc');
GO
-- 30.5 AUTO mode has no row name of its own, so ROOT is the only name to check
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML AUTO, ROOT('ns2:Doc');
GO
-- 30.6 A DEFAULT declaration binds no prefix, so a prefixed row name is still
-- undeclared.
WITH XMLNAMESPACES(DEFAULT 'http://example.com/d')
SELECT 1 AS y FOR XML RAW('ns2:Row');
GO
-- 30.7 Row name and ROOT name both undeclared: row name is reported
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns1:y] FOR XML RAW('ns2:Row'), ROOT('ns3:Doc');
GO
-- 30.8 Column alias and ROOT name both undeclared: ROOT name is reported
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns3:y] FOR XML RAW('ns1:Row'), ROOT('ns2:Doc');
GO
-- 30.9 Row name and column alias both undeclared: row name is reported
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns3:y] FOR XML RAW('ns2:Row');
GO
-- ============================================
-- SECTION 31: FOR XML with namespaces inside a stored procedure body
-- A routine body is walked twice: once as part of the CREATE statement's own
-- tree, where the body's WITH XMLNAMESPACES clause has not been processed yet,
-- and again when the body is parsed on its own with the declarations in place.
-- Prefix validation has to be left to the second walk, otherwise every prefix
-- in a routine body looks undeclared and the CREATE is rejected.
-- ============================================
-- 31.1 Prefixed row name, ROOT name and column alias in a procedure body
CREATE PROCEDURE hcc2a85_forxml_ns_proc1 AS
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT 1 AS [ns1:a] FOR XML RAW('ns1:Row'), ROOT('ns1:Doc');
GO
EXEC hcc2a85_forxml_ns_proc1;
GO
-- 31.2 Same in PATH mode, which validates aliases unconditionally
CREATE PROCEDURE hcc2a85_forxml_ns_proc2 AS
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT 1 AS [ns1:a] FOR XML PATH('ns1:Row');
GO
EXEC hcc2a85_forxml_ns_proc2;
GO
-- 31.3 A genuinely undeclared prefix in a procedure body is still rejected, so
-- the validation is deferred rather than dropped. T-SQL defers this one further
-- and only reports it when the procedure runs (BABEL-7267).
CREATE PROCEDURE hcc2a85_forxml_ns_proc3 AS
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT 1 AS [ns1:a] FOR XML RAW('ns2:Row');
GO
-- 31.4 Undeclared column alias in a procedure body is still rejected
CREATE PROCEDURE hcc2a85_forxml_ns_proc4 AS
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT 1 AS [ns2:a] FOR XML PATH('ns1:Row');
GO
-- 31.5 A failed validation must not leave rewrite fragments behind. Those are
-- keyed by position in the failed statement, and a CREATE PROCEDURE that
-- followed would apply them against its own body text and fail to mutate.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT 1 AS [ns1:a] FOR XML RAW('ns2:Row');
GO
CREATE PROCEDURE hcc2a85_forxml_ns_proc5 AS
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT 1 AS [ns1:a] FOR XML RAW('ns1:Row'), ROOT('ns1:Doc');
GO
EXEC hcc2a85_forxml_ns_proc5;
GO
DROP PROCEDURE hcc2a85_forxml_ns_proc1;
GO
DROP PROCEDURE hcc2a85_forxml_ns_proc2;
GO
DROP PROCEDURE hcc2a85_forxml_ns_proc5;
GO
-- 31.6 A body that declares nothing never gets the second walk, so the prefix
-- has to be reported on the first one. Deferring unconditionally would accept
-- this CREATE and leave the function emitting a prefixed name with no matching
-- xmlns declaration.
CREATE FUNCTION hcc2a85_forxml_ns_fn1() RETURNS XML AS
BEGIN
  RETURN (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
          FOR XML RAW('ns1:Emp'), TYPE);
END;
GO
-- 31.7 The same body with the declaration in place is still accepted, so the
-- case above did not turn into a rejection of declared prefixes in a function
-- body. T-SQL creates this function as well but reports the prefix as missing
-- when it runs: its clause does not reach a FOR XML nested in an assignment
-- inside a function body, while the same shape resolves in a procedure body, at
-- batch level and in an inline table function.
CREATE FUNCTION hcc2a85_forxml_ns_fn2() RETURNS XML AS
BEGIN
  DECLARE @r XML;
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT @r = (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
               FOR XML RAW('ns1:Emp'), TYPE);
  RETURN @r;
END;
GO
SELECT dbo.hcc2a85_forxml_ns_fn2();
GO
DROP FUNCTION hcc2a85_forxml_ns_fn2;
GO
-- 31.8 A procedure body with no declaration is reported the same way
CREATE PROCEDURE hcc2a85_forxml_ns_proc6 AS
  SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
  FOR XML RAW('ns1:Emp');
GO
-- ============================================
-- SECTION 32: The CTE form of the clause (WITH XMLNAMESPACES(...), cte AS ...)
-- This form is a different grammar rule from the statement form and is handled
-- by a different listener, so it strips the clause from the emitted SQL through
-- its own rewrite fragment. These cases cover the shapes where the strip and
-- the namespace context have to hold independently of each other: extra CTEs
-- between the clause and the query, the prefix used only inside a CTE body, and
-- a statement with no FOR XML or XML method at all, where the strip still has
-- to happen or the emitted SQL keeps a clause PostgreSQL cannot parse.
-- SECTION 5.1 covers the plain single-CTE case.
-- ============================================
-- 32.1 Several CTEs between the clause and the query using the prefix
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
     c1 AS (SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1),
     c2 AS (SELECT EmpID FROM c1)
SELECT EmpID AS [ns1:ID] FROM c2 FOR XML RAW('ns1:Emp');
GO
-- 32.2 Prefix used only inside the CTE body, on a FOR XML of its own, with no
-- FOR XML on the outer query
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
     c1 AS (SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
                    FOR XML RAW('ns1:Emp'), TYPE) AS frag)
SELECT frag FROM c1;
GO
-- 32.3 No FOR XML and no XML method anywhere: nothing consumes the declarations,
-- but the clause still has to be removed from the emitted SQL
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
     c1 AS (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1)
SELECT EmpID FROM c1;
GO
-- 32.4 Recursive CTE after the clause
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
     nums AS (SELECT 1 AS n UNION ALL SELECT n + 1 FROM nums WHERE n < 3)
SELECT n AS [ns1:N] FROM nums FOR XML RAW('ns1:Row');
GO
-- 32.5 Prefix validation still applies through the CTE form
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
     c1 AS (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1)
SELECT EmpID AS [ns2:ID] FROM c1 FOR XML RAW('ns1:Emp');
GO
-- ============================================
-- SECTION 33: The clause in front of a DML statement rather than a SELECT
-- The statement form of the clause accepts INSERT, UPDATE, DELETE and MERGE as
-- well as SELECT. Those go through the inner-DML path, which builds the
-- statement from the DML and hands the rewrite mutator to it, so the
-- declarations have to survive that hand-off and reach the FOR XML or XML
-- method nested inside.
-- ============================================
CREATE TABLE hcc2a85_xmlns_dml_t (x XML);
GO
-- 33.1 INSERT ... SELECT of a nested FOR XML fragment
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
INSERT INTO hcc2a85_xmlns_dml_t
SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW('ns1:Emp'), TYPE);
GO
SELECT x FROM hcc2a85_xmlns_dml_t;
GO
-- 33.2 INSERT ... SELECT where an XML method resolves the prefix. This is the
-- array-literal path rather than the FOR XML declarations path.
DELETE FROM hcc2a85_xmlns_dml_t;
GO
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
INSERT INTO hcc2a85_xmlns_dml_t
SELECT CAST('<r xmlns:ns1="http://example.com/ns1"><ns1:v>hit</ns1:v></r>' AS XML)
         .query('/r/ns1:v');
GO
SELECT x FROM hcc2a85_xmlns_dml_t;
GO
-- 33.3 UPDATE with the prefix used in the assigned value
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
UPDATE hcc2a85_xmlns_dml_t
SET x = (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
         FOR XML RAW('ns1:Emp'), TYPE);
GO
SELECT x FROM hcc2a85_xmlns_dml_t;
GO
-- 33.4 DELETE with the prefix used in the predicate
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
DELETE FROM hcc2a85_xmlns_dml_t
WHERE CAST('<r xmlns:ns1="http://example.com/ns1"><ns1:v>1</ns1:v></r>' AS XML)
        .value('(/r/ns1:v)[1]', 'int') = 1;
GO
SELECT COUNT(*) AS remaining FROM hcc2a85_xmlns_dml_t;
GO
-- 33.5 Prefix validation still reaches the DML form
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
INSERT INTO hcc2a85_xmlns_dml_t
SELECT (SELECT EmpID AS [ns2:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW('ns1:Emp'), TYPE);
GO
-- 33.6 DELETE whose predicate uses .exist() rather than .value(), so the
-- namespace has to reach the method rewrite inside a DELETE
DELETE FROM hcc2a85_xmlns_dml_t;
GO
INSERT INTO hcc2a85_xmlns_dml_t
VALUES ('<root xmlns:ns1="http://example.com/ns1"><ns1:item>v</ns1:item></root>');
GO
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
DELETE FROM hcc2a85_xmlns_dml_t WHERE x.exist('/root/ns1:item') = 1;
GO
SELECT COUNT(*) AS remaining FROM hcc2a85_xmlns_dml_t;
GO
-- 33.7 MERGE is the remaining branch of the inner-DML dispatch. MERGE itself is
-- off by default behind babelfishpg_tsql.enable_tsql_merge and is rejected before
-- the namespace context is consumed, which is the behaviour pinned here. With that
-- GUC enabled the branch resolves the prefix and inserts the same fragment T-SQL
-- does, so nothing here is waiting on the namespace side.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
MERGE INTO hcc2a85_xmlns_dml_t AS tgt
USING (SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
               FOR XML RAW('ns1:Emp'), TYPE) AS v) AS src
ON 1 = 0
WHEN NOT MATCHED THEN INSERT (x) VALUES (src.v);
GO
DROP TABLE hcc2a85_xmlns_dml_t;
GO
-- ============================================
-- 33.8 INSERT ... EXEC, where the rows come from a procedure whose body declares
-- its own namespaces. This does not go through the inner-DML dispatch above at
-- all: the procedure is compiled separately and only its result set is inserted,
-- so the declarations that matter are the ones inside the body.
-- ============================================
CREATE TABLE hcc2a85_xmlns_dml_exec (x XML);
GO
CREATE PROCEDURE hcc2a85_xmlns_dml_proc AS
  WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
  SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
  FOR XML RAW('ns1:Emp'), TYPE;
GO
-- 33.8a With a declaration on the outer INSERT as well. The outer clause has
-- nothing to resolve, and must not disturb the procedure's own declarations.
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
INSERT INTO hcc2a85_xmlns_dml_exec EXEC hcc2a85_xmlns_dml_proc;
GO
SELECT x FROM hcc2a85_xmlns_dml_exec;
GO
-- 33.8b The same INSERT ... EXEC with no outer declaration, which is the form
-- that has to keep working on its own
DELETE FROM hcc2a85_xmlns_dml_exec;
GO
INSERT INTO hcc2a85_xmlns_dml_exec EXEC hcc2a85_xmlns_dml_proc;
GO
SELECT x FROM hcc2a85_xmlns_dml_exec;
GO
DROP PROCEDURE hcc2a85_xmlns_dml_proc;
GO
DROP TABLE hcc2a85_xmlns_dml_exec;
GO
-- ============================================
-- SECTION 34: The captured xsi binding must not outlive its statement
-- The URI bound to 'xsi' is held in the namespace context so the ELEMENTS XSINIL
-- conflict check does not have to re-parse the declarations. A binding left
-- behind would make a later plain XSINIL statement fail for a redefinition it
-- never made, and the error path is the one most likely to leave it behind.
-- SECTION 4.7 and 4.8 cover xsi bound to its own URI.
-- ============================================
-- 34.1 xsi bound to another URI but no XSINIL in the statement: there is nothing
-- for it to conflict with, so this is allowed and the binding is emitted as
-- declared
WITH XMLNAMESPACES('http://wrong.uri' AS xsi) SELECT 1 AS [xsi:a] FOR XML RAW;
GO
-- 34.2 A plain XSINIL statement straight after must use the schema-instance URI
-- and must not inherit a conflict from the statement above
SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL;
GO
-- 34.3 The same redefinition together with XSINIL is the actual conflict
WITH XMLNAMESPACES('http://wrong.uri' AS xsi)
SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL;
GO
-- 34.4 And a plain XSINIL statement after that error must still succeed
SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL;
GO
-- ============================================
-- SECTION 35: PATH('') has no row element to carry the declarations
-- An empty row name means no row tag is emitted, so the xmlns declarations go on
-- each column element instead. That is already where FOR XML puts xmlns:xsi for
-- ELEMENTS XSINIL, and for the same reason. ROOT changes it back: the root
-- element carries them and the column elements must not repeat them.
-- ============================================
-- 35.1 Control: a named row element carries the declarations
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('Row');
GO
-- 35.2 PATH('') with a prefixed alias
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('');
GO
-- 35.3 PATH('') with an unprefixed alias: the declaration is still emitted
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('');
GO
-- 35.4 PATH('') over several columns and rows: every column element carries it
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees
WHERE EmpID IN (1, 2) ORDER BY EmpID
FOR XML PATH('');
GO
-- 35.5 PATH('') with a DEFAULT declaration
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
SELECT EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH('');
GO
-- 35.6 PATH('') with ROOT: the root carries them, the column elements do not
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML PATH(''), ROOT('Doc');
GO
-- 35.7 PATH('') with ELEMENTS XSINIL and no declarations: xmlns:xsi alone, the
-- behaviour the declarations are modelled on
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
FOR XML PATH(''), ELEMENTS XSINIL;
GO
-- 35.8 PATH('') with ELEMENTS XSINIL and declarations: both on every column
-- element, xmlns:xsi first
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees
WHERE EmpID = 3
FOR XML PATH(''), ELEMENTS XSINIL;
GO
-- 35.9 PATH('') with ELEMENTS XSINIL and ROOT: both on the root only
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees
WHERE EmpID = 3
FOR XML PATH(''), ROOT('Doc'), ELEMENTS XSINIL;
GO
-- ============================================
-- SECTION 36: FOR XML in a variable initializer (SET and DECLARE)
-- An initializer's expression becomes an assignment statement of its own and
-- does not pass through the FOR XML handling that validates prefixes, so these
-- shapes used to emit a prefixed name with no matching xmlns declaration. T-SQL
-- does not accept WITH XMLNAMESPACES ahead of SET or DECLARE, so nothing can be
-- in scope here and a prefixed identifier is always an undeclared one.
-- ============================================
-- 36.1 SET with a prefixed row name
DECLARE @x1 NVARCHAR(MAX);
SET @x1 = (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
           FOR XML RAW('ns1:Emp'));
GO
-- 36.2 SET with a prefixed column alias in PATH mode
DECLARE @x2 NVARCHAR(MAX);
SET @x2 = (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
           FOR XML PATH(''));
GO
-- 36.3 DECLARE initializer with a prefixed row name
DECLARE @x3 XML = (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
                   FOR XML RAW('ns1:Emp'), TYPE);
GO
-- 36.4 A prefixed column alias in RAW mode with no declarations is left alone,
-- matching T-SQL, which only validates aliases in RAW when declarations exist
DECLARE @x4 NVARCHAR(MAX);
SET @x4 = (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
           FOR XML RAW);
SELECT @x4;
GO
-- 36.5 An initializer with no prefixes anywhere is unaffected
DECLARE @x5 NVARCHAR(MAX);
SET @x5 = (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
           FOR XML PATH(''));
SELECT @x5;
GO
-- ============================================
-- SECTION 37: Empty namespace prefix
-- [] and "" strip to an empty prefix, which must not be taken for DEFAULT.
-- T-SQL rejects it with error 1038 followed by 6877. Babelfish raises only
-- the 1038 text, and every error in this section is reported as 33557097
-- rather than the T-SQL number given in the comment.
-- ============================================
-- 37.1 AS [] in RAW mode (T-SQL 1038, 6877)
WITH XMLNAMESPACES('http://example.com/x' AS []) SELECT 1 AS a FOR XML RAW;
GO
-- 37.2 AS "" with QUOTED_IDENTIFIER ON (T-SQL 1038, 6877)
SET QUOTED_IDENTIFIER ON;
GO
WITH XMLNAMESPACES('http://example.com/x' AS "") SELECT 1 AS a FOR XML RAW;
GO
-- 37.3 Control: AS [ ] is not empty but is not an NCName either (T-SQL 6870)
WITH XMLNAMESPACES('http://example.com/x' AS [ ]) SELECT 1 AS a FOR XML RAW;
GO
-- 37.4 AS [] next to a valid prefix, PATH mode (T-SQL 1038, 6877)
WITH XMLNAMESPACES('urn:p' AS p, 'http://example.com/x' AS []) SELECT 1 AS [p:a] FOR XML PATH('r');
GO
-- 37.5 AS [] in the CTE form of the clause (T-SQL 1038, 6877)
WITH XMLNAMESPACES('http://example.com/x' AS []), c AS (SELECT 1 AS a) SELECT a FROM c FOR XML RAW;
GO
-- 37.6 Empty prefix and empty URI in one declaration: the prefix is reported
-- (T-SQL 1038, 6877)
WITH XMLNAMESPACES('' AS []) SELECT 1 AS a FOR XML RAW;
GO
-- 37.7 Across declarations the first bad one is reported: the empty prefix
-- (T-SQL 1038, 6877), then the empty URI (T-SQL 6874)
WITH XMLNAMESPACES('urn:a' AS [], '' AS p) SELECT 1 AS a FOR XML RAW;
GO
WITH XMLNAMESPACES('' AS p, 'urn:b' AS []) SELECT 1 AS a FOR XML RAW;
GO
-- 37.8 In a procedure body the CREATE is rejected as well (T-SQL 1038, 6877)
CREATE PROCEDURE hcc2a85_forxml_ns_proc7 AS
  WITH XMLNAMESPACES('urn:b' AS []) SELECT 1 AS a FOR XML RAW;
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_proc7;
GO
-- ============================================
-- SECTION 38: Whitespace in a namespace URI is collapsed
-- T-SQL treats the URI as xs:anyURI, whose whitespace facet is collapse: TAB,
-- LF and CR become a space, runs of spaces become one, and both ends are
-- trimmed. A whitespace-only URI is therefore empty (T-SQL 6874). Every error
-- in this section is reported as 33557097 rather than the T-SQL number given
-- in the comment. TAB, LF and CR are built with CHAR() in dynamic SQL.
-- ============================================
-- 38.1 Three spaces (T-SQL 6874)
WITH XMLNAMESPACES('   ' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW;
GO
-- 38.2 DEFAULT three spaces (T-SQL 6874)
WITH XMLNAMESPACES(DEFAULT '   ') SELECT 1 AS a FOR XML RAW;
GO
-- 38.3 N-literal three spaces (T-SQL 6874)
WITH XMLNAMESPACES(N'   ' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW;
GO
-- 38.4 TAB only (T-SQL 6874)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + CHAR(9) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.5 LF only (T-SQL 6874)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + CHAR(10) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.6 CR only (T-SQL 6874)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + CHAR(13) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.7 CRLF only (T-SQL 6874)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + CHAR(13) + CHAR(10) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.8 Space, TAB, LF, space (T-SQL 6874)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES('' ' + CHAR(9) + CHAR(10) + N' '' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.9 DEFAULT TAB only (T-SQL 6874)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(DEFAULT ''' + CHAR(9) + N''') SELECT 1 AS a FOR XML RAW';
EXEC(@s);
GO
-- 38.10 Spaces around real content are trimmed
WITH XMLNAMESPACES('  urn:x  ' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW;
GO
-- 38.11 Same with DEFAULT
WITH XMLNAMESPACES(DEFAULT '  urn:x  ') SELECT 1 AS a FOR XML RAW;
GO
-- 38.12 TABs around real content are trimmed
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + CHAR(9) + N'urn:x' + CHAR(9) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.13 The xml URI rules apply after the collapse, so a padded xml namespace
-- URI may be bound to xml. As in T-SQL, no xmlns:xml is emitted on the row,
-- the same as with an unpadded URI.
WITH XMLNAMESPACES(' http://www.w3.org/XML/1998/namespace ' AS xml) SELECT 1 AS a FOR XML RAW;
GO
-- 38.14 ...and may not be bound to any other prefix (T-SQL 6872)
WITH XMLNAMESPACES(' http://www.w3.org/XML/1998/namespace' AS p) SELECT 1 AS [p:a] FOR XML RAW;
GO
-- 38.15 U+00A0 is not collapsed: an NBSP-only URI is accepted and NBSP
-- padding is kept
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(N''' + NCHAR(160) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(N''' + NCHAR(160) + N'urn:x' + NCHAR(160) + N''' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW';
EXEC(@s);
GO
-- 38.16 Duplicate prefix detection is unaffected (T-SQL 6869)
WITH XMLNAMESPACES('urn:x' AS p, ' urn:x ' AS p) SELECT 1 AS [p:a] FOR XML RAW;
GO
-- 38.17 URIs that are equal after the collapse are both emitted collapsed
WITH XMLNAMESPACES('urn:x' AS p, ' urn:x ' AS q) SELECT 1 AS [p:a], 2 AS [q:b] FOR XML RAW;
GO
-- 38.18 Within one declaration a problem with the prefix, or a second DEFAULT,
-- is reported ahead of an empty URI
-- 38.18a Space-only prefix (T-SQL 6870)
WITH XMLNAMESPACES('   ' AS [ ]) SELECT 1 AS a FOR XML RAW;
GO
-- 38.18b xmlns prefix (T-SQL 6871)
WITH XMLNAMESPACES('   ' AS xmlns) SELECT 1 AS a FOR XML RAW;
GO
-- 38.18c xml prefix (T-SQL 6872)
WITH XMLNAMESPACES('   ' AS xml) SELECT 1 AS a FOR XML RAW;
GO
-- 38.18d xmlns prefix with an empty URI (T-SQL 6871)
WITH XMLNAMESPACES('' AS xmlns) SELECT 1 AS a FOR XML RAW;
GO
-- 38.18e xml prefix with an empty URI (T-SQL 6872)
WITH XMLNAMESPACES('' AS xml) SELECT 1 AS a FOR XML RAW;
GO
-- 38.18f Duplicate prefix with an empty URI (T-SQL 6869)
WITH XMLNAMESPACES('urn:a' AS p, '' AS p) SELECT 1 AS a FOR XML RAW;
GO
-- 38.18g Second DEFAULT with an empty URI (T-SQL 6869)
WITH XMLNAMESPACES(DEFAULT 'urn:a', DEFAULT '') SELECT 1 AS a FOR XML RAW;
GO
-- 38.18h Across declarations the first bad one is reported (T-SQL 6874)
WITH XMLNAMESPACES(DEFAULT '  ', 'urn:b' AS []) SELECT 1 AS a FOR XML RAW;
GO
-- 38.19 A whitespace-only URI in a procedure body rejects the CREATE
-- (T-SQL 6874)
CREATE PROCEDURE hcc2a85_forxml_ns_proc8 AS
  WITH XMLNAMESPACES('   ' AS p) SELECT 1 AS [p:a] FOR XML RAW;
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_proc8;
GO
-- ============================================
-- SECTION 39: TAB, LF and CR inside a namespace URI
-- The collapse in SECTION 38 applies inside the URI too, so these characters
-- never reach the xmlns declaration. T-SQL neither writes them as character
-- references nor keeps a run of them: each run becomes one space.
-- ============================================
-- 39.1 A real LF and TAB inside the literal
WITH XMLNAMESPACES('urn:line1
line2	tabbed' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
-- 39.2 The same URI built with CHAR(10) and CHAR(9)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:line1' + CHAR(10) + N'line2' + CHAR(9) + N'tabbed'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- 39.3 CR alone
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(13) + N'b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- 39.4 CRLF is one space
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(13) + CHAR(10) + N'b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- 39.5 Two TABs are one space
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(9) + CHAR(9) + N'b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- 39.6 Two spaces are one space
WITH XMLNAMESPACES('urn:a  b' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
-- 39.7 TAB, space, LF are one space
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(9) + N' ' + CHAR(10) + N'b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- 39.8 DEFAULT with a TAB
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(DEFAULT ''urn:a' + CHAR(9) + N'b'') SELECT 1 AS a FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- 39.9 PATH mode with an LF
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(10) + N'b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML PATH(''r'')';
EXEC(@s);
GO
-- 39.10 AUTO mode with a TAB
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(9) + N'b'' AS ns1) SELECT EmpID AS [ns1:id] FROM hcc2a85_forxml_ns_employees AS t WHERE EmpID = 1 FOR XML AUTO';
EXEC(@s);
GO
-- 39.11 RAW, TYPE with a TAB
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(9) + N'b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row''), TYPE';
EXEC(@s);
GO
-- 39.12 A TAB next to characters that are escaped in the declaration
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + CHAR(9) + N'&<>"b'' AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW(''Row'')';
EXEC(@s);
GO
-- ============================================
-- SECTION 40: Characters XML does not allow in a namespace URI
-- C0 controls other than TAB, LF and CR, and U+FFFF, are rejected
-- (T-SQL 6875) with the first one reported, after the whitespace collapse.
-- Babelfish reports every error in this section as 33557097. The characters
-- are built with NCHAR() in dynamic SQL and appear raw in the message.
-- ============================================
-- 40.1 NCHAR(1) in RAW mode (T-SQL 6875, 0x0001)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.2 NCHAR(31) (T-SQL 6875, 0x001F)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(31) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.3 NCHAR(8) (T-SQL 6875, 0x0008)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(8) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.4 NCHAR(11) (T-SQL 6875, 0x000B)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(11) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.5 NCHAR(12) (T-SQL 6875, 0x000C)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(12) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.6 RAW, TYPE (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW, TYPE';
EXEC(@s);
GO
-- 40.7 PATH mode (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(31) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML PATH(''r'')';
EXEC(@s);
GO
-- 40.8 DEFAULT (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(DEFAULT ''urn:a' + NCHAR(1) + N'b'') SELECT 1 AS a FOR XML RAW';
EXEC(@s);
GO
-- 40.9 A URI of only NCHAR(1) (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + NCHAR(1) + N''' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.10 The URI is reported after the collapse, 'urn:a ' followed by the
-- character (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a  ' + NCHAR(1) + N''' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.11 Check order: the first bad declaration is reported, and within one
-- declaration the prefix checks come first
-- 40.11a Bad character, then [1p] in the next declaration (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N''' AS q, ''urn:x'' AS [1p]) SELECT 1 AS a FOR XML RAW';
EXEC(@s);
GO
-- 40.11b Bad character, then a duplicate prefix (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N''' AS q, ''urn:x'' AS q) SELECT 1 AS a FOR XML RAW';
EXEC(@s);
GO
-- 40.11c Bad DEFAULT, then a second DEFAULT (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(DEFAULT ''urn:a' + NCHAR(1) + N''', DEFAULT ''urn:x'') SELECT 1 AS a FOR XML RAW';
EXEC(@s);
GO
-- 40.11d Bad character with prefix xmlns (T-SQL 6871)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N''' AS xmlns) SELECT 1 AS a FOR XML RAW';
EXEC(@s);
GO
-- 40.11e A clause that nothing uses (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N''' AS q) SELECT 1 AS a';
EXEC(@s);
GO
-- 40.12 NCHAR(65535) (T-SQL 6875, 0xFFFF). The message shows each argument
-- that holds U+FFFF cut right after it, with its last three characters as
-- dots: 'urn...' and '.', then 'abcdefgh...' and '.'.
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(N''urn:a' + NCHAR(65535) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(N''abcdefghij' + NCHAR(65535) + N''' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.12a NCHAR(1) is reported first and U+FFFF follows it: the URI is still
-- shown cut, as 'urn:...' (T-SQL 6875, 0x0001)
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(N''urn:a' + NCHAR(1) + NCHAR(65535) + N''' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
-- 40.13 In a procedure body the CREATE is rejected (T-SQL 6875)
DECLARE @s NVARCHAR(MAX) = N'CREATE PROCEDURE hcc2a85_forxml_ns_proc9 AS WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW';
EXEC(@s);
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_proc9;
GO
-- ============================================
-- SECTION 41: Empty namespace prefix with FOR XML in routine bodies
-- The CREATE is rejected (T-SQL 1038, 6877). Babelfish raises only the 1038
-- text, as error 33557097.
-- ============================================
-- 41.1 PATH mode with AS "" (T-SQL 1038, 6877)
SET QUOTED_IDENTIFIER ON;
GO
CREATE PROCEDURE hcc2a85_forxml_ns_proc10 AS
  WITH XMLNAMESPACES('urn:x' AS "") SELECT 1 AS a FOR XML PATH('r');
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_proc10;
GO
-- 41.2 Scalar function (T-SQL 1038, 6877)
CREATE FUNCTION hcc2a85_forxml_ns_fn1() RETURNS NVARCHAR(200) AS
BEGIN
    DECLARE @r NVARCHAR(200);
    WITH XMLNAMESPACES('urn:x' AS [])
    SELECT @r = (SELECT 1 AS a FOR XML RAW);
    RETURN @r;
END
GO
DROP FUNCTION IF EXISTS hcc2a85_forxml_ns_fn1;
GO
-- 41.3 Trigger (T-SQL 1038, 6877)
CREATE TABLE hcc2a85_forxml_ns_trig_t (id INT);
GO
CREATE TRIGGER hcc2a85_forxml_ns_trig1 ON hcc2a85_forxml_ns_trig_t AFTER INSERT AS
  WITH XMLNAMESPACES('urn:x' AS []) SELECT 1 AS a FOR XML RAW;
GO
DROP TRIGGER IF EXISTS hcc2a85_forxml_ns_trig1;
DROP TABLE IF EXISTS hcc2a85_forxml_ns_trig_t;
GO
-- 41.4 AS [] next to a valid prefix (T-SQL 1038, 6877)
CREATE PROCEDURE hcc2a85_forxml_ns_proc11 AS
  WITH XMLNAMESPACES('urn:p' AS p, 'urn:x' AS []) SELECT 1 AS [p:a] FOR XML RAW;
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_proc11;
GO
-- ============================================
-- SECTION 42: WITH XMLNAMESPACES in a view, FOR XML
-- The declarations reach the FOR XML output of the view's SELECT.
-- ============================================
-- 42.1 RAW, TYPE in a scalar subquery
CREATE VIEW hcc2a85_forxml_ns_v1 AS
WITH XMLNAMESPACES('urn:x' AS p)
SELECT (SELECT 1 AS [p:a] FOR XML RAW, TYPE) AS c;
GO
SELECT c FROM hcc2a85_forxml_ns_v1;
GO
-- 42.2 DEFAULT with PATH in a scalar subquery
CREATE VIEW hcc2a85_forxml_ns_v2 AS
WITH XMLNAMESPACES(DEFAULT 'urn:d')
SELECT (SELECT 1 AS a FOR XML PATH('r'), TYPE) AS c;
GO
SELECT c FROM hcc2a85_forxml_ns_v2;
GO
-- 42.3 FOR XML at the top level of a view. T-SQL rejects the CREATE (4511,
-- no column name for column 1). Babelfish creates the view, as it does for
-- the same view without the clause (BABEL-2573).
CREATE VIEW hcc2a85_forxml_ns_v3 AS
WITH XMLNAMESPACES('urn:x' AS p)
SELECT 1 AS [p:a] FOR XML RAW;
GO
SELECT * FROM hcc2a85_forxml_ns_v3;
GO
-- 42.4 An alias prefix the clause does not declare (T-SQL 6846)
CREATE VIEW hcc2a85_forxml_ns_v4 AS
WITH XMLNAMESPACES('urn:x' AS p)
SELECT (SELECT 1 AS [q:a] FOR XML RAW, TYPE) AS c;
GO
DROP VIEW IF EXISTS hcc2a85_forxml_ns_v1;
DROP VIEW IF EXISTS hcc2a85_forxml_ns_v2;
DROP VIEW IF EXISTS hcc2a85_forxml_ns_v3;
DROP VIEW IF EXISTS hcc2a85_forxml_ns_v4;
GO
-- ============================================
-- SECTION 43: A procedure, a view and an inline function created in vu-prepare
-- These objects come from vu-prepare, so after an upgrade or a dump/restore
-- they run from their stored definitions. vu-cleanup drops them.
-- ============================================
-- 43.1 Procedure, FOR XML RAW then FOR XML PATH with ROOT. T-SQL returns
-- <e:emp xmlns:e="urn:emp" e:id="1" e:name="Alice"/><e:emp xmlns:e="urn:emp" e:id="2" e:name="Bob"/>
-- and <s:root xmlns:s="urn:simple"><s:row><s:a>1</s:a><s:b>val1</s:b></s:row><s:row><s:a>2</s:a><s:b>val2</s:b></s:row></s:root>
EXEC forxml_ns_upg_proc;
GO
-- 43.2 View, FOR XML RAW in a scalar subquery. T-SQL returns
-- <s:r xmlns:s="urn:simple" s:a="1" s:b="val1"/><s:r xmlns:s="urn:simple" s:a="2" s:b="val2"/>
SELECT c FROM forxml_ns_upg_view;
GO
-- 43.3 Inline table-valued function, FOR XML RAW in a scalar subquery.
-- T-SQL returns <e:emp xmlns:e="urn:emp" e:id="1" e:name="Alice"/>
SELECT x FROM forxml_ns_upg_itvf(1);
GO
-- ============================================
-- SECTION 44: not used (later section numbers are kept as they are)
-- ============================================
-- SECTION 45: FOR XML RAW('') with ELEMENTS
-- RAW('') emits no row element, so T-SQL puts what the row element would
-- carry on every column element: xmlns:xsi for XSINIL and the
-- WITH XMLNAMESPACES declarations. Unlike PATH(''), it does so even under
-- ROOT, which carries the declarations as well.
-- ============================================
-- 45.1 Prefixed columns. T-SQL returns
-- <ns1:ID xmlns:ns1="http://example.com/ns1">1</ns1:ID><ns1:Name xmlns:ns1="http://example.com/ns1">Alice</ns1:Name>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW(''), ELEMENTS;
GO
-- 45.2 Unprefixed columns still carry the declarations. T-SQL returns
-- <EmpID xmlns:ns1="http://example.com/ns1">1</EmpID><EmpName xmlns:ns1="http://example.com/ns1">Alice</EmpName>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW(''), ELEMENTS;
GO
-- 45.3 DEFAULT namespace. T-SQL returns
-- <EmpID xmlns="http://example.com/default">1</EmpID><EmpName xmlns="http://example.com/default">Alice</EmpName>
WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW(''), ELEMENTS;
GO
-- 45.4 Two prefixes, in reverse declaration order. T-SQL returns
-- <ns1:ID xmlns:ns2="http://example.com/ns2" xmlns:ns1="http://example.com/ns1">1</ns1:ID><ns2:Name xmlns:ns2="http://example.com/ns2" xmlns:ns1="http://example.com/ns1">Alice</ns2:Name>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1, 'http://example.com/ns2' AS ns2)
SELECT EmpID AS [ns1:ID], EmpName AS [ns2:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW(''), ELEMENTS;
GO
-- 45.5 XSINIL: xmlns:xsi, then the declarations, on each element. T-SQL returns
-- <ns1:ID xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:ns1="http://example.com/ns1">3</ns1:ID><ns1:Name xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:ns1="http://example.com/ns1" xsi:nil="true"/>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
FOR XML RAW(''), ELEMENTS XSINIL;
GO
-- 45.6 XSINIL with xsi declared to its own URI: declared once. T-SQL returns
-- <ns1:ID xmlns:ns1="http://example.com/ns1" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">3</ns1:ID><ns1:Name xmlns:ns1="http://example.com/ns1" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:nil="true"/>
WITH XMLNAMESPACES('http://www.w3.org/2001/XMLSchema-instance' AS xsi, 'http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
FOR XML RAW(''), ELEMENTS XSINIL;
GO
-- 45.7 ELEMENTS ABSENT drops the NULL column. T-SQL returns
-- <ns1:ID xmlns:ns1="http://example.com/ns1">3</ns1:ID>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
FOR XML RAW(''), ELEMENTS ABSENT;
GO
-- 45.8 With ROOT the declarations are on ROOT and on each element. T-SQL returns
-- <ns1:root xmlns:ns1="http://example.com/ns1"><ns1:ID xmlns:ns1="http://example.com/ns1">1</ns1:ID><ns1:ID xmlns:ns1="http://example.com/ns1">2</ns1:ID></ns1:root>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID <= 2 ORDER BY EmpID
FOR XML RAW(''), ELEMENTS, ROOT('ns1:root');
GO
-- 45.9 ROOT with XSINIL. T-SQL returns
-- <ns1:root xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:ns1="http://example.com/ns1"><ns1:ID xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:ns1="http://example.com/ns1">3</ns1:ID><ns1:Name xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:ns1="http://example.com/ns1" xsi:nil="true"/></ns1:root>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
FOR XML RAW(''), ELEMENTS XSINIL, ROOT('ns1:root');
GO
-- 45.10 TYPE: the result is namespace-well-formed XML. T-SQL returns
-- <ns1:ID xmlns:ns1="http://example.com/ns1">1</ns1:ID><ns1:Name xmlns:ns1="http://example.com/ns1">Alice</ns1:Name>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID], EmpName AS [ns1:Name] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW(''), ELEMENTS, TYPE;
GO
-- 45.11 Nested in PATH as a TYPE column. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1"><ns1:W><ns1:ID xmlns:ns1="http://example.com/ns1">1</ns1:ID></ns1:W></ns1:Emp>
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW(''), ELEMENTS, TYPE) AS [ns1:W]
FOR XML PATH('ns1:Emp');
GO
-- 45.12 In a procedure body. T-SQL returns
-- <ns1:ID xmlns:ns1="http://example.com/ns1">2</ns1:ID>
CREATE PROCEDURE hcc2a85_forxml_ns_raw_empty_proc AS
BEGIN
    ;WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
    FOR XML RAW(''), ELEMENTS;
END;
GO
EXEC hcc2a85_forxml_ns_raw_empty_proc;
GO
DROP PROCEDURE hcc2a85_forxml_ns_raw_empty_proc;
GO
-- 45.13 No clause: unchanged, xmlns:xsi on each element only. T-SQL returns
-- <EmpID xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">3</EmpID><EmpName xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:nil="true"/>
SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
FOR XML RAW(''), ELEMENTS XSINIL;
GO
-- 45.14 Attribute-centric RAW('') is still rejected (T-SQL 6864)
WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
FOR XML RAW('');
GO
-- ============================================
-- SECTION 46: not used (later section numbers are kept as they are)
-- ============================================
-- SECTION 47: WITH XMLNAMESPACES in an inline table-valued function
-- The body of an inline table-valued function keeps its declarations for
-- FOR XML, as a view, a procedure or another kind of function does.
-- ============================================
-- 47.1 FOR XML TYPE in a scalar subquery. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
CREATE FUNCTION hcc2a85_forxml_ns_itvf1() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp'), TYPE) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf1();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf1;
GO
-- 47.2 Without TYPE. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
CREATE FUNCTION hcc2a85_forxml_ns_itvf2() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp')) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf2();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf2;
GO
-- 47.3 DEFAULT, ELEMENTS. T-SQL returns
-- <Emp xmlns="http://example.com/default"><EmpID>1</EmpID></Emp>
CREATE FUNCTION hcc2a85_forxml_ns_itvf3() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
    SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('Emp'), ELEMENTS, TYPE) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf3();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf3;
GO
-- 47.4 With a CTE and a parameter, PATH ROOT TYPE. T-SQL returns
-- <ns1:R xmlns:ns1="http://example.com/ns1"><ns1:E><ns1:ID>2</ns1:ID></ns1:E></ns1:R>
CREATE FUNCTION hcc2a85_forxml_ns_itvf4(@id INT) RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
         c AS (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = @id)
    SELECT (SELECT EmpID AS [ns1:ID] FROM c FOR XML PATH('ns1:E'), ROOT('ns1:R'), TYPE) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf4(2);
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf4;
GO
-- 47.5 The declarations stay with the function: the caller's own clause
-- neither adds to them nor replaces them. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
CREATE FUNCTION hcc2a85_forxml_ns_itvf5() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp'), TYPE) AS x);
GO
WITH XMLNAMESPACES('http://example.com/other' AS ns1)
SELECT x FROM hcc2a85_forxml_ns_itvf5();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf5;
GO
-- 47.6 An inline function without the clause is unchanged. T-SQL returns
-- <Emp EmpID="1"/>
CREATE FUNCTION hcc2a85_forxml_ns_itvf6() RETURNS TABLE AS RETURN (
    SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('Emp'), TYPE) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf6();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf6;
GO
-- 47.7 Called from a procedure. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
CREATE FUNCTION hcc2a85_forxml_ns_itvf7() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp'), TYPE) AS x);
GO
CREATE PROCEDURE hcc2a85_forxml_ns_itvf7_proc AS SELECT x FROM hcc2a85_forxml_ns_itvf7();
GO
EXEC hcc2a85_forxml_ns_itvf7_proc;
GO
DROP PROCEDURE hcc2a85_forxml_ns_itvf7_proc;
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf7;
GO
-- ============================================
-- SECTION 48: WITH XMLNAMESPACES in a cursor's query
-- A cursor's query is planned when the cursor is opened; the declarations
-- of its clause still apply to a FOR XML nested in it.
-- ============================================
-- 48.1 Nested FOR XML TYPE in a batch. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
DECLARE forxml_ns_cur1 CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp'), TYPE) AS x;
DECLARE @x XML;
OPEN forxml_ns_cur1;
FETCH NEXT FROM forxml_ns_cur1 INTO @x;
SELECT @x;
CLOSE forxml_ns_cur1;
DEALLOCATE forxml_ns_cur1;
GO
-- 48.2 DEFAULT, ELEMENTS. T-SQL returns
-- <Emp xmlns="http://example.com/default"><EmpID>2</EmpID></Emp>
DECLARE forxml_ns_cur2 CURSOR FOR
    WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
    SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
            FOR XML RAW('Emp'), ELEMENTS, TYPE) AS x;
DECLARE @x XML;
OPEN forxml_ns_cur2;
FETCH NEXT FROM forxml_ns_cur2 INTO @x;
SELECT @x;
CLOSE forxml_ns_cur2;
DEALLOCATE forxml_ns_cur2;
GO
-- 48.3 With a CTE, one row per employee. T-SQL returns
-- <ns1:E xmlns:ns1="http://example.com/ns1" ns1:ID="1"/> and
-- <ns1:E xmlns:ns1="http://example.com/ns1" ns1:ID="2"/>
DECLARE forxml_ns_cur3 CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1),
         c AS (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID <= 2)
    SELECT (SELECT c.EmpID AS [ns1:ID] FOR XML RAW('ns1:E'), TYPE) AS x
    FROM c ORDER BY c.EmpID;
DECLARE @x XML;
OPEN forxml_ns_cur3;
FETCH NEXT FROM forxml_ns_cur3 INTO @x;
WHILE @@FETCH_STATUS = 0
BEGIN
    SELECT @x;
    FETCH NEXT FROM forxml_ns_cur3 INTO @x;
END
CLOSE forxml_ns_cur3;
DEALLOCATE forxml_ns_cur3;
GO
-- 48.4 In a procedure body, opened twice. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="4"/> twice
CREATE PROCEDURE hcc2a85_forxml_ns_cur_proc AS
BEGIN
    DECLARE forxml_ns_cur4 CURSOR FOR
        WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
        SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 4
                FOR XML RAW('ns1:Emp'), TYPE) AS x;
    DECLARE @x XML;
    OPEN forxml_ns_cur4;
    FETCH NEXT FROM forxml_ns_cur4 INTO @x;
    SELECT @x;
    CLOSE forxml_ns_cur4;
    OPEN forxml_ns_cur4;
    FETCH NEXT FROM forxml_ns_cur4 INTO @x;
    SELECT @x;
    CLOSE forxml_ns_cur4;
    DEALLOCATE forxml_ns_cur4;
END;
GO
EXEC hcc2a85_forxml_ns_cur_proc;
GO
DROP PROCEDURE hcc2a85_forxml_ns_cur_proc;
GO
-- 48.5 A cursor variable set to a cursor. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="2"/>
DECLARE @c CURSOR;
SET @c = CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
            FOR XML RAW('ns1:Emp'), TYPE) AS x;
DECLARE @x XML;
OPEN @c;
FETCH NEXT FROM @c INTO @x;
SELECT @x;
CLOSE @c;
DEALLOCATE @c;
GO
-- 48.6 The cursor's declarations do not reach the statements after it, and
-- a cursor without the clause is unchanged. T-SQL returns
-- <Emp EmpID="1"/> and then 6846 for the undeclared prefix
DECLARE forxml_ns_cur6 CURSOR FOR
    SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('Emp'), TYPE) AS x;
DECLARE @x XML;
OPEN forxml_ns_cur6;
FETCH NEXT FROM forxml_ns_cur6 INTO @x;
SELECT @x;
CLOSE forxml_ns_cur6;
DEALLOCATE forxml_ns_cur6;
GO
DECLARE forxml_ns_cur7 CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r'), TYPE) AS x;
DEALLOCATE forxml_ns_cur7;
SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r');
GO
-- 48.7 After a cursor with the clause is fetched, and after one whose query
-- fails to compile, a FOR XML without the clause gets no declarations.
-- T-SQL returns <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
-- and <Emp EmpID="1"/>, then caught and <Emp EmpID="1"/>
DECLARE forxml_ns_cur8 CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp'), TYPE) AS x;
DECLARE @x XML;
OPEN forxml_ns_cur8;
FETCH NEXT FROM forxml_ns_cur8 INTO @x;
SELECT @x;
SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Emp');
CLOSE forxml_ns_cur8;
DEALLOCATE forxml_ns_cur8;
GO
BEGIN TRY
    EXEC (N'DECLARE forxml_ns_cur9 CURSOR LOCAL FOR
        WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
        SELECT (SELECT a AS [ns1:a] FROM forxml_ns_no_such_table
                FOR XML RAW(''ns1:r''), TYPE) AS x;
        OPEN forxml_ns_cur9;');
END TRY
BEGIN CATCH
    SELECT 'caught' AS r;
END CATCH;
SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Emp');
GO
-- 48.8 A cursor variable set to a cursor with the clause: its declarations
-- do not reach a FOR XML later in the batch. With a prefix and no clause the
-- batch is rejected when it is compiled (T-SQL 6846). Once the cursor is
-- fetched, a FOR XML with its own clause and one without prefixes get only
-- their own declarations. T-SQL returns
-- <ns1:r xmlns:ns1="http://example.com/ns1" ns1:a="1"/>,
-- <ns2:r xmlns:ns2="http://example.com/ns2" ns2:a="1"/>, then the first
-- again and <r a="1"/>
DECLARE @c CURSOR;
SET @c = CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r'), TYPE) AS x;
DEALLOCATE @c;
SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r');
GO
DECLARE @c CURSOR, @x XML;
SET @c = CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r'), TYPE) AS x;
OPEN @c;
FETCH NEXT FROM @c INTO @x;
SELECT @x AS x;
CLOSE @c;
DEALLOCATE @c;
WITH XMLNAMESPACES('http://example.com/ns2' AS ns2)
SELECT 1 AS [ns2:a] FOR XML RAW('ns2:r');
GO
DECLARE @c CURSOR, @x XML;
SET @c = CURSOR FOR
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    SELECT (SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r'), TYPE) AS x;
OPEN @c;
FETCH NEXT FROM @c INTO @x;
SELECT @x AS x;
DEALLOCATE @c;
SELECT 1 AS a FOR XML RAW('r');
GO
-- ============================================
-- SECTION 49: WITH XMLNAMESPACES in an API cursor's query
-- sp_cursoropen and sp_cursorprepare plan the query themselves; the
-- declarations of its clause still apply to a FOR XML nested in it.
-- ============================================
-- 49.1 sp_cursoropen, nested FOR XML TYPE. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
DECLARE @h INT, @r INT = 0;
EXEC sp_cursoropen @h OUTPUT, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW(''ns1:Emp''), TYPE) AS x', 2, 1, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
GO
-- 49.2 DEFAULT, ELEMENTS. T-SQL returns
-- <Emp xmlns="http://example.com/default"><EmpID>2</EmpID></Emp>
DECLARE @h INT, @r INT = 0;
EXEC sp_cursoropen @h OUTPUT, N'WITH XMLNAMESPACES(DEFAULT ''http://example.com/default'')
SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
        FOR XML RAW(''Emp''), ELEMENTS, TYPE) AS x', 2, 1, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
GO
-- 49.3 sp_cursorprepare, then sp_cursorexecute twice. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="4"/> twice
DECLARE @p INT, @h INT, @s INT = 2, @c INT = 1, @r INT;
EXEC sp_cursorprepare @p OUTPUT, NULL, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 4
        FOR XML RAW(''ns1:Emp''), TYPE) AS x', 1, @s OUTPUT, @c OUTPUT;
EXEC sp_cursorexecute @p, @h OUTPUT, @s OUTPUT, @c OUTPUT, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
EXEC sp_cursorexecute @p, @h OUTPUT, @s OUTPUT, @c OUTPUT, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
EXEC sp_cursorunprepare @p;
GO
-- 49.4 The declarations do not reach the next statement, and an API cursor
-- without the clause is unchanged. T-SQL returns <Emp EmpID="1"/> and then
-- 6846 for the undeclared prefix
DECLARE @h INT, @r INT = 0;
EXEC sp_cursoropen @h OUTPUT, N'SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW(''Emp''), TYPE) AS x', 2, 1, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
GO
DECLARE @h INT, @r INT = 0;
EXEC sp_cursoropen @h OUTPUT, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT 1 AS [ns1:a] FOR XML RAW(''ns1:r''), TYPE) AS x', 2, 1, @r OUTPUT;
EXEC sp_cursorclose @h;
GO
SELECT 1 AS [ns1:a] FOR XML RAW('ns1:r');
GO
-- 49.5 After an API cursor with the clause is fetched, and after one whose
-- query fails to compile, a FOR XML without the clause gets no declarations.
-- T-SQL returns <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/>
-- and <Emp EmpID="1"/>, then 208 for the missing table (and 16945, the
-- cursor was not declared) and <Emp EmpID="1"/>
DECLARE @h INT, @r INT = 0;
EXEC sp_cursoropen @h OUTPUT, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW(''ns1:Emp''), TYPE) AS x', 2, 1, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Emp');
EXEC sp_cursorclose @h;
GO
DECLARE @h INT, @r INT = 0;
EXEC sp_cursoropen @h OUTPUT, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT a AS [ns1:a] FROM forxml_ns_no_such_table
        FOR XML RAW(''ns1:r''), TYPE) AS x', 2, 1, @r OUTPUT;
GO
SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Emp');
GO
-- ============================================
-- SECTION 50: More entry points, function kinds and URI shapes
-- ============================================
-- 50.1 sp_executesql runs the same query twice. T-SQL returns
-- <row xmlns:a="urn:a"><a:x>1</a:x></row> twice
EXEC sp_executesql N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT 1 AS [a:x] FOR XML RAW, ELEMENTS';
EXEC sp_executesql N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT 1 AS [a:x] FOR XML RAW, ELEMENTS';
GO
-- 50.2 sp_executesql with a parameter, twice. T-SQL returns
-- <a:e xmlns:a="urn:a" a:id="1"/> and <a:e xmlns:a="urn:a" a:id="2"/>
EXEC sp_executesql N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT EmpID AS [a:id] FROM hcc2a85_forxml_ns_employees WHERE EmpID = @i FOR XML RAW(''a:e'')', N'@i INT', @i = 1;
EXEC sp_executesql N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT EmpID AS [a:id] FROM hcc2a85_forxml_ns_employees WHERE EmpID = @i FOR XML RAW(''a:e'')', N'@i INT', @i = 2;
GO
-- 50.3 sp_cursorprepexec, then sp_cursorexecute on the same handle. T-SQL
-- returns <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/> twice
DECLARE @p INT, @h INT, @s INT = 2, @c INT = 1, @r INT;
EXEC sp_cursorprepexec @p OUTPUT, @h OUTPUT, NULL, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
        FOR XML RAW(''ns1:Emp''), TYPE) AS x', @s OUTPUT, @c OUTPUT, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
EXEC sp_cursorexecute @p, @h OUTPUT, @s OUTPUT, @c OUTPUT, @r OUTPUT;
EXEC sp_cursorfetch @h, 2, 0, 1;
EXEC sp_cursorclose @h;
EXEC sp_cursorunprepare @p;
GO
-- 50.4 A multi-statement table-valued function inserts from two queries
-- with their own clauses. T-SQL returns
-- <ns1:Emp xmlns:ns1="http://example.com/ns1" ns1:ID="1"/> and
-- <Emp xmlns="http://example.com/default"><EmpID>2</EmpID></Emp>
CREATE FUNCTION hcc2a85_forxml_ns_mstvf() RETURNS @t TABLE (x NVARCHAR(4000)) AS
BEGIN
    WITH XMLNAMESPACES('http://example.com/ns1' AS ns1)
    INSERT INTO @t SELECT (SELECT EmpID AS [ns1:ID] FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1
            FOR XML RAW('ns1:Emp'));
    WITH XMLNAMESPACES(DEFAULT 'http://example.com/default')
    INSERT INTO @t SELECT (SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 2
            FOR XML RAW('Emp'), ELEMENTS);
    RETURN;
END;
GO
SELECT x FROM hcc2a85_forxml_ns_mstvf();
GO
DROP FUNCTION hcc2a85_forxml_ns_mstvf;
GO
-- 50.5 An inline table-valued function is checked at CREATE as a plain
-- SELECT is: xsi bound elsewhere with ELEMENTS XSINIL (T-SQL 6873), and an
-- undeclared prefix on a column alias and on the row name (T-SQL 6846).
-- Each CREATE fails, so each DROP finds nothing.
CREATE FUNCTION hcc2a85_forxml_ns_itvf_xsi() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://wrong.uri' AS xsi)
    SELECT (SELECT EmpID, EmpName FROM hcc2a85_forxml_ns_employees WHERE EmpID = 3
            FOR XML RAW('Emp'), ELEMENTS XSINIL, TYPE) AS x);
GO
DROP FUNCTION IF EXISTS hcc2a85_forxml_ns_itvf_xsi;
GO
CREATE FUNCTION hcc2a85_forxml_ns_itvf_alias() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('urn:a' AS a)
    SELECT (SELECT 1 AS [zz:a] FOR XML RAW('a:r'), TYPE) AS x);
GO
DROP FUNCTION IF EXISTS hcc2a85_forxml_ns_itvf_alias;
GO
CREATE FUNCTION hcc2a85_forxml_ns_itvf_row() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('urn:a' AS a)
    SELECT (SELECT 1 AS [a:a] FOR XML RAW('zz:r'), TYPE) AS x);
GO
DROP FUNCTION IF EXISTS hcc2a85_forxml_ns_itvf_row;
GO
-- 50.6 xsi bound to its own URI is allowed there. T-SQL returns
-- <row xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"><a>1</a><b xsi:nil="true"/></row>
CREATE FUNCTION hcc2a85_forxml_ns_itvf_xsi_ok() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://www.w3.org/2001/XMLSchema-instance' AS xsi)
    SELECT (SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL, TYPE) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf_xsi_ok();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf_xsi_ok;
GO
-- 50.7 A URI of 1000 characters, the longest T-SQL takes, comes out whole.
-- T-SQL returns 1000, 1025 and 1
DECLARE @u NVARCHAR(MAX) = N'urn:' + REPLICATE(CAST('a' AS NVARCHAR(MAX)), 996), @r NVARCHAR(MAX);
DECLARE @s NVARCHAR(MAX) = N'WITH XMLNAMESPACES(''' + @u + N''' AS p) SELECT @o = (SELECT 1 AS [p:a] FOR XML RAW)';
EXEC sp_executesql @s, N'@o NVARCHAR(MAX) OUTPUT', @o = @r OUTPUT;
SELECT LEN(@u) AS len_u, LEN(@r) AS len_r,
       CASE WHEN @r = N'<row xmlns:p="' + @u + N'" p:a="1"/>' THEN 1 ELSE 0 END AS same;
GO
-- 50.8 A quote, a double quote, an ampersand, a less-than sign and a
-- backslash in one URI. T-SQL returns
-- <p:r xmlns:p="urn:a'&quot;&amp;&lt;\b" p:a="1"/>
WITH XMLNAMESPACES('urn:a''"&<\b' AS p)
SELECT 1 AS [p:a] FOR XML RAW('p:r');
GO
-- 50.9 After sp_cursorprepexec whose query fails to compile, a FOR XML
-- without the clause gets no declarations. T-SQL returns 208 for the
-- missing table and 8180, then <Emp EmpID="1"/>
DECLARE @p INT, @h INT, @s INT = 2, @c INT = 1, @r INT;
EXEC sp_cursorprepexec @p OUTPUT, @h OUTPUT, NULL, N'WITH XMLNAMESPACES(''http://example.com/ns1'' AS ns1)
SELECT (SELECT a AS [ns1:a] FROM forxml_ns_no_such_table
        FOR XML RAW(''ns1:r''), TYPE) AS x', @s OUTPUT, @c OUTPUT, @r OUTPUT;
GO
SELECT EmpID FROM hcc2a85_forxml_ns_employees WHERE EmpID = 1 FOR XML RAW('Emp');
GO
-- 50.10 ALTER FUNCTION makes the same checks (T-SQL 6873), and the
-- function keeps its earlier body (T-SQL
-- <row xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"><a>1</a><b xsi:nil="true"/></row>)
CREATE FUNCTION hcc2a85_forxml_ns_itvf_alter() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://www.w3.org/2001/XMLSchema-instance' AS xsi)
    SELECT (SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL, TYPE) AS x);
GO
ALTER FUNCTION hcc2a85_forxml_ns_itvf_alter() RETURNS TABLE AS RETURN (
    WITH XMLNAMESPACES('http://wrong.uri' AS xsi)
    SELECT (SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL, TYPE) AS x);
GO
SELECT x FROM hcc2a85_forxml_ns_itvf_alter();
GO
DROP FUNCTION hcc2a85_forxml_ns_itvf_alter;
GO
-- ============================================
-- SECTION 51: A whitespace-only or invalid-character URI outside CREATE
-- T-SQL rejects both at CREATE (6874, 6875). Earlier versions took them;
-- only a restore (and so a major version upgrade) still keeps such a URI
-- as written, so the database restores. Everything else rejects it: a
-- batch with check_function_bodies off, a call of a routine stored by an
-- earlier version (not tested here: this version cannot store one), and
-- sp_describe_*.
-- ============================================
-- 51.1 check_function_bodies off does not let CREATE store such a body:
-- both CREATEs fail, and 51.2 finds neither procedure
SELECT set_config('check_function_bodies', 'off', false) AS cfb;
GO
CREATE PROCEDURE hcc2a85_forxml_ns_stored_ws @run INT AS
BEGIN
    IF @run = 1
        WITH XMLNAMESPACES('   ' AS p) SELECT 1 AS [p:a] FOR XML RAW;
    SELECT 'ran' AS r;
END;
GO
DECLARE @s NVARCHAR(MAX) = N'CREATE PROCEDURE hcc2a85_forxml_ns_stored_ctl @run INT AS
BEGIN
    IF @run = 1
        WITH XMLNAMESPACES(''urn:a' + NCHAR(1) + N'b'' AS p) SELECT 1 AS [p:a] FOR XML RAW;
    SELECT ''ran'' AS r;
END;';
EXEC (@s);
GO
-- 51.2 A batch with check_function_bodies off: FOR XML (DEFAULT and a
-- prefix) and an XML method
WITH XMLNAMESPACES(DEFAULT '  ') SELECT 1 AS a FOR XML RAW;
GO
WITH XMLNAMESPACES('   ' AS p) SELECT CAST('<r/>' AS XML).exist('/r/p:a') AS e;
GO
SELECT set_config('check_function_bodies', 'on', false) AS cfb;
GO
SELECT COUNT(*) AS stored FROM sys.procedures
WHERE name IN ('hcc2a85_forxml_ns_stored_ws', 'hcc2a85_forxml_ns_stored_ctl');
GO
-- 51.3 sp_describe_first_result_set and sp_describe_undeclared_parameters
EXEC sp_describe_first_result_set N'WITH XMLNAMESPACES(''   '' AS p) SELECT 1 AS [p:a] FOR XML RAW';
GO
EXEC sp_describe_undeclared_parameters N'WITH XMLNAMESPACES(DEFAULT ''  '') SELECT @a AS a FOR XML RAW';
GO
-- 51.4 ALTER rejects the same clause, and the procedure keeps its body
CREATE PROCEDURE hcc2a85_forxml_ns_stored_ws @run INT AS SELECT 'ran' AS r;
GO
ALTER PROCEDURE hcc2a85_forxml_ns_stored_ws @run INT AS
    WITH XMLNAMESPACES('   ' AS p) SELECT 1 AS [p:a] FOR XML RAW;
GO
EXEC hcc2a85_forxml_ns_stored_ws 0;
GO
DROP PROCEDURE hcc2a85_forxml_ns_stored_ws;
GO
-- ============================================
-- SECTION 52: Prepared statements (sp_prepare, sp_prepexec, sp_execute)
-- sp_prepare plans the statement before it runs, so the declarations of
-- its clause must reach that plan; every sp_execute reuses it.
-- ============================================
CREATE TABLE hcc2a85_forxml_ns_prep_t (id INT PRIMARY KEY, n NVARCHAR(10));
INSERT INTO hcc2a85_forxml_ns_prep_t VALUES (1, N'one'), (2, NULL);
GO
CREATE PROCEDURE hcc2a85_forxml_ns_prep_p AS
    WITH XMLNAMESPACES('urn:p' AS p) SELECT id AS [p:id] FROM hcc2a85_forxml_ns_prep_t WHERE id = 1 FOR XML RAW('p:r');
GO
CREATE FUNCTION hcc2a85_forxml_ns_prep_f (@i INT) RETURNS XML AS
BEGIN
    DECLARE @r XML;
    WITH XMLNAMESPACES('urn:f' AS f) SELECT @r = (SELECT @i AS [f:x] FOR XML RAW('f:r'), TYPE);
    RETURN @r;
END;
GO
CREATE VIEW hcc2a85_forxml_ns_prep_v AS
    WITH XMLNAMESPACES('urn:v' AS v)
    SELECT id, (SELECT t2.id AS [v:id] FROM hcc2a85_forxml_ns_prep_t AS t2 WHERE t2.id = hcc2a85_forxml_ns_prep_t.id FOR XML RAW('v:r'), TYPE) AS fx
    FROM hcc2a85_forxml_ns_prep_t;
GO
-- 52.1 sp_prepare, sp_execute twice, statements with no clause and with
-- another clause, then sp_execute again. T-SQL returns
-- <a:root xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:a="urn:a"><a:r><a:id>1</a:id><a:n>one</a:n></a:r><a:r><a:id>2</a:id><a:n xsi:nil="true"/></a:r></a:root>,
-- the same for row 2 only, <row x="1"/>, <a:z xmlns:a="urn:z" a:x="1"/>,
-- then the first result again
DECLARE @h INT;
EXEC sp_prepare @h OUTPUT, N'@i INT', N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT id AS [a:id], n AS [a:n] FROM hcc2a85_forxml_ns_prep_t WHERE id >= @i ORDER BY id FOR XML RAW(''a:r''), ELEMENTS XSINIL, ROOT(''a:root'')';
EXEC sp_execute @h, 1;
EXEC sp_execute @h, 2;
SELECT 1 AS x FOR XML RAW;
WITH XMLNAMESPACES('urn:z' AS a) SELECT 1 AS [a:x] FOR XML RAW('a:z');
EXEC sp_execute @h, 1;
EXEC sp_unprepare @h;
GO
-- 52.2 AUTO and PATH through sp_prepare. T-SQL returns
-- <forxml_ns_prep_t xmlns:a="urn:a" a:id="1" a:n="one"/> and
-- <a:root xmlns:a="urn:a"><a:row a:id="2"/></a:root>
DECLARE @h1 INT, @h2 INT;
EXEC sp_prepare @h1 OUTPUT, N'@i INT', N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT id AS [a:id], n AS [a:n] FROM hcc2a85_forxml_ns_prep_t WHERE id = @i FOR XML AUTO';
EXEC sp_prepare @h2 OUTPUT, N'@i INT', N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT id AS [@a:id], n AS [a:n] FROM hcc2a85_forxml_ns_prep_t WHERE id = @i FOR XML PATH(''a:row''), ROOT(''a:root''), TYPE';
EXEC sp_execute @h1, 1;
EXEC sp_execute @h2, 2;
EXEC sp_unprepare @h1;
EXEC sp_unprepare @h2;
GO
-- 52.3 sp_prepexec, then sp_execute on its handle. T-SQL returns
-- <a:r xmlns:a="urn:a" a:id="1"/> and <a:r xmlns:a="urn:a" a:id="2"/>
DECLARE @h INT;
EXEC sp_prepexec @h OUTPUT, N'@i INT', N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT id AS [a:id] FROM hcc2a85_forxml_ns_prep_t WHERE id = @i FOR XML RAW(''a:r'')', 1;
EXEC sp_execute @h, 2;
EXEC sp_unprepare @h;
GO
-- 52.4 Two prepared handles binding p to different URIs, run in turns:
-- neither takes the other's declarations. sp_prepexec runs at once, so
-- T-SQL returns <p:r xmlns:p="urn:2" p:x="2"/>, <p:r xmlns:p="urn:1" p:x="1"/>,
-- then both again in the same order
DECLARE @h1 INT, @h2 INT;
EXEC sp_prepare @h1 OUTPUT, NULL, N'WITH XMLNAMESPACES(''urn:1'' AS p) SELECT 1 AS [p:x] FOR XML RAW(''p:r'')';
EXEC sp_prepexec @h2 OUTPUT, NULL, N'WITH XMLNAMESPACES(''urn:2'' AS p) SELECT 2 AS [p:x] FOR XML RAW(''p:r'')';
EXEC sp_execute @h1;
EXEC sp_execute @h2;
EXEC sp_execute @h1;
EXEC sp_unprepare @h1;
EXEC sp_unprepare @h2;
GO
-- 52.5 The handle still works after an execution fails, also from a
-- later batch. T-SQL returns <a:r xmlns:a="urn:a" a:q="10"/>, a divide by
-- zero error (Babelfish words it as division by zero), then
-- <a:r xmlns:a="urn:a" a:q="5"/>
CREATE TABLE #forxml_ns_prep_h (h INT);
DECLARE @h INT;
EXEC sp_prepare @h OUTPUT, N'@i INT', N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT 10 / @i AS [a:q] FOR XML RAW(''a:r'')';
INSERT INTO #forxml_ns_prep_h VALUES (@h);
EXEC sp_execute @h, 1;
GO
DECLARE @h INT = (SELECT h FROM #forxml_ns_prep_h);
EXEC sp_execute @h, 0;
GO
DECLARE @h INT = (SELECT h FROM #forxml_ns_prep_h);
EXEC sp_execute @h, 2;
EXEC sp_unprepare @h;
DROP TABLE #forxml_ns_prep_h;
GO
-- 52.6 A prepared statement whose clause binds the prefix elsewhere calls
-- a procedure, a function and a view with clauses of their own; each keeps
-- its own. T-SQL returns <p:r xmlns:p="urn:p" p:id="1"/> twice,
-- <f:r xmlns:f="urn:f" f:x="3"/>, and rows 1 and 2 with
-- <v:r xmlns:v="urn:v" v:id="1"/> and <v:r xmlns:v="urn:v" v:id="2"/>
DECLARE @h1 INT, @h2 INT, @h3 INT;
EXEC sp_prepare @h1 OUTPUT, NULL, N'EXEC hcc2a85_forxml_ns_prep_p';
EXEC sp_execute @h1;
EXEC sp_execute @h1;
EXEC sp_prepare @h2 OUTPUT, N'@i INT', N'WITH XMLNAMESPACES(''urn:outer'' AS f) SELECT dbo.hcc2a85_forxml_ns_prep_f(@i) AS x';
EXEC sp_execute @h2, 3;
EXEC sp_prepexec @h3 OUTPUT, NULL, N'WITH XMLNAMESPACES(''urn:outer'' AS v) SELECT id, fx FROM hcc2a85_forxml_ns_prep_v ORDER BY id';
EXEC sp_unprepare @h1;
EXEC sp_unprepare @h2;
EXEC sp_unprepare @h3;
GO
-- 52.7 A prefix the prepared text does not declare fails when it is
-- prepared (T-SQL 6846, which ends the batch, so the SELECT does not run)
DECLARE @h INT;
EXEC sp_prepare @h OUTPUT, NULL, N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT 1 AS [b:x] FOR XML RAW(''a:r'')';
SELECT CASE WHEN @h IS NULL THEN 'no handle' ELSE 'handle' END AS h;
GO
DECLARE @h INT;
EXEC sp_prepexec @h OUTPUT, NULL, N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT 1 AS [b:x] FOR XML RAW(''a:r'')';
SELECT CASE WHEN @h IS NULL THEN 'no handle' ELSE 'handle' END AS h;
GO
-- 52.8 After sp_unprepare, the next statements do not see the declarations
-- of the freed handle. T-SQL returns <r x="1"/> and then 6846 for 'a:x'
DECLARE @h INT;
EXEC sp_prepexec @h OUTPUT, NULL, N'WITH XMLNAMESPACES(''urn:a'' AS a) SELECT 1 AS [a:x] FOR XML RAW(''a:r'')';
EXEC sp_unprepare @h;
SELECT 1 AS x FOR XML RAW('r');
GO
SELECT 1 AS [a:x] FOR XML PATH('r');
GO
DROP VIEW hcc2a85_forxml_ns_prep_v;
GO
DROP FUNCTION hcc2a85_forxml_ns_prep_f;
GO
DROP PROCEDURE hcc2a85_forxml_ns_prep_p;
GO
DROP TABLE hcc2a85_forxml_ns_prep_t;
GO
-- ============================================
-- SECTION 53: RAW and AUTO column prefixes with TYPE and no clause
-- With TYPE the result is an xml value, so T-SQL checks a prefixed RAW or
-- AUTO column alias even when no WITH XMLNAMESPACES clause is in scope
-- (6846). Without TYPE the alias passes through unchanged.
-- ============================================
CREATE TABLE hcc2a85_forxml_ns_ty_t (id INT, n NVARCHAR(20));
INSERT INTO hcc2a85_forxml_ns_ty_t VALUES (1, N'one'), (2, NULL);
GO
-- 53.1 Nested TYPE in a derived table (T-SQL 6846)
SELECT d.x FROM (SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x) d;
GO
-- 53.2 Scalar subquery with TYPE (T-SQL 6846)
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x;
GO
-- 53.3 Top-level RAW with TYPE (T-SQL 6846)
SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE;
GO
-- 53.4 AUTO with TYPE, also with ROOT (T-SQL 6846)
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML AUTO, TYPE) AS x;
GO
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), ROOT('top'), TYPE) AS x;
GO
-- 53.5 Without TYPE the alias is kept as written (T-SQL <r a:id="1"/>)
SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r');
GO
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r')) AS x;
GO
-- 53.6 With TYPE and a clause that declares the prefix (T-SQL <r xmlns:a="urn:a" a:id="1"/>)
WITH XMLNAMESPACES('urn:a' AS a)
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x;
GO
-- 53.7 An unprefixed alias with TYPE is unchanged (T-SQL <r id="1"/>)
SELECT (SELECT id AS [id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x;
GO
-- 53.8 DECLARE CURSOR over the query (T-SQL 6846)
DECLARE @x XML;
DECLARE forxml_ns_ty_c CURSOR FOR SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE);
OPEN forxml_ns_ty_c; FETCH NEXT FROM forxml_ns_ty_c INTO @x; CLOSE forxml_ns_ty_c; DEALLOCATE forxml_ns_ty_c;
SELECT CAST(@x AS NVARCHAR(MAX)) AS x;
GO
-- 53.9 sp_executesql (T-SQL 6846)
EXEC sp_executesql N'SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW(''r''), TYPE) AS x';
GO
-- 53.10 API cursor (T-SQL 6846, no handle)
DECLARE @c INT;
EXEC sp_cursoropen @c OUTPUT, N'SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW(''r''), TYPE) AS x', 2, 8193;
SELECT CASE WHEN @c IS NULL OR @c = 0 THEN 'no handle' ELSE 'handle' END AS h;
GO
-- 53.11 CREATE PROCEDURE is rejected (T-SQL 6846 at CREATE), so EXEC finds no procedure
CREATE PROCEDURE hcc2a85_forxml_ns_ty_p AS
    SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x;
GO
EXEC hcc2a85_forxml_ns_ty_p;
GO
-- 53.12 CREATE VIEW is rejected, so the SELECT finds no view
CREATE VIEW hcc2a85_forxml_ns_ty_v AS
    SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x;
GO
SELECT CAST(x AS NVARCHAR(MAX)) AS x FROM hcc2a85_forxml_ns_ty_v;
GO
-- 53.13 An inline TVF is rejected at CREATE (T-SQL 6846 at CREATE FUNCTION)
CREATE FUNCTION hcc2a85_forxml_ns_ty_f() RETURNS TABLE AS RETURN
    (SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x);
GO
SELECT CAST(x AS NVARCHAR(MAX)) AS x FROM dbo.hcc2a85_forxml_ns_ty_f();
GO
-- 53.14 A trigger body is rejected at CREATE TRIGGER, so the INSERT runs no trigger
CREATE TRIGGER hcc2a85_forxml_ns_ty_tr ON hcc2a85_forxml_ns_ty_t AFTER INSERT AS
    SELECT (SELECT id AS [a:id] FROM inserted FOR XML RAW('r'), TYPE) AS x;
GO
INSERT INTO hcc2a85_forxml_ns_ty_t VALUES (3, N'three');
GO
-- 53.15 A scalar function body with TYPE is rejected at CREATE FUNCTION
CREATE FUNCTION hcc2a85_forxml_ns_ty_sf() RETURNS XML AS
BEGIN
    RETURN (SELECT 1 AS [a:id] FOR XML RAW('r'), TYPE);
END
GO
SELECT CAST(dbo.hcc2a85_forxml_ns_ty_sf() AS NVARCHAR(MAX)) AS x;
GO
-- 53.16 A DECLARE initializer and a SET with TYPE (T-SQL 6846 for both)
DECLARE @x XML = (SELECT 1 AS [a:id] FOR XML RAW('r'), TYPE);
SELECT CAST(@x AS NVARCHAR(MAX)) AS x;
GO
DECLARE @x XML;
SET @x = (SELECT 1 AS [a:id] FOR XML RAW('r'), TYPE);
SELECT CAST(@x AS NVARCHAR(MAX)) AS x;
GO
-- 53.17 The predefined xml prefix is always bound, so xml:lang with TYPE is
-- accepted by RAW and by AUTO, as in T-SQL. Only acceptance is checked here.
SELECT CASE WHEN (SELECT N'en' AS [xml:lang], 1 AS id FOR XML RAW('r'), TYPE) IS NOT NULL THEN 'accepted' END AS r;
GO
SELECT CASE WHEN (SELECT N'en' AS [xml:lang], id FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML AUTO, TYPE) IS NOT NULL THEN 'accepted' END AS r;
GO
-- 53.18 ALTER PROCEDURE is checked as CREATE is: the ALTER is rejected (6846)
-- and the procedure keeps its earlier body
CREATE PROCEDURE hcc2a85_forxml_ns_ty_p2 AS
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r')) AS x;
GO
ALTER PROCEDURE hcc2a85_forxml_ns_ty_p2 AS
SELECT (SELECT id AS [a:id] FROM hcc2a85_forxml_ns_ty_t WHERE id = 1 FOR XML RAW('r'), TYPE) AS x;
GO
EXEC hcc2a85_forxml_ns_ty_p2;
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_ty_p2;
GO
DROP TRIGGER IF EXISTS hcc2a85_forxml_ns_ty_tr;
GO
DROP FUNCTION IF EXISTS hcc2a85_forxml_ns_ty_sf;
GO
DROP FUNCTION IF EXISTS hcc2a85_forxml_ns_ty_f;
GO
DROP VIEW IF EXISTS hcc2a85_forxml_ns_ty_v;
GO
DROP PROCEDURE IF EXISTS hcc2a85_forxml_ns_ty_p;
GO
DROP TABLE hcc2a85_forxml_ns_ty_t;
GO
-- ============================================
-- SECTION 54: A double-quoted URI with QUOTED_IDENTIFIER OFF
-- With QUOTED_IDENTIFIER OFF a double-quoted literal is a string, so it can
-- be a namespace URI. T-SQL refuses XML data type methods with
-- QUOTED_IDENTIFIER OFF (54.8), so only FOR XML uses it.
-- ============================================
SET QUOTED_IDENTIFIER OFF;
GO
-- 54.1 FOR XML RAW. T-SQL returns <Row xmlns:a="urn:dq" a:x="1"/>
WITH XMLNAMESPACES("urn:dq" AS a) SELECT 1 AS [a:x] FOR XML RAW('Row');
GO
-- 54.2 DEFAULT and a doubled quote. T-SQL returns
-- <Row xmlns:a="urn:a&quot;b" xmlns="urn:d"><a:x>1</a:x></Row>
WITH XMLNAMESPACES(DEFAULT "urn:d", "urn:a""b" AS a) SELECT 1 AS [a:x] FOR XML RAW('Row'), ELEMENTS;
GO
-- 54.3 With a CTE. T-SQL returns <a:E xmlns:a="urn:dq" a:v="1"/>
WITH XMLNAMESPACES("urn:dq" AS a), c AS (SELECT 1 AS v) SELECT v AS [a:v] FROM c FOR XML RAW('a:E');
GO
-- 54.4 Other double-quoted strings in the statement are still strings.
-- T-SQL returns <Row xmlns:a="urn:dq" a:x="hi"/>
WITH XMLNAMESPACES("urn:dq" AS a) SELECT "hi" AS [a:x] FOR XML RAW('Row');
GO
-- 54.5 In a procedure created with QUOTED_IDENTIFIER OFF, run with it ON:
-- the procedure keeps the setting it was created with. T-SQL returns
-- <Row xmlns:a="urn:dq" a:x="1"/>
CREATE PROCEDURE hcc2a85_forxml_ns_dq_proc AS
    WITH XMLNAMESPACES("urn:dq" AS a) SELECT 1 AS [a:x] FOR XML RAW('Row');
GO
SET QUOTED_IDENTIFIER ON;
GO
EXEC hcc2a85_forxml_ns_dq_proc;
GO
SET QUOTED_IDENTIFIER OFF;
GO
DROP PROCEDURE hcc2a85_forxml_ns_dq_proc;
GO
-- 54.6 Errors still use the URI as written (T-SQL 6874)
WITH XMLNAMESPACES("" AS a) SELECT 1 AS [a:x] FOR XML RAW('Row');
GO
-- 54.7 The clause ahead of INSERT and UPDATE. T-SQL returns
-- 1 <Row xmlns:a="urn:up" a:x="2"/>
CREATE TABLE #forxml_ns_dq_t (id INT, x NVARCHAR(200));
GO
WITH XMLNAMESPACES("urn:dq" AS a)
INSERT INTO #forxml_ns_dq_t SELECT 1, (SELECT 1 AS [a:x] FOR XML RAW('Row'));
GO
WITH XMLNAMESPACES("urn:up" AS a)
UPDATE #forxml_ns_dq_t SET x = (SELECT 2 AS [a:x] FOR XML RAW('Row')) WHERE id = 1;
GO
SELECT id, x FROM #forxml_ns_dq_t;
GO
DROP TABLE #forxml_ns_dq_t;
GO
-- 54.8 An XML data type method is refused with QUOTED_IDENTIFIER OFF
-- (T-SQL 1934, with a longer list of features in the message)
DECLARE @d XML = '<r xmlns:p="urn:dq"><p:n>1</p:n></r>';
WITH XMLNAMESPACES("urn:dq" AS p) SELECT @d.value('(/r/p:n)[1]', 'INT') AS v;
GO
-- 54.9 A doubled double quote and a semicolon in the URI. T-SQL returns
-- <Row xmlns:ns1="x'; SELECT 1; --&quot;y" ns1:a="1"/>
WITH XMLNAMESPACES("x'; SELECT 1; --""y" AS ns1) SELECT 1 AS [ns1:a] FOR XML RAW('Row');
GO
SET QUOTED_IDENTIFIER ON;
GO

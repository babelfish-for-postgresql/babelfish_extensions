-- Should throw Error , att-centric after normal columns
SELECT  String as param1, hello.String as [@param2] FROM for_xml_path hello ORDER BY SequenceNumber FOR XML PATH('hello')
GO

-- Should throw error, PATH supplied is NULL
SELECT hello.String as [@param2] FROM for_xml_path hello ORDER BY SequenceNumber FOR XML PATH('')
GO


-- NORMAL Usecase both types of columns
SELECT hello.String as [@param2] , string  FROM for_xml_path hello ORDER BY SequenceNumber FOR XML PATH
GO

-- Only att-centric columns
SELECT String as [@param2]  FROM for_xml_path ORDER BY SequenceNumber FOR XML PATH
GO

-- Complex expression without column name , should not add a <?column?> tag
SELECT ' '+string  FROM for_xml_path hello ORDER BY SequenceNumber FOR XML PATH('')
GO

-- Complex expression without column name , should not add a <?column?> tag
SELECT ' '+string  FROM for_xml_path hello ORDER BY SequenceNumber FOR XML PATH
GO

-- Dep Objects
SELECT * FROM for_xml_path_v1
GO

SELECT * FROM for_xml_path_v2
GO

SELECT * FROM for_xml_path_v3
GO

SELECT * FROM for_xml_path_v4
GO

EXEC for_xml_path_p1
GO

EXEC for_xml_path_p2
GO

EXEC for_xml_path_p3
GO

EXEC for_xml_path_p4
GO

-- BABEL-5364
-- Crash causing query
SELECT col1 from for_xml_path_all_null FOR XML PATH('')
GO

SELECT col1 from for_xml_path_all_null FOR XML PATH(''), ELEMENTS, TYPE
GO

SELECT Top 10 col1 from for_xml_path_all_null FOR XML PATH('element')
GO


-- The predefined xml prefix. T-SQL binds 'xml' to
-- http://www.w3.org/XML/1998/namespace without a declaration and never emits
-- xmlns:xml, also when WITH XMLNAMESPACES binds it.
-- PATH attribute, no WITH XMLNAMESPACES. T-SQL returns <r xml:lang="en"/>
SELECT 'en' AS [@xml:lang] FOR XML PATH('r')
GO

-- Quoted alias and alias = expression forms
SELECT 'en' AS '@xml:lang' FOR XML PATH('r')
GO

SELECT [@xml:lang] = 'en' FOR XML PATH('r')
GO

-- Through a derived table, with an element column
SELECT * FROM (SELECT 'en' AS [@xml:lang], 'Alice' AS t) d FOR XML PATH('r')
GO

-- PATH element named xml:lang
SELECT 'en' AS [xml:lang] FOR XML PATH('r')
GO

-- PATH element named xml:lang with ELEMENTS XSINIL
SELECT 'en' AS [xml:lang] FOR XML PATH('r'), ELEMENTS XSINIL
GO

-- RAW and AUTO column names with no namespace other than xml in scope:
-- xml:lang, not _x0078_ml:lang. T-SQL writes xml:xml:lang here, which is not
-- namespace-well-formed, so Babelfish intentionally writes xml:lang
SELECT 'en' AS [xml:lang], 1 AS a FOR XML RAW('r')
GO

SELECT 'en' AS [xml:space] FOR XML RAW('xml:r')
GO

SELECT 'en' AS [xml:lang], 1 AS a FOR XML RAW('r'), TYPE
GO

SELECT 'en' AS [xml:lang] FOR XML RAW('r'), ELEMENTS XSINIL
GO

SELECT d.id, d.[xml:lang] FROM (SELECT 1 AS id, 'en' AS [xml:lang]) d FOR XML AUTO
GO

SELECT d.[xml:lang] FROM (SELECT 'en' AS [xml:lang]) d FOR XML AUTO, ELEMENTS
GO

-- An AUTO table alias keeps xml:t
SELECT [xml:t].a FROM (SELECT 1 AS a) [xml:t] FOR XML AUTO
GO

-- xml prefix on the row name and the ROOT name
SELECT 1 AS a FOR XML RAW('xml:r')
GO

SELECT 1 AS a FOR XML PATH('r'), ROOT('xml:root')
GO

-- xml: with no local part, or with a further colon, is not a valid name
SELECT 1 AS [@xml:] FOR XML PATH('r')
GO

SELECT 1 AS a FOR XML RAW('xml:')
GO

SELECT 1 AS a FOR XML PATH('r'), ROOT('xml:')
GO

SELECT 1 AS [@xml:a:b] FOR XML PATH('r')
GO

SELECT 1 AS [xml::a] FOR XML PATH('r')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [@xml:] FOR XML PATH('r')
GO

-- RAW('') with ELEMENTS XSINIL puts xmlns:xsi on each element
SELECT 'en' AS [xml:lang] FOR XML RAW(''), ELEMENTS XSINIL
GO

-- Prefixes are case-sensitive: XML is not the xml prefix, so this still fails
SELECT 'en' AS [@XML:lang] FOR XML PATH('r')
GO

-- Another prefix declared, xml used without a declaration
WITH XMLNAMESPACES('urn:a' AS a)
SELECT 'en' AS [@xml:lang], 1 AS [a:x] FOR XML PATH('r')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT 'en' AS [xml:lang], 1 AS [a:x] FOR XML RAW('r')
GO

WITH XMLNAMESPACES(DEFAULT 'urn:d')
SELECT 'en' AS [xml:lang] FOR XML RAW('r'), ELEMENTS
GO

WITH XMLNAMESPACES('http://www.w3.org/2001/XMLSchema-instance' AS xsi)
SELECT 'en' AS [xml:lang] FOR XML RAW('r')
GO

-- xml declared with its own URI: no xmlns:xml on the row or ROOT
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 'en' AS [@xml:lang], 'Alice' AS t FOR XML PATH('r')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml, 'urn:a' AS a)
SELECT 'en' AS [@xml:lang], 1 AS [a:x] FOR XML PATH('r'), ROOT('root')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml, DEFAULT 'urn:d')
SELECT 'en' AS [@xml:lang], 1 AS x FOR XML PATH('r')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 'en' AS [@xml:lang] FOR XML PATH('r'), TYPE
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 'en' AS [xml:lang] FOR XML RAW('r'), ELEMENTS
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml, 'urn:a' AS a)
SELECT d.[a:id], d.[xml:lang] FROM (SELECT 1 AS [a:id], 'en' AS [xml:lang]) d
FOR XML AUTO, ROOT('root')
GO

-- A clause that declares only xml leaves XSINIL as without a clause
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT n FROM (VALUES (CAST(NULL AS VARCHAR(10))), ('b')) d(n)
FOR XML RAW, ELEMENTS XSINIL, ROOT('root')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT CAST(NULL AS VARCHAR(10)) AS n FOR XML PATH(''), ELEMENTS XSINIL
GO

-- xml bound to another URI is still rejected
WITH XMLNAMESPACES('urn:other' AS xml)
SELECT 'en' AS [@xml:lang] FOR XML PATH('r')
GO

-- In a procedure, with and without the declaration
CREATE PROCEDURE for_xml_path_xml_prefix_proc AS
BEGIN
    SELECT 'en' AS [@xml:lang] FOR XML PATH('r');
    WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml, 'urn:a' AS a)
    SELECT 'en' AS [xml:lang], 1 AS [a:x] FOR XML RAW('r');
END;
GO

EXEC for_xml_path_xml_prefix_proc
GO

DROP PROCEDURE for_xml_path_xml_prefix_proc
GO

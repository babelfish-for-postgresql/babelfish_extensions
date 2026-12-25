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


-- The predefined xml prefix: bound without a declaration, never written as
-- xmlns:xml. Error texts match T-SQL, under Babelfish's own error code.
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

-- RAW and AUTO, no namespace other than xml: written xml:lang, not _x0078_ml:lang
-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT 'en' AS [xml:lang], 1 AS a FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes the column as xml:xml:space here
SELECT 'en' AS [xml:space] FOR XML RAW('xml:r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT 'en' AS [xml:lang], 1 AS a FOR XML RAW('r'), TYPE
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT 'en' AS [xml:lang] FOR XML RAW('r'), ELEMENTS XSINIL
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT d.id, d.[xml:lang] FROM (SELECT 1 AS id, 'en' AS [xml:lang]) d FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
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

SELECT 1 AS a FOR XML PATH('xml:r')
GO

-- Row and ROOT names are checked with or without WITH XMLNAMESPACES
SELECT 1 AS a FOR XML RAW('zz:r')
GO

SELECT 1 AS a FOR XML RAW('r'), ROOT('zz:r')
GO

-- xml: with no local part, or with a further colon, is not a valid name
SELECT 1 AS [@xml:] FOR XML PATH('r')
GO

SELECT 1 AS a FOR XML RAW('xml:')
GO

SELECT 1 AS a FOR XML PATH('r'), ROOT('xml:')
GO

SELECT 1 AS a FOR XML RAW('xml:a:b')
GO

SELECT 1 AS a FOR XML RAW('r'), ROOT('xml:a:b')
GO

SELECT 1 AS [@xml:a:b] FOR XML PATH('r')
GO

SELECT 1 AS [xml::a] FOR XML PATH('r')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [@xml:] FOR XML PATH('r')
GO

-- RAW('') with ELEMENTS XSINIL puts xmlns:xsi on each element
-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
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

-- A FOR XML subquery, with and without an outer WITH XMLNAMESPACES
SELECT (SELECT 'en' AS [xml:lang], 1 AS a FOR XML PATH('i'), TYPE) AS c FOR XML PATH('o')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT (SELECT 'en' AS [xml:lang], 1 AS [a:x] FOR XML PATH('i'), TYPE) AS c FOR XML PATH('o')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang in the inner RAW
SELECT (SELECT 'en' AS [xml:lang] FOR XML RAW('i'), TYPE) AS c FOR XML PATH('o')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT (SELECT 'en' AS [xml:lang] FOR XML RAW('i'), TYPE) AS c FOR XML PATH('o')
GO

SELECT (SELECT 1 AS [@xml:] FOR XML PATH('i'), TYPE) AS c FOR XML PATH('o')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT (SELECT 1 AS [xml:a:b] FOR XML RAW('i'), TYPE) AS c FOR XML PATH('o')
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

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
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

-- An invalid xml name in a procedure with no WITH XMLNAMESPACES
-- Known difference, BABEL-7391: T-SQL creates the procedure and raises 6850 only at EXEC (pre-existing)
CREATE PROCEDURE for_xml_path_xml_prefix_bad_proc AS
SELECT 1 AS [@xml:] FOR XML PATH('r')
GO

-- Known difference, BABEL-7391: T-SQL raises 6850 here; Babelfish raised it at CREATE (pre-existing)
EXEC for_xml_path_xml_prefix_bad_proc
GO

DROP PROCEDURE IF EXISTS for_xml_path_xml_prefix_bad_proc
GO

-- In a view and an inline table-valued function
CREATE VIEW for_xml_path_xml_prefix_view AS
SELECT (SELECT 'en' AS [@xml:lang] FOR XML PATH('r'), TYPE) AS p,
       (SELECT 'en' AS [xml:lang] FOR XML RAW('r'), TYPE) AS r
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang in the RAW column
SELECT * FROM for_xml_path_xml_prefix_view
GO

DROP VIEW for_xml_path_xml_prefix_view
GO

CREATE FUNCTION for_xml_path_xml_prefix_func() RETURNS TABLE AS
RETURN (SELECT (SELECT 'en' AS [@xml:lang] FOR XML PATH('r'), TYPE) AS p,
               (SELECT 'en' AS [xml:lang] FOR XML RAW('r'), TYPE) AS r)
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang in the RAW column
SELECT * FROM for_xml_path_xml_prefix_func()
GO

DROP FUNCTION for_xml_path_xml_prefix_func
GO

-- A table column named xml:lang or xml:, with no alias
CREATE TABLE for_xml_path_xml_prefix_tbl (id INT, [xml:lang] VARCHAR(10), [xml:] INT)
GO

INSERT INTO for_xml_path_xml_prefix_tbl VALUES (1, 'en', 2)
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT id, [xml:lang] FROM for_xml_path_xml_prefix_tbl FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT id, [xml:lang] FROM for_xml_path_xml_prefix_tbl FOR XML AUTO
GO

SELECT id, [xml:lang] FROM for_xml_path_xml_prefix_tbl FOR XML PATH('r')
GO

-- Known difference, BABEL-7391: T-SQL raises 6850 for a table column too; Babelfish checks only aliases (pre-existing)
SELECT [xml:] FROM for_xml_path_xml_prefix_tbl FOR XML PATH('r')
GO

-- Known difference, BABEL-7391: T-SQL raises 6850 for a table column too; Babelfish checks only aliases (pre-existing)
WITH XMLNAMESPACES('urn:a' AS a)
SELECT [xml:] FROM for_xml_path_xml_prefix_tbl FOR XML RAW('r')
GO

DROP TABLE for_xml_path_xml_prefix_tbl
GO

SELECT d.[xml:lang] FROM (SELECT 'en' AS [xml:lang]) d FOR XML PATH('r')
GO

-- RAW and AUTO, no namespace other than xml: names are not checked, but with
-- TYPE an undeclared prefix raises 6846
-- Known difference, BABEL-7391: T-SQL writes xml:xml: here
SELECT 1 AS [xml:] FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:a:b here
SELECT t.[xml:a:b] FROM (SELECT 1 AS [xml:a:b]) t FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:a:b here
SELECT 1 AS [xml:a:b] FOR XML RAW('r'), TYPE
GO

-- Known difference, BABEL-7391: T-SQL returns 1; Babelfish cannot parse the TYPE result (pre-existing)
DECLARE @x XML = (SELECT 1 AS [xml:a:b] FOR XML RAW('r'), TYPE)
SELECT @x.value('(/r/@*)[1]', 'int')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml: here
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [xml:] FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml::a here
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [xml::a] FOR XML RAW('r'), ELEMENTS
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [zz:b] FOR XML RAW('r')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT (SELECT 1 AS [zz:b] FOR XML RAW('r'), TYPE).value('(/r/@*)[1]', 'int')
GO

-- With another namespace, RAW and AUTO reject an invalid xml name; the message
-- starts with a space, as in T-SQL
WITH XMLNAMESPACES('urn:a' AS a)
SELECT 1 AS [xml:] FOR XML RAW('r')
GO

WITH XMLNAMESPACES(DEFAULT 'urn:d')
SELECT 1 AS [xml:] FOR XML RAW('r')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT 1 AS [xml:a:b] FROM (SELECT 1 AS c) t FOR XML AUTO
GO

-- AUTO with TYPE
-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
SELECT t.id, t.[xml:lang] FROM (SELECT 1 AS id, 'en' AS [xml:lang]) t FOR XML AUTO, TYPE
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT t.id, t.[xml:lang] FROM (SELECT 1 AS id, 'en' AS [xml:lang]) t FOR XML AUTO, TYPE
GO

-- xml declared, RAW and AUTO with TYPE: no xmlns:xml
-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 'en' AS [xml:lang] FOR XML RAW('r'), TYPE
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT t.id, t.[xml:lang] FROM (SELECT 1 AS id, 'en' AS [xml:lang]) t FOR XML AUTO, TYPE
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 'en' AS [xml:lang] FOR XML RAW('xml:r'), TYPE, ROOT('xml:root')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml, 'urn:a' AS a)
SELECT 'en' AS [xml:lang], 1 AS [a:b] FOR XML RAW('r'), TYPE
GO

-- A variable initializer
DECLARE @x XML = (SELECT 'en' AS [xml:lang] FOR XML PATH('r'), TYPE)
SELECT @x
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:lang here
DECLARE @x XML = (SELECT 'en' AS [xml:lang] FOR XML RAW('r'), TYPE)
SELECT @x
GO

-- Known difference, BABEL-7391: T-SQL returns NULL, as its value has xml:xml:lang
DECLARE @x XML = (SELECT 'en' AS [xml:lang] FOR XML RAW('r'), TYPE)
SELECT @x.value('(/r/@xml:lang)[1]', 'varchar(10)')
GO

DECLARE @x XML = (SELECT 1 AS [@xml:] FOR XML PATH('r'), TYPE)
SELECT @x
GO

-- _x0078_ml written in the alias is not the xml prefix
SELECT 'en' AS [_x0078_ml:lang] FOR XML RAW('r')
GO

SELECT t.[_x0078_ml:lang] FROM (SELECT 'en' AS [_x0078_ml:lang]) t FOR XML AUTO
GO

SELECT 'en' AS [@_x0078_ml:lang] FOR XML PATH('r')
GO

-- In RAW and AUTO the @ is part of the name, so the prefix is @xml
SELECT 'en' AS [@xml:lang] FOR XML RAW('r')
GO

SELECT t.[@xml:lang] FROM (SELECT 'en' AS [@xml:lang]) t FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL raises 6846 for the prefix _x0040_xml; Babelfish skips names with @ (pre-existing)
WITH XMLNAMESPACES('urn:a' AS a)
SELECT 'en' AS [@xml:lang] FOR XML RAW('r')
GO

-- Other names in the xml namespace
SELECT 'preserve' AS [@xml:space] FOR XML PATH('r')
GO

SELECT 'http://b/' AS [@xml:base] FOR XML PATH('r')
GO

SELECT 'i1' AS [@xml:id] FOR XML PATH('r')
GO

SELECT 'preserve' AS [xml:space], 'i1' AS [xml:id], 'u' AS [xml:base] FOR XML PATH('r')
GO

SELECT N'v' AS [@xml:é] FOR XML PATH('r')
GO

SELECT 'v' AS [xml:a-b.c] FOR XML PATH('r')
GO

-- A literal _x003A_ in the local part
-- Known difference, BABEL-7391: T-SQL writes xml:xml:a_x005F_x003A_b
SELECT 1 AS [xml:a_x003A_b] FOR XML RAW('r')
GO

SELECT 1 AS [@xml:a_x003A_b] FOR XML PATH('r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:a_x003A_b; Babelfish escapes the literal _x in PATH elements (pre-existing)
SELECT 1 AS [xml:a_x003A_b] FOR XML PATH('r')
GO

-- A literal _x003A_ is not an encoded colon: RAW and AUTO write _x005F_x003A_
SELECT 1 AS [b_x003A_c] FOR XML RAW('r')
GO

SELECT 1 AS [b_x003A_c_x003A_d] FOR XML RAW('r'), ELEMENTS
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT 1 AS [a:b_x003A_c] FOR XML RAW('r')
GO

SELECT t.c AS [b_x003A_c] FROM (SELECT 1 AS c) t FOR XML AUTO
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT t.c AS [a:b_x003A_c] FROM (SELECT 1 AS c) t FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL writes b_x003A_c; Babelfish escapes the literal _x in PATH elements (pre-existing)
SELECT 1 AS [b_x003A_c] FOR XML PATH('r')
GO

-- Known difference, BABEL-7391: T-SQL writes a:b_x003A_c; Babelfish escapes the literal _x in PATH elements (pre-existing)
WITH XMLNAMESPACES('urn:a' AS a)
SELECT 1 AS [a:b_x003A_c] FOR XML PATH('r')
GO

SELECT 1 AS [@b_x003A_c] FOR XML PATH('r')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT 1 AS [@a:b_x003A_c] FOR XML PATH('r')
GO

SELECT 1 AS [!x003A_b] FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes _x01F600_x003A_b, Babelfish _x1F600_x003A_b (pre-existing)
SELECT 1 AS [😀x003A_b] FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes t_x005F_x003A_u; Babelfish lowercases the alias (pre-existing)
SELECT [t_x003A_u].c FROM (SELECT 1 AS c) [t_x003A_u] FOR XML AUTO
GO

-- Mixed case is not the xml prefix
WITH XMLNAMESPACES('urn:a' AS a)
SELECT 'en' AS [Xml:lang] FOR XML RAW('r')
GO

SELECT 'en' AS [@Xml:lang] FOR XML PATH('r')
GO

WITH XMLNAMESPACES('urn:x' AS Xml)
SELECT 'en' AS [Xml:lang] FOR XML RAW('r')
GO

WITH XMLNAMESPACES('urn:x' AS XML)
SELECT 'en' AS [@XML:lang] FOR XML PATH('r')
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS XML)
SELECT 'en' AS [@XML:lang] FOR XML PATH('r')
GO

-- xmlns is reserved
WITH XMLNAMESPACES('urn:x' AS xmlns)
SELECT 1 AS a FOR XML RAW('r')
GO

-- RAW and AUTO with TYPE: an undeclared prefix raises 6846, xml names are not checked
SELECT 1 AS [zz:b] FOR XML RAW('r'), TYPE
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [zz:b] FOR XML RAW('r'), TYPE
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [a:] FOR XML RAW('r'), TYPE
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT 1 AS [zz:b] FROM (SELECT 1 AS c) t FOR XML AUTO, TYPE
GO

SELECT (SELECT 1 AS [zz:b] FOR XML RAW('r'), TYPE) AS c
GO

DECLARE @x XML = (SELECT 1 AS [zz:b] FOR XML RAW('r'), TYPE)
SELECT @x
GO

SELECT 1 AS [zz:b] FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml: here
SELECT 1 AS [xml:] FOR XML RAW('r'), TYPE
GO

SELECT 'en' AS [XML:lang] FOR XML RAW('r'), TYPE
GO

-- AUTO table aliases are checked when a namespace other than xml is declared
CREATE TABLE for_xml_path_xml_prefix_alias_tbl (a INT)
GO

INSERT INTO for_xml_path_xml_prefix_alias_tbl VALUES (1)
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [xml:a:b].a FROM for_xml_path_xml_prefix_alias_tbl AS [xml:a:b] FOR XML AUTO
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [xml:].a FROM for_xml_path_xml_prefix_alias_tbl AS [xml:] FOR XML AUTO, TYPE
GO

WITH XMLNAMESPACES(DEFAULT 'urn:d')
SELECT [xml::a].a FROM for_xml_path_xml_prefix_alias_tbl AS [xml::a] FOR XML AUTO, ELEMENTS
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] FOR XML AUTO
GO

WITH XMLNAMESPACES(DEFAULT 'urn:d')
SELECT [a:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [a:t] FOR XML AUTO
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [a:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [a:t] FOR XML AUTO
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [xml:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [xml:t] FOR XML AUTO
GO

-- With TYPE and no namespace other than xml, the alias is not checked
-- Known difference, BABEL-7391: T-SQL raises 9459 (undeclared prefix) parsing the TYPE result; Babelfish does not parse it (pre-existing)
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] FOR XML AUTO, TYPE
GO

-- Known difference, BABEL-7391: T-SQL raises 9459 (undeclared prefix) parsing the TYPE result; Babelfish does not parse it (pre-existing)
WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] FOR XML AUTO, TYPE
GO

-- Known difference, BABEL-7391: T-SQL raises 9456 (multiple colons) parsing the TYPE result; Babelfish does not parse it (pre-existing)
SELECT [xml:a:b].a FROM for_xml_path_xml_prefix_alias_tbl AS [xml:a:b] FOR XML AUTO, TYPE
GO

-- DEFAULT is a namespace other than xml: 6846, same as T-SQL
WITH XMLNAMESPACES(DEFAULT 'urn:d')
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] FOR XML AUTO, TYPE
GO

-- A column already named xml:xml:lang
-- Known difference, BABEL-7391: T-SQL writes xml:xml:xml:lang
SELECT 'en' AS [xml:xml:lang] FOR XML RAW('r')
GO

-- Known difference, BABEL-7391: T-SQL writes xml:xml:xml:lang
SELECT 'en' AS [xml:xml:lang] FOR XML RAW('r'), TYPE
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT 'en' AS [xml:xml:lang] FOR XML RAW('r')
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [xml:a:b].a FROM (SELECT 1 AS a) [xml:a:b] FOR XML AUTO
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT p.a, [zz:k].a FROM for_xml_path_xml_prefix_alias_tbl p
JOIN for_xml_path_xml_prefix_alias_tbl [zz:k] ON [zz:k].a = p.a FOR XML AUTO
GO

WITH XMLNAMESPACES('http://www.w3.org/XML/1998/namespace' AS xml)
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] FOR XML AUTO
GO

SELECT [xml:a:b].a FROM for_xml_path_xml_prefix_alias_tbl AS [xml:a:b] FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL raises 6846 for the prefix XML; Babelfish lowercases the alias (pre-existing)
WITH XMLNAMESPACES('urn:a' AS a)
SELECT [XML:lang].a FROM for_xml_path_xml_prefix_alias_tbl AS [XML:lang] FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL writes XML:lang; Babelfish lowercases table aliases (pre-existing)
SELECT [XML:lang].a FROM for_xml_path_xml_prefix_alias_tbl AS [XML:lang] FOR XML AUTO
GO

-- A prefix declared with upper case matches the lowercased alias
-- Known difference, BABEL-7391: T-SQL writes A:t; Babelfish lowercases the alias, so its prefix a is undeclared (pre-existing)
WITH XMLNAMESPACES('urn:a' AS A)
SELECT [A:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [A:t] FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL raises 6846 (prefixes are case-sensitive); Babelfish lowercases the alias, so the prefix match ignores case
WITH XMLNAMESPACES('urn:a' AS A)
SELECT [a:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [a:t] FOR XML AUTO
GO

-- Known difference, BABEL-7391: T-SQL raises 6846 (prefixes are case-sensitive); Babelfish lowercases the alias (pre-existing)
WITH XMLNAMESPACES('urn:a' AS a)
SELECT [A:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [A:t] FOR XML AUTO
GO

WITH XMLNAMESPACES('urn:a' AS a)
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] WHERE 1 = 0 FOR XML AUTO
GO

CREATE PROCEDURE for_xml_path_xml_prefix_alias_proc AS
WITH XMLNAMESPACES('urn:a' AS a)
SELECT [zz:t].a FROM for_xml_path_xml_prefix_alias_tbl AS [zz:t] FOR XML AUTO
GO

EXEC for_xml_path_xml_prefix_alias_proc
GO

DROP PROCEDURE for_xml_path_xml_prefix_alias_proc
GO

DROP TABLE for_xml_path_xml_prefix_alias_tbl
GO

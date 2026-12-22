-- Objects a 6.3 (18.7) server stores with WITH XMLNAMESPACES, for the
-- 18.7 upgrade only (listed in upgrade/18_7/schedule, ignored elsewhere:
-- this version rejects some of these at CREATE).
-- Not created here, because 6.3 rejects them at CREATE:
--   a view with the clause (syntax error at the URI);
--   AS [] or AS "" (zero-length delimited identifier; the restore form is
--   in forxml-namespaces-stored);
--   an undeclared column prefix under a clause (declaration is missing);
--   the no-clause form with TYPE is used for that case instead.
CREATE TABLE forxml_ns_u187_t (id int, d xml);
GO
INSERT INTO forxml_ns_u187_t VALUES (1, '<r xmlns="urn:a"><c>7</c></r>');
GO
CREATE TABLE forxml_ns_u187_log (m nvarchar(4000));
GO

-- FOR XML under a clause: procedure and inline table-valued function
CREATE PROCEDURE forxml_ns_u187_p_forxml AS WITH XMLNAMESPACES('urn:a' AS p) SELECT 1 AS [p:a] FOR XML RAW;
GO
CREATE FUNCTION forxml_ns_u187_f_forxml() RETURNS TABLE AS RETURN (WITH XMLNAMESPACES('urn:a' AS p) SELECT 1 AS [p:a] FOR XML RAW);
GO

-- XML methods under a clause
CREATE PROCEDURE forxml_ns_u187_p_value AS WITH XMLNAMESPACES('urn:a' AS p) SELECT d.value('(/p:r/p:c)[1]', 'int') AS v FROM forxml_ns_u187_t WHERE id = 1;
GO
CREATE PROCEDURE forxml_ns_u187_p_exist AS WITH XMLNAMESPACES('urn:a' AS p) SELECT d.exist('/p:r/p:c') AS e FROM forxml_ns_u187_t WHERE id = 1;
GO
CREATE PROCEDURE forxml_ns_u187_p_query AS WITH XMLNAMESPACES('urn:a' AS p) SELECT d.query('/p:r/p:c') AS q FROM forxml_ns_u187_t WHERE id = 1;
GO
CREATE PROCEDURE forxml_ns_u187_p_nodes AS WITH XMLNAMESPACES('urn:a' AS p) SELECT n.c.value('.', 'int') AS nv FROM forxml_ns_u187_t CROSS APPLY d.nodes('/p:r/p:c') AS n(c) WHERE id = 1;
GO

-- A trigger and a cursor body
CREATE TRIGGER forxml_ns_u187_tr ON forxml_ns_u187_t AFTER INSERT AS
BEGIN
    WITH XMLNAMESPACES('urn:a' AS p) INSERT INTO forxml_ns_u187_log SELECT (SELECT id AS [p:id] FROM inserted FOR XML RAW);
END
GO
CREATE PROCEDURE forxml_ns_u187_p_cursor AS
BEGIN
    DECLARE @x nvarchar(4000);
    DECLARE forxml_ns_u187_c CURSOR FOR WITH XMLNAMESPACES('urn:a' AS p) SELECT (SELECT 1 AS [p:a] FOR XML RAW);
    OPEN forxml_ns_u187_c;
    FETCH NEXT FROM forxml_ns_u187_c INTO @x;
    SELECT @x AS x;
    CLOSE forxml_ns_u187_c;
    DEALLOCATE forxml_ns_u187_c;
END
GO

-- Forms this version rejects at CREATE: whitespace-only URI, a URI with a
-- control character (built with NCHAR(1) so this file stays ASCII), and an
-- undeclared column prefix with TYPE in a branch that never runs
CREATE PROCEDURE forxml_ns_u187_p_ws AS WITH XMLNAMESPACES('   ' AS p) SELECT 1 AS a FOR XML RAW;
GO
DECLARE @s nvarchar(400) = N'CREATE PROCEDURE forxml_ns_u187_p_ctl AS WITH XMLNAMESPACES(''urn:' + NCHAR(1) + N'a'' AS p) SELECT 1 AS a FOR XML RAW;';
EXEC (@s);
GO
CREATE PROCEDURE forxml_ns_u187_p_undecl AS IF 1 = 0 SELECT 1 AS [q:a] FOR XML RAW, TYPE; SELECT 'p_undecl ran' AS r;
GO

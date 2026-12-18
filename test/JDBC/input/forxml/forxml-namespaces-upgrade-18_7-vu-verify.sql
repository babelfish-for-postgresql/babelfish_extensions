-- After the upgrade from 6.3 (18.7): what each stored object does now
EXEC forxml_ns_u187_p_forxml;
GO
SELECT * FROM forxml_ns_u187_f_forxml();
GO
-- XML methods: the body 6.3 stored has the method call already rewritten,
-- without the namespace argument, so the prefix does not resolve; the
-- routine must be re-created (xml-methods-namespaces covers a new CREATE)
EXEC forxml_ns_u187_p_value;
GO
EXEC forxml_ns_u187_p_exist;
GO
EXEC forxml_ns_u187_p_query;
GO
EXEC forxml_ns_u187_p_nodes;
GO
INSERT INTO forxml_ns_u187_t VALUES (2, '<r xmlns="urn:a"><c>8</c></r>');
GO
SELECT m FROM forxml_ns_u187_log;
GO
EXEC forxml_ns_u187_p_cursor;
GO
-- Stored forms this version rejects at CREATE: the bad URIs raise the
-- error when called; the undeclared prefix with TYPE is checked only at
-- CREATE and ALTER, so that routine runs
EXEC forxml_ns_u187_p_ws;
GO
-- the message holds the U+0001 character as stored
EXEC forxml_ns_u187_p_ctl;
GO
EXEC forxml_ns_u187_p_undecl;
GO

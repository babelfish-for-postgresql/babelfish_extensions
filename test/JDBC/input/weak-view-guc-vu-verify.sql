-- CHECK the GUC setting for weak view binding
EXEC sp_babelfish_configure;
GO

DROP TABLE he9f655_TV1;
GO

DROP VIEW he9f655_V1;
GO

-- Turn on GUC for weak view binding
EXEC sp_babelfish_configure 'babelfishpg_tsql.weak_view_binding', 'on';
GO

ALTER VIEW he9f655_V1 AS SELECT a, b FROM he9f655_TV1;
GO

ALTER VIEW he9f655_V3 AS SELECT a FROM he9f655_TV1 JOIN he9f655_TV2 ON he9f655_TV1.a = he9f655_TV2.id;
GO

DROP TABLE he9f655_TV1;
GO

CREATE TABLE he9f655_TV1 (a int, b int);
GO

SELECT * FROM he9f655_V1;
GO

SELECT * FROM he9f655_V2;
GO

-- Turn off GUC for weak view binding
EXEC sp_babelfish_configure 'babelfishpg_tsql.weak_view_binding', 'off';
GO

CREATE VIEW he9f655_V4 AS SELECT a, b FROM he9f655_TV1;
GO

DROP TABLE he9f655_TV1;
GO
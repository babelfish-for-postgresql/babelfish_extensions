-- Latin1_General_CI_AS_KS_WS and Latin1_General_BIN as database collations.
-- They are accepted like the collations they translate to.

-- CI_AS_KS_WS translates to bbf_unicode_cp1_ci_as
CREATE DATABASE babel_coll_ks_ws_db COLLATE Latin1_General_CI_AS_KS_WS;
GO
SELECT name, collation_name FROM sys.databases WHERE name = 'babel_coll_ks_ws_db';
GO
DROP DATABASE babel_coll_ks_ws_db;
GO

-- BIN translates to bbf_unicode_bin2, the same as Latin1_General_BIN2
CREATE DATABASE babel_coll_bin_db COLLATE Latin1_General_BIN;
GO
CREATE DATABASE babel_coll_bin2_db COLLATE Latin1_General_BIN2;
GO
SELECT name, collation_name FROM sys.databases WHERE name IN ('babel_coll_bin_db', 'babel_coll_bin2_db') ORDER BY name;
GO
DROP DATABASE babel_coll_bin_db;
GO
DROP DATABASE babel_coll_bin2_db;
GO

-- the upgrade script must register the new collation names
SELECT name FROM fn_helpcollations() WHERE name IN ('latin1_general_bin', 'latin1_general_ci_as_ks_ws') ORDER BY name;
GO

-- and the names are usable against pre-existing data
SELECT id FROM babel_coll_bin_ks_ws_vu_prepare_t WHERE val COLLATE Latin1_General_BIN = 'apfel' ORDER BY id;
GO
SELECT id FROM babel_coll_bin_ks_ws_vu_prepare_t ORDER BY val COLLATE Latin1_General_BIN, id;
GO
SELECT id FROM babel_coll_bin_ks_ws_vu_prepare_t WHERE val COLLATE Latin1_General_CI_AS_KS_WS = 'apfel' ORDER BY id;
GO
ALTER TABLE babel_coll_bin_ks_ws_vu_prepare_t ALTER COLUMN val VARCHAR(50) COLLATE Latin1_General_BIN;
GO
SELECT collation_name FROM sys.columns WHERE object_id = OBJECT_ID('babel_coll_bin_ks_ws_vu_prepare_t') AND name = 'val';
GO

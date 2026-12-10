-- Latin1_General_BIN and Latin1_General_CI_AS_KS_WS are accepted wherever other
-- Latin1_General_* names are. Latin1_General_BIN maps to bbf_unicode_bin2 and
-- Latin1_General_CI_AS_KS_WS maps to bbf_unicode_cp1_ci_as.

CREATE TABLE babel_coll_bin_ks_ws_t (
    id INT,
    v_bin   VARCHAR(50)  COLLATE Latin1_General_BIN,
    n_bin   NVARCHAR(50) COLLATE Latin1_General_BIN,
    v_ks_ws VARCHAR(50)  COLLATE Latin1_General_CI_AS_KS_WS,
    n_ks_ws NVARCHAR(50) COLLATE Latin1_General_CI_AS_KS_WS
);
GO

INSERT INTO babel_coll_bin_ks_ws_t VALUES
    (1, 'apfel', N'apfel', 'apfel', N'apfel'),
    (2, 'Apfel', N'Apfel', 'Apfel', N'Apfel'),
    (3, 'APFEL', N'APFEL', 'APFEL', N'APFEL'),
    (4, 'Äpfel', N'Äpfel', 'Äpfel', N'Äpfel'),
    (5, 'Birne', N'Birne', 'Birne', N'Birne');
GO

-- column collations are reported as the translated Babelfish collations
SELECT name, collation_name FROM sys.columns WHERE object_id = OBJECT_ID('babel_coll_bin_ks_ws_t') ORDER BY column_id;
GO

-- BIN is case- and accent-sensitive
SELECT id FROM babel_coll_bin_ks_ws_t WHERE v_bin = 'apfel' ORDER BY id;
GO
SELECT id FROM babel_coll_bin_ks_ws_t WHERE n_bin = N'apfel' ORDER BY id;
GO

-- BIN sorts by code point: uppercase before lowercase, Ä after z
SELECT id, v_bin FROM babel_coll_bin_ks_ws_t ORDER BY v_bin;
GO
SELECT id, n_bin FROM babel_coll_bin_ks_ws_t ORDER BY n_bin;
GO

-- BIN and BIN2 order Latin1 data the same way
SELECT
    (SELECT STRING_AGG(CAST(id AS VARCHAR(10)), ',') WITHIN GROUP (ORDER BY v_bin COLLATE Latin1_General_BIN) FROM babel_coll_bin_ks_ws_t) AS bin_order,
    (SELECT STRING_AGG(CAST(id AS VARCHAR(10)), ',') WITHIN GROUP (ORDER BY v_bin COLLATE Latin1_General_BIN2) FROM babel_coll_bin_ks_ws_t) AS bin2_order;
GO

-- CI_AS_KS_WS is case-insensitive and accent-sensitive
SELECT id FROM babel_coll_bin_ks_ws_t WHERE v_ks_ws = 'apfel' ORDER BY id;
GO
SELECT id FROM babel_coll_bin_ks_ws_t WHERE n_ks_ws = N'apfel' ORDER BY id;
GO

-- COLLATE in expressions and with variables
SELECT COUNT(*) FROM babel_coll_bin_ks_ws_t WHERE v_ks_ws COLLATE Latin1_General_BIN = 'apfel';
GO
DECLARE @v VARCHAR(20) = 'APFEL';
SELECT COUNT(*) FROM babel_coll_bin_ks_ws_t WHERE v_bin = @v COLLATE Latin1_General_CI_AS_KS_WS;
GO

-- ALTER TABLE ... ALTER COLUMN ... COLLATE
CREATE TABLE babel_coll_bin_ks_ws_alter_t (c VARCHAR(50) COLLATE Latin1_General_CI_AS);
GO
ALTER TABLE babel_coll_bin_ks_ws_alter_t ALTER COLUMN c VARCHAR(50) COLLATE Latin1_General_BIN;
GO
SELECT collation_name FROM sys.columns WHERE object_id = OBJECT_ID('babel_coll_bin_ks_ws_alter_t');
GO
ALTER TABLE babel_coll_bin_ks_ws_alter_t ALTER COLUMN c VARCHAR(50) COLLATE Latin1_General_CI_AS_KS_WS;
GO
SELECT collation_name FROM sys.columns WHERE object_id = OBJECT_ID('babel_coll_bin_ks_ws_alter_t');
GO

-- catalog: fn_helpcollations and COLLATIONPROPERTY
SELECT name FROM fn_helpcollations() WHERE name IN ('latin1_general_bin', 'latin1_general_bin2', 'latin1_general_ci_as_ks_ws') ORDER BY name;
GO
SELECT CAST(COLLATIONPROPERTY('Latin1_General_BIN', 'CodePage') AS INT) AS bin_codepage,
       CAST(COLLATIONPROPERTY('Latin1_General_CI_AS_KS_WS', 'CodePage') AS INT) AS ks_ws_codepage;
GO

-- other kana/width variants are still rejected
SELECT 'x' COLLATE Latin1_General_CS_AS_KS_WS;
GO
SELECT 'x' COLLATE Latin1_General_CI_AS_KS;
GO

DROP TABLE babel_coll_bin_ks_ws_alter_t;
GO
DROP TABLE babel_coll_bin_ks_ws_t;
GO

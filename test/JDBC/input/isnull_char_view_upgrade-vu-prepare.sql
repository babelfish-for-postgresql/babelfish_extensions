-- Test only (do not merge): how an ISNULL view over CHAR and NCHAR columns,
-- created on the version before an upgrade, behaves before and after it.
SET NOCOUNT ON;
GO

CREATE TABLE isnull_char_view_upgrade_t (c5 CHAR(5), n5 NCHAR(5), v5 VARCHAR(5));
GO

INSERT INTO isnull_char_view_upgrade_t VALUES ('abcde', N'abcde', 'abcde');
GO

CREATE VIEW isnull_char_view_upgrade_v AS
SELECT ISNULL(c5, '') AS i1, ISNULL(n5, N'') AS i2, ISNULL(c5, v5) AS i3, ISNULL(n5, 'x') AS i4
FROM isnull_char_view_upgrade_t;
GO

-- before the upgrade
SELECT i1, i2, i3, i4 FROM isnull_char_view_upgrade_v;
GO

SELECT '[' + i1 + ']', '[' + i2 + ']', '[' + i3 + ']', '[' + i4 + ']' FROM isnull_char_view_upgrade_v;
GO

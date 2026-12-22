-- after the upgrade
SELECT i1, i2, i3, i4 FROM isnull_char_view_upgrade_v;
GO

SELECT '[' + i1 + ']', '[' + i2 + ']', '[' + i3 + ']', '[' + i4 + ']' FROM isnull_char_view_upgrade_v;
GO

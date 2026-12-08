-- Cleanup: Drop all objects created in prepare/verify

DROP VIEW IF EXISTS pcc_view
GO
DROP TABLE IF EXISTS pcc_fk_child
GO
DROP TABLE IF EXISTS pcc_fk_parent
GO
DROP TABLE IF EXISTS pcc_concat
GO
DROP TABLE IF EXISTS pcc_convert
GO
DROP TABLE IF EXISTS pcc_multi
GO
DROP TABLE IF EXISTS pcc_concatfn
GO
DROP TABLE IF EXISTS pcc_eomonth
GO
DROP TABLE IF EXISTS pcc_concatws
GO
DROP TABLE IF EXISTS pcc_datetrunc
GO
DROP TABLE IF EXISTS pcc_cast
GO
DROP TABLE IF EXISTS pcc_castbig
GO
DROP TABLE IF EXISTS pcc_castsmall
GO
DROP TABLE IF EXISTS pcc_conv_money
GO
DROP TABLE IF EXISTS pcc_type_collation
GO
DROP TABLE IF EXISTS pcc_normal
GO
DROP TABLE IF EXISTS pcc_outer_join_keys
GO
DROP TABLE IF EXISTS pcc_outer_nulling
GO
DROP TABLE IF EXISTS pcc_dst
GO
DROP TABLE IF EXISTS pcc_bulk
GO
DROP TABLE IF EXISTS pcc_ctas_dest_on
GO
DROP TABLE IF EXISTS pcc_ctas_dest_off
GO
DROP TABLE IF EXISTS pcc_ctas_source
GO

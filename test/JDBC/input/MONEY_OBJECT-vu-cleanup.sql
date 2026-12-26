-- Drop Views first (dependent on tables)
DROP VIEW hf3917d_babel_5512_upgrade_v1;
DROP VIEW hf3917d_babel_5512_upgrade_v2;
DROP VIEW hf3917d_babel_5512_upgrade_v3;
DROP VIEW hf3917d_babel_5512_upgrade_v6;
DROP VIEW hf3917d_babel_5512_upgrade_v7;
DROP VIEW hf3917d_babel_5512_upgrade_v8;
DROP VIEW hf3917d_babel_5512_upgrade_v9;
DROP VIEW hf3917d_babel_5512_upgrade_v10;
GO

-- Drop Indexes
DROP INDEX hf3917d_babel_5512_upgrade_idx1 ON hf3917d_babel_5512_upgrade_t3;
DROP INDEX babel_5512_upgrade_idx2 ON babel_5512_upgrade_t4;
GO

-- Drop Functions (ITVF, MSTVF, and regular functions)
DROP FUNCTION hf3917d_babel_5512_upgrade_f1;
DROP FUNCTION hf3917d_babel_5512_upgrade_f2;
DROP FUNCTION hf3917d_babel_5512_upgrade_f3;
DROP FUNCTION hf3917d_babel_5512_upgrade_f4;
DROP FUNCTION hf3917d_babel_5512_upgrade_f5;
DROP FUNCTION hf3917d_babel_5512_upgrade_f6;
DROP FUNCTION hf3917d_babel_5512_upgrade_f7;
DROP FUNCTION hf3917d_babel_5512_upgrade_f8;
DROP FUNCTION hf3917d_babel_5512_upgrade_f9;
DROP FUNCTION hf3917d_babel_5512_upgrade_f10;
DROP FUNCTION hf3917d_babel_5512_upgrade_itvf1;
DROP FUNCTION hf3917d_babel_5512_upgrade_itvf2;
DROP FUNCTION hf3917d_babel_5512_upgrade_mstvf1;
DROP FUNCTION hf3917d_babel_5512_upgrade_mstvf2;
GO

-- Drop Procedures
DROP PROCEDURE hf3917d_babel_5512_upgrade_p1;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p2;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p3;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p4;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p5;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p6;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p7;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p8;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p9;
DROP PROCEDURE hf3917d_babel_5512_get_column_info_p10;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p10;
DROP PROCEDURE hf3917d_babel_5512_upgrade_p11;
GO

-- Drop Tables
DROP TABLE hf3917d_babel_5512_upgrade_t1;
DROP TABLE hf3917d_babel_5512_upgrade_t2;
DROP TABLE hf3917d_babel_5512_upgrade_t3;
DROP TABLE babel_5512_upgrade_t4;
DROP TABLE hf3917d_babel_5512_upgrade_t5;
DROP TABLE hf3917d_babel_5512_upgrade_t9;
DROP TABLE hf3917d_babel_5512_upgrade_t10;
DROP TABLE hf3917d_babel_5512_upgrade_t11;
GO

-- Drop Partition Scheme
DROP PARTITION SCHEME babel_5512_upgrade_s1;
GO

-- Drop Partition Function
DROP PARTITION FUNCTION babel_5512_upgrade_f11;
GO

-- Drop User-Defined Types (drop last as they might be used by other objects)
DROP TYPE hf3917d_babel_5512_upgrade_type1;
DROP TYPE hf3917d_babel_5512_upgrade_type2;
GO


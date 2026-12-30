CREATE TABLE hd7fecb_babel_4489_ltrim_t1(a NCHAR(50))
GO
INSERT INTO hd7fecb_babel_4489_ltrim_t1 VALUES(N'  abc🙂defghi🙂🙂    ')
INSERT INTO hd7fecb_babel_4489_ltrim_t1 VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_t2(a NVARCHAR(50))
GO
INSERT INTO hd7fecb_babel_4489_ltrim_t2 VALUES(N'  abc🙂defghi🙂🙂    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_t3(a CHAR(50))
GO
INSERT INTO hd7fecb_babel_4489_ltrim_t3 VALUES('  abcdefghi    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_t4(a VARCHAR(50))
GO
INSERT INTO hd7fecb_babel_4489_ltrim_t4 VALUES('  abcdefghi    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_t5(a VARBINARY(50))
GO
INSERT INTO hd7fecb_babel_4489_ltrim_t5 VALUES(0x2020616263642020)
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_chinese_prc_ci_as(a VARCHAR(50) COLLATE CHINESE_PRC_CI_AS)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_chinese_prc_ci_as VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_chinese_prc_cs_as(a VARCHAR(50) COLLATE CHINESE_PRC_CS_AS)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_chinese_prc_cs_as VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_chinese_prc_ci_ai(a VARCHAR(50) COLLATE CHINESE_PRC_CI_AI)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_chinese_prc_ci_ai VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_arabic_ci_as(a VARCHAR(50) COLLATE ARABIC_CI_AS)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_arabic_ci_as VALUES(N'  الله مع المتقين    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_arabic_cs_as(a VARCHAR(50) COLLATE ARABIC_CS_AS)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_arabic_cs_as VALUES(N'  الله مع المتقين    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_arabic_ci_ai(a VARCHAR(50) COLLATE ARABIC_CI_AI)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_arabic_ci_ai VALUES(N'  الله مع المتقين    ')
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_image(a IMAGE)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_image values(CAST ('6F9619FF-8B86-D011-B42D-00C04FC964FF' AS image))
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_text(a TEXT, b NTEXT)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_text VALUES (N'  abc🙂defghi🙂🙂    ', N'  abc🙂defghi🙂🙂    ')
GO

CREATE TYPE dbo.hd7fecb_babel_4489_ltrim_imageUDT FROM image;
GO

CREATE TYPE dbo.hd7fecb_babel_4489_ltrim_varUDT FROM varchar(50);
GO

CREATE TABLE hd7fecb_babel_4489_ltrim_UDT(a dbo.hd7fecb_babel_4489_ltrim_imageUDT, b dbo.hd7fecb_babel_4489_ltrim_varUDT)
GO
INSERT INTO hd7fecb_babel_4489_ltrim_UDT VALUES(CAST('abcdef' as dbo.hd7fecb_babel_4489_ltrim_imageUDT), CAST('abcdef' as dbo.hd7fecb_babel_4489_ltrim_varUDT))
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t2
GO

CREATE PROCEDURE hd7fecb_babel_4489_ltrim_dep_proc AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t2
GO

CREATE FUNCTION hd7fecb_babel_4489_ltrim_dep_func()
RETURNS NVARCHAR(50)
AS
BEGIN
RETURN (SELECT TOP 1 ('|' + LTRIM(a) + '|') FROM hd7fecb_babel_4489_ltrim_t2)
END
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_1 AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t1
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_2 AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t2
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_3 AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t3
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_4 AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t4
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_5 AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t5
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_6 AS
    SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_text
GO

CREATE VIEW hd7fecb_babel_4489_ltrim_dep_view_7 AS
    SELECT ('|' + LTRIM(b) + '|') as result FROM hd7fecb_babel_4489_ltrim_text
GO

CREATE FUNCTION hd7fecb_babel_4489_ltrim_itvf_func()
RETURNS TABLE
AS
RETURN (SELECT ('|' + LTRIM(a) + '|') as result FROM hd7fecb_babel_4489_ltrim_t2)
GO
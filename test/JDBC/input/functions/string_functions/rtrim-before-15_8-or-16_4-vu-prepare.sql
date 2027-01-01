CREATE TABLE h1dfccb_babel_4489_rtrim_t1(a NCHAR(50))
GO
INSERT INTO h1dfccb_babel_4489_rtrim_t1 VALUES(N'  abc🙂defghi🙂🙂    ')
INSERT INTO h1dfccb_babel_4489_rtrim_t1 VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_t2(a NVARCHAR(50))
GO
INSERT INTO h1dfccb_babel_4489_rtrim_t2 VALUES(N'  abc🙂defghi🙂🙂    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_t3(a CHAR(50))
GO
INSERT INTO h1dfccb_babel_4489_rtrim_t3 VALUES('  abcdefghi    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_t4(a VARCHAR(50))
GO
INSERT INTO h1dfccb_babel_4489_rtrim_t4 VALUES('  abcdefghi    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_t5(a VARBINARY(50))
GO
INSERT INTO h1dfccb_babel_4489_rtrim_t5 VALUES(0x2020616263642020)
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_chinese_prc_ci_as(a VARCHAR(50) COLLATE CHINESE_PRC_CI_AS)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_chinese_prc_ci_as VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_chinese_prc_cs_as(a VARCHAR(50) COLLATE CHINESE_PRC_CS_AS)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_chinese_prc_cs_as VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_chinese_prc_ci_ai(a VARCHAR(50) COLLATE CHINESE_PRC_CI_AI)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_chinese_prc_ci_ai VALUES(N'  比尔·拉莫斯    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_arabic_ci_as(a VARCHAR(50) COLLATE ARABIC_CI_AS)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_arabic_ci_as VALUES(N'  الله مع المتقين    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_arabic_cs_as(a VARCHAR(50) COLLATE ARABIC_CS_AS)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_arabic_cs_as VALUES(N'  الله مع المتقين    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_arabic_ci_ai(a VARCHAR(50) COLLATE ARABIC_CI_AI)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_arabic_ci_ai VALUES(N'  الله مع المتقين    ')
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_image(a IMAGE)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_image values(CAST ('6F9619FF-8B86-D011-B42D-00C04FC964FF' AS image))
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_text(a TEXT, b NTEXT)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_text VALUES (N'  abc🙂defghi🙂🙂    ', N'  abc🙂defghi🙂🙂    ')
GO

CREATE TYPE dbo.h1dfccb_babel_4489_rtrim_imageUDT FROM image;
GO

CREATE TYPE dbo.h1dfccb_babel_4489_rtrim_varUDT FROM varchar(50);
GO

CREATE TABLE h1dfccb_babel_4489_rtrim_UDT(a dbo.h1dfccb_babel_4489_rtrim_imageUDT, b dbo.h1dfccb_babel_4489_rtrim_varUDT)
GO
INSERT INTO h1dfccb_babel_4489_rtrim_UDT VALUES(CAST('abcdef' as dbo.h1dfccb_babel_4489_rtrim_imageUDT), CAST('abcdef' as dbo.h1dfccb_babel_4489_rtrim_varUDT))
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view AS
    SELECT ('|' + RTRIM(a) + '|') as result from h1dfccb_babel_4489_rtrim_t2
GO

CREATE PROCEDURE h1dfccb_babel_4489_rtrim_dep_proc AS
    SELECT ('|' + RTRIM(a) + '|') as result from h1dfccb_babel_4489_rtrim_t2
GO

CREATE FUNCTION h1dfccb_babel_4489_rtrim_dep_func()
RETURNS NVARCHAR(50)
AS
BEGIN
RETURN (SELECT TOP 1 ('|' + RTRIM(a) + '|') FROM h1dfccb_babel_4489_rtrim_t2)
END
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_1 AS
    SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_t1
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_2 AS
    SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_t2
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_3 AS
    SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_t3
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_4 AS
    SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_t4
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_5 AS
    SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_t5
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_6 AS
    SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_text
GO

CREATE VIEW h1dfccb_babel_4489_rtrim_dep_view_7 AS
    SELECT ('|' + RTRIM(b) + '|') as result FROM h1dfccb_babel_4489_rtrim_text
GO

CREATE FUNCTION h1dfccb_babel_4489_rtrim_itvf_func()
RETURNS TABLE
AS
RETURN (SELECT ('|' + RTRIM(a) + '|') as result FROM h1dfccb_babel_4489_rtrim_t2)
GO
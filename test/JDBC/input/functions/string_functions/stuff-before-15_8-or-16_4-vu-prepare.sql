CREATE TABLE h518198_babel_4838_stuff_t1(a NCHAR(50))
GO
INSERT INTO h518198_babel_4838_stuff_t1 VALUES(N'abc🙂defghi🙂🙂')
INSERT INTO h518198_babel_4838_stuff_t1 VALUES(N'比尔·拉莫斯')
GO

CREATE TABLE h518198_babel_4838_stuff_t2(a NVARCHAR(50))
GO
INSERT INTO h518198_babel_4838_stuff_t2 VALUES(N'abc🙂defghi🙂🙂')
GO

CREATE TABLE h518198_babel_4838_stuff_t3(a CHAR(50))
GO
INSERT INTO h518198_babel_4838_stuff_t3 VALUES('abcdefghi')
GO

CREATE TABLE h518198_babel_4838_stuff_t4(a VARCHAR(50))
GO
INSERT INTO h518198_babel_4838_stuff_t4 VALUES('abcdefghi')
GO

CREATE TABLE h518198_babel_4838_stuff_t5(a VARBINARY(50))
GO
INSERT INTO h518198_babel_4838_stuff_t5 VALUES(0x2020616263642020)
GO

CREATE TABLE h518198_babel_4838_stuff_chinese_prc_ci_as(a VARCHAR(50) COLLATE CHINESE_PRC_CI_AS)
GO
INSERT INTO h518198_babel_4838_stuff_chinese_prc_ci_as VALUES(N'比尔·拉莫斯')
GO

CREATE TABLE h518198_babel_4838_stuff_chinese_prc_cs_as(a VARCHAR(50) COLLATE CHINESE_PRC_CS_AS)
GO
INSERT INTO h518198_babel_4838_stuff_chinese_prc_cs_as VALUES(N'比尔·拉莫斯')
GO

CREATE TABLE h518198_babel_4838_stuff_chinese_prc_ci_ai(a VARCHAR(50) COLLATE CHINESE_PRC_CI_AI)
GO
INSERT INTO h518198_babel_4838_stuff_chinese_prc_ci_ai VALUES(N'比尔·拉莫斯')
GO

CREATE TABLE h518198_babel_4838_stuff_arabic_ci_as(a VARCHAR(50) COLLATE ARABIC_CI_AS)
GO
INSERT INTO h518198_babel_4838_stuff_arabic_ci_as VALUES(N'الله مع المتقين')
GO

CREATE TABLE h518198_babel_4838_stuff_arabic_cs_as(a VARCHAR(50) COLLATE ARABIC_CS_AS)
GO
INSERT INTO h518198_babel_4838_stuff_arabic_cs_as VALUES(N'الله مع المتقين')
GO

CREATE TABLE h518198_babel_4838_stuff_arabic_ci_ai(a VARCHAR(50) COLLATE ARABIC_CI_AI)
GO
INSERT INTO h518198_babel_4838_stuff_arabic_ci_ai VALUES(N'الله مع المتقين')
GO

CREATE TABLE h518198_babel_4838_stuff_image(a IMAGE)
GO
INSERT INTO h518198_babel_4838_stuff_image values(CAST ('6F9619FF-8B86-D011-B42D-00C04FC964FF' AS image))
GO

CREATE TABLE h518198_babel_4838_stuff_text(a TEXT, b NTEXT)
GO
INSERT INTO h518198_babel_4838_stuff_text VALUES (N'abc🙂defghi🙂🙂', N'abc🙂defghi🙂🙂')
GO

CREATE TYPE dbo.h518198_babel_4838_stuff_imageUDT FROM image;
GO

CREATE TYPE dbo.h518198_babel_4838_stuff_varUDT FROM varchar(50);
GO

CREATE TABLE h518198_babel_4838_stuff_UDT(a dbo.h518198_babel_4838_stuff_imageUDT, b dbo.h518198_babel_4838_stuff_varUDT)
GO
INSERT INTO h518198_babel_4838_stuff_UDT VALUES(CAST('abcdef' as dbo.h518198_babel_4838_stuff_imageUDT), CAST('abcdef' as dbo.h518198_babel_4838_stuff_varUDT))
GO

CREATE VIEW h518198_babel_4838_stuff_dep_view AS
    SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result from h518198_babel_4838_stuff_t2
GO

CREATE PROCEDURE h518198_babel_4838_stuff_dep_proc AS
    SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result from h518198_babel_4838_stuff_t2
GO

CREATE FUNCTION h518198_babel_4838_stuff_dep_func()
RETURNS NVARCHAR(200)
AS
BEGIN
RETURN (SELECT TOP 1 stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') from h518198_babel_4838_stuff_t2)
END
GO

CREATE VIEW h518198_babel_4838_stuff_dep_view_1 AS
    SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result FROM h518198_babel_4838_stuff_t1
GO

CREATE VIEW h518198_babel_4838_stuff_dep_view_2 AS
    SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result FROM h518198_babel_4838_stuff_t2
GO

CREATE VIEW h518198_babel_4838_stuff_dep_view_3 AS
    SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result FROM h518198_babel_4838_stuff_t3
GO

CREATE VIEW h518198_babel_4838_stuff_dep_view_4 AS
    SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result FROM h518198_babel_4838_stuff_t4
GO

CREATE VIEW h518198_babel_4838_stuff_dep_view_5 AS
    SELECT stuff(a, 4, 2, 0x6566) as result FROM h518198_babel_4838_stuff_t5
GO

CREATE FUNCTION h518198_babel_4838_stuff_itvf_func()
RETURNS TABLE
AS
RETURN (SELECT stuff(a, 4, 2, 'xyz🙂🙂wuytgdy🙂') as result from h518198_babel_4838_stuff_t2)
GO

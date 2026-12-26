CREATE TABLE h0bc2b3_babel_5222_xml_exist_t1 (XmlColumn XML)
GO

INSERT INTO h0bc2b3_babel_5222_xml_exist_t1
VALUES ('<artists> <artist name="John Doe"/> <artist name="Edward Poe"/> <artist name="Mark The Great"/> </artists>')
GO

CREATE TABLE h0bc2b3_babel_5222_xml_exist_t2 (Id INT PRIMARY KEY, XmlColumn XML);
GO

INSERT INTO h0bc2b3_babel_5222_xml_exist_t2 (Id, XmlColumn)
VALUES (1, '<Root><Child1>Value1</Child1></Root>'),
       (2, '<Root><Child2>Value2</Child2></Root>'),
       (3, '<Root><Child1>Value1</Child1><Child2>Value2</Child2></Root>');
GO

CREATE TABLE h0bc2b3_babel_5222_xml_exist_text (XmlColumn TEXT)
GO

INSERT INTO h0bc2b3_babel_5222_xml_exist_text
VALUES ('<artists> <artist name="John Doe"/> <artist name="Edward Poe"/> <artist name="Mark The Great"/> </artists>')
GO

CREATE TYPE dbo.h0bc2b3_babel_5222_xml_exist_varcharUDT FROM VARCHAR(100);
GO

CREATE TYPE dbo.h0bc2b3_babel_5222_xml_exist_imageUDT FROM IMAGE;
GO

CREATE TYPE dbo.h0bc2b3_babel_5222_xml_exist_xmlUDT FROM XML;
GO

CREATE TABLE h0bc2b3_babel_5222_xml_exist_udt (VarUDTColumn dbo.h0bc2b3_babel_5222_xml_exist_varcharUDT, ImageUDTColumn dbo.h0bc2b3_babel_5222_xml_exist_imageUDT, XmlUDTColumn dbo.h0bc2b3_babel_5222_xml_exist_xmlUDT)
GO

INSERT INTO h0bc2b3_babel_5222_xml_exist_udt
VALUES ('<Root><Child1>Value1</Child1></Root>', CAST('<Root><Child1>Value1</Child1></Root>' AS IMAGE), '<Root><Child1>Value1</Child1></Root>')
GO

CREATE VIEW h0bc2b3_babel_5222_xml_exist_dep_view AS
    SELECT XmlColumn.exist('/artists/artist/@name') as nameExists FROM h0bc2b3_babel_5222_xml_exist_t1
GO

CREATE PROCEDURE h0bc2b3_babel_5222_xml_exist_dep_proc AS
    SELECT XmlColumn.exist('/artists/artist/@name') FROM h0bc2b3_babel_5222_xml_exist_t1
GO

CREATE FUNCTION h0bc2b3_babel_5222_xml_exist_dep_func()
RETURNS BIT
AS
BEGIN
RETURN (SELECT TOP 1 XmlColumn.exist('/artists/artist/@name') FROM h0bc2b3_babel_5222_xml_exist_t1)
END
GO

CREATE FUNCTION h0bc2b3_babel_5222_xml_exist_itvf_func()
RETURNS TABLE
AS
RETURN (SELECT XmlColumn.exist('/artists/artist/@name') as nameExists FROM h0bc2b3_babel_5222_xml_exist_t1)
GO

CREATE FUNCTION dbo.h0bc2b3_babel_5222_xml_exist_func1()
RETURNS XML
AS
BEGIN
RETURN CAST('<artists> <artist name="John Doe"/> <artist name="Edward Poe"/> <artist name="Mark The Great"/> </artists>' as XML)
END
GO

-- computed columns
CREATE TABLE h0bc2b3_babel_5222_xml_exist_compcol(id INT, col_xml XML, comp_col as col_xml.exist('/artist/@name'))
GO

-- check constraints
CREATE TABLE h0bc2b3_babel_5222_xml_exist_constraint(col_xml XML, constraint h0bc2b3_chkNameExist check(col_xml.exist('/artist/@name') = 1))
GO

-- Create a table to test the trigger and constraints
CREATE TABLE h0bc2b3_babel_5222_xml_exist_school_details (
    id INT,
    student XML
);
GO

INSERT INTO h0bc2b3_babel_5222_xml_exist_school_details (id, student)
VALUES
    (1, '<student classid="1" rollid="1" studentname="StudentA" />'),
    (2, '<student classid="1" rollid="2" studentname="StudentB" />'),
    (3, '<student classid="1" rollid="3" studentname="StudentC" />'),
    (4, '<student classid="2" rollid="1" studentname="StudentD" />'),
    (5, '<student classid="2" rollid="2" studentname="StudentE" />')
GO

-- Create a trigger to display invalid student entries
CREATE TRIGGER  h0bc2b3_babel_5222_xml_exist_tr_parital_student_entry
ON h0bc2b3_babel_5222_xml_exist_school_details
AFTER INSERT, UPDATE, DELETE
AS
BEGIN
    SELECT id, student AS invalid_entries FROM h0bc2b3_babel_5222_xml_exist_school_details
    WHERE student.exist('/student/@classid') = 0
            OR student.exist('/student/@rollid') = 0
            OR student.exist('/student/@studentname') = 0
    ORDER BY id;
END;
GO

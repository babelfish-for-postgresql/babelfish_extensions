-- ============================================
-- SECTION: Base Tables
-- ============================================

CREATE TABLE hf54030_forxml_raw_elements_t1 (id INT, name VARCHAR(50), salary INT, department VARCHAR(50));
INSERT INTO hf54030_forxml_raw_elements_t1 VALUES (1, 'John', 50000, 'IT');
INSERT INTO hf54030_forxml_raw_elements_t1 VALUES (2, 'Jane', 60000, 'HR');
INSERT INTO hf54030_forxml_raw_elements_t1 VALUES (3, 'Bob', NULL, 'Finance');
INSERT INTO hf54030_forxml_raw_elements_t1 VALUES (4, 'Alice', 70000, NULL);
INSERT INTO hf54030_forxml_raw_elements_t1 VALUES (5, NULL, NULL, NULL);
GO

CREATE TABLE hf54030_forxml_raw_elements_t2 (col1 INT, col2 VARCHAR(20), col3 DECIMAL(10,2), col4 DATE, col5 BIT);
INSERT INTO hf54030_forxml_raw_elements_t2 VALUES (1, 'test', 123.45, '2024-01-15', 1);
INSERT INTO hf54030_forxml_raw_elements_t2 VALUES (2, NULL, NULL, NULL, NULL);
GO

-- ============================================
-- SECTION: Special Characters Table
-- ============================================

CREATE TABLE hf54030_forxml_raw_elements_t3 (id INT, value VARCHAR(100));
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (1, 'a & b');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (2, 'a < b');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (3, 'a > b');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (4, 'say "hello"');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (5, 'it''s working');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (6, '<tag>value</tag>');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (7, '   spaces   ');
INSERT INTO hf54030_forxml_raw_elements_t3 VALUES (8, '');
GO

-- ============================================
-- SECTION: Unicode/Multibyte Characters Table
-- ============================================

CREATE TABLE hf54030_forxml_raw_elements_unicode (id INT, name NVARCHAR(50));
INSERT INTO hf54030_forxml_raw_elements_unicode VALUES (1, N'日本語');
INSERT INTO hf54030_forxml_raw_elements_unicode VALUES (2, N'中文');
INSERT INTO hf54030_forxml_raw_elements_unicode VALUES (3, N'한국어');
INSERT INTO hf54030_forxml_raw_elements_unicode VALUES (4, N'العربية');
INSERT INTO hf54030_forxml_raw_elements_unicode VALUES (5, N'émoji 😀');
GO

-- ============================================
-- SECTION: Long Column Names Table (>64 characters)
-- ============================================

CREATE TABLE hf54030_forxml_raw_elements_long_cols (
    id INT,
    this_is_a_very_long_column_name_that_exceeds_sixty_four_characters_in_length VARCHAR(50),
    another_extremely_long_column_name_for_testing_xml_element_generation_limits VARCHAR(50)
);
INSERT INTO hf54030_forxml_raw_elements_long_cols VALUES (1, 'value1', 'value2');
INSERT INTO hf54030_forxml_raw_elements_long_cols VALUES (2, NULL, 'value3');
GO

-- ============================================
-- SECTION: Results Table for INSERT..EXEC
-- ============================================

CREATE TABLE hf54030_forxml_raw_elements_results (xml_data VARCHAR(MAX));
GO

-- ============================================
-- SECTION: Stored Procedures
-- ============================================

-- Basic procedure with ELEMENTS
CREATE PROCEDURE hf54030_forxml_raw_elements_proc1
AS
BEGIN
    SELECT 1 AS a, 2 AS b FOR XML RAW, ELEMENTS;
END;
GO

-- Procedure with ELEMENTS XSINIL
CREATE PROCEDURE hf54030_forxml_raw_elements_proc2
AS
BEGIN
    SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL;
END;
GO

-- Procedure with custom element name and ROOT
CREATE PROCEDURE hf54030_forxml_raw_elements_proc3
AS
BEGIN
    SELECT * FROM hf54030_forxml_raw_elements_t1 FOR XML RAW('Employee'), ELEMENTS, ROOT('Employees');
END;
GO

-- Procedure with parameter - ELEMENTS
CREATE PROCEDURE hf54030_forxml_raw_elements_proc4 @empid INT
AS
BEGIN
    SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE id = @empid FOR XML RAW, ELEMENTS;
END;
GO

-- Procedure with parameter - ELEMENTS XSINIL
CREATE PROCEDURE hf54030_forxml_raw_elements_proc5 @empid INT
AS
BEGIN
    SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE id = @empid FOR XML RAW, ELEMENTS XSINIL;
END;
GO

-- Procedure with parameter - custom element and ROOT
CREATE PROCEDURE hf54030_forxml_raw_elements_proc6 @dept VARCHAR(50)
AS
BEGIN
    SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE department = @dept FOR XML RAW('Employee'), ELEMENTS, ROOT('Department');
END;
GO

-- Procedures for INSERT..EXEC tests
CREATE PROCEDURE hf54030_forxml_raw_elements_proc_insert
AS
BEGIN
    SELECT 1 AS a, 2 AS b FOR XML RAW, ELEMENTS;
END;
GO

CREATE PROCEDURE hf54030_forxml_raw_elements_proc_insert2
AS
BEGIN
    SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL;
END;
GO

CREATE PROCEDURE hf54030_forxml_raw_elements_proc_insert3
AS
BEGIN
    SELECT * FROM hf54030_forxml_raw_elements_t1 FOR XML RAW, ELEMENTS, ROOT('data');
END;
GO

-- ============================================
-- SECTION: Dependent Views (using FOR XML RAW, ELEMENTS)
-- These views test that dependent objects work correctly
-- ============================================

-- View using FOR XML RAW, ELEMENTS
CREATE VIEW hf54030_forxml_raw_elements_dep_view1 AS
SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE salary IS NOT NULL FOR XML RAW, ELEMENTS;
GO

-- View using FOR XML RAW, ELEMENTS XSINIL
CREATE VIEW hf54030_forxml_raw_elements_dep_view2 AS
SELECT * FROM hf54030_forxml_raw_elements_t1 FOR XML RAW, ELEMENTS XSINIL;
GO

-- View using FOR XML RAW with custom element and ELEMENTS
CREATE VIEW hf54030_forxml_raw_elements_dep_view3 AS
SELECT * FROM hf54030_forxml_raw_elements_t1 FOR XML RAW('Employee'), ELEMENTS, ROOT('Employees');
GO

-- View using FOR XML RAW, ELEMENTS with specific columns
CREATE VIEW hf54030_forxml_raw_elements_dep_view4 AS
SELECT id, name FROM hf54030_forxml_raw_elements_t1 WHERE id <= 3 FOR XML RAW, ELEMENTS;
GO

-- ============================================
-- SECTION: Regular Views (not using FOR XML)
-- ============================================

CREATE VIEW hf54030_forxml_raw_elements_view1 AS
SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE salary IS NOT NULL;
GO

CREATE VIEW hf54030_forxml_raw_elements_view2 (col1, col2) AS
SELECT id, name FROM hf54030_forxml_raw_elements_t1;
GO

-- ============================================
-- SECTION: Dependent Functions (using FOR XML RAW, ELEMENTS)
-- ============================================

-- Function returning XML with ELEMENTS
CREATE FUNCTION hf54030_forxml_raw_elements_func1()
RETURNS NVARCHAR(MAX)
AS
BEGIN
    DECLARE @result NVARCHAR(MAX);
    SELECT @result = (SELECT 1 AS a, 2 AS b FOR XML RAW, ELEMENTS);
    RETURN @result;
END;
GO

-- Function returning XML with ELEMENTS XSINIL
CREATE FUNCTION hf54030_forxml_raw_elements_func2()
RETURNS NVARCHAR(MAX)
AS
BEGIN
    DECLARE @result NVARCHAR(MAX);
    SELECT @result = (SELECT 1 AS a, NULL AS b FOR XML RAW, ELEMENTS XSINIL);
    RETURN @result;
END;
GO

-- Function returning XML with TYPE
CREATE FUNCTION hf54030_forxml_raw_elements_func3()
RETURNS XML
AS
BEGIN
    DECLARE @result XML;
    SELECT @result = (SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE id = 1 FOR XML RAW, ELEMENTS, TYPE);
    RETURN @result;
END;
GO

-- Function with parameter
CREATE FUNCTION hf54030_forxml_raw_elements_func4(@empid INT)
RETURNS NVARCHAR(MAX)
AS
BEGIN
    DECLARE @result NVARCHAR(MAX);
    SELECT @result = (SELECT * FROM hf54030_forxml_raw_elements_t1 WHERE id = @empid FOR XML RAW('Employee'), ELEMENTS);
    RETURN @result;
END;
GO

-- ============================================
-- SECTION: Tables for JOIN Tests
-- ============================================

CREATE TABLE hf54030_forxml_raw_elements_departments (
    dept_id INT PRIMARY KEY,
    dept_name VARCHAR(50),
    location VARCHAR(50)
);
INSERT INTO hf54030_forxml_raw_elements_departments VALUES (1, 'IT', 'New York');
INSERT INTO hf54030_forxml_raw_elements_departments VALUES (2, 'HR', 'Chicago');
INSERT INTO hf54030_forxml_raw_elements_departments VALUES (3, 'Finance', 'Boston');
INSERT INTO hf54030_forxml_raw_elements_departments VALUES (4, 'Marketing', NULL);
GO

CREATE TABLE hf54030_forxml_raw_elements_employees (
    emp_id INT PRIMARY KEY,
    emp_name VARCHAR(50),
    dept_id INT,
    manager_id INT,
    salary INT
);
INSERT INTO hf54030_forxml_raw_elements_employees VALUES (1, 'John', 1, NULL, 50000);
INSERT INTO hf54030_forxml_raw_elements_employees VALUES (2, 'Jane', 2, 1, 60000);
INSERT INTO hf54030_forxml_raw_elements_employees VALUES (3, 'Bob', 1, 1, 55000);
INSERT INTO hf54030_forxml_raw_elements_employees VALUES (4, 'Alice', 3, 2, 70000);
INSERT INTO hf54030_forxml_raw_elements_employees VALUES (5, 'Charlie', NULL, 2, 45000);
INSERT INTO hf54030_forxml_raw_elements_employees VALUES (6, 'Diana', 1, 3, NULL);
GO

CREATE TABLE hf54030_forxml_raw_elements_projects (
    project_id INT PRIMARY KEY,
    project_name VARCHAR(50),
    dept_id INT,
    budget DECIMAL(10,2)
);
INSERT INTO hf54030_forxml_raw_elements_projects VALUES (1, 'Website Redesign', 1, 50000.00);
INSERT INTO hf54030_forxml_raw_elements_projects VALUES (2, 'HR System', 2, 30000.00);
INSERT INTO hf54030_forxml_raw_elements_projects VALUES (3, 'Budget Analysis', 3, NULL);
INSERT INTO hf54030_forxml_raw_elements_projects VALUES (4, 'Mobile App', 1, 75000.00);
GO

CREATE TABLE hf54030_forxml_raw_elements_emp_projects (
    emp_id INT,
    project_id INT,
    role VARCHAR(50)
);
INSERT INTO hf54030_forxml_raw_elements_emp_projects VALUES (1, 1, 'Lead');
INSERT INTO hf54030_forxml_raw_elements_emp_projects VALUES (1, 4, 'Developer');
INSERT INTO hf54030_forxml_raw_elements_emp_projects VALUES (2, 2, 'Lead');
INSERT INTO hf54030_forxml_raw_elements_emp_projects VALUES (3, 1, 'Developer');
INSERT INTO hf54030_forxml_raw_elements_emp_projects VALUES (3, 4, 'Tester');
INSERT INTO hf54030_forxml_raw_elements_emp_projects VALUES (4, 3, 'Analyst');
GO
-- Create test schemas and tables
CREATE SCHEMA view_test;
GO

CREATE TABLE view_test.ha72f7b_base_table1 (
    id INT,
    name VARCHAR(50)
);
GO

CREATE TABLE view_test.base_table2 (
    id INT,
    name VARCHAR(50)
);
GO

CREATE TABLE view_test.base_table3 (
    id INT PRIMARY KEY,
    category VARCHAR(50)
);
GO

INSERT INTO view_test.ha72f7b_base_table1 VALUES 
    (1, 'Test1'),
    (2, 'Test2'),
    (3, 'Test3');
GO

INSERT INTO view_test.base_table2 VALUES 
    (1, 'Test1'),
    (2, 'Test2'),
    (3, 'Test3');
GO

CREATE VIEW view_test.strong_view1 AS 
    SELECT id, name FROM view_test.ha72f7b_base_table1;
GO

CREATE VIEW view_test.strong_view2 AS 
    SELECT id, name FROM view_test.strong_view1;
GO

CREATE VIEW view_test.weak_view1 AS 
    SELECT * FROM view_test.base_table2;
GO

CREATE VIEW view_test.weak_view2 AS 
    SELECT * FROM view_test.weak_view1;
GO

CREATE FUNCTION view_test.sample_function1()
RETURNS TABLE AS
RETURN (
    SELECT id, name FROM view_test.base_table2
);
GO

CREATE VIEW view_test.weak_view_function1 AS
SELECT * FROM view_test.sample_function1();
GO

CREATE TABLE test_table_for_strong_view (
    id INT,
    name VARCHAR(50)
);
GO

/* Script from customer */

CREATE TABLE ha72f7b_customer (
    customer_id INT IDENTITY(1,1) PRIMARY KEY,
    customer_name TEXT NOT NULL
);
GO

CREATE FUNCTION fnc_dependancy_check (@param1 NVARCHAR(100),
                                        @param2 NVARCHAR(100),
                                        @param3 NVARCHAR(100))
    RETURNS NVARCHAR(300)
    AS
        BEGIN
            RETURN @param1 + ' - ' + @param2 + ' - ' + @param3;
    END;
GO

CREATE VIEW vw_fnc_check AS
SELECT customer_id,
       fnc_dependancy_check(customer_name, 'Code', 'Desc') AS code_desc
FROM ha72f7b_customer;
GO

DROP FUNCTION fnc_dependancy_check;
GO

CREATE TABLE test_ord (
    order_id INT PRIMARY KEY,
    customer_id INT REFERENCES ha72f7b_customer(customer_id),
    order_date DATE NOT NULL
);
GO

CREATE VIEW ha72f7b_test_view AS
SELECT c.customer_id, c.customer_name, o.order_id, o.order_date
FROM ha72f7b_customer c
JOIN test_ord o ON c.customer_id = o.customer_id
GO

CREATE VIEW dependent_view AS
SELECT customer_id, customer_name FROM ha72f7b_test_view;
GO

DROP VIEW ha72f7b_test_view;
GO
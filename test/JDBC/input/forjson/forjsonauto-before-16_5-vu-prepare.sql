CREATE TABLE h270ebd_forjson_auto_vu_t_users ([Id] int, [firstname] varchar(50), [lastname] varchar(50), [email] varchar(50));
CREATE TABLE h270ebd_forjson_auto_vu_t_orders ([Id] int, [userid] int, [productid] int, [quantity] int, [orderdate] Date);
CREATE TABLE h270ebd_forjson_auto_vu_t_products ([Id] int, [name] varchar(50), [price] varchar (25));
CREATE TABLE h270ebd_forjson_auto_vu_t_sales ([Id] int, [price] varchar(25), [totalSales] int);
CREATE TABLE h270ebd_forjson_auto_vu_t_times ([Id] int, [date] Date);

INSERT INTO h270ebd_forjson_auto_vu_t_users VALUES (1, 'j', 'o', 'testemail'), (1, 'e', 'l', 'testemail2');
INSERT INTO h270ebd_forjson_auto_vu_t_orders VALUES (1, 1, 1, 5, '2023-06-25'), (2, 1, 1, 6, '2023-06-25');
INSERT INTO h270ebd_forjson_auto_vu_t_products VALUES (1, 'A', 20), (1, 'B', 30);
INSERT INTO h270ebd_forjson_auto_vu_t_sales VALUES (1, 20, 50), (2, 30, 100);
INSERT INTO h270ebd_forjson_auto_vu_t_times VALUES (1, '2023-11-26'), (2, '2023-11-27');
GO

CREATE VIEW h270ebd_forjson_vu_v_1 AS 
SELECT (
    select U.Id AS "users.userid", O.productId AS "order.productId", O.Id AS "product.oid", P.price AS "product.price" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_2 AS
SELECT (
    select U.Id AS "users.userid",
           U.firstname as "firstname"
    FROM h270ebd_forjson_auto_vu_t_users U FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_3 AS
SELECT (
    select U.Id AS "users.userid",
           U.firstname as "firstname",
           O.productId AS "order.productId"
    FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_4 AS 
SELECT (
    select U.Id AS "users.userid", O.productId AS "order.productId", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_5 AS
SELECT (
    select h270ebd_forjson_auto_vu_t_users.Id,
           firstname,
           productId
    FROM h270ebd_forjson_auto_vu_t_users JOIN h270ebd_forjson_auto_vu_t_orders ON (h270ebd_forjson_auto_vu_t_users.id = userid) FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_6 AS
SELECT (
    select Id,
           firstname,
           lastname
    FROM h270ebd_forjson_auto_vu_t_users FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_7 AS
SELECT (
    select U.Id,
           name,
           price
    FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_products P ON (U.Id = P.Id) FOR JSON AUTO
) c1
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_1 AS
SELECT (
    select U.Id AS "users.userid", O.productId AS "order.productId", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) FOR JSON AUTO
) c1
GO

INSERT INTO h270ebd_forjson_auto_vu_t_sales VALUES (1, NULL, NULL), (2, NULL, NULL);
GO

CREATE VIEW h270ebd_forjson_vu_v_8 AS 
SELECT (
    select U.Id AS "users.userid", O.productId AS "order.productId", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_9 AS 
SELECT (
    select U.Id AS "users.userid", O.productId AS "order.productId", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales", T.date as "date" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) JOIN h270ebd_forjson_auto_vu_t_times T ON (S.Id = T.Id) FOR JSON AUTO
) c1
GO

-- tests unique characters
CREATE VIEW h270ebd_forjson_vu_v_10 AS 
SELECT (
    select U.Id AS "users.userid", O.productId AS "өглөө", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_11 AS
SELECT (
    select U.Id AS "users.ελπίδα",
           U.firstname as "爱",
           U.lastname as "كلب"
    FROM h270ebd_forjson_auto_vu_t_users U FOR JSON AUTO
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_12 AS 
SELECT (
    select totalSales FROM h270ebd_forjson_auto_vu_t_sales FOR JSON AUTO, INCLUDE_NULL_VALUES
) c1
GO

create table h270ebd_t50 (x nvarchar(20))
insert into h270ebd_t50 values ('some string')
go

CREATE VIEW h270ebd_forjson_vu_v_13 AS 
SELECT (
    select json_modify('{"a":"b"}', '$.a', x) from (select * from h270ebd_t50 for json auto) a ([x])
) c1
GO

CREATE VIEW h270ebd_forjson_vu_v_14 AS 
SELECT (
    select json_query((select U.Id AS "users.userid", O.productId AS "order.productId", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) JOIN h270ebd_forjson_auto_vu_t_times T ON (S.Id = T.Id) FOR JSON AUTO)) AS [data]
) c1
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_2 AS
BEGIN
    CREATE TABLE h270ebd_users ([Id] int, [firstname] varchar(50));
    CREATE TABLE h270ebd_orders ([Id] int, [productid] int, [quantity] int, [orderdate] Date);
    INSERT INTO h270ebd_users VALUES (1, 'j'), (2, 'k'), (3, 'l')
    INSERT INTO h270ebd_orders VALUES (1, 1, 100, '01-01-2024'), (2, 2, 500, '01-01-2024')
    select U.Id AS "users.userid", U.firstname as "firstname" FROM h270ebd_users U JOIN h270ebd_orders O ON (U.id = O.Id) FOR JSON AUTO
    DROP TABLE h270ebd_users
    DROP TABLE h270ebd_orders
END
GO

CREATE FUNCTION h270ebd_forjson_vu_f_1()
RETURNS sys.NVARCHAR(5000) AS
BEGIN
RETURN (select U.Id AS "users.userid", O.productId AS "өглөө", O.Id AS "product.oid", P.price AS "product.price", S.totalSales AS "totalsales" FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) JOIN h270ebd_forjson_auto_vu_t_sales S ON (P.price = S.price) FOR JSON AUTO)
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_3 AS
BEGIN
    with cte as (select 1 as Id), cte2 as (select 1 as Id) select U.Id, O.Id from cte U JOIN cte2 O on (U.Id = O.Id) for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_4 AS
BEGIN
    with cte as (select Id, firstname from h270ebd_forjson_auto_vu_t_users), cte2 as (select Id, productid from h270ebd_forjson_auto_vu_t_orders) 
    select U.Id, O.productId from cte U JOIN cte2 O ON (U.Id = O.Id) for JSON AUTO
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_5 AS
BEGIN
    SELECT  x.Val, y.Val ValY FROM (VALUES (1)) AS x(Val) JOIN (SELECT  Val FROM (VALUES (1)) AS _(Val)) y ON y.Val = x.Val for json auto
END
GO

CREATE TRIGGER h270ebd_forjson_vu_trigger_1 on h270ebd_forjson_auto_vu_t_users for insert as
BEGIN
    with cte (Id, firstname) as (select Id, firstname from h270ebd_forjson_auto_vu_t_users), cte2 (Id, firstname) as (select Id, firstname from cte) 
    select * from cte2 for JSON AUTO
END
GO

CREATE TRIGGER h270ebd_forjson_vu_trigger_2 on h270ebd_forjson_auto_vu_t_users for insert as
begin
    select U.Id AS "users.userid",
           U.firstname as "firstname",
           U.lastname as "lastname",
           O.productId AS "order.productId"
    FROM h270ebd_forjson_auto_vu_t_users U JOIN h270ebd_forjson_auto_vu_t_orders O ON (U.id = O.userid) FOR JSON AUTO
end;
go

CREATE PROCEDURE h270ebd_forjson_vu_p_6 AS
BEGIN
    select top 10 U.id, U.firstname, (select O.productId from h270ebd_forjson_auto_vu_t_orders O where O.userid = U.id for json auto) as details from h270ebd_forjson_auto_vu_t_users U for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_7 AS
BEGIN
    select * from h270ebd_forjson_auto_vu_t_users U where
    U.id = (SELECT MAX(O.userid) from h270ebd_forjson_auto_vu_t_orders O)
    for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_8 AS
BEGIN
    select * from h270ebd_forjson_auto_vu_t_users U where
    U.id = (SELECT MAX(O.userid) from h270ebd_forjson_auto_vu_t_orders O for json auto)
    for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_9 AS
BEGIN
    select distinct top 10
        U.id,
        (select distinct O.productId from h270ebd_forjson_auto_vu_t_orders O where O.userid = U.id)
        as details
        from h270ebd_forjson_auto_vu_t_users U 
        group by U.id
        for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_10 AS
BEGIN
    select distinct top 2
        U.Id,
        O.orderdate
        from h270ebd_forjson_auto_vu_t_users U INNER JOIN
            h270ebd_forjson_auto_vu_t_orders O ON U.Id = O.Id
        for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_11 AS
BEGIN
    select distinct top 10 U.id, (select distinct O.productId from h270ebd_forjson_auto_vu_t_orders O where O.userid = U.id for json auto) as details from h270ebd_forjson_auto_vu_t_users U group by U.id for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_12 AS
BEGIN
    select U.id, U.firstname, (select U.lastname, O.productId from h270ebd_forjson_auto_vu_t_orders O where O.userid = U.id for json auto) as details from h270ebd_forjson_auto_vu_t_users U for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_13 AS
BEGIN
    select * from h270ebd_forjson_auto_vu_t_users U where U.Id = (SELECT MAX(O.userid) from h270ebd_forjson_auto_vu_t_orders O) for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_14 AS
BEGIN
    select U.id, U.firstname, (select P.price, O.productId from h270ebd_forjson_auto_vu_t_orders O JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) for json auto) as "details" from h270ebd_forjson_auto_vu_t_users U for json auto
END
GO

CREATE PROCEDURE h270ebd_forjson_vu_p_15 AS 
    BEGIN 
        DECLARE @json_string NVARCHAR(2000) 
        SET @json_string = (select P.price, O.productId from h270ebd_forjson_auto_vu_t_orders O JOIN h270ebd_forjson_auto_vu_t_products P ON (P.id = O.productid) for json auto) 
        select U.id, U.firstname, @json_string as details from h270ebd_forjson_auto_vu_t_users U for json auto
END
GO

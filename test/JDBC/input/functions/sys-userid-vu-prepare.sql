CREATE VIEW dbo.view_current_principal_id AS
SELECT user_name(DATABASE_PRINCIPAL_ID());
GO

CREATE VIEW dbo.current_user_id_v1 AS
SELECT user_name(user_id());
GO

CREATE PROCEDURE dbo.current_user_id_p1
AS
BEGIN
    SELECT user_name(user_id());
END;
GO

CREATE VIEW dbo.current_user_id_v2 AS
SELECT user_name(user_id('dbo'));
GO

CREATE PROCEDURE dbo.current_user_id_p2
AS
BEGIN
    SELECT user_name(user_id('dbo'));
END;
GO

CREATE PROCEDURE dbo.proc_current_principal_id
AS
BEGIN
    SELECT user_name(DATABASE_PRINCIPAL_ID());
END;
GO

CREATE VIEW dbo.view_NULL_principal_id AS
SELECT (DATABASE_PRINCIPAL_ID(NULL));
GO

CREATE PROCEDURE dbo.proc_NULL_principal_id
AS
BEGIN
    SELECT (DATABASE_PRINCIPAL_ID(NULL));
END;
GO

CREATE VIEW dbo.view_db_owner_principal_id AS
SELECT user_name(DATABASE_PRINCIPAL_ID('db_owner'));
GO

CREATE PROCEDURE dbo.proc_db_owner_principal_id
AS
BEGIN
    SELECT user_name(DATABASE_PRINCIPAL_ID('db_owner'));
END;
GO

CREATE VIEW dbo.view_db_owner_principal_id_v1 AS
SELECT (DATABASE_PRINCIPAL_ID('db_temp'));
GO

CREATE LOGIN ha5c63d_testuser WITH PASSWORD = 'testpassword';
CREATE USER ha5c63d_testuser FOR LOGIN ha5c63d_testuser;
CREATE ROLE roletest;
GO
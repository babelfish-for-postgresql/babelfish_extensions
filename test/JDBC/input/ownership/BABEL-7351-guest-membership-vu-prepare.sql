-- tsql
-- BABEL-7351: a login acts as guest only where guest may connect.
-- Guest is disabled by default in a user database.
CREATE DATABASE babel_7351_vu_db_off;
GO

CREATE DATABASE babel_7351_vu_db_on;
GO

USE babel_7351_vu_db_on;
GO

GRANT CONNECT TO guest;
GO

USE master;
GO

CREATE LOGIN babel_7351_vu_l1 WITH PASSWORD = '12345678';
GO

CREATE LOGIN babel_7351_vu_l2 WITH PASSWORD = '12345678';
GO

USE babel_7351_vu_db_off;
GO

CREATE USER babel_7351_vu_u2 FOR LOGIN babel_7351_vu_l2;
GO

USE master;
GO

CREATE DATABASE h9faffc_db1;
GO

USE h9faffc_db1
GO

CREATE VIEW rand_name1 AS select 1;
GO

SELECT COUNT(*) FROM sys.views WHERE name = 'rand_name1';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type='V';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type='v';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type_desc='VIEW';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type_desc='view';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'rand_name1';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'rand_name1';
GO

USE master;
GO

#view rand_name1 should not be visible in master database.
SELECT COUNT(*) FROM sys.views WHERE name = 'rand_name1';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'rand_name1';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'rand_name1';
GO

CREATE VIEW h9faffc_rand_name2 AS select 1;
GO

SELECT COUNT(*) FROM sys.views WHERE name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

USE h9faffc_db1
GO

#view rand_name2 should not be visible in db1 database.
SELECT COUNT(*) FROM sys.views WHERE name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

DROP VIEW rand_name1;
GO

USE master;
GO

DROP DATABASE h9faffc_db1;
GO

DROP VIEW h9faffc_rand_name2;
GO

CREATE DATABASE h9faffc_db1 COLLATE BBF_Unicode_CP1_CI_AI;
GO

USE h9faffc_db1
GO

CREATE VIEW rand_name1 AS select 1;
GO

SELECT COUNT(*) FROM sys.views WHERE name = 'rand_name1';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type='V';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type='v';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type_desc='VIEW';
GO

SELECT count(*) FROM sys.views WHERE name='RAND_nAME1' and type_desc='view';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'rand_name1';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'rand_name1';
GO

USE master;
GO

#view rand_name1 should not be visible in master database.
SELECT COUNT(*) FROM sys.views WHERE name = 'rand_name1';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'rand_name1';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'rand_name1';
GO

CREATE VIEW h9faffc_rand_name2 AS select 1;
GO

SELECT COUNT(*) FROM sys.views WHERE name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

USE h9faffc_db1
GO

#view rand_name2 should not be visible in db1 database.
SELECT COUNT(*) FROM sys.views WHERE name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

SELECT COUNT(*) FROM sys.all_objects WHERE type='V' and name = 'h9faffc_rand_name2';
GO

DROP VIEW rand_name1;
GO

USE master;
GO

DROP DATABASE h9faffc_db1;
GO

DROP VIEW h9faffc_rand_name2;
GO
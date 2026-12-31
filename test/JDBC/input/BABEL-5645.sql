-- setup
CREATE TABLE had663d_parent(a int primary key);
GO
CREATE TABLE had663d_child(b int, foreign key (b) references had663d_parent(a) ON UPDATE CASCADE);
GO
CREATE TRIGGER had663d_trig1 on had663d_child AFTER UPDATE AS BEGIN SELECT 1 END
GO
INSERT INTO had663d_parent values(1)
INSERT INTO had663d_child values(1)
GO

-- check metadata
select name,is_disabled from sys.triggers
GO

-- check if trigger enabled, as well as fkey action works
UPDATE had663d_parent set a=2 where a=1
GO
SELECT * from had663d_parent;select * from had663d_child;
GO

ALTER TABLE had663d_child disable trigger all
GO

-- check metadata
select name,is_disabled from sys.triggers
GO

-- check if only trigger disabled and not fkey action
UPDATE had663d_parent set a=3 where a=2
GO
SELECT * from had663d_parent;select * from had663d_child;
GO


ALTER TABLE had663d_child enable trigger all
GO

-- check metadata
select name,is_disabled from sys.triggers
GO

-- check  if trigger renabled
UPDATE had663d_parent set a=4 where a=3
GO
SELECT * from had663d_parent;select * from had663d_child;
GO

DISABLE trigger all on had663d_child;
GO

-- check metadata
select name,is_disabled from sys.triggers
GO

-- check  if only trigger disabled and not fkey action
UPDATE had663d_parent set a=5 where a=4
GO
SELECT * from had663d_parent;select * from had663d_child;
GO

ENABLE trigger all on had663d_child;
GO

-- check metadata
select name,is_disabled from sys.triggers
GO

-- check  if trigger renabled
UPDATE had663d_parent set a=6 where a=5
GO
SELECT * from had663d_parent;select * from had663d_child;
GO

-- cleanup
DROP TABLE had663d_child;DROP TABLE had663d_parent;
GO
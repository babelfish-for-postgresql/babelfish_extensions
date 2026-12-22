-- A login that gets no permission on the table at the other end of each
-- foreign key
CREATE LOGIN fk_permissions_vu_prepare_l1 WITH PASSWORD = '12345678'
GO
CREATE USER fk_permissions_vu_prepare_u1 FOR LOGIN fk_permissions_vu_prepare_l1
GO

-- Owner of a schema other than dbo
CREATE LOGIN fk_permissions_vu_prepare_l2 WITH PASSWORD = '12345678'
GO
CREATE USER fk_permissions_vu_prepare_u2 FOR LOGIN fk_permissions_vu_prepare_l2
GO
CREATE SCHEMA fk_permissions_vu_prepare_s2 AUTHORIZATION fk_permissions_vu_prepare_u2
GO

-- Child table: the login may write it but has nothing on the parent
CREATE TABLE fk_permissions_vu_prepare_p1 (pid INT PRIMARY KEY)
GO
INSERT INTO fk_permissions_vu_prepare_p1 VALUES (1), (2)
GO
CREATE TABLE fk_permissions_vu_prepare_c1 (cid INT, pid INT,
    CONSTRAINT fk_permissions_vu_prepare_fk1 FOREIGN KEY (pid) REFERENCES fk_permissions_vu_prepare_p1 (pid))
GO
GRANT SELECT, INSERT, UPDATE ON fk_permissions_vu_prepare_c1 TO fk_permissions_vu_prepare_u1
GO
CREATE PROCEDURE fk_permissions_vu_prepare_ins @cid INT, @pid INT
AS
    INSERT INTO fk_permissions_vu_prepare_c1 VALUES (@cid, @pid)
GO
GRANT EXECUTE ON fk_permissions_vu_prepare_ins TO fk_permissions_vu_prepare_u1
GO

-- Parent table with NO ACTION: the login may write it but has nothing on
-- the child
CREATE TABLE fk_permissions_vu_prepare_p2 (pid INT PRIMARY KEY)
GO
INSERT INTO fk_permissions_vu_prepare_p2 VALUES (1), (2), (3)
GO
CREATE TABLE fk_permissions_vu_prepare_c2 (cid INT, pid INT,
    CONSTRAINT fk_permissions_vu_prepare_fk2 FOREIGN KEY (pid) REFERENCES fk_permissions_vu_prepare_p2 (pid))
GO
INSERT INTO fk_permissions_vu_prepare_c2 VALUES (10, 1)
GO
GRANT SELECT, UPDATE, DELETE ON fk_permissions_vu_prepare_p2 TO fk_permissions_vu_prepare_u1
GO

-- Parent table with referential actions
CREATE TABLE fk_permissions_vu_prepare_p3 (pid INT PRIMARY KEY)
GO
INSERT INTO fk_permissions_vu_prepare_p3 VALUES (1), (2), (3)
GO
CREATE TABLE fk_permissions_vu_prepare_c3 (cid INT, pid INT,
    CONSTRAINT fk_permissions_vu_prepare_fk3 FOREIGN KEY (pid) REFERENCES fk_permissions_vu_prepare_p3 (pid)
        ON DELETE CASCADE ON UPDATE CASCADE)
GO
CREATE TABLE fk_permissions_vu_prepare_c3n (cid INT, pid INT,
    CONSTRAINT fk_permissions_vu_prepare_fk3n FOREIGN KEY (pid) REFERENCES fk_permissions_vu_prepare_p3 (pid)
        ON DELETE SET NULL ON UPDATE SET NULL)
GO
INSERT INTO fk_permissions_vu_prepare_c3 VALUES (10, 1), (20, 2)
GO
INSERT INTO fk_permissions_vu_prepare_c3n VALUES (10, 1), (20, 2)
GO
GRANT SELECT, UPDATE, DELETE ON fk_permissions_vu_prepare_p3 TO fk_permissions_vu_prepare_u1
GO

-- Parent owned by another user
CREATE TABLE fk_permissions_vu_prepare_s2.h4cdc76_p4 (pid INT PRIMARY KEY)
GO
INSERT INTO fk_permissions_vu_prepare_s2.h4cdc76_p4 VALUES (1)
GO
CREATE TABLE fk_permissions_vu_prepare_c4 (cid INT, pid INT,
    CONSTRAINT fk_permissions_vu_prepare_fk4 FOREIGN KEY (pid) REFERENCES fk_permissions_vu_prepare_s2.h4cdc76_p4 (pid))
GO
GRANT SELECT, INSERT ON fk_permissions_vu_prepare_c4 TO fk_permissions_vu_prepare_u1
GO

-- Two-column key
CREATE TABLE fk_permissions_vu_prepare_p5 (a INT, b INT, PRIMARY KEY (a, b))
GO
INSERT INTO fk_permissions_vu_prepare_p5 VALUES (1, 1)
GO
CREATE TABLE fk_permissions_vu_prepare_c5 (cid INT, a INT, b INT,
    CONSTRAINT fk_permissions_vu_prepare_fk5 FOREIGN KEY (a, b) REFERENCES fk_permissions_vu_prepare_p5 (a, b))
GO
GRANT SELECT, INSERT ON fk_permissions_vu_prepare_c5 TO fk_permissions_vu_prepare_u1
GO


CREATE TABLE hc01055_babel_4330_vu_prepare_t1(a varchar(50) NULL);
GO

INSERT INTO hc01055_babel_4330_vu_prepare_t1 VALUES('ababa');
GO

CREATE VIEW hc01055_babel_4330_vu_prepare_v1 AS 
SELECT replace(a, 'a', 'c') FROM hc01055_babel_4330_vu_prepare_t1
GO

CREATE FUNCTION hc01055_babel_4330_vu_prepare_f1() returns table as return
SELECT replace(a, 'a', 'c') FROM hc01055_babel_4330_vu_prepare_t1
GO

CREATE PROCEDURE hc01055_babel_4330_vu_prepare_p1 AS SELECT replace(a, 'a', 'c') FROM hc01055_babel_4330_vu_prepare_t1
GO
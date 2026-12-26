SELECT replace(a, 'a', 'c') FROM hc01055_babel_4330_vu_prepare_t1;
go

SELECT * FROM hc01055_babel_4330_vu_prepare_v1;
go


SELECT * FROM hc01055_babel_4330_vu_prepare_f1();
go

EXEC hc01055_babel_4330_vu_prepare_p1;
GO


DROP PROCEDURE hc01055_babel_4330_vu_prepare_p1;
GO

DROP FUNCTION hc01055_babel_4330_vu_prepare_f1;
GO

DROP VIEW hc01055_babel_4330_vu_prepare_v1;
GO

DROP TABLE hc01055_babel_4330_vu_prepare_t1;
GO
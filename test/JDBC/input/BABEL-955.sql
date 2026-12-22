create schema hd93cac_test1;
GO

CREATE TABLE hd93cac_test1.hd93cac_t1(c1 int, c2 varchar(10) )
GO
-- Doesn't matter if it's DECLARE or a SELECT @@rowcount
CREATE TRIGGER hd93cac_test1.hd93cac_tr1 ON hd93cac_test1.hd93cac_t1 AFTER DELETE AS
    DECLARE @rowcnt int
    SET @rowcnt = @@ROWCOUNT
    SELECT @rowcnt AS "#rows"
go

CREATE TRIGGER hd93cac_tr1 ON hd93cac_test1.hd93cac_t1 AFTER DELETE AS
    DECLARE @rowcnt int
    SET @rowcnt = @@ROWCOUNT
    SELECT @rowcnt AS "#rows"
go

create schema hd93cac_test2;
go

CREATE TRIGGER hd93cac_test2.hd93cac_tr2 ON hd93cac_test1.hd93cac_t1 AFTER DELETE AS
    DECLARE @rowcnt int
    SET @rowcnt = @@ROWCOUNT
    SELECT @rowcnt AS "#rows"
go

CREATE TRIGGER hd93cac_test2.hd93cac_tr2 ON hd93cac_t1 AFTER DELETE AS
    DECLARE @rowcnt int
    SET @rowcnt = @@ROWCOUNT
    SELECT @rowcnt AS "#rows"
go

drop schema hd93cac_test2;
go

drop trigger hd93cac_tr1
go

drop trigger hd93cac_test2.hd93cac_tr1
go

drop trigger hd93cac_test1.hd93cac_tr1
go

drop table hd93cac_test1.hd93cac_t1
go

drop schema hd93cac_test1
go

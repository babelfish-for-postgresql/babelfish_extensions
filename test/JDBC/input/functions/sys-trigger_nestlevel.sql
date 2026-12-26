SELECT * FROM trigger_nestlevel()
GO

SET trigger_nestlevel 3
GO

DROP TABLE IF EXISTS hf2c059_t1
GO

CREATE TABLE hf2c059_t1(c1 int)
GO

CREATE TRIGGER hf2c059_trigger1 ON hf2c059_t1
AFTER INSERT
AS
BEGIN
   IF (trigger_nestlevel()) = 1
     BEGIN
        INSERT INTO hf2c059_t1(c1) VALUES (1); -- trigger_nestlevel should be 1 on first trigger call, so this should execute once & only once
     END
END
GO

INSERT INTO hf2c059_t1(c1) VALUES (0);
GO

SELECT * FROM hf2c059_t1
GO

DROP TABLE hf2c059_t1
GO

SELECT trigger_nestlevel()
GO

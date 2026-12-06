-- Objects that use the money -> int casts and the CONVERT(..., [N][VAR]CHAR)
-- helpers, created on the base version so that they are checked again after
-- the helpers have been replaced by C functions.
-- The view has no CONVERT(NVARCHAR, ...) column: before 3.2.0 that was stored
-- as a plain cast to nvarchar, so its output depends on the base version.
CREATE TABLE convert_money_varchar_helpers_vu_prepare_t1 (id INT, m MONEY, sm SMALLMONEY)
GO

INSERT INTO convert_money_varchar_helpers_vu_prepare_t1 VALUES
    (1, 0.5, 0.5), (2, 1.5, 1.5), (3, 2.5, 2.5), (4, -0.5, -0.5), (5, -2.5, -2.5),
    (6, 2.4999, 2.4999), (7, 2.5001, 2.5001), (8, 1234567.5678, 12345.6789),
    (9, -999.994, -999.994), (10, NULL, NULL)
GO

CREATE VIEW convert_money_varchar_helpers_vu_prepare_v1 AS
SELECT id,
    CAST(m AS INT) AS m_int,
    CAST(m AS BIGINT) AS m_bigint,
    CAST(sm AS INT) AS sm_int,
    CONVERT(VARCHAR(30), m) AS m_style_default,
    CONVERT(VARCHAR(30), m, 1) AS m_style_1,
    CONVERT(VARCHAR(30), m, 2) AS m_style_2,
    CONVERT(VARCHAR(30), sm, 126) AS sm_style_126,
    CONVERT(VARCHAR(10), id) AS id_varchar
FROM convert_money_varchar_helpers_vu_prepare_t1
GO

-- money assigned to integer variables (assignment cast) in a loop
CREATE PROCEDURE convert_money_varchar_helpers_vu_prepare_p1
AS
BEGIN
    SET NOCOUNT ON
    DECLARE @id INT = 1, @i INT, @b BIGINT, @str VARCHAR(30)
    DECLARE @r TABLE (id INT, i INT, b BIGINT, str VARCHAR(30))
    WHILE @id <= 9
    BEGIN
        SELECT @i = m, @b = m, @str = CONVERT(VARCHAR(30), m)
        FROM convert_money_varchar_helpers_vu_prepare_t1 WHERE id = @id
        INSERT INTO @r VALUES (@id, @i, @b, @str)
        SET @id = @id + 1
    END
    SELECT * FROM @r ORDER BY id
END
GO

-- ISNULL(a, b) has the type and length of a, so b is padded or truncated to it
CREATE TABLE babel_1001_t (
    id int,
    c5 char(5),
    v3 varchar(3),
    nv3 nvarchar(3),
    vb2 varbinary(2),
    v10 varchar(10),
    v30 varchar(30))
GO

INSERT INTO babel_1001_t VALUES
    (1, NULL, NULL, NULL, NULL, NULL, 'Hello'),
    (2, 'ab', 'xy', N'ΘЖ', 0xAB, 'short', 'unused')
GO

CREATE VIEW babel_1001_v AS
SELECT id,
       ISNULL(c5, 'x') AS c5,
       ISNULL(v3, 'Hello') AS v3,
       ISNULL(nv3, N'ΘЖऌฒ') AS nv3,
       ISNULL(vb2, 0x123456) AS vb2,
       ISNULL(v10, v30 + 'abcdefghijkl') AS v10
FROM babel_1001_t
GO

CREATE PROCEDURE babel_1001_p @c char(5) = NULL, @v varchar(3) = NULL
AS
SELECT '[' + ISNULL(@c, '') + ']' AS c, ISNULL(@v, 'Hello') AS v, DATALENGTH(ISNULL(@v, 'Hello')) AS v_len
GO

-- Objects that use LTRIM, RTRIM, TRIM, LOWER, UPPER and REVERSE, created on
-- the base version so that the upgrade (which rewrites the PL/pgSQL wrappers
-- as SQL functions) can be verified to keep them working.
CREATE TABLE inline_sql_string_functions_t (
    id INT PRIMARY KEY,
    v VARCHAR(40),
    nv NVARCHAR(40),
    tx TEXT,
    c CHAR(10),
    vb VARBINARY(20)
)
GO

INSERT INTO inline_sql_string_functions_t VALUES
    (1, '  Hello World  ', N'  Hello World  ', '  Hello World  ', ' Ab ', 0x2020616263202020),
    (2, 'xxAbCxx', N'xxAbCxx', 'xxAbCxx', 'xAbCx', 0x78616263),
    (3, '', N'', '', '', 0x),
    (4, NULL, NULL, NULL, NULL, NULL),
    (5, '   ', N'   ', '   ', '   ', 0x2020),
    (6, ' Mixed Case 123 ', N' Àbç ß İIıi 日本語 ', 'Text Value ', 'char', 0x41427A)
GO

CREATE VIEW inline_sql_string_functions_v AS
    SELECT id,
        '[' + LTRIM(v) + ']' AS v_ltrim, '[' + RTRIM(nv) + ']' AS nv_rtrim, '[' + TRIM(v) + ']' AS v_trim,
        '[' + TRIM('x' FROM nv) + ']' AS nv_trim_x, LOWER(v) AS v_lower, UPPER(nv) AS nv_upper,
        REVERSE(v) AS v_reverse, REVERSE(nv) AS nv_reverse
    FROM inline_sql_string_functions_t
    WHERE id IN (1, 2, 3, 4, 5)
GO

CREATE TABLE inline_sql_string_functions_cc (
    v VARCHAR(20),
    v_trim AS LTRIM(RTRIM(v)),
    v_upper AS UPPER(v),
    v_reverse AS REVERSE(v),
    CONSTRAINT inline_sql_string_functions_cc_chk CHECK (LEN(TRIM(v)) > 0)
)
GO

INSERT INTO inline_sql_string_functions_cc (v) VALUES ('  Abc ')
GO

CREATE TABLE inline_sql_string_functions_d (
    id INT,
    v VARCHAR(20) DEFAULT (LTRIM('  dflt')),
    nv NVARCHAR(20) DEFAULT (UPPER(REVERSE(N'abc')))
)
GO

CREATE FUNCTION inline_sql_string_functions_f (@s NVARCHAR(40))
RETURNS NVARCHAR(40)
AS
BEGIN
    RETURN REVERSE(UPPER(LTRIM(RTRIM(@s)))) + LOWER(TRIM(@s))
END
GO

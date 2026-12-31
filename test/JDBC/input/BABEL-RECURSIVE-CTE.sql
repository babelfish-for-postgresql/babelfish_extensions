USE master;
GO

CREATE SCHEMA h52b5a0_babel_recursive_cte;
GO

CREATE TABLE h52b5a0_babel_recursive_cte.h52b5a0_numbers (c1 int);
GO

INSERT INTO h52b5a0_babel_recursive_cte.h52b5a0_numbers VALUES (3)
GO

-- basic positive case
WITH h52b5a0_numbers(c1)
AS (
    SELECT 1
    UNION ALL
    SELECT c1 + 1 FROM h52b5a0_numbers WHERE c1 <= 5
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

-- basic negative case (not recursive)
WITH h52b5a0_numbers(c1)
AS (
    SELECT 1
    UNION ALL
    SELECT c1 + 1 FROM h52b5a0_babel_recursive_cte.h52b5a0_numbers WHERE c1 <= 5  -- referring physical table
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

-- invalid recursive cte 1
WITH h52b5a0_numbers(c1)
AS (
    SELECT 1 FROM h52b5a0_numbers
    UNION ALL
    SELECT c1 + 1 FROM h52b5a0_numbers WHERE c1 <= 5
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

-- invalid recursive cte 2
WITH h52b5a0_numbers(c1)
AS (
    SELECT c1 + 1 FROM h52b5a0_numbers WHERE c1 <= 5
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

-- recursive + join
WITH h52b5a0_numbers(c1)
AS (
    SELECT 1
    UNION ALL
    SELECT Y.c1 + 1 FROM h52b5a0_babel_recursive_cte.h52b5a0_numbers X INNER JOIN h52b5a0_numbers Y on 1 = 1 WHERE Y.c1 <= 5
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

-- recursive + subquery
WITH h52b5a0_numbers(c1)
AS (
    SELECT 1
    UNION ALL
    SELECT c1 + 1 FROM (SELECT * FROM h52b5a0_numbers) X WHERE c1 <= 5
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

-- recursive + expr-subquery (unsupported)
WITH h52b5a0_numbers(c1)
AS (
    SELECT 1
    UNION ALL
    SELECT (SELECT c1 FROM h52b5a0_numbers) + 1 FROM h52b5a0_babel_recursive_cte.h52b5a0_numbers X WHERE c1 <= 5
)
SELECT c1 FROM h52b5a0_numbers ORDER BY c1
GO

DROP TABLE h52b5a0_babel_recursive_cte.h52b5a0_numbers;
GO

DROP SCHEMA h52b5a0_babel_recursive_cte;
GO
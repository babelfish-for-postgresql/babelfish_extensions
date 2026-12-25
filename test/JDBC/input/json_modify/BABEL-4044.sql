-- JSON_MODIFY with a NULL value sets an array element to null and removes an
-- object property (BABEL-4044)
SELECT id, JSON_MODIFY(doc, path, NULL) AS result
FROM (VALUES
    (1, N'{"h": ["a", "b", "c"]}', '$.h[0]'),          -- first element
    (2, N'{"h": ["a", "b", "c"]}', '$.h[2]'),          -- last element
    (3, N'{"h": ["a", "b", "c"]}', 'lax $.h[1]'),
    (4, N'{"h": ["a", "b", "c"]}', 'strict $.h[1]'),
    (5, N'{"h": ["a", "b", "c"]}', '$.h[7]'),          -- past the end
    (6, N'[1, 2]', '$[0]'),                            -- top-level array
    (7, N'[[1, 2], 3]', '$[0][1]'),                    -- nested arrays
    (8, N'[{"x": 1}, 2]', '$[0]'),                     -- object element
    (9, N'[{"x": 1, "y": 2}]', '$[0].x'),              -- property in an element
    (10, N'{"a": [1, 2], "b": 1}', '$.a'),             -- property holding an array
    (11, N'{"a": [1, 2]}', '$."a"[1]'),                -- quoted name
    (12, N'{"a": {"b": 1}}', '$.a[0]'),                -- [n] on an object
    (13, N'{"a": 5}', '$.a[0]'),                       -- [n] on a scalar
    (14, N'{"a": {"0": 1}}', 'strict $.a'),
    (15, N'{"a": [1, 2]}', 'append $.a')               -- append adds a null
) t(id, doc, path)
ORDER BY id
GO

-- In UPDATE, and chained with append
DECLARE @t TABLE (id int, j nvarchar(100))
INSERT @t VALUES (1, N'{"a": [1, 2]}'), (2, N'{"a": 5}')
UPDATE @t SET j = JSON_MODIFY(j, '$.a[0]', NULL)
SELECT id, j, JSON_MODIFY(j, 'append $.a', N'x') AS appended FROM @t ORDER BY id
GO

-- strict mode with a missing element is an error
SELECT JSON_MODIFY(N'{"a": [1]}', 'strict $.a[3]', NULL)
GO

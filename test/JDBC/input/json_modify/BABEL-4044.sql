-- JSON_MODIFY with a NULL new value in lax mode removes an object property,
-- but sets an array element to null instead of removing it (BABEL-4044)
DECLARE @data NVARCHAR(4000) = N'{"Suspect": {"Hobbies": ["Eating", "Sleeping", "Base Jumping"]}}'
SELECT JSON_MODIFY(@data, '$.Suspect.Hobbies[0]', NULL) AS first_item,
       JSON_MODIFY(@data, '$.Suspect.Hobbies[2]', NULL) AS last_item,
       JSON_MODIFY(@data, 'lax $.Suspect.Hobbies[1]', NULL) AS lax_item,
       JSON_MODIFY(@data, 'strict $.Suspect.Hobbies[1]', NULL) AS strict_item
GO

-- An index past the end of the array leaves the document unchanged
SELECT JSON_MODIFY(N'{"a": [1, 2, 3]}', '$.a[7]', NULL) AS missing_item
GO

-- Nested arrays, an array inside an object inside an array, and a top-level array
SELECT JSON_MODIFY(N'{"o": {"arr": [{"x": 1}, [5, 6]]}}', '$.o.arr[1][0]', NULL) AS nested_array,
       JSON_MODIFY(N'{"o": {"arr": [{"x": 1}, [5, 6]]}}', '$.o.arr[0]', NULL) AS object_item,
       JSON_MODIFY(N'[1, 2]', '$[0]', NULL) AS top_level
GO

-- Object properties are still removed, including one inside an array element
SELECT JSON_MODIFY(N'{"o": {"arr": [{"x": 1, "y": 2}]}}', '$.o.arr[0].x', NULL) AS property_in_item,
       JSON_MODIFY(N'{"a": [1, 2], "b": 1}', '$.a', NULL) AS array_property
GO

-- A quoted property name before the index
SELECT JSON_MODIFY(N'{"a": [1, 2, 3]}', '$."a"[1]', NULL) AS quoted_name
GO

-- APPEND still adds a null to the end of the array
SELECT JSON_MODIFY(N'{"a": [1, 2]}', 'append $.a', NULL) AS appended
GO

-- [n] on a value that is not an array changes nothing
SELECT JSON_MODIFY(N'{"a":{"b":1}}', '$.a[0]', NULL)
GO

SELECT JSON_MODIFY(N'{"a":5}', '$.a[0]', NULL)
GO

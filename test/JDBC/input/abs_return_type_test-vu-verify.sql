SELECT abs_a, abs_mul, abs_add FROM abs_typmod_v1 ORDER BY b
GO

SELECT abs_case FROM abs_typmod_v2 ORDER BY b
GO

SELECT abs_sum FROM abs_typmod_v3
GO

EXEC abs_typmod_p1
GO

EXEC abs_typmod_p2
GO

SELECT dbo.abs_typmod_f1()
GO

SELECT c_int, c_arith, c_floor, c_isnull, c_coalesce FROM abs_typmod_v4 ORDER BY id
GO

SELECT name, precision, scale FROM sys.columns WHERE object_id = object_id('abs_typmod_v4') AND name LIKE 'c[_]%' ORDER BY name
GO

SELECT v FROM abs_typmod_cc ORDER BY id
GO

SELECT name, precision, scale FROM sys.columns WHERE object_id = object_id('abs_typmod_cc') AND name = 'v'
GO

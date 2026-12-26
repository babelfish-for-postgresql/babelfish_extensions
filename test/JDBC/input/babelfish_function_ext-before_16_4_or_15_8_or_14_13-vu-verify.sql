SELECT pg_get_functiondef(cast('hcd8d4e_babel_2877_vu_prepare_func1' as regproc));
GO

SELECT pg_get_functiondef(cast('hcd8d4e_babel_2877_vu_prepare_func2' as regproc));
GO

SELECT pg_get_functiondef(cast('hcd8d4e_babel_2877_vu_prepare_func3' as regproc));
GO

SELECT pg_get_functiondef(cast('hcd8d4e_babel_2877_vu_prepare_proc1' as regproc));
GO

SELECT pg_get_functiondef(cast('hcd8d4e_babel_2877_vu_prepare_proc2' as regproc));
GO

SELECT pg_get_functiondef(cast('hcd8d4e_babel_2877_vu_prepare_proc3' as regproc));
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_func1(10); -- should fail, required argument @c not supplied
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_func1(10, 'abc', $5);
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_func2();
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_func3(); -- should fail, all parameters are required
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_func3(10, 'abc', $5, 1.2);
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_view1;
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_view2;
GO

SELECT * FROM hcd8d4e_babel_2877_vu_prepare_view3;
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc1; -- should fail, required arguments @a and @d not supplied
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc1 10; -- should fail, required argument @d not supplied
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc1 @d=40; -- should fail, required argument @a not supplied
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc1 @a = 10, @d = 1.8;
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc1 @a = 10, @b = 20, @c = 30, @d = 40;
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc2;
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc2 @d = 1.5;
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc3; -- should fail, all parameters are required
GO

EXEC hcd8d4e_babel_2877_vu_prepare_proc3 10, 'def', $10, 1.8; -- should fail, all parameters are required
GO

-- babelfish_function_ext table should have entry for all the above functions and procedures
SELECT nspname,
		funcname,
		funcsignature,
		default_positions
FROM sys.babelfish_function_ext
	WHERE funcname LIKE 'hcd8d4e_babel_2877_vu_prepare%'
	AND funcname NOT LIKE '%ansi%' ORDER BY funcname;
GO

SELECT orig_name,
	CASE flag_validity & 1
		WHEN 0
			THEN NULL
		ELSE
			CASE flag_values & 1
				WHEN 0
					THEN 0
				ELSE 1
			END
	END AS ansi_null,
	CASE flag_validity & 2
		WHEN 0
			THEN NULL
		ELSE
			CASE flag_values & 2
				WHEN 0
					THEN 0
				ELSE 1
			END
	END AS quoted_identifier
FROM sys.babelfish_function_ext WHERE funcname LIKE 'hcd8d4e_babel-2877-vu-prepare%' ORDER BY funcname;
GO

-- Rename the existing functions to fix the originally stored incorrect orig_name
EXEC sp_rename 'hcd8d4e_BABEL-2877-vu-prepare_FUNC_Schema.hcd8d4e_BABEL-2877-vu-prepare_FUNC', 'hcd8d4e_BABEL-2877-vu-prepare_FUNC2', 'OBJECT'
GO

EXEC sp_rename '"hcd8d4e_BABEL-2877-vu-prepare Schema . WITH .. DOTS"."hcd8d4e_BABEL-2877-vu-prepare Function . WITH .. DOTS"', 'hcd8d4e_BABEL-2877-vu-prepare Function . WITH .. DOTS2', 'OBJECT'
GO

-- create a new function with name which is prefix of schema name to verify new behavior
CREATE FUNCTION [hcd8d4e_BABEL-2877-vu-prepare_FUNC_Schema]  .  [hcd8d4e_BABEL-2877-vu-prepare_FUNC] (@a int)
RETURNS INT AS BEGIN RETURN 1; END;
GO

SELECT orig_name,
	CASE flag_validity & 1
		WHEN 0
			THEN NULL
		ELSE
			CASE flag_values & 1
				WHEN 0
					THEN 0
				ELSE 1
			END
	END AS ansi_null,
	CASE flag_validity & 2
		WHEN 0
			THEN NULL
		ELSE
			CASE flag_values & 2
				WHEN 0
					THEN 0
				ELSE 1
			END
	END AS quoted_identifier
FROM sys.babelfish_function_ext WHERE funcname LIKE 'hcd8d4e_babel-2877-vu-prepare%' ORDER BY funcname;
GO

DROP FUNCTION [hcd8d4e_BABEL-2877-vu-prepare_FUNC_Schema]  .  [hcd8d4e_BABEL-2877-vu-prepare_FUNC2]
GO

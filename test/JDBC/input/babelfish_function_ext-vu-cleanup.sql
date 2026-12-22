DROP VIEW h299c64_babel_2877_vu_prepare_view1;
GO

DROP VIEW h299c64_babel_2877_vu_prepare_view2;
GO

DROP VIEW h299c64_babel_2877_vu_prepare_view3;
GO

DROP FUNCTION IF EXISTS h299c64_babel_2877_vu_prepare_func1;
GO

DROP FUNCTION IF EXISTS h299c64_babel_2877_vu_prepare_func2;
GO

DROP FUNCTION IF EXISTS h299c64_babel_2877_vu_prepare_func3;
GO

DROP PROCEDURE IF EXISTS h299c64_babel_2877_vu_prepare_proc1;
GO

DROP PROCEDURE IF EXISTS h299c64_babel_2877_vu_prepare_proc2;
GO

DROP PROCEDURE IF EXISTS h299c64_babel_2877_vu_prepare_proc3;
GO

DROP FUNCTION IF EXISTS [h299c64_BABEL-2877-vu-prepare_FUNC_ANSI_NULLON_QIDON];
GO

DROP FUNCTION IF EXISTS [h299c64_BABEL-2877-vu-prepare_FUNC_ANSI_NULLOFF_QIDON];
GO

DROP FUNCTION IF EXISTS [h299c64_BABEL-2877-vu-prepare_FUNC_ANSI_NULLOFF_QIDOFF];
GO

DROP FUNCTION IF EXISTS [h299c64_BABEL-2877-vu-prepare_FUNC_ANSI_NULLON_QIDOFF];
GO

DROP FUNCTION [h299c64_BABEL-2877-vu-prepare_FUNC_Schema].[h299c64_BABEL-2877-vu-prepare_FUNC];
GO

DROP FUNCTION [h299c64_BABEL-2877-vu-prepare Schema . WITH .. DOTS].[h299c64_BABEL-2877-vu-prepare Function . WITH .. DOTS];
GO

DROP SCHEMA [h299c64_BABEL-2877-vu-prepare_FUNC_Schema];
GO

DROP SCHEMA [h299c64_BABEL-2877-vu-prepare Schema . WITH .. DOTS];
GO

-- babelfish_function_ext entry should have been removed after dropping all these functions/procedure
SELECT * FROM sys.babelfish_function_ext WHERE funcname LIKE 'h299c64_babel_2877_vu_prepare%';
GO
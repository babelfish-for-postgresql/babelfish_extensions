CREATE FUNCTION h64934c_TestLogFunction(@input float)
RETURNS float
AS
BEGIN
  DECLARE @output float
  SET @output = LOG(@input)
  RETURN @output
END
GO

CREATE FUNCTION h64934c_TestLogFunctionWithBase(@input float, @base float)
RETURNS float
AS
BEGIN
  DECLARE @output float
  SET @output = LOG(@input, @base)
  RETURN @output
END
GO

CREATE FUNCTION h64934c_TestLog10Function(@input float)
RETURNS float
AS
BEGIN
  DECLARE @output float
  SET @output = LOG10(@input)
  RETURN @output
END
GO

CREATE PROCEDURE h64934c_TestLogProcedure(@input float)
AS
BEGIN
    SELECT log(@input)
END
GO

CREATE PROCEDURE h64934c_TestLogProcedureWithBase(@input float, @base float)
AS
BEGIN
    SELECT log(@input, @base)
END
GO

CREATE PROCEDURE h64934c_TestLog10Procedure(@input float)
AS
BEGIN
    SELECT log10(@input)
END
GO

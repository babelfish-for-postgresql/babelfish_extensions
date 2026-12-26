-- Create dependant objects
CREATE VIEW h4f3b0f_fn_varbintohexsubstring_vu_prepare_view AS
SELECT sys.fn_varbintohexsubstring(1,0x1234, 1, 4)
GO

CREATE PROC h4f3b0f_fn_varbintohexsubstring_vu_prepare_proc AS
SELECT sys.fn_varbintohexsubstring(1,0x1234, 1, 4)
GO

CREATE FUNCTION h4f3b0f_fn_varbintohexsubstring_vu_prepare_func()
RETURNS nvarchar(128)
AS
BEGIN
RETURN sys.fn_varbintohexsubstring(1,0x1234, 1, 4)
END
GO

CREATE TABLE h4f3b0f_babel_5654_t1 (set_prefix sys.BIT,
                            expression sys.varbinary(MAX),
                            start_offset INT,
                            substr_length INT,
                            CHECK (sys.fn_varbintohexsubstring(set_prefix, expression, start_offset, substr_length) != NULL));
GO

INSERT INTO h4f3b0f_babel_5654_t1 VALUES (0,0x123486534659789876435656,1,4)
GO

CREATE TABLE h4f3b0f_babel_5654_t2 (set_prefix sys.BIT,
                            expression sys.varbinary(MAX),
                            start_offset INT,
                            substr_length INT,
                            [varbintohexsubstring] AS sys.fn_varbintohexsubstring(set_prefix, expression, start_offset, substr_length));
GO

INSERT INTO h4f3b0f_babel_5654_t2 VALUES (0,0x3486534659789876435656,1,4)
GO

CREATE TYPE h4f3b0f_SetPrefixType from sys.bit;
GO

CREATE TYPE h4f3b0f_ExpressionType from sys.varbinary(MAX);
GO

CREATE TYPE h4f3b0f_StartOffsetType from int;
GO

CREATE TYPE h4f3b0f_SubstrLengthType from int;
GO

CREATE TABLE h4f3b0f_babel_5654_t3 (set_prefix h4f3b0f_SetPrefixType,
                            expression h4f3b0f_ExpressionType,
                            start_offset h4f3b0f_StartOffsetType,
                            substr_length h4f3b0f_SubstrLengthType,
                            [varbintohexsubstring] AS sys.fn_varbintohexsubstring(set_prefix, expression, start_offset, substr_length));
GO

INSERT INTO h4f3b0f_babel_5654_t3 VALUES (0,0x3486534659789876435656,1,4)
GO


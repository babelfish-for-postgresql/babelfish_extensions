-- Create dependant objects
CREATE VIEW hc97a76_fn_varbintohexsubstring_vu_prepare_view AS
SELECT sys.fn_varbintohexsubstring(1,0x1234, 1, 4)
GO

CREATE PROC hc97a76_fn_varbintohexsubstring_vu_prepare_proc AS
SELECT sys.fn_varbintohexsubstring(1,0x1234, 1, 4)
GO

CREATE FUNCTION hc97a76_fn_varbintohexsubstring_vu_prepare_func()
RETURNS nvarchar(128)
AS
BEGIN
RETURN sys.fn_varbintohexsubstring(1,0x1234, 1, 4)
END
GO

CREATE TABLE hc97a76_babel_5654_t1 (set_prefix sys.BIT,
                            expression sys.varbinary(MAX),
                            start_offset INT,
                            substr_length INT,
                            CHECK (sys.fn_varbintohexsubstring(set_prefix, expression, start_offset, substr_length) != NULL));
GO

INSERT INTO hc97a76_babel_5654_t1 VALUES (0,0x123486534659789876435656,1,4)
GO

CREATE TABLE hc97a76_babel_5654_t2 (set_prefix sys.BIT,
                            expression sys.varbinary(MAX),
                            start_offset INT,
                            substr_length INT,
                            [varbintohexsubstring] AS sys.fn_varbintohexsubstring(set_prefix, expression, start_offset, substr_length));
GO

INSERT INTO hc97a76_babel_5654_t2 VALUES (0,0x3486534659789876435656,1,4)
GO

CREATE TYPE hc97a76_SetPrefixType from sys.bit;
GO

CREATE TYPE hc97a76_ExpressionType from sys.varbinary(MAX);
GO

CREATE TYPE hc97a76_StartOffsetType from int;
GO

CREATE TYPE hc97a76_SubstrLengthType from int;
GO

CREATE TABLE hc97a76_babel_5654_t3 (set_prefix hc97a76_SetPrefixType,
                            expression hc97a76_ExpressionType,
                            start_offset hc97a76_StartOffsetType,
                            substr_length hc97a76_SubstrLengthType,
                            [varbintohexsubstring] AS sys.fn_varbintohexsubstring(set_prefix, expression, start_offset, substr_length));
GO

INSERT INTO hc97a76_babel_5654_t3 VALUES (0,0x3486534659789876435656,1,4)
GO


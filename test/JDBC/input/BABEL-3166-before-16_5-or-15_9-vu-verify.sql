-- Look at function's probin for typmod information
SELECT proname, probin FROM pg_proc WHERE proname = 'h6f784e_babel_3166_func';
go

SELECT h6f784e_babel_3166_func(1.2, 'abc', 'abcd', 'abcdefgh', 0x12bcfe);
go

DROP FUNCTION h6f784e_babel_3166_func;

-- Look at procedures's probin for typmod information
SELECT proname, probin FROM pg_proc WHERE proname = 'h6f784e_babel_3166_proc';
go

EXEC h6f784e_babel_3166_proc 1.2, 'abc', 'abcd', 'abcdefgh', 0x12bcfe;
go

DROP PROCEDURE h6f784e_babel_3166_proc;
go

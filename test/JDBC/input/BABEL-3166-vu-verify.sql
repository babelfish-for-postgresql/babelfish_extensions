-- Look at function's probin for typmod information
SELECT proname, probin FROM pg_proc WHERE proname = 'h520956_babel_3166_func';
go

SELECT h520956_babel_3166_func(1.2, 'abc', 'abcd', 'abcdefgh', 0x12bcfe);
go

DROP FUNCTION h520956_babel_3166_func;

-- Look at procedures's probin for typmod information
SELECT proname, probin FROM pg_proc WHERE proname = 'h520956_babel_3166_proc';
go

EXEC h520956_babel_3166_proc 1.2, 'abc', 'abcd', 'abcdefgh', 0x12bcfe;
go

DROP PROCEDURE h520956_babel_3166_proc;
go

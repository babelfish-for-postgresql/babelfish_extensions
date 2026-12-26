-- Look at function's probin for typmod information
SELECT proname, probin FROM pg_proc WHERE proname = 'hd41b90_babel_3166_func';
go

SELECT hd41b90_babel_3166_func(1.2, 'abc', 'abcd', 'abcdefgh', 0x12bcfe);
go

DROP FUNCTION hd41b90_babel_3166_func;

-- Look at procedures's probin for typmod information
SELECT proname, probin FROM pg_proc WHERE proname = 'hd41b90_babel_3166_proc';
go

EXEC hd41b90_babel_3166_proc 1.2, 'abc', 'abcd', 'abcdefgh', 0x12bcfe;
go

DROP PROCEDURE hd41b90_babel_3166_proc;
go

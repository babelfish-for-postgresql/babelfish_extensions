SELECT r, DATALENGTH(r) AS len FROM babel_7492_vu_v1
GO
SELECT r, DATALENGTH(r) AS len FROM babel_7492_vu_v2
GO
EXEC babel_7492_vu_p 'zz'
GO

drop index h375e41_ix3 on babel_2917_vu_prepare_t1
go

drop table babel_2917_vu_prepare_t1
go

drop index h375e41_ix1 on babel_2917_vu_prepare_t2
go

drop index h375e41_ix2 on babel_2917_vu_prepare_t2
go

drop index h375e41_ix3 on babel_2917_vu_prepare_t2
go

drop table babel_2917_vu_prepare_t2
go

sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_ignore_dup_key', 'strict'
go
create table h375e41_t1 (a int not null)
go

create unique index h375e41_ix1 on h375e41_t1(a) with ignore_dup_key
go

create unique index h375e41_ix2 on h375e41_t1(a) with ignore_dup_key=on
go

create unique index h375e41_ix3 on h375e41_t1(a) with ignore_dup_key=off
go

drop index h375e41_ix3 on h375e41_t1
go

drop table h375e41_t1
go

sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_ignore_dup_key', 'ignore'
go

create table h375e41_t1 (a int not null)
go

create unique index h375e41_ix1 on h375e41_t1(a) with ignore_dup_key
go

create unique index h375e41_ix2 on h375e41_t1(a) with ignore_dup_key=on
go

create unique index h375e41_ix3 on h375e41_t1(a) with ignore_dup_key=off
go

drop index h375e41_ix1 on h375e41_t1
go

drop index h375e41_ix2 on h375e41_t1
go

drop index h375e41_ix3 on h375e41_t1
go

drop table h375e41_t1
go

sp_babelfish_configure 'babelfishpg_tsql.escape_hatch_ignore_dup_key', 'strict'
go

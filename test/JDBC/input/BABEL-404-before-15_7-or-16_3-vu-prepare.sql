EXECUTE sp_babelfish_configure 'escape_hatch_unique_constraint', 'ignore'
go

create table h422fbc_babel_404_vu_prepare_t1 (
    a int,
    b int,
    c int,
    d int,
    constraint h422fbc_pk primary key(
            a asc,
            b desc,
            c desc
    ),
    unique (
        a desc,
        b desc,
        d desc
    )
);
go

alter table h422fbc_babel_404_vu_prepare_t1 add constraint h422fbc_new_constr unique (
    a desc,
    b asc,
    c desc,
    d desc
)
go
--
insert into h422fbc_babel_404_vu_prepare_t1 values (1, 1, 1, 1);
insert into h422fbc_babel_404_vu_prepare_t1 values (1, 2, 1, 1);
insert into h422fbc_babel_404_vu_prepare_t1 values (1, 3, 1, 1);
insert into h422fbc_babel_404_vu_prepare_t1 values (1, 1, 2, 2);
insert into h422fbc_babel_404_vu_prepare_t1 values (1, 2, 2, 2);
go
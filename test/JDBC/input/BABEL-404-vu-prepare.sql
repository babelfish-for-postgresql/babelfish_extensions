create table hd767af_babel_404_vu_prepare_t1 (
    a int,
    b int,
    c int,
    d int,
    constraint hd767af_pk primary key(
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

alter table hd767af_babel_404_vu_prepare_t1 add constraint hd767af_new_constr unique (
    a desc,
    b asc,
    c desc,
    d desc
)
go
--
insert into hd767af_babel_404_vu_prepare_t1 values (1, 1, 1, 1);
insert into hd767af_babel_404_vu_prepare_t1 values (1, 2, 1, 1);
insert into hd767af_babel_404_vu_prepare_t1 values (1, 3, 1, 1);
insert into hd767af_babel_404_vu_prepare_t1 values (1, 1, 2, 2);
insert into hd767af_babel_404_vu_prepare_t1 values (1, 2, 2, 2);
go
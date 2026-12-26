-- check that we are actually using constraint index in the query plan
select
    a, b, c, d 
from hd767af_babel_404_vu_prepare_t1
order by
    a asc,
    b desc, 
    c desc
;
go
--
select
    a, b, d
from hd767af_babel_404_vu_prepare_t1
order by
    a desc,
    b desc,
    d desc
;
go

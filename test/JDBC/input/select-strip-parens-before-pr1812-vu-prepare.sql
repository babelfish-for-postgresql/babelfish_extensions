create table h4eeafe_select_strip_parens_t1(field1 int, " field2  " int, [  field3 ] int);
go

insert into h4eeafe_select_strip_parens_t1(field1, " field2  ", [  field3 ]) values(41, 42, 43);
go

create view h4eeafe_select_strip_parens_v1 as
select (
  ( field1 )
), (
  ( " field2  " )
), (
  ( [  field3 ] )
)
from h4eeafe_select_strip_parens_t1;
go

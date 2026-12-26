use master
go
create procedure h9b3245_p1_drop_index @p int=0
as
if @p = 0
	drop index guest.h9b3245_t1_drop_index.h9b3245_ix1
else
	drop index if exists guest.h9b3245_t1_drop_index.h9b3245_ix1	

	select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go

create procedure h9b3245_p2_drop_index @p int=0
as
if @p = 0
	drop index h9b3245_ix1 on guest.h9b3245_t1_drop_index
else
	drop index if exists h9b3245_ix1 on guest.h9b3245_t1_drop_index	

	select db_name(), object_name(id), object_schema_name(id), name from sysindexes where name like 'h9b3245_ix1%' order by 1,2,3,4	
go

use tempdb
go


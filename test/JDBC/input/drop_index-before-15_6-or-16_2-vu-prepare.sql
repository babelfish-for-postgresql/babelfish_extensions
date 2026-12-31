use master
go
create table dbo.haa54ea_t1_drop_index(a int)
go
create index haa54ea_ix1 on dbo.haa54ea_t1_drop_index(a)
go

create procedure haa54ea_p1_drop_index 
as
	drop index dbo.haa54ea_t1_drop_index.haa54ea_ix1
	drop index if exists dbo.haa54ea_t1_drop_index.haa54ea_ix1	
go

create table dbo.t2_drop_index(a int)
go
create index haa54ea_ix1 on dbo.t2_drop_index(a)
go

create procedure haa54ea_p2_drop_index 
as
	drop index haa54ea_ix1 on dbo.t2_drop_index
	drop index if exists haa54ea_ix1 on dbo.t2_drop_index	
go




SELECT set_config('babelfishpg_tsql.escape_hatch_for_replication', 'ignore', 'false')
GO

-- Test 'NOT FOR REPLICATION' syntax
create schema hca600f_sch
GO
create table hca600f_sch.testing1(col nvarchar(60));
GO
create trigger hca600f_sch.notify on hca600f_sch.testing1 after insert
NOT FOR REPLICATION
as
begin
  PRINT 'trigger invoked'
end
;
GO

insert into hca600f_sch.testing1 (col) select N'Muffler';
GO

drop trigger hca600f_sch.notify;
GO

-- clean up
drop table hca600f_sch.testing1;
GO
drop schema hca600f_sch
GO

SELECT set_config('babelfishpg_tsql.escape_hatch_for_replication', 'strict', 'false')
GO

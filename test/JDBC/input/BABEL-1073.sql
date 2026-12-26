SELECT set_config('babelfishpg_tsql.escape_hatch_for_replication', 'ignore', 'false')
GO

-- Test 'NOT FOR REPLICATION' syntax
create table hca600f_testing1(col nvarchar(60));
GO
create trigger hca600f_notify on hca600f_testing1 after insert
NOT FOR REPLICATION
as
begin
  PRINT 'trigger invoked'
end
;
GO

insert into hca600f_testing1 (col) select N'Muffler';
GO

drop trigger hca600f_notify;
GO

-- clean up
drop table hca600f_testing1;
GO

SELECT set_config('babelfishpg_tsql.escape_hatch_for_replication', 'strict', 'false')
GO

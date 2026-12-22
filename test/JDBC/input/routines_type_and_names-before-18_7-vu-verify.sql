select ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME, ROUTINE_TYPE from information_schema.routines where ROUTINE_SCHEMA = 'h7672e1_Routines Sc Mixed' ORDER BY ROUTINE_NAME;
go

select ROUTINE_SCHEMA, ROUTINE_NAME from information_schema.routines where ROUTINE_TYPE = 'PROCEDURE' and ROUTINE_SCHEMA = 'h7672e1_Routines Sc Mixed' ORDER BY ROUTINE_NAME;
go

select ROUTINE_SCHEMA, ROUTINE_NAME from information_schema.routines where ROUTINE_TYPE IN ('FUNCTION') and ROUTINE_SCHEMA = 'h7672e1_Routines Sc Mixed' ORDER BY ROUTINE_NAME;
go

select COUNT(*) from information_schema.routines where (ROUTINE_TYPE IS NULL OR ROUTINE_TYPE NOT IN ('PROCEDURE', 'FUNCTION')) and ROUTINE_SCHEMA = 'h7672e1_Routines Sc Mixed';
go

select COUNT(*) from information_schema.routines r join sys.schemas s on s.name = r.SPECIFIC_SCHEMA
where r.SPECIFIC_SCHEMA = 'h7672e1_Routines Sc Mixed' and r.SPECIFIC_CATALOG = DB_NAME() and r.ROUTINE_CATALOG = DB_NAME();
go

use [h7672e1_Db_Routines_Second];
go

select ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME, ROUTINE_TYPE from information_schema.routines ORDER BY ROUTINE_NAME;
go

use master;
go

select ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME, ROUTINE_TYPE from h7672e1_Db_Routines_Second.information_schema.routines ORDER BY ROUTINE_NAME;
go

select ROUTINE_CATALOG, ROUTINE_SCHEMA, ROUTINE_NAME, ROUTINE_TYPE from information_schema.routines where ROUTINE_SCHEMA = 'h7672e1_Routines Sc Mixed' ORDER BY ROUTINE_NAME;
go

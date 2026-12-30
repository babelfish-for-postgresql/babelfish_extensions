-- sla 400000
SELECT name,type,type_desc FROM sys.system_objects WHERE name = 'key_constraints'
GO

SELECT name,type,type_desc FROM sys.system_objects WHERE name = 'KEY_CONSTRAINTS'
GO

EXEC h2b3b66_sys_system_objects_vu_prepare_p1
GO

SELECT * FROM h2b3b66_sys_system_objects_vu_prepare_f1()
SELECT * FROM h2b3b66_sys_system_objects_vu_prepare_f2()
GO

SELECT * FROM h2b3b66_sys_system_objects_vu_prepare_v1
GO

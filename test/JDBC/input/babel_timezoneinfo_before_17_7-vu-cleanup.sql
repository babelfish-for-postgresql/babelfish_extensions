DROP VIEW IF EXISTS dbo.h9519b1_vw_UTC;
GO

DROP VIEW h9519b1_v_test;
GO

IF OBJECT_ID('dbo.h9519b1_fn_GetUTCZonesWithOffset') IS NOT NULL
    DROP FUNCTION dbo.h9519b1_fn_GetUTCZonesWithOffset;
GO

IF OBJECT_ID('dbo.h9519b1_vw_TimeZoneCount') IS NOT NULL
    DROP VIEW dbo.h9519b1_vw_TimeZoneCount;
GO

IF OBJECT_ID('h9519b1_test_timezone_offset', 'FN') IS NOT NULL
DROP FUNCTION h9519b1_test_timezone_offset;
GO

IF OBJECT_ID('h9519b1_sp_ValidateTimeZoneData', 'P') IS NOT NULL
    DROP PROCEDURE h9519b1_sp_ValidateTimeZoneData;
GO

IF EXISTS (SELECT 1 FROM sys.objects WHERE name = 'h9519b1_validate_utc_offset' AND type = 'FN')
    DROP FUNCTION h9519b1_validate_utc_offset;
GO

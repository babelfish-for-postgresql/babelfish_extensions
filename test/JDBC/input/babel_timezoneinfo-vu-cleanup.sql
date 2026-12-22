DROP VIEW IF EXISTS dbo.hf595c3_vw_UTC;
GO

DROP VIEW hf595c3_v_test;
GO

IF OBJECT_ID('dbo.hf595c3_fn_GetUTCZonesWithOffset') IS NOT NULL
    DROP FUNCTION dbo.hf595c3_fn_GetUTCZonesWithOffset;
GO

IF OBJECT_ID('dbo.hf595c3_vw_TimeZoneCount') IS NOT NULL
    DROP VIEW dbo.hf595c3_vw_TimeZoneCount;
GO

IF OBJECT_ID('hf595c3_test_timezone_offset', 'FN') IS NOT NULL
DROP FUNCTION hf595c3_test_timezone_offset;
GO

IF OBJECT_ID('hf595c3_sp_ValidateTimeZoneData', 'P') IS NOT NULL
    DROP PROCEDURE hf595c3_sp_ValidateTimeZoneData;
GO

IF EXISTS (SELECT 1 FROM sys.objects WHERE name = 'hf595c3_validate_utc_offset' AND type = 'FN')
    DROP FUNCTION hf595c3_validate_utc_offset;
GO

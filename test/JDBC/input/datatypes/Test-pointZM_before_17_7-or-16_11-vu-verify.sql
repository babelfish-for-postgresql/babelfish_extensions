-- This file tests support for POINT with ZM flags
-- It also includes test for HasM , HasZ, Z , M functions

-- HasM, HasZ, Z, M tests
SELECT location.HasM from  h07964e_GEOSPATIALPOINTGEOMRCV_dt ORDER BY location.STX;
go

SELECT location.HasM from  h07964e_GEOSPATIALPOINTGEOGRCV_dt ORDER BY location.Lat;
go

SELECT location.HasZ from  h07964e_GEOSPATIALPOINTGEOMRCV_dt ORDER BY location.STX;
go

SELECT location.HasZ from  h07964e_GEOSPATIALPOINTGEOGRCV_dt ORDER BY location.Lat;
go

SELECT location.M from  h07964e_GEOSPATIALPOINTGEOMRCV_dt ORDER BY location.STX;
go

SELECT location.M from  h07964e_GEOSPATIALPOINTGEOGRCV_dt ORDER BY location.Lat;
go

SELECT location.Z from  h07964e_GEOSPATIALPOINTGEOMRCV_dt ORDER BY location.STX;
go

SELECT location.Z from  h07964e_GEOSPATIALPOINTGEOGRCV_dt ORDER BY location.Lat;
go

SELECT geom.STAsText(), geog.STAsText() FROM h07964e_GEOSPATIALPOINTEMPTYdt;
go

SELECT geom.STAsBinary(), geog.STAsBinary() FROM h07964e_GEOSPATIALPOINTEMPTYdt;
go

SELECT geom.STDimension(), geog.STDimension() FROM h07964e_GEOSPATIALPOINTEMPTYdt;
go

SELECT geom.STIsClosed(), geog.STIsClosed() FROM h07964e_GEOSPATIALPOINTEMPTYdt;
go

DECLARE @point geometry;
SET @point = geometry::STGeomFromText('POINT(-122.34900 47.65100 3.0 4.0)', 4326);
SELECT HasM(@point);
SELECT HasZ(@point);
SELECT M(@point);
SELECT Z(@point);
SELECT @point.HasM;
SELECT @point.HasZ;
SELECT @point.M;
SELECT @point.Z;
Go

DECLARE @point1 geometry;
SET @point1 = geometry::STPointFromText(null, 4326);
SELECT @point1.HasM;
SELECT @point1.HasZ;
SELECT @point1.M;
SELECT @point1.Z;
go

SELECT [h07964e_GEOSPATIALPOINTGEOM_dt].[location].[HasM] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasM;
GO

SELECT [location].[HasM] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasM;
GO

SELECT [h07964e_GEOSPATIALPOINTGEOM_dt].[location].[HasZ] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasZ;
GO

SELECT [location].[HasZ] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasZ;
GO

SELECT [h07964e_GEOSPATIALPOINTGEOM_dt].[location].[M] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.M;
GO

SELECT [location].[M] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.M;
GO

SELECT [h07964e_GEOSPATIALPOINTGEOM_dt].[location].[Z] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.Z;
GO

SELECT [location].[Z] from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.Z;
GO

-- TEST with QUOTED_IDENTIFIER ON
SET QUOTED_IDENTIFIER ON
GO
SELECT [location]."HasM" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasM;
GO

SELECT [location]."HasZ" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasZ;
GO

SELECT [location]."M" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.M;
GO

SELECT [location]."Z" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.Z;
GO

SET QUOTED_IDENTIFIER OFF
GO

-- TEST with QUOTED_IDENTIFIER OFF
SELECT [location]."HasM" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasM;
GO

SELECT [location]."HasZ" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.HasZ;
GO

SELECT [location]."M" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.M;
GO

SELECT [location]."Z" from [h07964e_GEOSPATIALPOINTGEOM_dt] ORDER BY location.Z;
GO

-- STGeomFromText tests with different SRIDs

SELECT geography::STGeomFromText('POINT(45 90)', 4326);
GO

SELECT geography::STGeomFromText('POINT(45 90 30)', 104001);
GO

SELECT geography::STGeomFromText('POINT(45 90 NULL)', 4300);
GO

SELECT geography::STGeomFromText('POINT(45 90 30 1)', 4326);
GO

SELECT geography::STGeomFromText('POINT(45 90 NULL 1)', 4279);
GO

SELECT geography::STGeomFromText('POINT(45 90 30 NULL)', 4733);
GO

SELECT geography::STGeomFromText('POINT(45 90 NULL NULL)', 7844);
GO

SELECT geography::STGeomFromText('POINT EMPTY', 4220);
GO

SELECT geography::STGeomFromText(NULL, 4120);
GO

SELECT geography::STGeomFromText('POINT(45 90)', NULL);
GO

-- STPointFromText tests
SELECT geography::STPointFromText('POINT(45 90)', 4326);
GO

SELECT geography::STPointFromText('POINT(45 90 30)', 4326);
GO

SELECT geography::STPointFromText('POINT(45 90 NULL)', 4326);
GO

SELECT geography::STPointFromText('POINT(45 90 30 1)', 4326);
GO

SELECT geography::STPointFromText('POINT(45 90 NULL 1)', 4326);
GO

SELECT geography::STPointFromText('POINT(45 90 30 NULL)', 4326);
GO

SELECT geography::STPointFromText('POINT(45 90 NULL NULL)', 4326);
GO

SELECT geography::STPointFromText('POINT EMPTY', 4326);
GO

SELECT geography::STPointFromText(NULL, 4326);
GO

-- Test with Point empty
SELECT geography::STPointFromText('POINT	EMPTY', 4326);
GO

SELECT geography::STPointFromText('POINT 
EMPTY', 4326);
GO

SELECT geography::STPointFromText('Point Empty', 4326);
GO

SELECT geography::STPointFromText('point empty', 4326);
GO

-- Geography::Point constructor tests
SELECT geography::Point(90, 45, 4326);
GO

SELECT geography::Point(90, 45, 4121);
GO

SELECT geography::Point(90, 45, 4122);
GO

SELECT geography::Point(90, 45, 0);
GO

SELECT geography::Point(90, 45, NULL);
GO

SELECT geography::Point(NULL, 45, 4326);
GO

SELECT geography::Point(90, NULL, 4326);
GO

-- Test with zero values
SELECT geometry::STGeomFromText('POINT(0 0)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(0 0 0)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(0 0 0 0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(0 0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(0 0 0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(0 0 0 0)', 4326);
GO

-- Test with negative values
SELECT geometry::STGeomFromText('POINT(-1 -1)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(-1 -1 -1)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(-1 -1 -1 -1)', 4326);
GO

SELECT geography::STGeomFromText('POINT(-1 -1)', 4326);
GO

SELECT geography::STGeomFromText('POINT(-1 -1 -1)', 4326);
GO

SELECT geography::STGeomFromText('POINT(-1 -1 -1 -1)', 4326);
GO

-- Scientific notation
SELECT geometry::STGeomFromText('POINT(1.5e2 2.5e-2)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(1.5e2 2.5e-2 3.5e1)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(1.5e2 2.5e-2 3.5e1 4.5e0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(1.5e2 2.5e-2)', 4326);
GO

SELECT geography::STGeomFromText('POINT(1.5e2 2.5e-2 3.5e1)', 4326);
GO

SELECT geography::STGeomFromText('POINT(1.5e2 2.5e-2 3.5e1 4.5e0)', 4326);
GO

-- Edge cases
SELECT geometry::STGeomFromText('POINT(0.0 0.0)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(-3.0 +2.0 0.0)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(0.0 0.0 0.0 0.0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(0.0 0.0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(-0.0 +0.0 0.0)', 4326);
GO

SELECT geography::STGeomFromText('POINT(0.0 0.0 0.0 0.0)', 4326);
GO

-- Decimal Values
SELECT geometry::STGeomFromText('POINT(.23 .45)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(.23 .45)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(.23 0.45 .67)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(.23 .45 0.67 .89)', 4326)
GO

SELECT geography::STGeomFromText('POINT(.23 0.45)', 4326);
GO

SELECT geography::STGeomFromText('POINT(0.23 .45 .67)', 4326);
GO

-- Test with extra whitespace
SELECT geometry::STGeomFromText('  POINT  (  1  1  )  ', 4326);
GO

SELECT geography::STGeomFromText('  POINT  (  1  1  )  ', 4326);
GO

SELECT geography::STGeomFromText('  POINT  (  1  1  NULL 1  )  ', 4326);
GO

SELECT geography::STGeomFromText('  POINT  (  1  1  1       NULL )  ', 4326);
GO

-- Test case sensitivity
SELECT geometry::STGeomFromText('point(1 1 NULL 1)', 4326);
GO

SELECT geometry::STGeomFromText('Point (1 1 1)', 4326);
GO

SELECT geography::STGeomFromText('point(1 1)', 4326);
GO

SELECT geography::STGeomFromText('Point (1 1 1)', 4326);
GO

-- Test invalid WKT (these should raise errors)
SELECT geometry::STGeomFromText('POINT(1)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(1 2 3 4 5)', 4326);
GO

SELECT geometry::STGeomFromText('POINT(1,2)', 4326);
GO

SELECT geography::STGeomFromText('POINT(1)', 4326);
GO

SELECT geography::STGeomFromText('POINT(1 2 3 4 5)', 4326);
GO

SELECT geography::STGeomFromText('POINT(1,2)', 4326);
GO

-- TODO: This test will be updated later to match T-SQL output
SELECT geometry::STGeomFromText('POINT(1 1)', NULL);
GO

SELECT geography::STGeomFromText('POINT(1 1)', NULL);
GO

SELECT geography::STPointFromText('POINT(45 90)', NULL);
GO

-- Input length is less than 22 bytes
SELECT CAST(0xE6100000010C000000000000F03F0000000000040 as geometry)
GO

SELECT CAST(0xE6100000010C000000000000F03F0000000000040 as geography)
GO

-- Test with Invalid flags
SELECT CAST(0xE61000000105000000000000F03F0000000000000040 as geometry)
GO

SELECT CAST(0xE61000000105000000000000F03F0000000000000040 as geography)
GO

SELECT CAST(0xE61000000104000000000000F03F0000000000000040 as geometry)
GO

SELECT CAST(0xE61000000104000000000000F03F0000000000000040 as geography)
GO

-- When SRID is above 999999 for geometry 
SELECT CAST(0x40420F00010D000000000000F03F00000000000000400000000000000840 as geometry)
GO

-- When SRID is invalid for geography
SELECT CAST(0x10270000010D000000000000F03F00000000000000400000000000000840 as geography)
GO

-- Latitude is less than -90 and greater than 90 for geography
SELECT CAST(0xE6100000010D000000000000594000000000000000400000000000000840 as geography)
GO

SELECT CAST(0xE6100000010D00000000000059C000000000000000400000000000000840 as geography)
GO

--  Negative Tests for Nan X and Y coordinates in CASTS
SELECT CAST(CAST(0xE6100000010C0000000000000040000000000000F87F as geometry) As Varchar(MAX))
GO

SELECT CAST(CAST(0xE6100000010D0000000000000040000000000000F87F0000000000000840 as geometry) As Varchar(MAX))
GO

SELECT CAST(CAST(0xE6100000010F0000000000000040000000000000F87F0000000000000840000000000000F03F as geometry) As Varchar(MAX))
GO

--  Negative Tests Empty Geometries in CASTS
SELECT CAST(CAST(0x000000000104000000000000084000000000000069400000000000001040 as geometry) As varchar(MAX))
GO

SELECT CAST(CAST(0x000000000104000000000000000001000000fffffffffffffff02 as geometry) As varchar(MAX))
GO

SELECT CAST(CAST(0x000000000104000000000000000001000000ffffffffffffffc01 as geometry) As varchar(MAX))
GO

SELECT CAST(CAST(0x000000000104000000000000000003000000fffffffffffffff01 as geometry) As varchar(MAX))
GO

SELECT CAST(CAST(0x000000000104000000000000000001000000fffffffffffffff02 as geometry) As varchar(MAX))
GO

SELECT CAST(CAST(0x000000000104000001100000000001000000fffffffffffffff01 as geometry) As varchar(MAX))
GO

SELECT CAST(CAST(0x000000000104000000000000000001000000ffffffffffffff01 as geometry) As varchar(MAX))
GO

--  Negative Tests for Nan coordinates
SELECT geometry::STGeomFromText('Point ( 1 NaN 2 3)', 0);
GO

SELECT geometry::STGeomFromText('Point ( NaN 1 2 3)', 0);
GO

SELECT geometry::STGeomFromText('Point ( 1 2 NaN)', 0);
GO

SELECT geometry::STGeomFromText('Point ( 1 2 NULL NaN)', 0);
GO

SELECT geometry::STGeomFromText('Point ( 1 2 NaN 3)', 0);
GO

SELECT geometry::STGeomFromText('Point ( 1 2 3 NaN)', 0);
GO


-- Test with unsupported geometry instances (these should raise errors)
-- TODO: Update these tests as we implement support for each geometry instance

-- POLYGON
SELECT geometry::STGeomFromText('POLYGON((0 0, 0 1, 1 1, 1 0, 0 0))', 4326);
GO

SELECT geography::STGeomFromText('POLYGON((0 0, 0 1, 1 1, 1 0, 0 0))', 4326);
GO

-- CIRCULARSTRING
SELECT geometry::STGeomFromText('CIRCULARSTRING(0 0, 1 1, 2 0)', 4326);
GO

SELECT geography::STGeomFromText('CIRCULARSTRING(0 0, 1 1, 2 0)', 4326);
GO

-- MULTIPOINT
SELECT geometry::STGeomFromText('MULTIPOINT((0 0), (1 1), (2 2))', 4326);
GO

SELECT geography::STGeomFromText('MULTIPOINT((0 0), (1 1), (2 2))', 4326);
GO


-- MULTILINESTRING
SELECT geometry::STGeomFromText('MULTILINESTRING((0 0, 1 1, 2 2), (3 3, 4 4, 5 5))', 4326);
GO

SELECT geography::STGeomFromText('MULTILINESTRING((0 0, 1 1, 2 2), (3 3, 4 4, 5 5))', 4326);
GO

-- MULTIPOLYGON
SELECT geometry::STGeomFromText('MULTIPOLYGON(((0 0, 0 1, 1 1, 1 0, 0 0)), ((2 2, 2 3, 3 3, 3 2, 2 2)))', 4326);
GO

SELECT geography::STGeomFromText('MULTIPOLYGON(((0 0, 0 1, 1 1, 1 0, 0 0)), ((2 2, 2 3, 3 3, 3 2, 2 2)))', 4326);
GO

-- CURVEPOLYGON
SELECT geometry::STGeomFromText('CURVEPOLYGON(CIRCULARSTRING(0 0, 1 1, 2 0, 1 -1, 0 0))', 4326);
GO

SELECT geography::STGeomFromText('CURVEPOLYGON(CIRCULARSTRING(0 0, 1 1, 2 0, 1 -1, 0 0))', 4326);
GO

-- COMPOUNDCURVE
SELECT geometry::STGeomFromText('COMPOUNDCURVE(CIRCULARSTRING(0 0, 1 1, 2 0), (2 0, 3 1))', 4326);
GO

SELECT geography::STGeomFromText('COMPOUNDCURVE(CIRCULARSTRING(0 0, 1 1, 2 0), (2 0, 3 1))', 4326);
GO

-- GEOMETRYCOLLECTION
SELECT geometry::STGeomFromText('GEOMETRYCOLLECTION(POINT(0 0), LINESTRING(1 1, 2 2))', 4326);
GO

SELECT geography::STGeomFromText('GEOMETRYCOLLECTION(POINT(0 0), LINESTRING(1 1, 2 2))', 4326);
GO

-- Test with invalid types (these should raise errors)

-- MULTISURFACE
SELECT geometry::STGeomFromText('MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 0, 1 1, 2 0, 1 -1, 0 0)))', 4326);
GO

SELECT geography::STGeomFromText('MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 0, 1 1, 2 0, 1 -1, 0 0)))', 4326);
GO

-- MULTICURVE
SELECT geometry::STGeomFromText('MULTICURVE(CIRCULARSTRING(0 0, 1 1, 2 0), LINESTRING(3 3, 4 4))', 4326);
GO

SELECT geography::STGeomFromText('MULTICURVE(CIRCULARSTRING(0 0, 1 1, 2 0), LINESTRING(3 3, 4 4))', 4326);
GO

-- POLYHEDRALSURFACE
SELECT geometry::STGeomFromText('POLYHEDRALSURFACE(((0 0 0, 0 1 0, 1 1 0, 1 0 0, 0 0 0)))', 4326);
GO

SELECT geography::STGeomFromText('POLYHEDRALSURFACE(((0 0 0, 0 1 0, 1 1 0, 1 0 0, 0 0 0)))', 4326);
GO


-- TRIANGLE
SELECT geometry::STGeomFromText('TRIANGLE((0 0, 0 1, 1 0, 0 0))', 4326);
GO

SELECT geography::STGeomFromText('TRIANGLE((0 0, 0 1, 1 0, 0 0))', 4326);
GO

-- TIN
SELECT geometry::STGeomFromText('TIN(((0 0 0, 0 1 0, 1 0 0, 0 0 0)))', 4326);
GO

SELECT geography::STGeomFromText('TIN(((0 0 0, 0 1 0, 1 0 0, 0 0 0)))', 4326);
GO

-- Random input
SELECT geometry::STGeomFromText('BABEL(0 0)', 4326);
GO

SELECT geography::STGeomFromText('BABEL(0 0)', 4326);
GO

-- Test with POINT M in diffrent scenarios (these should raise errors)

SELECT geometry::STGeomFromText('POINT M(1 2 3)', 4326);
GO

SELECT geography::STGeomFromText('POINT M(1 2 3)', 4326);
GO

SELECT geometry::STGeomFromText(CAST('POINT M(1 2 3)' AS CHAR(20)), 4326)
GO

SELECT geography::STGeomFromText(CAST('POINT M(1 2 3)' AS CHAR(20)), 4326)
GO

SELECT geometry::STGeomFromText(CAST('POINT M(1 2 3)' AS VARCHAR(20)), 4326)
GO

SELECT geography::STGeomFromText(CAST('POINT M(1 2 3)' AS VARCHAR(20)), 4326)
GO

SELECT CAST('POINT M ( 1 2 3)' AS geometry)
GO

SELECT CAST('POINT M ( 1 2 3)' AS geography)
GO

SELECT CAST(geometry::STGeomFromText('POINT M(1 2 3 )', 4326) AS bytea)
GO

SELECT CAST(geography::STGeomFromText('POINT M(1 2 3 )', 4326) AS bytea)
GO

SELECT CAST(geometry::STGeomFromText('POINT M(1 2 3)', 4326) AS VARBINARY(100))
GO

SELECT CAST(geography::STGeomFromText('POINT M(1 2 3)', 4326) AS VARBINARY(100))
GO

SELECT CAST(geometry::STGeomFromText(CAST('POINT M(1 2 3)' AS CHAR(20)), 4326) AS VARBINARY(100))
GO

SELECT CAST(geography::STGeomFromText(CAST('POINT M(1 2 3)' AS CHAR(20)), 4326) AS VARBINARY(100))
GO

SELECT CAST(geometry::STGeomFromText(CAST('POINT M(1 2 3)' AS VARCHAR(20)), 4326) AS VARBINARY(100))
GO

SELECT CAST(geography::STGeomFromText(CAST('POINT M(1 2 3)' AS VARCHAR(20)), 4326) AS VARBINARY(100))
GO

SELECT CAST(CAST('POINT M(1 2 3)' AS VARCHAR(100)) AS geometry)
GO

SELECT CAST(CAST('POINT M(1 2 3)' AS VARCHAR(100)) AS geography)
GO

SELECT CAST(CAST(geometry::STGeomFromText('POINT M(1 2 3)', 4326) AS VARBINARY(100)) AS geometry)
GO

SELECT CAST(CAST(geography::STGeomFromText('POINT M(1 2 3)', 4326) AS VARBINARY(100)) AS geography)
GO

SELECT CAST(CAST(geometry::STGeomFromText('POINT M(1 2 3)', 4326) AS VARCHAR(100)) AS geometry)
GO

SELECT CAST(CAST(geography::STGeomFromText('POINT M(1 2 3)', 4326) AS VARCHAR(100)) AS geography)
GO

-- Geography__STFlipCoordinates tests (Not supported by TSQL, it's for internal use)
SELECT sys.STAsText(sys.Geography__STFlipCoordinates(geography::STGeomFromText('POINT(45 90)', 4326)));
GO

SELECT sys.STAsText(sys.Geography__STFlipCoordinates(geography::STGeomFromText('POINT(-180 -90)', 4326)));
GO

SELECT sys.STAsText(sys.Geography__STFlipCoordinates(geography::STGeomFromText('POINT(180 90)', 4326)));
GO

SELECT sys.STAsText(sys.Geography__STFlipCoordinates(geography::STGeomFromText('POINT(1 2 10)', 4326)));    -- 3D point
GO

SELECT sys.STAsText(sys.Geography__STFlipCoordinates(geography::STGeomFromText('POINT(45 90 10 1)', 4326)));    -- 4D point
GO

SELECT sys.STAsText(sys.Geography__STFlipCoordinates(geography::STGeomFromText('POINT EMPTY', 4326)));
GO

-- Test CAST ( Geometry/Geography As Varbinary )
SELECT ID, geometryData FROM h07964e_geometryAsVarbinary ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_GeographyAsVarbinary ORDER BY ID;
GO

-- Test CAST ( Geometry/Geography As Varchar )
SELECT ID, geometryData FROM h07964e_geometryAsVarchar ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_GeographyAsVarchar ORDER BY ID;
GO

-- Test CAST ( Geometry/Geography As Char )
SELECT ID, geometryData FROM h07964e_geometryAsChar ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_GeographyAsChar ORDER BY ID;
GO

-- Test CAST ( Char As Varbinary )
SELECT ID, geometryData FROM h07964e_CharAsVarbinaryGeom ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_CharAsVarbinary ORDER BY ID;
GO

-- Test CAST ( Varchar As Varbinary )
SELECT ID, geometryData FROM h07964e_VarcharAsVarbinaryGeom ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_VarcharAsVarbinary ORDER BY ID;
GO

-- Test CAST ( Varbinary As Geometry/Geography )
SELECT ID, geometryData FROM h07964e_VarbinaryAsgeometry ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_VarbinaryAsGeography ORDER BY ID;
GO

-- Test CAST ( Char As Geometry/Geography )
SELECT ID, geometryData FROM h07964e_CharAsgeometry ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_CharAsGeography ORDER BY ID;
GO

-- Test CAST ( Varchar As Geometry/Geography )
SELECT ID, geometryData FROM h07964e_VarcharAsgeometry ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_VarcharAsGeography ORDER BY ID;
GO

-- Test CAST ( GeoVarchar As Geometry/Geography )
SELECT ID, geometryData FROM h07964e_GeoVarcharAsgeometry ORDER BY ID;
GO

SELECT ID, GeographyData FROM h07964e_GeoVarcharAsGeography ORDER BY ID;
GO

-- Test CAST ( Bytea As Geometry/Geography )
SELECT ID, CAST(bytea_point AS geometry) AS geo_point FROM h07964e_ByteaTogeometry;
GO

SELECT ID, CAST(bytea_point AS geography) AS geo_point FROM h07964e_ByteaToGeography;
GO

-- Test CAST ( Geometry/Geography As  Bytea )
SELECT ID, CAST(geo_point AS bytea ) AS bytea_point FROM h07964e_geometryToBytea;
GO

SELECT ID,  CAST(geo_point AS bytea  ) AS bytea_point FROM h07964e_GeographyToBytea;
GO

-- STDimension
SELECT * FROM h07964e_DimOfGeometry;
GO

SELECT * FROM h07964e_DimOfGeography;
GO

-- STArea
SELECT * FROM h07964e_AreaOfGeometry;
GO

SELECT * FROM h07964e_AreaOfGeography;
GO

-- STAsText
SELECT * FROM h07964e_TextFromGeometry;
GO

SELECT * FROM h07964e_TextFromGeography;
GO

-- STAsBinary
SELECT * FROM h07964e_BinaryFromGeometry;
GO

SELECT * FROM h07964e_BinaryFromGeography;
GO

-- STX, STY, Lat, Long
SELECT * FROM h07964e_CoordsFromGeometry;
GO

SELECT * FROM h07964e_CoordsFromGeography;
GO

-- STSrid
SELECT * FROM h07964e_SridFromGeometry;
GO

SELECT * FROM h07964e_SridFromGeography;
GO

-- STIsEmpty
SELECT * FROM h07964e_EmptyGeometry;
GO

SELECT * FROM h07964e_EmptyGeography;
GO

-- STIsValid
SELECT * FROM h07964e_ValidGeometry;
GO

SELECT * FROM h07964e_ValidGeography;
GO

-- STIsClosed
SELECT * FROM h07964e_ClosedGeometry;
GO

SELECT * FROM h07964e_ClosedGeography;
GO

-- STDisjoint
SELECT * FROM h07964e_DisjointTempGeom;
GO

SELECT * FROM h07964e_DisjointTempGeog;
GO

SELECT * FROM h07964e_DisjointTempGeomsr;
GO

SELECT * FROM h07964e_DisjointTempGeogsr;
GO

-- STDistance
SELECT * FROM h07964e_DistanceTempGeom;
GO

SELECT * FROM h07964e_DistanceTempGeog;
GO

SELECT * FROM h07964e_DistanceTempGeomsr;
GO

SELECT * FROM h07964e_DistanceTempGeogsr;
GO

-- STIntersects
SELECT * FROM h07964e_IntersectsTempGeom;
GO

SELECT * FROM h07964e_IntersectsTempGeog;
GO

SELECT * FROM h07964e_IntersectsTempGeomsr;
GO

SELECT * FROM h07964e_IntersectsTempGeogsr;
GO


-- STEquals
SELECT * FROM h07964e_EqualsTempGeom;
GO

SELECT * FROM h07964e_EqualsTempGeog;
GO

SELECT * FROM h07964e_EqualsTempGeomsr;
GO

SELECT * FROM h07964e_EqualsTempGeogsr;
GO

-- STContains
SELECT * FROM h07964e_ContainTempGeom;
GO

SELECT * FROM h07964e_ContainsTempGeog;
GO

SELECT * FROM h07964e_ContainTempGeomsr;
GO

SELECT * FROM h07964e_ContainsTempGeogsr;
GO

-- Operator = ( Equals)
SELECT * FROM h07964e_equals_opgeom;
GO

SELECT * FROM h07964e_equal_opgeog;
GO

SELECT * FROM h07964e_equals_opgeomsr;
GO

SELECT * FROM h07964e_equal_opgeogsr;
GO

-- Operator <> ( Not Equals )
SELECT * FROM h07964e_notequal_opgeom;
GO

SELECT * FROM h07964e_notequal_opgeog;
GO

SELECT * FROM h07964e_notequal_opgeomsr;
GO

SELECT * FROM h07964e_notequal_opgeogsr;
GO

SELECT * FROM h72f43a_Purchasing;
GO

-- Verify DELETE TOP without parens
-- This should fail
DELETE TOP 2 FROM h72f43a_Purchasing;
GO

DELETE TOP (2) FROM h72f43a_Purchasing;
GO

SELECT * FROM h72f43a_Purchasing;
GO

-- Verify UPDATE TOP without parens
-- This should fail
UPDATE TOP 2 h72f43a_Purchasing SET VendorID = 0;
GO

UPDATE TOP (2) h72f43a_Purchasing SET VendorID = 0;
GO

SELECT * FROM h72f43a_Purchasing;
GO

SELECT * FROM insertTest
GO

-- Verify INSERT TOP without parens
-- This should fail

INSERT TOP 3 INTO insertTest(VendorID) SELECT VendorID FROM h72f43a_Purchasing
GO

INSERT TOP (3) INTO insertTest(VendorID) SELECT VendorID FROM h72f43a_Purchasing
GO

SELECT * FROM insertTest
GO


-- Tests for transaction name in babel

CREATE TABLE TestTxnName(C1 INT);
GO

-- Transaction name longer than 32 chars no allowed
BEGIN TRANSACTION longname11111111111111111111111111111111111111;
GO

-- Transaction name longer than 32 truncated
DECLARE @txnName varchar(100) = 'a1111111111111111111111111111111truncatethis';
BEGIN TRAN @txnName;
ROLLBACK TRAN a1111111111111111111111111111111
GO

SELECT @@trancount;
GO

-- Multibyte names are limited and truncated by UTF-16 code units, not bytes
BEGIN TRANSACTION ééééééééééééééééééééééééééééééééé;
GO

DECLARE @txnName nvarchar(100) = REPLICATE(N'é', 40);
BEGIN TRAN @txnName;
ROLLBACK TRAN éééééééééééééééééééééééééééééééé
GO

SELECT @@trancount;
GO

DECLARE @txnName nvarchar(100) = N'a' + REPLICATE(N'中', 40);
BEGIN TRAN;
INSERT INTO TestTxnName VALUES(1);
SAVE TRAN @txnName;
INSERT INTO TestTxnName VALUES(2);
ROLLBACK TRAN [a中中中中中中中中中中中中中中中中中中中中中中中中中中中中中中中];
SELECT @@trancount, C1 FROM TestTxnName ORDER BY C1;
ROLLBACK TRAN;
GO

-- A character outside the BMP counts as two UTF-16 code units
BEGIN TRAN [😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀];
SELECT @@trancount;
ROLLBACK TRAN [😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀];
GO

BEGIN TRAN [😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀];
GO

SAVE TRAN [a😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀😀];
GO

SELECT @@trancount;
GO

DECLARE @spName nvarchar(100) = REPLICATE(N'😀', 20);
DECLARE @rbName nvarchar(100) = REPLICATE(N'😀', 16);
BEGIN TRAN;
INSERT INTO TestTxnName VALUES(1);
SAVE TRAN @spName;
INSERT INTO TestTxnName VALUES(2);
ROLLBACK TRAN @rbName;
SELECT @@trancount, C1 FROM TestTxnName ORDER BY C1;
ROLLBACK TRAN;
GO

DECLARE @spName nvarchar(100) = N'a' + REPLICATE(N'😀', 20);
DECLARE @rbName nvarchar(100) = N'a' + REPLICATE(N'😀', 16);
BEGIN TRAN;
INSERT INTO TestTxnName VALUES(1);
SAVE TRAN @spName;
INSERT INTO TestTxnName VALUES(2);
ROLLBACK TRAN @rbName;
SELECT @@trancount, C1 FROM TestTxnName ORDER BY C1;
ROLLBACK TRAN;
GO

-- Names with ']' fail until the scanner accepts ']]' inside brackets
BEGIN TRAN [a]]b];
GO

SELECT @@trancount;
GO

-- Transaction/savepoint names are case sensitive
DECLARE @txnName varchar(100) = 'Abc';
DECLARE @spName varchar(100) = 'aBc';

BEGIN TRAN abc;
INSERT INTO TestTxnName VALUES(1);
SAVE TRAN @spName;
INSERT INTO TestTxnName VALUES(2);
SAVE TRAN abC;
INSERT INTO TestTxnName VALUES(3);
SAVE TRAN ABc;
INSERT INTO TestTxnName VALUES(4);
SAVE TRAN AbC;
INSERT INTO TestTxnName VALUES(5);
SAVE TRAN [aBC];
INSERT INTO TestTxnName VALUES(6);
BEGIN TRAN @txnName;
GO

SELECT C1 FROM TestTxnName ORDER BY C1;
GO

ROLLBACK TRAN [AbC];
SELECT C1 FROM TestTxnName ORDER BY C1;
GO

ROLLBACK TRAN ABc;
SELECT C1 FROM TestTxnName ORDER BY C1;
GO

ROLLBACK TRAN aBc;
SELECT C1 FROM TestTxnName ORDER BY C1;
GO

DECLARE @txnName varchar(100) = 'abc';
ROLLBACK TRAN @txnName;
SELECT C1 FROM TestTxnName ORDER BY C1;
GO

SELECT @@trancount;
GO

DECLARE @txnName varchar(100) = 'abc';
BEGIN TRAN @txnName;
COMMIT TRAN @txnName;
GO

SELECT @@trancount;
GO

DROP TABLE TestTxnName;
GO

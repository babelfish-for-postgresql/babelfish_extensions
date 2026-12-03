-- sp_getapplock with an out-of-range @LockTimeout (below -1, other than the
-- -99 default) must return -999 with the T-SQL message, let the batch
-- continue, leave the session lock_timeout untouched and leave the resource
-- usable by later calls.

SET LOCK_TIMEOUT 1500;
GO

DECLARE @r int = 12345;
EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Exclusive', @LockOwner = 'Session', @LockTimeout = -5;
SELECT @r AS ret_minus5, current_setting('lock_timeout') AS lock_timeout;
GO

DECLARE @r int = 12345;
EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Exclusive', @LockOwner = 'Session', @LockTimeout = -2;
SELECT @r AS ret_minus2, current_setting('lock_timeout') AS lock_timeout;
GO

DECLARE @r int = 12345;
EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Shared', @LockOwner = 'Session', @LockTimeout = -2147483648;
SELECT @r AS ret_intmin, current_setting('lock_timeout') AS lock_timeout;
GO

-- transaction owner: rejected the same way, transaction stays usable
BEGIN TRAN;
DECLARE @r int = 12345;
EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Exclusive', @LockTimeout = -100;
SELECT @r AS ret_tran_minus100, @@TRANCOUNT AS trancount;
COMMIT;
GO

-- inside TRY/CATCH the call returns -999 and the TRY block carries on
DECLARE @r int = 12345;
BEGIN TRY
    EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Exclusive', @LockOwner = 'Session', @LockTimeout = -5;
    SELECT 'try' AS block, @r AS ret;
END TRY
BEGIN CATCH
    SELECT 'catch' AS block, ERROR_MESSAGE() AS msg;
END CATCH
GO

-- nothing was acquired
SELECT APPLOCK_MODE('dbo', 'applock_badtimeout', 'Session');
GO

-- -1 (wait forever) and 0 (no wait) are still accepted
DECLARE @r int;
EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Exclusive', @LockOwner = 'Session', @LockTimeout = -1;
SELECT @r AS ret_minus1, APPLOCK_MODE('dbo', 'applock_badtimeout', 'Session') AS mode;
EXEC @r = sp_releaseapplock @Resource = 'applock_badtimeout', @LockOwner = 'Session';
SELECT @r AS release_ret;
EXEC @r = sp_getapplock @Resource = 'applock_badtimeout', @LockMode = 'Shared', @LockOwner = 'Session', @LockTimeout = 0;
SELECT @r AS ret_zero, APPLOCK_MODE('dbo', 'applock_badtimeout', 'Session') AS mode;
EXEC @r = sp_releaseapplock @Resource = 'applock_badtimeout', @LockOwner = 'Session';
SELECT @r AS release_ret, APPLOCK_MODE('dbo', 'applock_badtimeout', 'Session') AS mode;
GO

SELECT current_setting('lock_timeout');
GO

SET LOCK_TIMEOUT -1;
GO

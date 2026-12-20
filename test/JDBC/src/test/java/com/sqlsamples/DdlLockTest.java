package com.sqlsamples;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.HashSet;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

// DdlLock's classification of batches; needs no engine
public class DdlLockTest {

    @Test
    void principalAndDatabaseDdlIsDetected() {
        for (String sql : new String[] {
                "CREATE DATABASE db1", "drop login l1", "ALTER USER u1 WITH DEFAULT_SCHEMA = s", "create  role r1",
                "EXEC sp_addrolemember 'r1', 'u1'", "ALTER AUTHORIZATION ON SCHEMA::s TO u1",
                "GRANT CONNECT TO u1", "GRANT r1, r2 TO u1", "revoke create view from u1",
                "GRANT ALTER ANY DATABASE TO l1", "/* c */ CREATE USER u1 FOR LOGIN l1"}) {
            assertTrue(DdlLock.isDdl(sql), sql);
        }
    }

    @Test
    void otherStatementsAreNotDdl() {
        for (String sql : new String[] {
                "CREATE TABLE t1 (a int)", "SELECT * FROM t1", "GRANT SELECT ON t1 TO u1", "REVOKE EXECUTE ON p1 FROM u1"}) {
            assertFalse(DdlLock.isDdl(sql), sql);
        }
    }

    @Test
    void scanProceduresFindsBodiesWithDdlAndTheirCallers(@TempDir File dir) throws IOException {
        Files.write(new File(dir, "a.sql").toPath(), Arrays.asList(
                "CREATE PROCEDURE dbo.p_ddl AS CREATE LOGIN l1 WITH PASSWORD = 'x'", "GO",
                "CREATE PROCEDURE p_calls AS EXEC p_ddl", "GO",
                "CREATE PROCEDURE p_plain AS SELECT 1", "GO"));
        assertEquals(new HashSet<>(Arrays.asList("p_ddl", "p_calls")), DdlLock.scanProcedures(dir));
    }
}

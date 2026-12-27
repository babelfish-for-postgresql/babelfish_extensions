/*
 * UPDATE/DELETE ... WHERE CURRENT OF when another session changes the row
 * the cursor is positioned on.
 *
 * A local cursor lives only as long as its batch, so the other session has to
 * act while the batch of the first one is running. The first session fetches
 * a row and then blocks, either on a lock the second session holds on another
 * table (the "gate") or on the row itself. The second session waits until the
 * first one is blocked, changes the row (or another one), and ends its
 * transaction, which lets the first one go on to WHERE CURRENT OF.
 */

package com.sqlsamples;

import org.apache.logging.log4j.Logger;
import java.io.*;
import java.sql.*;
import java.util.concurrent.atomic.AtomicReference;

import static com.sqlsamples.Config.*;
import static com.sqlsamples.Statistics.curr_exec_time;

public class WhereCurrentOfConcurrencyTest {

    private static final long WAIT_MILLIS = 30000;

    private static String initializeConnectionString() {
        String url = properties.getProperty("URL");
        String port = properties.getProperty("tsql_port");
        String databaseName = properties.getProperty("databaseName");
        String user = properties.getProperty("user");
        String password = properties.getProperty("password");

        return createSQLServerConnectionString(url, port, databaseName, user, password);
    }

    public static void runTest(BufferedWriter bw, Logger logger) {
        long startTime = System.nanoTime();
        String cs = initializeConnectionString();

        try {
            exec(cs, "CREATE TABLE where_current_of_conc_t (id INT PRIMARY KEY, v INT)");
            exec(cs, "CREATE TABLE where_current_of_conc_gate (n INT)");
            exec(cs, "INSERT INTO where_current_of_conc_gate VALUES (0)");

            runCase(cs, bw,
                    "the other session updates the row of the cursor",
                    "UPDATE", true,
                    "UPDATE where_current_of_conc_t SET v = v + 1 WHERE id = 1", true);
            runCase(cs, bw,
                    "the other session deletes the row of the cursor",
                    "UPDATE", true,
                    "DELETE FROM where_current_of_conc_t WHERE id = 1", true);
            runCase(cs, bw,
                    "the other session updates another row",
                    "UPDATE", true,
                    "UPDATE where_current_of_conc_t SET v = v + 1 WHERE id = 2", true);
            runCase(cs, bw,
                    "the other session updates the row of the cursor, then DELETE",
                    "DELETE", true,
                    "UPDATE where_current_of_conc_t SET v = v + 1 WHERE id = 1", true);
            runCase(cs, bw,
                    "WHERE CURRENT OF waits for the other session's update of the row, which commits",
                    "UPDATE", false,
                    "UPDATE where_current_of_conc_t SET v = v + 1 WHERE id = 1", true);
            runCase(cs, bw,
                    "WHERE CURRENT OF waits for the other session's update of the row, which rolls back",
                    "UPDATE", false,
                    "UPDATE where_current_of_conc_t SET v = v + 1 WHERE id = 1", false);
        } catch (Exception e) {
            try {
                bw.write("Test failed: " + e.getMessage());
                bw.newLine();
            } catch (IOException ioe) {
                ioe.printStackTrace();
            }
        } finally {
            try {
                exec(cs, "DROP TABLE IF EXISTS where_current_of_conc_t");
                exec(cs, "DROP TABLE IF EXISTS where_current_of_conc_gate");
            } catch (Exception e) {
                e.printStackTrace();
            }
        }

        curr_exec_time = System.nanoTime() - startTime;
    }

    /*
     * One case.
     *
     * dml: UPDATE or DELETE, the WHERE CURRENT OF statement of the first
     *      session.
     * gate: true to have the first session block on the gate after its FETCH,
     *      false to have it block on the row, in WHERE CURRENT OF itself.
     * change: the statement of the second session.
     * commit: whether the second session commits or rolls back.
     */
    private static void runCase(String cs, BufferedWriter bw, String title,
                                String dml, boolean gate, String change,
                                boolean commit) throws Exception {
        bw.write("=== " + title + " ===");
        bw.newLine();

        exec(cs, "DELETE FROM where_current_of_conc_t");
        exec(cs, "INSERT INTO where_current_of_conc_t VALUES (1, 10), (2, 20)");

        String stmt = dml.equals("UPDATE") ?
            "UPDATE where_current_of_conc_t SET v = 100 WHERE CURRENT OF c;" :
            "DELETE FROM where_current_of_conc_t WHERE CURRENT OF c;";
        String batchA =
            "DECLARE @i INT, @rc INT;\n" +
            "DECLARE c CURSOR FOR SELECT id FROM where_current_of_conc_t ORDER BY id;\n" +
            "OPEN c;\n" +
            "FETCH c INTO @i;\n" +
            (gate ? "UPDATE where_current_of_conc_gate SET n = n + 1;\n" : "") +
            "BEGIN TRY\n" +
            "\t" + stmt + "\n" +
            "\tSET @rc = @@ROWCOUNT;\n" +
            "\tSELECT 0 AS error_number, @rc AS row_count;\n" +
            "END TRY\n" +
            "BEGIN CATCH\n" +
            "\tSELECT ERROR_NUMBER() AS error_number, NULL AS row_count;\n" +
            "END CATCH\n" +
            "CLOSE c;\n" +
            "DEALLOCATE c;\n";

        try (Connection connA = DriverManager.getConnection(cs);
             Connection connB = DriverManager.getConnection(cs);
             Connection connC = DriverManager.getConnection(cs)) {
            connB.setAutoCommit(false);
            try (Statement sB = connB.createStatement()) {
                if (gate)
                    sB.executeUpdate("UPDATE where_current_of_conc_gate SET n = n + 1");
                else
                    sB.executeUpdate(change);

                AtomicReference<String> resultA = new AtomicReference<>();
                Thread a = new Thread(() -> resultA.set(runBatch(connA, batchA)));
                a.start();

                if (!waitForBlockedSession(connC)) {
                    connB.rollback();
                    a.join();
                    throw new Exception("the first session did not block");
                }

                if (gate)
                    sB.executeUpdate(change);
                if (commit)
                    connB.commit();
                else
                    connB.rollback();

                a.join(WAIT_MILLIS);
                if (a.isAlive())
                    throw new Exception("the first session did not finish");

                bw.write("first session: " + resultA.get());
                bw.newLine();
            }
        }

        try (Connection conn = DriverManager.getConnection(cs);
             Statement s = conn.createStatement();
             ResultSet rs = s.executeQuery("SELECT id, v FROM where_current_of_conc_t ORDER BY id")) {
            StringBuilder sb = new StringBuilder("rows:");
            while (rs.next())
                sb.append(" (").append(rs.getInt(1)).append(", ").append(rs.getInt(2)).append(")");
            bw.write(sb.toString());
            bw.newLine();
        }
    }

    /* Wait until some session waits for a lock. */
    private static boolean waitForBlockedSession(Connection conn) throws Exception {
        long deadline = System.currentTimeMillis() + WAIT_MILLIS;

        try (Statement s = conn.createStatement()) {
            while (System.currentTimeMillis() < deadline) {
                try (ResultSet rs = s.executeQuery(
                        "SELECT count(*) FROM pg_catalog.pg_locks l WHERE l.granted = 'false'")) {
                    rs.next();
                    if (rs.getInt(1) > 0)
                        return true;
                }
                Thread.sleep(100);
            }
        }
        return false;
    }

    /* Run a batch, and give the rows of its result sets, or its error. */
    private static String runBatch(Connection conn, String batch) {
        StringBuilder sb = new StringBuilder();

        try (Statement s = conn.createStatement()) {
            boolean isResultSet = s.execute(batch);
            while (true) {
                if (isResultSet) {
                    try (ResultSet rs = s.getResultSet()) {
                        int n = rs.getMetaData().getColumnCount();
                        while (rs.next()) {
                            for (int i = 1; i <= n; i++) {
                                if (sb.length() > 0)
                                    sb.append(", ");
                                sb.append(rs.getMetaData().getColumnName(i)).append(" = ").append(rs.getString(i));
                            }
                        }
                    }
                } else if (s.getUpdateCount() == -1)
                    break;
                isResultSet = s.getMoreResults();
            }
        } catch (SQLException e) {
            sb.append("error ").append(e.getErrorCode()).append(": ").append(e.getMessage());
        }
        return sb.toString();
    }

    private static void exec(String cs, String sql) throws SQLException {
        try (Connection conn = DriverManager.getConnection(cs);
             Statement s = conn.createStatement()) {
            s.execute(sql);
        }
    }
}

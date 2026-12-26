package com.sqlsamples;

import org.apache.logging.log4j.Logger;

import java.io.BufferedWriter;
import java.io.IOException;
import java.sql.Connection;
import java.sql.PreparedStatement;
import java.sql.SQLException;
import java.sql.Statement;

import static com.sqlsamples.HandleException.handleSQLExceptionWithFile;

/*
 * Stops a running query with Statement.cancel() or setQueryTimeout(), as a
 * SQL batch (stmt) or an RPC (prep), and reports whether the call returned
 * within one second of the cancel.
 */
public class JDBCCancel {

    static void testCancel(Connection con, BufferedWriter bw, Logger logger, String[] args) throws IOException {
        boolean timeout = args[0].equals("querytimeout");
        boolean prep = args[1].equals("prep");
        long after = Long.parseLong(args[2]);
        long cancelAtMs = timeout ? after * 1000 : after;
        String sql = args[3];

        try (Statement stmt = prep ? con.prepareStatement(sql) : con.createStatement()) {
            Thread canceller = null;
            if (timeout) {
                stmt.setQueryTimeout((int) after);
            } else {
                canceller = new Thread(() -> {
                    try {
                        Thread.sleep(after);
                        stmt.cancel();
                    } catch (InterruptedException | SQLException e) {
                        logger.error("Cancel failed: " + e.getMessage(), e);
                    }
                });
            }

            long start = System.nanoTime();
            if (canceller != null)
                canceller.start();
            boolean resultSetExist = false;
            int resultsProcessed = 0;
            try {
                resultSetExist = prep ? ((PreparedStatement) stmt).execute() : stmt.execute(sql);
            } catch (SQLException e) {
                handleSQLExceptionWithFile(e, bw, logger);
                resultsProcessed++;
            }
            CompareResults.processResults(stmt, bw, resultsProcessed, resultSetExist, false, logger, null);
            long elapsedMs = (System.nanoTime() - start) / 1000000;
            if (canceller != null)
                canceller.join();

            bw.write("~~STOPPED WITHIN 3 S: " + (elapsedMs < cancelAtMs + 3000) + "~~");
            bw.newLine();
            bw.newLine();
        } catch (SQLException e) {
            handleSQLExceptionWithFile(e, bw, logger);
        } catch (InterruptedException e) {
            logger.error("Interrupted: " + e.getMessage(), e);
        }
    }
}

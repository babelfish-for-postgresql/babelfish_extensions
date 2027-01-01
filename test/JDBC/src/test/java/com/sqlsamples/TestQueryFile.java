package com.sqlsamples;

import org.apache.logging.log4j.Logger;
import org.apache.logging.log4j.LogManager;
import org.junit.jupiter.api.*;
import org.junit.jupiter.api.parallel.Execution;
import org.junit.jupiter.api.parallel.ExecutionMode;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.Arguments;
import org.junit.jupiter.params.provider.MethodSource;
import org.junit.jupiter.params.provider.NullSource;
import java.io.*;
import java.nio.file.Files;
import java.nio.file.StandardOpenOption;
import java.sql.*;
import java.text.SimpleDateFormat;
import java.util.*;
import java.util.regex.*;
import java.util.Date;
import java.util.stream.Stream;

import static com.sqlsamples.Config.*;
import static com.sqlsamples.JDBCTempTable.*;

import static com.sqlsamples.Statistics.exec_times;
import static com.sqlsamples.Statistics.curr_exec_time;
import static com.sqlsamples.Statistics.sla;

public class TestQueryFile {
    
    static String timestamp = new SimpleDateFormat("dd-MM-yyyy'T'HH:mm:ss.SSS").format(new Date());
    static String generatedFilesDirectoryPath = testFileRoot + "/expected/";
    static String parallelQueryGeneratedFilesDirectoryPath = testFileRoot + "/expected/parallel_query/";
    static String sqlServerGeneratedFilesDirectoryPath = testFileRoot + "/sql_expected/";
    static String outputFilesDirectoryPath = testFileRoot + "/output/";
    static Logger summaryLogger = LogManager.getLogger("testSummaryLogger");    //logger to write summary of tests executed
    static Logger logger = LogManager.getLogger("eventLoggger");                //logger to log any test framework events
    static ArrayList<AbstractMap.SimpleEntry<String, Boolean>> summaryMap = new ArrayList<>(); //map to store test names and status
    static ArrayList<AbstractMap.SimpleEntry<String, ArrayList<Long>>> slaMap = new ArrayList<>(); //map to store execution time and SLA
    static ArrayList<AbstractMap.SimpleEntry<String, ArrayList<Integer>>> testCountMap = new ArrayList<>(); //map to store test names and number of tests passed
    static ArrayList <String> fileList = new ArrayList<>();
    static HashMap<String, String> filePaths = new HashMap<>(); //map to store fileName and their paths
    static ArrayList<String> testsToRun = new ArrayList();
    static HashSet<String> testsToIgnore = new HashSet();
    static File diffFile;
    // a concurrent run's child JVM writes to the directory its parent gives it
    static String testRunDir = ConcurrentRun.isChild() ? System.getenv("CONCURRENT_RUN_DIR") : "Info/" + timestamp + "/";
    
    String inputFileName;
    static Connection connection_bbl;  // connection object for Babel instance
    static String lastFile = null;     // the file that was recorded last, for a crash between two files (HandleException)
    
    public static void createTestFilesListUtil(String directory, String testToRun) {
        File dir = new File(directory);

        File[] directoryListing = dir.listFiles();
        if (directoryListing != null) {
            for (File file : directoryListing) {

                if (file.getName().startsWith(".")) {
                    continue;
                }

                if (file.isDirectory()) {
                    createTestFilesListUtil(file.getAbsolutePath(), testToRun);
                } else {
                    // append filename to arraylist and omit extension
                    String fileName = file.getName().replaceFirst("[.][^.]+$", "");

                    if (testToRun.equals("all") || testToRun.equals(fileName)) {
                        fileList.add(fileName);
                        filePaths.put(fileName, file.getAbsolutePath());
                    }
                }
            }
        }
    }

    // helper function to fetch the prefix of a prepare,
    // verify or cleanup test file name
    public static String getFileNamePrefix (String fileName) {
        if (fileName.contains("-vu-prepare")) {
            return fileName.split("-vu-prepare")[0];
        } else if (fileName.contains("-vu-verify")) {
            return fileName.split("-vu-verify")[0];
        } else if (fileName.contains("-vu-cleanup")) {
            return fileName.split("-vu-cleanup")[0];
        } else {
            return fileName;
        }
    }

    // helper function to tell us whether a file is a prepare
    // verify or a cleanup file. Numbers are allocated based on
    // what ordering we want the files to be in
    public static int getFileOrderUtil (String fileName) {
        if (fileName.contains("-vu-prepare")) {
            return 0;
        } else if (fileName.contains("-vu-verify")) {
            return 1;
        } else if (fileName.contains("-vu-cleanup")) {
            return 2;
        } else {
            return 3;
        }
    }

    public static void createTestFilesList(String directory) {
        for(String testToRun : testsToRun) {
            /* prefix indicates it is a postgres command */
            if (testToRun.startsWith("cmd#!#")) {
                fileList.add(testToRun);
            }
            else if (testToRun.startsWith("ignore#!#")) {
                testsToIgnore.add(testToRun.split("#!#", -1)[1]);
            } else {
                createTestFilesListUtil(directory, testToRun);
            }
        }
    }

    public static void execCommand(String cmd) throws ClassNotFoundException {
        String[] command = cmd.split("#!#");

        String URL = properties.getProperty("URL");
        String tsql_port = properties.getProperty("tsql_port");
        String psql_port = properties.getProperty("psql_port");
        String databaseName = properties.getProperty("databaseName");
        String physicalDatabaseName = properties.getProperty("physicalDatabaseName");
        String user = properties.getProperty("user");
        String password = properties.getProperty("password");
        String connectionString;

        if (command[1].equalsIgnoreCase("sqlserver")) {
            /* if are trying to execute a t-sql command but we are using postgres driver */
            if(JDBCDriver.equalsIgnoreCase("postgresql")) {
                Class.forName("com.microsoft.sqlserver.jdbc.SQLServerDriver");     //use sql server driver
            }
            connectionString = createSQLServerConnectionString(URL, tsql_port, databaseName, user, password);
            summaryLogger.info("Execute T-SQL Command: " + command[2]);
        } else if (command[1].equalsIgnoreCase("postgresql")) {
            /* if are trying to execute a postgres command but we are using sqlserver driver */
            if(JDBCDriver.equalsIgnoreCase("sqlserver")) {
                Class.forName("org.postgresql.Driver");     //use postgres driver
            }
            connectionString = createPostgreSQLConnectionString(URL, psql_port, physicalDatabaseName, user, password);
            summaryLogger.info("Execute Postgres Command: " + command[2]);
        } else {
            summaryLogger.error("Invalid cmd type. Choose from \"sqlserver\" or \"postgresql\"");
            return;
        }

        try {
            // close the connection: a schedule with many cmd#!# lines otherwise
            // exhausts max_connections
            try (Connection c = DriverManager.getConnection(connectionString)) {
                c.createStatement().executeQuery(command[2]);
            }
        } catch (SQLException e) {
            summaryLogger.error(e.getMessage());
        }

        /* use the driver specified in config.txt */
        selectDriver();
    }

    static void selectDriver() throws ClassNotFoundException {
        if (JDBCDriver.equalsIgnoreCase("postgresql")) {
            Class.forName("org.postgresql.Driver");
        } else if (JDBCDriver.equalsIgnoreCase("sqlserver")) {
            Class.forName("com.microsoft.sqlserver.jdbc.SQLServerDriver");
        } else throw new ClassNotFoundException("Driver not found for: " + JDBCDriver +". Choose from either 'sqlserver' or 'postgresql'");
    }

    // test data is seeded from here
    static Stream<?> inputFileNames() throws Exception {
        // concurrent run: the files run in child JVMs, see concurrentRun()
        if (ConcurrentRun.active()) return concurrentRun();
        if (ConcurrentRun.requested())
            summaryLogger.info("runConcurrently is on, running serially: " + ConcurrentRun.serialReason());
        List<String> files = scheduledFiles();
        return ConcurrentQueue.enabled() ? queueUnits() : files.stream();
    }

    // the files of the schedule in use, in run order (testsToIgnore filled, not applied)
    static List<String> scheduledFiles() {
        File dir = new File(inputFilesDirectoryPath);
        File scheduleFile = new File(scheduleFileName);
        File parallelQueryTestIgnoreFile = new File(parallelQueryTestIgnoreFileName);
        File dbCollationIgnoreFile = new File(dbCollationIgnoreFileName);
        File singleDBIgnoreFile = new File(singleDBIgnoreFileName);

        // queue mode: the units come from the queue file (queueUnits), not from the schedule
        if (!ConcurrentQueue.enabled()) {
            try (BufferedReader br = new BufferedReader(new FileReader(scheduleFile))) {
                String line;
                while ((line = br.readLine()) != null) {
                    if (!line.startsWith("#") && line.trim().length() > 0)
                        testsToRun.add(line);
                }
            } catch (IOException e) {
                e.printStackTrace();
            }
        }

        /* Ignore tests in case of parallel query mode on */
        if (isParallelQueryMode) {
            try (BufferedReader br = new BufferedReader(new FileReader(parallelQueryTestIgnoreFile))) {
                String line;
                while ((line = br.readLine()) != null) {
                    if (!line.startsWith("#") && line.trim().length() > 0 && line.startsWith("ignore#!#"))
                        testsToIgnore.add(line.split("#!#", -1)[1]);
                }
            } catch (IOException e) {
                e.printStackTrace();
            }
        }

        /* Ignore tests in case of single-db mode test */
        if (isSingleDbMode) {
            try (BufferedReader br = new BufferedReader(new FileReader(singleDBIgnoreFile))) {
                String line;
                while ((line = br.readLine()) != null) {
                    if (!line.startsWith("#") && line.trim().length() > 0 && line.startsWith("ignore#!#"))
                        testsToIgnore.add(line.split("#!#", -1)[1]);
                }
            } catch (IOException e) {
                e.printStackTrace();
            }
        }

        /* Ignore tests in case of database level collation test */
        if (isdbCollationMode) {
            try (BufferedReader br = new BufferedReader(new FileReader(dbCollationIgnoreFile))) {
                String line;
                while ((line = br.readLine()) != null) {
                    if (!line.startsWith("#") && line.trim().length() > 0 && line.startsWith("ignore#!#"))
                        testsToIgnore.add(line.split("#!#", -1)[1]);
                }
            } catch (IOException e) {
                e.printStackTrace();
            }
        }
        
        createTestFilesList(dir.getAbsolutePath());

        // if this is a normal JDBC test run, we need to run the prepare, verify
        // and cleanup scripts for one use-case, one after the other
        // if (!isUpgradeTestMode) {
            // first sort all files based only on file prefix
            Collections.sort(fileList, new Comparator<String>() {
                @Override
                public int compare (String file1, String file2) {
                    return getFileNamePrefix(file1).compareTo(getFileNamePrefix(file2));
                }
            });

            // next sort in such a way that filenames that have same prefix should
            // run prepare file first, verify file next and cleanup file at the end
            Collections.sort(fileList, new Comparator<String>() {
                @Override
                public int compare (String file1, String file2) {
                    if (getFileNamePrefix(file1).equals(getFileNamePrefix(file2))) {
                        return getFileOrderUtil(file1) - getFileOrderUtil(file2);
                    } else {
                        return 0;
                    }
                }
            });
        // }

        return fileList;
    }

    // configure logger for summary file and setup initial directory structure
    @BeforeAll
    public static void setup() throws IOException {
        new File(testRunDir).mkdirs();
        
        new File(outputFilesDirectoryPath).mkdirs();
        diffFile = new File(testRunDir + (ConcurrentRun.isChild() ? ConcurrentRun.CHILD_DIFF : timestamp + ".diff"));
        diffFile.createNewFile();
        
        String logSummaryFile = testRunDir + (ConcurrentRun.isChild() ? ConcurrentRun.CHILD_SUMMARY : timestamp + "_runSummary");
        configureSummaryLogger(logSummaryFile, summaryLogger);

        String logFile = testRunDir + timestamp;
        configureLogger(logFile, logger);
        if (ConcurrentRun.isChild()) {
            ConcurrentRun.exitWithParent();
            HandleException.crashEventsFile = testRunDir + ConcurrentRun.CHILD_CRASHES;
        }
        if (!ConcurrentRun.active()) HandleException.crashInit();   // the epoch this run starts in, see HandleException

        String URL = properties.getProperty("URL");
        String tsql_port = properties.getProperty("tsql_port");
        String databaseName = properties.getProperty("databaseName");
        String user = properties.getProperty("user");
        String password = properties.getProperty("password");

        Connection getVersionCon = null;
        Statement stmt = null;
        ResultSet rs = null;
        
        // Query against database to find test version
        try {
            getVersionCon = DriverManager.getConnection(createSQLServerConnectionString(URL, tsql_port, databaseName, user, password));
            rs = getVersionCon.createStatement().executeQuery("SELECT @@VERSION;");

            int columnCount = rs.getMetaData().getColumnCount();
            StringBuilder queryOutputBuilder = new StringBuilder();

            while (rs.next()) {
                for (int i = 1; i <= columnCount; i++) {
                    queryOutputBuilder.append(rs.getString(i) + " ");
                }
            }

            String queryOutput = queryOutputBuilder.toString();
            Pattern pattern = Pattern.compile("PostgreSQL (\\d+\\.\\d+)");
            Matcher matcher = pattern.matcher(queryOutput);

            if (matcher.find()) {
                String versionString = matcher.group(1);
                majorVersion = Integer.parseInt(versionString.split("\\.")[0]);
                minorVersion = Integer.parseInt(versionString.split("\\.")[1]);
            }
            else {
                majorVersion = 0;
                minorVersion = 0;
            }

            try {
                if (getVersionCon != null) {
                    getVersionCon.close();
                }
                getVersionCon = null;
            }
            catch (Exception e) {
                e.printStackTrace();
            }
            return;
        } 
        catch (SQLException e) {
            majorVersion = 0;
            minorVersion = 0;
            System.out.println("Error executing query: " + e.getMessage());
        }

        summaryLogger.info("Started test suite. Now running tests...");
    }
    
    // close connections that are not null after every test
    @AfterEach
    public void closeConnections() throws SQLException, ClassNotFoundException, Throwable {
        if ((majorVersion > 16 || (majorVersion == 16 && minorVersion >= 6)) && allowConnectionReset) {
            if (connection_bbl == null) {
                return;
            }
            else {
                try {
                    connection_bbl.createStatement().execute("EXEC sys.sp_reset_connection");
                }
                catch (Exception e) {
                    e.printStackTrace();
                }
                return;
            }
        }
        else {
            try {
                if (connection_bbl != null) {
                    connection_bbl.close();
                }
                connection_bbl = null;
            }
            catch (Exception e) {
                e.printStackTrace();
            }
            return;
        }
    }

    // write summary log after all tests have been executed
    @AfterAll
    public static void logSummary() {
        // a crash that came between two files is not seen by any error: compare the server's epoch with the last one known
        if (concurrentPass == null && !ConcurrentRun.active()) HandleException.crashLateCheck();
        int passed = 0;
        int failed = 0;
        int maxlen = 0;
        String testStats = "";

        summaryLogger.info("All tests executed successfully!");

        // ConcurrentRun.ChildConsole finds this block in a child's console by its header and
        // its TESTS FAILED line: keep their text
        summaryLogger.info("###########################################################################");
        summaryLogger.info("################################  SUMMARY  ################################");
        summaryLogger.info("###########################################################################");

        // get max length of test name (used for pretty print in logs)
        for(AbstractMap.SimpleEntry<String, Boolean> set: summaryMap){
            String testMethodName = set.getKey();
            int len = testMethodName.length();
            if(len > maxlen) maxlen = len;
        }
        
        // for every test in map, log test name and status
        int i;
        
        for (i = 0; i < summaryMap.size(); i++) {
            String testMethodName = summaryMap.get(i).getKey();

            boolean status = summaryMap.get(i).getValue();
            Long exec_time = slaMap.get(i).getValue().get(0);
            Long sla_val = slaMap.get(i).getValue().get(1);
            int testsPassed = 0, totalTests = 0;
            String crashNote = HandleException.fileCrashed(testMethodName) ? " SERVER CRASH" : "";   // failed because the server crashed, not by a diff

            if(status){
                //extra spaces for right side padding
                summaryLogger.info(testMethodName + ":" + " ".repeat(maxlen + 2 - (testMethodName.length()+1)) + "Passed! (" + exec_time + "/" + sla_val + "ms OK)" + testStats);
                passed++;
            }
            else if(exec_time <= sla_val){
                //extra spaces for right side padding
                summaryLogger.info(testMethodName + ":" + " ".repeat(maxlen + 2 - (testMethodName.length()+1)) + "Failed! (" + exec_time + "/" + sla_val + "ms OK)" + crashNote + testStats);
                failed++;
            }
            else{
                //extra spaces for right side padding
                summaryLogger.info(testMethodName + ":" + " ".repeat(maxlen + 2 - (testMethodName.length()+1)) + "Failed! (" + exec_time + "/" + sla_val + "ms TIME OUT)" + crashNote + testStats);
                failed++;
            }
        }

        summaryLogger.info("###########################################################################");
        summaryLogger.info("TOTAL TESTS:\t" + (passed + failed));
        summaryLogger.info("TESTS PASSED:\t" + passed);
        summaryLogger.info("TESTS FAILED:\t" + failed);
        summaryLogger.info("###########################################################################");
        for (String l : HandleException.crashSummary()) summaryLogger.info(l);
        
        if (performanceTest) {
            performanceSummary(exec_times);
        }
        
        // print absolute path to file containing diff
        if(failed > 0 && !ConcurrentRun.isChild()) {
            summaryLogger.info("Output diff can be found in '" + diffFile.getAbsolutePath() + "'");
        }

        // displays content of file holding diff to console (a concurrent run's parent shows the merged diff)
        if(printLogsToConsole && !ConcurrentRun.isChild()) {
            System.out.println("############################# DIFF STARTS HERE #############################");
            try (BufferedReader br = new BufferedReader(new FileReader(diffFile))) {
                String line;
                while ((line = br.readLine()) != null) {
                    System.out.println(line);
                }
            } catch (IOException e) {
                e.printStackTrace();
            }
            System.out.println("############################## DIFF ENDS HERE ##############################");
        }

        // a crash fails the run even when every file that ran after it passed; a concurrent run's parent
        // reports it with the result of the run (ConcurrentRun.problems), and a runner's parent reads it from its events
        String crash = HandleException.crashProblem();
        if (crash != null && !ConcurrentRun.isChild() && concurrentPass == null)
            throw new AssertionError(crash);
    }

    // generates performance report which has mean, median, mode of query execution times
    static void performanceSummary(ArrayList<Long> exec_times) {

        com.sqlsamples.Statistics stats = new com.sqlsamples.Statistics(exec_times.stream().filter(Objects::nonNull).mapToDouble(i -> i).toArray());

        HashMap <String, com.sqlsamples.Statistics> statisticsHashMap = new HashMap<String, com.sqlsamples.Statistics>() {
            {
                put(connectionString, stats);
            }
        };

        String CSVFileName = testRunDir + timestamp + "_performanceReport";
        com.sqlsamples.ExportResults.createCSVFile(CSVFileName, statisticsHashMap);
    }

    /**
     * Helper method to process include directives in expected files
     * Expands include#!#<path> lines by reading and inserting content from referenced files
     */
    private static File processIncludes(File expectedFile) throws IOException {
        // First check if the file contains any include directives
        boolean hasIncludes = false;
        try (BufferedReader br = new BufferedReader(new FileReader(expectedFile))) {
            String line;
            while ((line = br.readLine()) != null) {
                if (line.trim().startsWith("include#!#")) {
                    hasIncludes = true;
                    break;
                }
            }
        }
        
        // If no includes found, return the original file
        if (!hasIncludes) {
            return expectedFile;
        }
        
        // Process includes and create a temporary expanded file
        File tempFile = File.createTempFile("expanded_expected_", ".out");
        tempFile.deleteOnExit();
        
        try (BufferedReader br = new BufferedReader(new FileReader(expectedFile));
             BufferedWriter bw = new BufferedWriter(new FileWriter(tempFile))) {
            
            String line;
            while ((line = br.readLine()) != null) {
                String trimmedLine = line.trim();
                if (trimmedLine.startsWith("include#!#")) {
                    // Extract the path from the include directive
                    String includePath = trimmedLine.substring("include#!#".length()).trim();
                    
                    // Resolve the path relative to the expected file's directory if it's not absolute
                    File includeFile;
                    if (new File(includePath).isAbsolute()) {
                        includeFile = new File(includePath);
                    } else {
                        includeFile = new File(expectedFile.getParent(), includePath);
                    }
                    
                    // Read and write the content of the included file
                    if (includeFile.exists() && includeFile.canRead()) {
                        // Recursively process includes in the included file
                        File processedIncludeFile = processIncludes(includeFile);
                        try (BufferedReader includeBr = new BufferedReader(new FileReader(processedIncludeFile))) {
                            String includeLine;
                            while ((includeLine = includeBr.readLine()) != null) {
                                bw.write(includeLine);
                                bw.newLine();
                            }
                        }
                        // Clean up temporary file if it was created for the included file
                        if (!processedIncludeFile.equals(includeFile)) {
                            processedIncludeFile.delete();
                        }
                    } else {
                        // If include file doesn't exist, write a comment indicating the issue
                        bw.write("// ERROR: Could not find include file: " + includePath);
                        bw.newLine();
                        System.err.println("Warning: Could not find include file: " + includePath);
                    }
                } else {
                    // Regular line, write as-is
                    bw.write(line);
                    bw.newLine();
                }
            }
        }
        
        return tempFile;
    }

    private static boolean compareOutFiles (File outputFile, File expectedFile) {
        String outputFilePath = outputFile.getAbsolutePath();
        ProcessBuilder diffProcessBuilder;
        File processedExpectedFile = expectedFile;
        
        try {
            // Process includes in the expected file
            processedExpectedFile = processIncludes(expectedFile);
            String expectedFilePath = processedExpectedFile.getAbsolutePath();

            //if expected file is generated from SQL Server, do not compare error code and message
            if (expectedFile.getAbsolutePath().contains("sql_expected")) {
                // if expected file is generated from T-SQL, do not compare error code and error message
                diffProcessBuilder = new ProcessBuilder("diff", "-a", "-u", "-I", "~~ERROR", "-I", "Babelfish T-SQL Batch Parsing Time", "-I", "<Babelfish-T-SQL-Batch-Parsing-Time", expectedFilePath, outputFilePath);
            } else {
                // Do not compare T-SQL Batch parsing time
                diffProcessBuilder = new ProcessBuilder("diff", "-a", "-u", "-I", ".*could not open relation with OID", "-I", "Babelfish T-SQL Batch Parsing Time", "-I", "<Babelfish-T-SQL-Batch-Parsing-Time", expectedFilePath, outputFilePath);
            }

            diffProcessBuilder.redirectError(ProcessBuilder.Redirect.appendTo(diffFile));
            diffProcessBuilder.redirectOutput(ProcessBuilder.Redirect.appendTo(diffFile));
            int exitCode = diffProcessBuilder.start().waitFor();
            
            switch (exitCode) {
                case 0:
                    return true;

                case 1:
                    return false;

                case 2:
                    System.out.println("There was some trouble when the diff command was executed!");
                    return false;

                default:
                    System.out.println("Unknown exit code encountered while running diff!");
                    return false;
            }
        } catch (IOException | InterruptedException e) {
            e.printStackTrace();
        } finally {
            // Clean up temporary file if it was created
            if (processedExpectedFile != expectedFile) {
                processedExpectedFile.delete();
            }
        }
        
        return false;
    }

    // Adds a file's result (execution time and SLA in ms) to the summary. A concurrent
    // run's child also appends it to its results file at once, so that the results of
    // the files it finished survive when the JVM is killed.
    static void record(String file, boolean pass, long execMs, long slaMs) {
        lastFile = file;
        summaryMap.add(new AbstractMap.SimpleEntry<>(file, pass));
        slaMap.add(new AbstractMap.SimpleEntry<>(file, new ArrayList<>(Arrays.asList(execMs, slaMs))));
        if (ConcurrentRun.isChild()) ConcurrentRun.writeResult(testRunDir, file, pass, execMs, slaMs);
    }

    // concurrent run (runConcurrently, see ConcurrentRun): child JVMs run the files and their
    // results go into this JVM's summary and diff as if it had run them. There is one
    // TestQueryBatch invocation per file, which checks its merged result as a serial
    // run would fail, and "concurrent run", which fails when the run is invalid, a child
    // JVM did not finish cleanly or a planned file has no result.
    static final String CONCURRENT_CHECK = "concurrent run";
    static Map<String, Boolean> concurrentPass;   // file -> merged result; null unless this JVM runs the parent
    static List<String> concurrentProblems = new ArrayList<>();

    static Stream<Arguments> concurrentRun() throws Exception {
        List<String> files = new ArrayList<>();
        for (String f : scheduledFiles()) {
            if (f.startsWith("cmd#!#"))
                throw new IllegalStateException("runConcurrently: the schedule has a cmd#!# line, which has no place in a concurrent run: " + f);
            if (!testsToIgnore.contains(f)) files.add(f);
        }
        ConcurrentRun concurrent = new ConcurrentRun(testRunDir, summaryLogger);
        concurrent.run(files, filePaths);
        concurrentPass = new LinkedHashMap<>();
        for (ConcurrentRun.Result r : concurrent.results) {
            record(r.file, r.pass, r.execMs, r.slaMs);
            concurrentPass.merge(r.file, r.pass, Boolean::logicalAnd);
        }
        for (File d : concurrent.diffs())
            Files.write(diffFile.toPath(), Files.readAllBytes(d.toPath()), StandardOpenOption.APPEND);
        concurrentProblems = concurrent.problems();
        HandleException.crashAddAll(concurrent.crashes);
        return Stream.concat(concurrentPass.keySet().stream(), Stream.of(CONCURRENT_CHECK)).map(Arguments::of);
    }

    // queue mode (CONCURRENT_QUEUE, see ConcurrentQueue): one TestQueryBatch invocation per
    // unit. The argument is the marker, the unit's line index and its name (the test name).
    // A unit is claimed when JUnit asks for the next argument, after the previous
    // invocation has run on this thread (see @Execution on TestQueryBatch).
    static final String QUEUE_UNIT = "queue-unit#!#";

    // the order of a serial run: by prefix, then prepare, verify, cleanup; ties by name
    static final Comparator<String> RUNNER_ORDER = Comparator.comparing(TestQueryFile::getFileNamePrefix)
            .thenComparingInt(TestQueryFile::getFileOrderUtil).thenComparing(Comparator.naturalOrder());

    static Stream<Arguments> queueUnits() {
        return Stream.generate(TestQueryFile::claimUnit).takeWhile(Objects::nonNull);
    }

    // the next unit, or null when the queue is empty
    static Arguments claimUnit() {
        try {
            int i = ConcurrentQueue.claim();
            if (i < 0) return null;
            return Arguments.of(QUEUE_UNIT + i + "#!#" + ConcurrentQueue.unitName(ConcurrentQueue.lines().get(i)));
        } catch (IOException e) {
            // not null: a failed claim must not look like an empty queue
            throw new UncheckedIOException(e);
        }
    }

    // Runs one unit's files as a schedule would, records every file in the
    // summary, and leaves no connection or per-file state behind.
    void runUnit(String line) throws Throwable {
        long start = System.currentTimeMillis();
        Throwable first = null;
        try {
            fileList.clear();
            testsToRun.clear();
            testsToRun.addAll(ConcurrentQueue.entries(line));
            createTestFilesList(new File(inputFilesDirectoryPath).getAbsolutePath());
            fileList.sort(RUNNER_ORDER);
            for (String file : fileList) {
                int recorded = summaryMap.size();
                try {
                    TestQueryBatch(file);
                } catch (Throwable t) {
                    if (first == null) first = t;
                    if (summaryMap.size() == recorded) {
                        // failed before it was recorded (e.g. no connection): record it here
                        summaryLogger.error(file + " FAILED: " + t);
                        record(file, false, 0L, defaultSLA);
                    }
                    // the server did not come back: the rest of the unit cannot run
                    if (HandleException.isCrashInvalid()) break;
                } finally {
                    sla = 0L;
                    // every file gets a fresh session
                    try {
                        if (connection_bbl != null) connection_bbl.close();
                    } catch (SQLException e) {
                        summaryLogger.warn(file + ": close failed: " + e.getMessage());
                    }
                    connection_bbl = null;
                }
            }
        } catch (Throwable t) {
            if (first == null) first = t;
            summaryLogger.error("Queue unit " + ConcurrentQueue.unitName(line) + " FAILED: " + t);
        } finally {
            ConcurrentQueue.log(ConcurrentQueue.unitName(line), start, System.currentTimeMillis(), first == null);
        }
        if (first != null) throw first;
    }

    // parameterized test
    @ParameterizedTest(name="{0}")
    @NullSource
    @MethodSource("inputFileNames")
    @Execution(ExecutionMode.SAME_THREAD)   // the runner state is static; queue units are claimed lazily
    public void TestQueryBatch(String inputFileName) throws SQLException, ClassNotFoundException, Throwable {
        if(inputFileName == null) return;
        if (concurrentPass != null) {
            if (inputFileName.equals(CONCURRENT_CHECK))
                Assertions.assertTrue(concurrentProblems.isEmpty(), String.join("; ", concurrentProblems));
            else
                Assertions.assertTrue(concurrentPass.get(inputFileName), "Assertion Error in " + inputFileName);
            return;
        }
        if (inputFileName.startsWith(QUEUE_UNIT)) {
            String idx = inputFileName.substring(QUEUE_UNIT.length());
            runUnit(ConcurrentQueue.lines().get(Integer.parseInt(idx.substring(0, idx.indexOf("#!#")))));
            return;
        }

        // the server did not come back after a crash: the run is invalid and no file can run
        if (HandleException.isCrashInvalid() && !testsToIgnore.contains(inputFileName)) {
            if (!inputFileName.startsWith("cmd#!#")) HandleException.crashSkipped();
            Assumptions.assumeTrue(false, HandleException.crashInvalidReason());
        }

        HandleException.CrashAbort crash = runGuarded(inputFileName);
        if (crash != null && crash.rerun) {
            // the file lost the connection of the file before on its first statement: that file met the crash,
            // and this one starts again on a new connection
            failRecorded(crash.file, crash.getMessage());
            crash = runGuarded(inputFileName);
        }
        if (crash != null) failCrashed(inputFileName, crash);
    }

    // Runs one test file. Returns the crash the file met, if any, whether its CrashAbort reached here or was
    // swallowed on the way (HandleException). A connection that was lost, by a crash or not, is not used again.
    private HandleException.CrashAbort runGuarded(String inputFileName) throws Throwable {
        HandleException.CrashAbort crash = null;
        try {
            runTestFile(inputFileName);
        } catch (HandleException.CrashAbort a) {
            crash = a;
        } catch (Exception e) {
            // a lost connection raised where no error handler sees it
            crash = HandleException.confirmCrash(e);
            if (crash == null) throw e;
        } finally {
            if (HandleException.connectionLost()) dropConnection();
        }
        HandleException.CrashAbort pending = HandleException.crashFileEnd();
        return crash != null ? crash : pending;
    }

    private static void dropConnection() {
        try {
            if (connection_bbl != null) connection_bbl.close();
        } catch (SQLException e) {
            // dead anyway
        }
        connection_bbl = null;
    }

    // Marks a file that already has a result as failed by a crash (the crash came after its last statement).
    static void failRecorded(String file, String reason) {
        String msg = file + " FAILED! " + reason;
        summaryLogger.error(msg);
        writeDiff(msg);
        for (int i = summaryMap.size() - 1; i >= 0; i--) {
            if (summaryMap.get(i).getKey().equals(file)) {
                summaryMap.set(i, new AbstractMap.SimpleEntry<>(file, false));
                return;
            }
        }
        record(file, false, 0L, defaultSLA);
    }

    private static void writeDiff(String msg) {
        try {
            Files.write(diffFile.toPath(), (msg + "\n").getBytes(), StandardOpenOption.APPEND);
        } catch (IOException e) {
            summaryLogger.warn("cannot write the crash to the diff file: " + e.getMessage());
        }
    }

    // The server crashed while this file ran (see HandleException; the crash is recorded already). The file fails
    // and is not run again, since it may have created objects. Its connection is gone: the next file opens a new one.
    static void failCrashed(String file, HandleException.CrashAbort a) throws HandleException.CrashFailed {
        dropConnection();
        String msg = file + " FAILED! " + a.getMessage();
        summaryLogger.error(msg);
        writeDiff(msg);
        record(file, false, curr_exec_time/1000000L, sla == 0L ? defaultSLA : sla/1000000L);
        sla = 0L;
        throw new HandleException.CrashFailed(msg);
    }

    // runs one test file or command of the schedule
    private void runTestFile(String inputFileName) throws Throwable {
        // if it is a command and not a fileName
        if (inputFileName.startsWith("cmd#!#")) {
            execCommand(inputFileName);
            return;
        } else if (testsToIgnore.contains(inputFileName)) {
            // if test is to be ignored, don't run it
            return;
        } else {
            selectDriver();
            curr_exec_time = 0L;
            // the two files below open their own connections; the others start on the one of the file before, if it is open
            boolean ownConnections = inputFileName.equals("temp_table_jdbc") || inputFileName.equals("babel_output_clause_concurrency_test");
            HandleException.crashFileStart(inputFileName, lastFile, connection_bbl != null && !ownConnections);
            if (connection_bbl == null)
                connection_bbl = HandleException.crashConnect(connectionString);
        }

        summaryLogger.info("RUNNING " + inputFileName);

        logger.info("Running " + inputFileName + "...");

        String testFilePath = filePaths.get(inputFileName);
        
        boolean result; // whether test passed or failed
        boolean timeout;
        int failed;
        String outputFileName;

        if(inputFilesDirectoryPath.substring(inputFilesDirectoryPath.length() - 1) == "/"){
            outputFileName = inputFilesDirectoryPath.split("/",2).length > 1 ? inputFilesDirectoryPath.split("/",2)[1].replace("/","__") + inputFileName : inputFileName;
        }
        else{
            outputFileName = inputFilesDirectoryPath.split("/",2).length > 1 ? inputFilesDirectoryPath.split("/",2)[1].replace("/","__") + "__" + inputFileName : inputFileName;
        }

        File outputFile = new File(outputFilesDirectoryPath + outputFileName + ".out");

        // generate buffer reader associated with the file
        BufferedWriter bw = new BufferedWriter(new FileWriter(outputFile));
        checkParallelQueryExpected = false;
        checkSingleDbModeExpected = false;
        try {
            if (inputFileName.equals("temp_table_jdbc")) {
                JDBCTempTable.runTest(bw, logger);
                sla = defaultSLA*1000000L * 2; /* Increase SLA to avoid flakiness */
            } else if (inputFileName.equals("babel_output_clause_concurrency_test")) {
                BabelOutputClauseConcurrencyTest.runTest(bw, logger);
                sla = defaultSLA*1000000L * 3; /* Increase SLA for concurrency test */
            } else {
                try {
                    batch_run.batch_run_sql(connection_bbl, bw, testFilePath, logger);
                } finally {
                    DdlLock.endOfFile(logger);
                }
            }
        } finally {
            bw.close();
        }
        // a crash that a catch on the way swallowed still fails the file
        HandleException.crashRethrow();
        if(sla == 0){
            sla = defaultSLA*1000000L;
        }
        File expectedFile;
        File nonDefaultServerCollationExpectedFile;
        File dbCollationExpectedFile;

        if (isParallelQueryMode && checkParallelQueryExpected){
            expectedFile = new File(parallelQueryGeneratedFilesDirectoryPath + outputFileName + ".out");
            nonDefaultServerCollationExpectedFile = new File(parallelQueryGeneratedFilesDirectoryPath + "non_default_server_collation/" + serverCollationName + "/" + outputFileName + ".out");
            dbCollationExpectedFile = new File(parallelQueryGeneratedFilesDirectoryPath + "db_collation/" + outputFileName + ".out");
        }
        else if (isSingleDbMode && checkSingleDbModeExpected){
            expectedFile = new File(generatedFilesDirectoryPath + "single_db/" + outputFileName + ".out");
            nonDefaultServerCollationExpectedFile = new File(generatedFilesDirectoryPath + "single_db/" + "non_default_server_collation/" + serverCollationName + "/" + outputFileName + ".out");
            dbCollationExpectedFile = new File(generatedFilesDirectoryPath + "single_db/" + "db_collation/" + outputFileName + ".out");
        }
        else{
            expectedFile = new File(generatedFilesDirectoryPath + outputFileName + ".out");
            nonDefaultServerCollationExpectedFile = new File(generatedFilesDirectoryPath + "non_default_server_collation/" + serverCollationName + "/" + outputFileName + ".out");
            dbCollationExpectedFile = new File(generatedFilesDirectoryPath + "db_collation/" + outputFileName + ".out");
        }


        File sqlExpectedFile = new File(sqlServerGeneratedFilesDirectoryPath + outputFileName + ".out");

        if(curr_exec_time <= sla){
            timeout = false;
        }
        else{
            timeout = true;
        }

        if (serverCollationName != "default" && nonDefaultServerCollationExpectedFile.exists()){    /* If server collation name is non-default then use it's corresponding expected file if exists */
            // get the diff
            result = compareOutFiles(outputFile, nonDefaultServerCollationExpectedFile);
        }
        else if (isdbCollationMode && dbCollationExpectedFile.exists()){    /* If database collation name is non-default then use it's corresponding expected file if exists */
            // get the diff
            result = compareOutFiles(outputFile, dbCollationExpectedFile);
        }
        else if (expectedFile.exists()) {
            // get the diff
            result = compareOutFiles(outputFile, expectedFile);
        } else if (sqlExpectedFile.exists()) {
            // get the diff
            result = compareOutFiles(outputFile, sqlExpectedFile);
        } else {
            result = false;
        }

        // queue phase with poison: output that shows a poison object fails the file even when the diff is empty
        // (the message also goes to the diff file, which the parent merges)
        String poisonMsg = ConcurrentQueue.enabled() && concurrentPoison ? ConcurrentRun.poisonFailure(inputFileName, outputFile) : null;
        if (poisonMsg != null) {
            result = false;
            summaryLogger.error(poisonMsg);
            Files.write(diffFile.toPath(), (poisonMsg + "\n").getBytes(), StandardOpenOption.APPEND);
        }

        record(inputFileName, result && !timeout, curr_exec_time/1000000L, sla/1000000L);
        sla = 0L;

        try {
            Assertions.assertTrue(result && !timeout);
        } catch (AssertionError e) {
            if(timeout && result){
                Throwable throwable = new Throwable(inputFileName + " FAILED! Execution timed out!!");
                throwable.setStackTrace(new StackTraceElement[0]);
                throw throwable;
            }
            else if(timeout && !result){
                Throwable throwable = new Throwable(inputFileName + " FAILED! Execution timed out! Output diff can be found in '" + diffFile.getAbsolutePath() + "'");
                throwable.setStackTrace(new StackTraceElement[0]);
                throw throwable;
            }
            else{
                Throwable throwable = new Throwable(inputFileName + " FAILED! Output diff can be found in '" + diffFile.getAbsolutePath() + "'");
                throwable.setStackTrace(new StackTraceElement[0]);
                throw throwable;
            }
        }
    }
}

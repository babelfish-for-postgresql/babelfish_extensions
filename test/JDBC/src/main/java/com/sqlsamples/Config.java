package com.sqlsamples;

import org.apache.logging.log4j.*;
import org.apache.logging.log4j.core.LoggerContext;
import org.apache.logging.log4j.core.appender.*;
import org.apache.logging.log4j.core.config.AppenderRef;
import org.apache.logging.log4j.core.config.Configuration;
import org.apache.logging.log4j.core.config.Configurator;
import org.apache.logging.log4j.core.config.LoggerConfig;
import org.apache.logging.log4j.core.layout.PatternLayout;

import java.io.*;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Properties;
import java.util.Set;

import static java.util.Objects.isNull;

public class Config {
    
    // The settings of a concurrent run (ConcurrentRun). The environment and -D can set them
    // even when a custom config file lacks them. Declared before properties, which
    // readConfig fills.
    static final List<String> CONCURRENT_KEYS = Arrays.asList("runConcurrently", "concurrentWorkers", "concurrentInputs",
            "concurrentScheduleFile", "concurrentGroupsFile", "concurrentDdlLock", "concurrentPhaseTimeout", "concurrentPoison");
    static String configFilePath;    // the config file read (passed on to child runner JVMs)
    static Properties properties = readConfig();
    static String inputFilesDirectoryPath = properties.getProperty("inputFilesPath");
    static boolean printLogsToConsole = Boolean.parseBoolean(properties.getProperty("printLogsToConsole"));
    static String JDBCDriver = properties.getProperty("driver");
    static boolean performanceTest = Boolean.parseBoolean(properties.getProperty("performanceTest"));
    static boolean outputColumnName = Boolean.parseBoolean(properties.getProperty("outputColumnName"));
    static boolean outputErrorCode = Boolean.parseBoolean(properties.getProperty("outputErrorCode"));
    static String scheduleFileName = properties.getProperty("scheduleFile");
    static boolean isParallelQueryMode = Boolean.parseBoolean(properties.getProperty("isParallelQueryMode"));
    static boolean isSingleDbMode = Boolean.parseBoolean(properties.getProperty("isSingleDbMode"));
    static String serverCollationName = properties.getProperty("serverCollationName");
    static String parallelQueryTestIgnoreFileName = "./parallel_query_jdbc_schedule";
    static boolean checkParallelQueryExpected = false;
    static boolean checkSingleDbModeExpected = false;
    static String testFileRoot = properties.getProperty("testFileRoot");
    static long defaultSLA = Long.parseLong(properties.getProperty("defaultSLA"));
    static boolean allowConnectionReset = Boolean.parseBoolean(properties.getProperty("allowConnectionReset"));
    static boolean isdbCollationMode = Boolean.parseBoolean(properties.getProperty("isdbCollationMode"));
    static String dbCollationIgnoreFileName = "./db_collation_jdbc_schedule";
    static String singleDBIgnoreFileName = "./singledb_jdbc_schedule";

    static int majorVersion = 13;
    static int minorVersion = 6;

    static String connectionString = constructConnectionString();

    // defaults for a config file that lacks the keys; a malformed number is reported
    // when a concurrent run starts, so it does not fail a serial run
    static boolean runConcurrently = Boolean.parseBoolean(properties.getProperty("runConcurrently"));
    static int concurrentWorkers = intOrMinus1(properties.getProperty("concurrentWorkers", "4"));
    static String concurrentInputs = properties.getProperty("concurrentInputs", "input");
    static String concurrentScheduleFile = properties.getProperty("concurrentScheduleFile", "./concurrent_schedule");
    static String concurrentGroupsFile = properties.getProperty("concurrentGroupsFile", "default");
    static boolean concurrentDdlLock = Boolean.parseBoolean(properties.getProperty("concurrentDdlLock", "true"));
    static int concurrentPhaseTimeout = intOrMinus1(properties.getProperty("concurrentPhaseTimeout", "240"));
    static boolean concurrentPoison = Boolean.parseBoolean(properties.getProperty("concurrentPoison", "true"));

    // seconds the runner waits for the server to accept connections again after a crash (see HandleException);
    // a malformed or negative value is reported when a run starts, 0 means not to wait
    static int crashRecoveryTimeout = intOrMinus1(properties.getProperty("crashRecoveryTimeout", "120"));

    static int intOrMinus1(String v) {
        try {
            return Integer.parseInt(v.trim());
        } catch (NumberFormatException e) {
            return -1;
        }
    }

    // a setting given outside config.txt: the environment variable, else the system
    // property of the same name; null when neither is set or both are empty
    static String setting(String name) {
        String v = System.getenv(name);
        if (v == null || v.isEmpty()) v = System.getProperty(name);
        return (v == null || v.isEmpty()) ? null : v;
    }

    // read configuration from text file "config.txt" and load it as properties
    static Properties readConfig() {
        Properties prop = new Properties();
        String filePath = System.getProperty("babel-config-file");
        if (filePath == null){
            filePath = "resources/config.txt";
        }
        
        try {
            File file = new File(filePath);
            FileInputStream fis;

            if (!file.isFile()) {
                // try alternate path
                file = new File("src/main/resources/config.txt");
            }
            fis = new FileInputStream(file);
            configFilePath = file.getAbsolutePath();

            prop.load(fis);

            // override configuration if system environment variables are defined
            String env, property;

            Set<Object> keys = new HashSet<>(prop.keySet());
            keys.addAll(CONCURRENT_KEYS);
            for(Object key : keys){
                property = key.toString();
                env = System.getenv(property);
                if (isNull(env)) {
                    env = System.getProperty(property);
                }

                if(!isNull(env)) {
                    prop.put(property, env);
                }
            }

            // a trailing space would make e.g. 'concurrentInputs = input ' match nothing
            for (String k : CONCURRENT_KEYS) {
                if (prop.getProperty(k) != null) prop.put(k, prop.getProperty(k).trim());
            }
        } catch (IOException e) {
            e.printStackTrace();
        }
        
        return prop;
    }

    // configure properties of logger
    public static void configureLogger(String logFileName, Logger logger) throws IOException {
        LoggerContext context = LoggerContext.getContext(false);
        Configuration config = context.getConfiguration();

        PatternLayout pattern = PatternLayout.newBuilder().withPattern("%d{yyyy-MM-dd HH:mm:ss,SSS} %-5p - %m%n").build();
        FileAppender fileAppender = FileAppender.newBuilder().setName("fileAppender").setLayout(pattern).withFileName(logFileName+ ".log").build();

        AppenderRef ref = AppenderRef.createAppenderRef("fileAppender", null, null);
        AppenderRef[] refs = new AppenderRef[] { ref };
        LoggerConfig loggerConfig = LoggerConfig.createLogger(false, Level.ERROR, logger.getName(), null, refs, null, config, null);
        loggerConfig.addAppender(fileAppender, null, null);

        config.addLogger(logger.getName(), loggerConfig); /* 2 */
        context.updateLoggers();
    }

    // configure properties of summary logger
    public static void configureSummaryLogger(String logFileName, Logger summaryLogger) throws IOException {
        Logger rootLogger = LogManager.getRootLogger();
        Configurator.setLevel(rootLogger.getName(), Level.DEBUG);

        LoggerContext context = LoggerContext.getContext(false);
        Configuration config = context.getConfiguration();

        PatternLayout pattern = PatternLayout.newBuilder().withPattern("%m%n").build();
        FileAppender fileAppender = FileAppender.newBuilder().setName("summaryFileAppender").setLayout(pattern).withFileName(logFileName+ ".log").build();
        ConsoleAppender consoleAppender = ConsoleAppender.newBuilder().setName("summaryConsoleAppender").setLayout(pattern).build();

        AppenderRef fileRef = AppenderRef.createAppenderRef("summaryFileAppender", null, null);
        AppenderRef consoleRef = AppenderRef.createAppenderRef("summaryConsoleAppender", null, null);

        AppenderRef[] refs = new AppenderRef[] { fileRef, consoleRef };
        LoggerConfig loggerConfig = LoggerConfig.createLogger(false, summaryLogger.getLevel(), summaryLogger.getName(), null, refs, null, config, null);
        loggerConfig.addAppender(fileAppender, null, null);
        loggerConfig.addAppender(consoleAppender, null, null);

        config.addLogger(summaryLogger.getName(), loggerConfig);
        context.updateLoggers();
    }
    
    static String createSQLServerConnectionString(String URL, String port, String databaseName, String user, String password) {
        return "jdbc:sqlserver://" + URL + ":" + port + ";" + "databaseName="
                + databaseName + ";" + "user=" + user + ";" + "password=" + password;
    }

    static String createPostgreSQLConnectionString(String URL, String port, String databaseName, String user, String password) {
        return "jdbc:postgresql://" + URL + ":" + port + "/"
                + databaseName + "?" + "user=" + user + "&" + "password=" + password;
    }
    
    private static String constructConnectionString() {

        String URL = properties.getProperty("URL");
        String port = properties.getProperty("port");
        String databaseName = properties.getProperty("databaseName");
        String physicalDatabaseName = properties.getProperty("physicalDatabaseName");
        String user = properties.getProperty("user");
        String password = properties.getProperty("password");

        // return connection strings
        if (JDBCDriver.equalsIgnoreCase("sqlserver")) {
            String tsql_port = properties.getProperty("tsql_port");
            return createSQLServerConnectionString(URL, tsql_port, databaseName, user, password);
        } else if (JDBCDriver.equalsIgnoreCase("postgresql")) {
            String psql_port = properties.getProperty("psql_port");
            return createPostgreSQLConnectionString(URL, psql_port, physicalDatabaseName, user, password);
        } else System.out.println("Incorrect driver specified in config.txt . Please specify either \"sqlserver\" or \"postgresql\"");
        
        return null;
    }
}

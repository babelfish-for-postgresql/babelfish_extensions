#include "../src/odbc_handler.h"
#include "../src/drivers.h"

#include <gtest/gtest.h>
#include <sqlext.h>

#include <string>

using std::string;

// A scalar UDF declared RETURNS varchar(n) / nvarchar(n) must report its
// declared length in the column metadata, as T-SQL does, not VARCHAR(MAX) /
// NVARCHAR(MAX). The length is set during parse analysis, so it also holds
// through subqueries, CTEs, views and procedures.
class MSSQL_Udf_String_Typmod : public testing::Test {
  void SetUp() override {
    if (!Drivers::DriverExists(ServerType::MSSQL)) {
      GTEST_SKIP() << "MSSQL Driver not present: skipping all tests for this fixture.";
    }
    OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
    odbcHandler.ConnectAndExecQuery(
      "CREATE TABLE odbc_udf_typmod_t (v30 VARCHAR(30), n30 NVARCHAR(30))");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "INSERT INTO odbc_udf_typmod_t VALUES ('abcdefghijklmnopqrstuvwxyz', N'abcdefghijklmnopqrstuvwxyz')");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_udf_typmod_v25 (@p VARCHAR(100)) RETURNS VARCHAR(25) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_udf_typmod_n40 (@p NVARCHAR(100)) RETURNS NVARCHAR(40) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_udf_typmod_v5 (@p VARCHAR(100)) RETURNS VARCHAR(5) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_udf_typmod_n3 (@p NVARCHAR(100)) RETURNS NVARCHAR(3) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_udf_typmod_vmax (@p VARCHAR(100)) RETURNS VARCHAR(MAX) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_udf_typmod_nmax (@p NVARCHAR(100)) RETURNS NVARCHAR(MAX) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE VIEW odbc_udf_typmod_vw AS SELECT dbo.odbc_udf_typmod_v25(v30) AS v25 FROM odbc_udf_typmod_t");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE PROCEDURE odbc_udf_typmod_p AS SELECT dbo.odbc_udf_typmod_n40(n30) FROM odbc_udf_typmod_t");
  }

  void TearDown() override {
    if (!Drivers::DriverExists(ServerType::MSSQL)) {
      return;
    }
    OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
    odbcHandler.ConnectAndExecQuery("DROP VIEW IF EXISTS odbc_udf_typmod_vw");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP PROCEDURE IF EXISTS odbc_udf_typmod_p");
    odbcHandler.CloseStmt();
    for (const char *f : {"v25", "n40", "v5", "n3", "vmax", "nmax"}) {
      odbcHandler.ExecQuery(string("DROP FUNCTION IF EXISTS odbc_udf_typmod_") + f);
      odbcHandler.CloseStmt();
    }
    odbcHandler.ExecQuery("DROP TABLE IF EXISTS odbc_udf_typmod_t");
  }
};

// Runs the query and checks the SQL type and column size of its first column,
// then the value of the first row.
static void CheckColumn(const string &query, SQLSMALLINT expected_type, SQLULEN expected_size,
                        const string &expected_value) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size;
  char value[256];
  SQLLEN indicator;

  ASSERT_NO_FATAL_FAILURE(odbcHandler.ConnectAndExecQuery(query));
  RETCODE rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                                 &name_length, &data_type, &col_size, &dec_digits, &nullable);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(data_type, expected_type) << query;
  EXPECT_EQ(col_size, expected_size) << query;
  rcode = SQLFetch(odbcHandler.GetStatementHandle());
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLGetData(odbcHandler.GetStatementHandle(), 1, SQL_C_CHAR, value, sizeof(value), &indicator);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(string(value), expected_value) << query;
}

TEST_F(MSSQL_Udf_String_Typmod, DeclaredLength) {
  CheckColumn("SELECT dbo.odbc_udf_typmod_v25(v30) FROM odbc_udf_typmod_t", SQL_VARCHAR, 25,
              "abcdefghijklmnopqrstuvwxy");
  CheckColumn("SELECT dbo.odbc_udf_typmod_n40(n30) FROM odbc_udf_typmod_t", SQL_WVARCHAR, 40,
              "abcdefghijklmnopqrstuvwxyz");
}

// The function truncates the returned value to its declared type, so the
// value always fits the reported length.
TEST_F(MSSQL_Udf_String_Typmod, LongerValueIsTruncatedByTheFunction) {
  CheckColumn("SELECT dbo.odbc_udf_typmod_v5(v30) FROM odbc_udf_typmod_t", SQL_VARCHAR, 5, "abcde");
  CheckColumn("SELECT dbo.odbc_udf_typmod_n3(n30) FROM odbc_udf_typmod_t", SQL_WVARCHAR, 3, "abc");
}

TEST_F(MSSQL_Udf_String_Typmod, MaxStaysMax) {
  CheckColumn("SELECT dbo.odbc_udf_typmod_vmax(v30) FROM odbc_udf_typmod_t", SQL_VARCHAR, 0,
              "abcdefghijklmnopqrstuvwxyz");
  CheckColumn("SELECT dbo.odbc_udf_typmod_nmax(n30) FROM odbc_udf_typmod_t", SQL_WVARCHAR, 0,
              "abcdefghijklmnopqrstuvwxyz");
}

TEST_F(MSSQL_Udf_String_Typmod, QueryShapes) {
  CheckColumn("SELECT s.x FROM (SELECT dbo.odbc_udf_typmod_v25(v30) AS x FROM odbc_udf_typmod_t) AS s",
              SQL_VARCHAR, 25, "abcdefghijklmnopqrstuvwxy");
  CheckColumn("WITH c AS (SELECT dbo.odbc_udf_typmod_n40(n30) AS x FROM odbc_udf_typmod_t) SELECT x FROM c",
              SQL_WVARCHAR, 40, "abcdefghijklmnopqrstuvwxyz");
  CheckColumn("SELECT v25 FROM odbc_udf_typmod_vw", SQL_VARCHAR, 25, "abcdefghijklmnopqrstuvwxy");
  CheckColumn("EXEC odbc_udf_typmod_p", SQL_WVARCHAR, 40, "abcdefghijklmnopqrstuvwxyz");
  CheckColumn("EXEC sp_executesql N'SELECT dbo.odbc_udf_typmod_v5(@s)', N'@s VARCHAR(30)', 'abcdefgh'",
              SQL_VARCHAR, 5, "abcde");
}

// A prepared statement reports the same length whatever the parameter value.
TEST_F(MSSQL_Udf_String_Typmod, PreparedStatement) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  const char *values[] = {"a", "abcdefghij"};
  ASSERT_NO_FATAL_FAILURE(odbcHandler.Connect(true));
  RETCODE rcode = SQLPrepare(odbcHandler.GetStatementHandle(),
                             (SQLCHAR *) "SELECT dbo.odbc_udf_typmod_v5(?)", SQL_NTS);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  for (const char *v : values) {
    SQLLEN len = SQL_NTS;
    rcode = SQLBindParameter(odbcHandler.GetStatementHandle(), 1, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR,
                             30, 0, (SQLPOINTER) v, 0, &len);
    ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
    rcode = SQLExecute(odbcHandler.GetStatementHandle());
    ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);

    SQLCHAR col_name[256];
    SQLSMALLINT name_length, data_type, dec_digits, nullable;
    SQLULEN col_size;
    rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                           &name_length, &data_type, &col_size, &dec_digits, &nullable);
    ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
    EXPECT_EQ(data_type, SQL_VARCHAR);
    EXPECT_EQ(col_size, 5u) << v;
    SQLCloseCursor(odbcHandler.GetStatementHandle());
  }
}

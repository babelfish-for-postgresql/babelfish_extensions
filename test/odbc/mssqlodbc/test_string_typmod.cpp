#include "../src/odbc_handler.h"
#include "../src/drivers.h"

#include <gtest/gtest.h>
#include <sqlext.h>

#include <cstring>
#include <string>
#include <tuple>
#include <vector>

using std::string;
using std::tuple;
using std::vector;

// Column metadata of string expressions must report a bounded length, as
// T-SQL does, not VARCHAR(MAX). PostgreSQL drops the typmod of function
// results and most expressions, so the TDS layer derives it.
//
// Babelfish counts nvarchar(n) in characters, and a character outside the BMP
// takes two UTF-16 units on the wire, so an nvarchar length derived from a
// declared length n is reported as 2n. String literals are measured exactly.
class MSSQL_String_Typmod : public testing::Test {
  void SetUp() override {
    if (!Drivers::DriverExists(ServerType::MSSQL)) {
      GTEST_SKIP() << "MSSQL Driver not present: skipping all tests for this fixture.";
    }
    OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
    odbcHandler.ConnectAndExecQuery(
      "CREATE TABLE odbc_string_typmod_t (v10 VARCHAR(10), v20 VARCHAR(20), v30 VARCHAR(30), "
      "n15 NVARCHAR(15), vmax VARCHAR(MAX), v4000 VARCHAR(4000), n1000 NVARCHAR(1000), "
      "cjk VARCHAR(4) COLLATE chinese_prc_ci_as)");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "INSERT INTO odbc_string_typmod_t VALUES ('a', 'b', 'c', N'd', 'e', REPLICATE('x', 4000), "
      "REPLICATE(N'y', 1000), 'ab')");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE VIEW odbc_string_typmod_v AS SELECT LEFT(v30, 5) AS l5, v10 + v20 AS c30 FROM odbc_string_typmod_t");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE PROCEDURE odbc_string_typmod_p AS SELECT LEFT(v30, 6) FROM odbc_string_typmod_t");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_string_typmod_f (@p VARCHAR(100)) RETURNS VARCHAR(25) AS BEGIN RETURN LEFT(@p, 25) END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_string_typmod_nf (@p NVARCHAR(100)) RETURNS NVARCHAR(40) AS BEGIN RETURN @p END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_string_typmod_long () RETURNS VARCHAR(5) AS BEGIN RETURN 'abcdefgh' END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_string_typmod_nlong () RETURNS NVARCHAR(3) AS BEGIN RETURN N'abcdef' END");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery(
      "CREATE FUNCTION odbc_string_typmod_vmaxf (@p VARCHAR(10)) RETURNS VARCHAR(MAX) AS BEGIN RETURN @p END");
  }

  void TearDown() override {
    if (!Drivers::DriverExists(ServerType::MSSQL)) {
      return;
    }
    OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
    odbcHandler.ConnectAndExecQuery("DROP VIEW IF EXISTS odbc_string_typmod_v");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP PROCEDURE IF EXISTS odbc_string_typmod_p");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS dbo.replace");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS dbo.format");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS odbc_string_typmod_f");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS odbc_string_typmod_nf");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS odbc_string_typmod_long");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS odbc_string_typmod_nlong");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP FUNCTION IF EXISTS odbc_string_typmod_vmaxf");
    odbcHandler.CloseStmt();
    odbcHandler.ExecQuery("DROP TABLE IF EXISTS odbc_string_typmod_t");
  }
};

// query, expected SQL type, expected column size
static void CheckColumnSize(const string &query, SQLSMALLINT expected_type, SQLULEN expected_size) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size;

  ASSERT_NO_FATAL_FAILURE(odbcHandler.ConnectAndExecQuery(query));
  RETCODE rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                                 &name_length, &data_type, &col_size, &dec_digits, &nullable);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(data_type, expected_type) << query;
  EXPECT_EQ(col_size, expected_size) << query;
  // the row must also be sent: the derived length may not be shorter than the data
  rcode = SQLFetch(odbcHandler.GetStatementHandle());
  ASSERT_TRUE(rcode == SQL_SUCCESS || rcode == SQL_NO_DATA) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
}

static void CheckValue(const string &query, SQLULEN expected_size, const string &expected_value) {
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
  EXPECT_EQ(col_size, expected_size) << query;
  rcode = SQLFetch(odbcHandler.GetStatementHandle());
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLGetData(odbcHandler.GetStatementHandle(), 1, SQL_C_CHAR, value, sizeof(value), &indicator);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(string(value), expected_value) << query;
}

TEST_F(MSSQL_String_Typmod, ScalarUdfReturnsDeclaredLength) {
  CheckColumnSize("SELECT dbo.odbc_string_typmod_f(v30) FROM odbc_string_typmod_t", SQL_VARCHAR, 25);
  CheckColumnSize("SELECT dbo.odbc_string_typmod_nf(n15) FROM odbc_string_typmod_t", SQL_WVARCHAR, 80);
}

TEST_F(MSSQL_String_Typmod, StringLiteral) {
  CheckColumnSize("SELECT 'abcd'", SQL_VARCHAR, 4);
}

// Characters outside the BMP take two UTF-16 code units on the wire. A length
// derived from a literal must count them, or sending the row fails.
TEST_F(MSSQL_String_Typmod, LiteralOutsideBmp) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size;
  // SELECT quotename('x<U+1F680><U+1F31F>') sent as UTF-16 so the driver does not convert it
  const char16_t query[] = u"SELECT quotename('x\U0001F680\U0001F31F')";

  ASSERT_NO_FATAL_FAILURE(odbcHandler.Connect(true));
  RETCODE rcode = SQLExecDirectW(odbcHandler.GetStatementHandle(), (SQLWCHAR *) query, SQL_NTS);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                         &name_length, &data_type, &col_size, &dec_digits, &nullable);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(data_type, SQL_WVARCHAR);
  EXPECT_EQ(col_size, 7);
  rcode = SQLFetch(odbcHandler.GetStatementHandle());
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
}

TEST_F(MSSQL_String_Typmod, Concatenation) {
  CheckColumnSize("SELECT v10 + v20 FROM odbc_string_typmod_t", SQL_VARCHAR, 30);
  CheckColumnSize("SELECT v10 + '-' + v20 FROM odbc_string_typmod_t", SQL_VARCHAR, 31);
  CheckColumnSize("SELECT CONCAT(v10, v20) FROM odbc_string_typmod_t", SQL_VARCHAR, 30);
  // NULL literals add no length
  CheckColumnSize("SELECT CONCAT(NULL, v10) FROM odbc_string_typmod_t", SQL_VARCHAR, 10);
  CheckColumnSize("SELECT CONCAT(v10, NULL, v20) FROM odbc_string_typmod_t", SQL_VARCHAR, 30);
  // nvarchar: 2 units per declared character, literals exact
  CheckColumnSize("SELECT n15 + N'ab' FROM odbc_string_typmod_t", SQL_WVARCHAR, 32);
}

TEST_F(MSSQL_String_Typmod, BoundedByInput) {
  CheckColumnSize("SELECT LEFT(v30, 5) FROM odbc_string_typmod_t", SQL_VARCHAR, 5);
  CheckColumnSize("SELECT SUBSTRING(v30, 2, 7) FROM odbc_string_typmod_t", SQL_VARCHAR, 7);
  CheckColumnSize("SELECT LTRIM(RTRIM(v20)) FROM odbc_string_typmod_t", SQL_VARCHAR, 20);
  CheckColumnSize("SELECT LEFT(n15, 5) FROM odbc_string_typmod_t", SQL_WVARCHAR, 10);
  CheckColumnSize("SELECT LEFT(v30, NULL) FROM odbc_string_typmod_t", SQL_VARCHAR, 30);
}

// TRIM(chars FROM s) is rewritten to sys.trim(chars, s): the length comes
// from s, the last argument, not from the characters to remove.
TEST_F(MSSQL_String_Typmod, TrimFromUsesString) {
  CheckColumnSize("SELECT TRIM(v20) FROM odbc_string_typmod_t", SQL_VARCHAR, 20);
  CheckColumnSize("SELECT TRIM('ab' FROM v30) FROM odbc_string_typmod_t", SQL_VARCHAR, 30);
  CheckValue("DECLARE @s VARCHAR(30) = 'xxMicrosoft JDBC Driver' "
             "SELECT '|' + TRIM('0123456789.x' FROM @s) + '|'",
             32, "|Microsoft JDBC Driver|");
}

// UPPER/LOWER can change the length of a value (full case mapping), so they
// keep MAX and the whole value is returned.
TEST_F(MSSQL_String_Typmod, UpperLowerStayMax) {
  CheckColumnSize("SELECT UPPER(v10) FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT LOWER(n15) FROM odbc_string_typmod_t", SQL_WVARCHAR, 0);
}

TEST_F(MSSQL_String_Typmod, IsNullUsesFirstArgument) {
  CheckColumnSize("SELECT ISNULL(v10, v30) FROM odbc_string_typmod_t", SQL_VARCHAR, 10);
}

TEST_F(MSSQL_String_Typmod, LongestArm) {
  CheckColumnSize("SELECT COALESCE(v10, v20) FROM odbc_string_typmod_t", SQL_VARCHAR, 20);
  CheckColumnSize("SELECT CASE WHEN v10 = 'a' THEN v10 ELSE v30 END FROM odbc_string_typmod_t", SQL_VARCHAR, 30);
  CheckColumnSize("SELECT CASE WHEN v10 = 'a' THEN v20 ELSE NULL END FROM odbc_string_typmod_t", SQL_VARCHAR, 20);
  CheckColumnSize("SELECT v10 FROM odbc_string_typmod_t UNION ALL SELECT v30 FROM odbc_string_typmod_t",
                  SQL_VARCHAR, 30);
}

TEST_F(MSSQL_String_Typmod, Aggregates) {
  CheckColumnSize("SELECT MAX(v20) FROM odbc_string_typmod_t", SQL_VARCHAR, 20);
  CheckColumnSize("SELECT x FROM (SELECT MIN(v10) AS x FROM odbc_string_typmod_t) s", SQL_VARCHAR, 10);
}

TEST_F(MSSQL_String_Typmod, ReplaceIs8000) {
  CheckColumnSize("SELECT REPLACE(v10, 'a', 'b') FROM odbc_string_typmod_t", SQL_VARCHAR, 8000);
}

TEST_F(MSSQL_String_Typmod, UnknownStaysMax) {
  // varchar(max) input and lengths above 8000 keep reporting MAX
  CheckColumnSize("SELECT vmax FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT v10 + vmax FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT ISNULL(vmax, v10) FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
}

// An explicit MAX cast as the column expression is kept, as in T-SQL, also
// when the input has a declared length. Inside a larger expression the
// planner merges it with the implicit casts around it, so the length of the
// input is used there: the value always fits it. A cast of a literal is
// folded into the literal and reported by its length, for the same reason.
TEST_F(MSSQL_String_Typmod, ExplicitMaxStaysMax) {
  CheckColumnSize("SELECT CAST(v10 AS VARCHAR(MAX)) FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT CAST(n15 AS NVARCHAR(MAX)) FROM odbc_string_typmod_t", SQL_WVARCHAR, 0);
  CheckColumnSize("SELECT dbo.odbc_string_typmod_vmaxf(v10) FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
}

// T-SQL truncates the value of a UDF to its declared type, so the column is
// clipped to it, in characters.
TEST_F(MSSQL_String_Typmod, LongerValueIsClipped) {
  CheckValue("SELECT dbo.odbc_string_typmod_long()", 5, "abcde");
  CheckValue("SELECT dbo.odbc_string_typmod_nlong()", 6, "abc");
}

// Inside another expression a truncated length cannot bound the result, so
// MAX is kept and the whole value is returned, not clipped.
TEST_F(MSSQL_String_Typmod, TruncatedLengthInsideExpressionStaysMax) {
  CheckColumnSize("SELECT dbo.odbc_string_typmod_long() + 'x'", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT '|' + ISNULL(v10, v30) + '|' FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT LEFT(dbo.odbc_string_typmod_f(v30), 3) FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
}

TEST_F(MSSQL_String_Typmod, OtherFunctions) {
  CheckColumnSize("SELECT NULLIF(v10, 'x') FROM odbc_string_typmod_t", SQL_VARCHAR, 10);
  CheckColumnSize("SELECT RIGHT(v30, 4) FROM odbc_string_typmod_t", SQL_VARCHAR, 4);
  CheckColumnSize("SELECT STUFF(v10, 1, 1, 'q') FROM odbc_string_typmod_t", SQL_VARCHAR, 8000);
  CheckColumnSize("SELECT STUFF(v4000, 1, 1, v4000 + v4000) FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT SCHEMA_NAME()", SQL_VARCHAR, 128);
  CheckColumnSize("SELECT DB_NAME()", SQL_WVARCHAR, 256);
}

// Exactly at the cap the length is reported; one more character gives MAX.
TEST_F(MSSQL_String_Typmod, CapBoundary) {
  CheckColumnSize("SELECT v4000 + v4000 FROM odbc_string_typmod_t", SQL_VARCHAR, 8000);
  CheckColumnSize("SELECT v4000 + v4000 + 'a' FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT CONCAT(v4000, v4000) FROM odbc_string_typmod_t", SQL_VARCHAR, 8000);
  CheckColumnSize("SELECT CONCAT(v4000, v4000, 'a') FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT n1000 + n1000 FROM odbc_string_typmod_t", SQL_WVARCHAR, 4000);
  CheckColumnSize("SELECT n1000 + n1000 + N'a' FROM odbc_string_typmod_t", SQL_WVARCHAR, 0);
}

TEST_F(MSSQL_String_Typmod, QueryShapes) {
  CheckColumnSize("SELECT v10 FROM odbc_string_typmod_t UNION SELECT v30 FROM odbc_string_typmod_t ORDER BY 1",
                  SQL_VARCHAR, 30);
  CheckColumnSize("SELECT x FROM (SELECT LEFT(y, 3) AS x FROM (SELECT v30 AS y FROM odbc_string_typmod_t) a) b",
                  SQL_VARCHAR, 3);
  CheckColumnSize("WITH c AS (SELECT v10 + 'z' AS x FROM odbc_string_typmod_t) SELECT x FROM c", SQL_VARCHAR, 11);
  CheckColumnSize("SELECT l5 FROM odbc_string_typmod_v", SQL_VARCHAR, 5);
  CheckColumnSize("EXEC odbc_string_typmod_p", SQL_VARCHAR, 6);
  CheckColumnSize("EXEC sp_executesql N'SELECT LEFT(v30, 7) FROM odbc_string_typmod_t'", SQL_VARCHAR, 7);
}

TEST_F(MSSQL_String_Typmod, PreparedStatement) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size;

  ASSERT_NO_FATAL_FAILURE(odbcHandler.Connect(true));
  RETCODE rcode = SQLPrepare(odbcHandler.GetStatementHandle(),
                             (SQLCHAR *) "SELECT LEFT(v30, 8) FROM odbc_string_typmod_t", SQL_NTS);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLExecute(odbcHandler.GetStatementHandle());
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                         &name_length, &data_type, &col_size, &dec_digits, &nullable);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(data_type, SQL_VARCHAR);
  EXPECT_EQ(col_size, 8);
}

// Varchar lengths are counted in characters but enforced in bytes of the
// client code page, so no length is derived for multi-byte code pages.
TEST_F(MSSQL_String_Typmod, MultiByteCollationStaysMax) {
  CheckColumnSize("SELECT 'ab' + cjk FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
  CheckColumnSize("SELECT cjk + cjk FROM odbc_string_typmod_t", SQL_VARCHAR, 0);
}


// Length of a long value returned by the first column.
static void CheckLongValueLength(const string &query, SQLULEN expected_size, SQLLEN expected_length) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size;
  vector<char> value(20000);
  SQLLEN indicator;

  ASSERT_NO_FATAL_FAILURE(odbcHandler.ConnectAndExecQuery(query));
  RETCODE rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                                 &name_length, &data_type, &col_size, &dec_digits, &nullable);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(col_size, expected_size) << query;
  rcode = SQLFetch(odbcHandler.GetStatementHandle());
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLGetData(odbcHandler.GetStatementHandle(), 1, SQL_C_CHAR, value.data(), value.size(), &indicator);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(indicator, expected_length) << query;
}

// A user function named like a built-in (dbo.replace, dbo.format) has unknown
// length: it must keep MAX and return the whole value, not be clipped to the
// length of the built-in.
TEST_F(MSSQL_String_Typmod, UdfNamedLikeBuiltinIsNotClipped) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  odbcHandler.ConnectAndExecQuery(
    "CREATE FUNCTION dbo.replace (@p VARCHAR(10)) RETURNS VARCHAR(MAX) AS "
    "BEGIN RETURN REPLICATE(CAST(@p AS VARCHAR(MAX)), 9000) END");
  odbcHandler.CloseStmt();
  odbcHandler.ExecQuery(
    "CREATE FUNCTION dbo.format (@p VARCHAR(10)) RETURNS VARCHAR(MAX) AS "
    "BEGIN RETURN REPLICATE(CAST(@p AS VARCHAR(MAX)), 5000) END");
  odbcHandler.CloseStmt();

  CheckLongValueLength("SELECT dbo.replace(v10) FROM odbc_string_typmod_t", 0, 9000);
  CheckLongValueLength("SELECT dbo.format(v10) FROM odbc_string_typmod_t", 0, 5000);
}

// UTF-16 helpers: queries with characters outside the BMP are sent with
// SQLExecDirectW so the driver does not convert them, and values are read
// back as SQL_C_WCHAR.
static void ExecW(OdbcHandler &odbcHandler, const std::u16string &query) {
  RETCODE rcode = SQLExecDirectW(odbcHandler.GetStatementHandle(), (SQLWCHAR *) query.c_str(), SQL_NTS);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
}

static void CheckValueW(const std::u16string &query, SQLULEN expected_size, const std::u16string &expected_value) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size;
  static char16_t value[8192];
  SQLLEN indicator;

  ASSERT_NO_FATAL_FAILURE(odbcHandler.Connect(true));
  ASSERT_NO_FATAL_FAILURE(ExecW(odbcHandler, query));
  RETCODE rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), 1, col_name, sizeof(col_name),
                                 &name_length, &data_type, &col_size, &dec_digits, &nullable);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_EQ(data_type, SQL_WVARCHAR);
  EXPECT_EQ(col_size, expected_size);
  rcode = SQLFetch(odbcHandler.GetStatementHandle());
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  rcode = SQLGetData(odbcHandler.GetStatementHandle(), 1, SQL_C_WCHAR, value, sizeof(value), &indicator);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  EXPECT_TRUE(std::u16string(value) == expected_value)
    << "value of " << std::u16string(value).size() << " UTF-16 units, expected " << expected_value.size();
}

// LEFT/SUBSTRING count characters. A character outside the BMP must come back
// whole: it must not be cut, or dropped so that an empty string is returned.
TEST_F(MSSQL_String_Typmod, CharactersOutsideBmpAreNotCut) {
  CheckValueW(u"DECLARE @s NVARCHAR(25) = N'abc\U0001F642d' SELECT SUBSTRING(@s, 4, 1)", 2, u"\U0001F642");
  CheckValueW(u"DECLARE @s NVARCHAR(25) = N'abc\U0001F642d' SELECT LEFT(@s, 5)", 10, u"abc\U0001F642d");
  CheckValueW(u"DECLARE @s NVARCHAR(25) = N'abc\U0001F642d' SELECT '|' + LEFT(@s, 5) + '|'", 12,
              u"|abc\U0001F642d|");
  CheckValueW(u"DECLARE @s NCHAR(25) = N'abc\U0001F642defghi\U0001F642\U0001F642' SELECT '|' + LEFT(@s, 50) + '|'",
              52, u"|abc\U0001F642defghi\U0001F642\U0001F642             |");
  CheckValueW(u"DECLARE @s NCHAR(50) = N'  abc\U0001F642defghi\U0001F642\U0001F642    ' "
              u"SELECT '|' + CONCAT(RTRIM(@s), N'ab\U0001F642', N'x\U0001F642y') + '|'",
              114, u"|  abc\U0001F642defghi\U0001F642\U0001F642ab\U0001F642x\U0001F642y|");
}

// REPLACE: T-SQL truncates the result at 4000 UTF-16 units. The value is
// clipped there without splitting a character outside the BMP.
TEST_F(MSSQL_String_Typmod, ReplaceClipKeepsCharactersOutsideBmp) {
  std::u16string expected;
  for (int i = 0; i < 2000; i++)
    expected += u"\U0001F642";
  CheckValueW(u"SELECT REPLACE(n1000, N'y', N'\U0001F642\U0001F642\U0001F642') FROM odbc_string_typmod_t",
              4000, expected);
  // an odd number of units left: the last character is dropped whole
  CheckValueW(u"SELECT REPLACE(N'a' + n1000, N'y', N'\U0001F642\U0001F642\U0001F642') FROM odbc_string_typmod_t",
              4000, u"a" + expected.substr(0, 3998));
}

// With a bound RPC parameter (sp_executesql from the driver) the value is
// folded into the plan. The announced size must not follow the value: it is
// the same for a short and a long value and after the plan becomes generic.
TEST_F(MSSQL_String_Typmod, BoundParameterSizeIsStable) {
  OdbcHandler odbcHandler(Drivers::GetDriver(ServerType::MSSQL));
  SQLCHAR col_name[256];
  SQLSMALLINT name_length, data_type, dec_digits, nullable;
  SQLULEN col_size, first_size = 0;
  char param[64];
  SQLLEN param_len = SQL_NTS;
  const char *values[] = {"abc", "abcdefghijklmnopqrst", "a", "abcdefghij", "ab", "abcdefghijklmnopqrstuvwxyz",
                          "abcd", "abcdefghijklmnopqrstuvwxy"};

  ASSERT_NO_FATAL_FAILURE(odbcHandler.Connect(true));
  RETCODE rcode = SQLPrepare(odbcHandler.GetStatementHandle(), (SQLCHAR *) "SELECT ?, ? + 'x'", SQL_NTS);
  ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  for (int p = 1; p <= 2; p++) {
    rcode = SQLBindParameter(odbcHandler.GetStatementHandle(), p, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, 30, 0,
                             param, sizeof(param), &param_len);
    ASSERT_TRUE(SQL_SUCCEEDED(rcode)) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
  }
  for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
    char value[64];
    SQLLEN indicator;

    strcpy(param, values[i]);
    rcode = SQLExecute(odbcHandler.GetStatementHandle());
    ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
    for (SQLUSMALLINT c = 1; c <= 2; c++) {
      rcode = SQLDescribeCol(odbcHandler.GetStatementHandle(), c, col_name, sizeof(col_name),
                             &name_length, &data_type, &col_size, &dec_digits, &nullable);
      ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
      if (i == 0 && c == 1)
        first_size = col_size;
      if (c == 1)
        EXPECT_EQ(col_size, first_size) << "execution " << i << " value " << values[i];
      EXPECT_TRUE(col_size == 0 || col_size >= strlen(values[i]) + c - 1) << "execution " << i;
    }
    rcode = SQLFetch(odbcHandler.GetStatementHandle());
    ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
    rcode = SQLGetData(odbcHandler.GetStatementHandle(), 1, SQL_C_CHAR, value, sizeof(value), &indicator);
    ASSERT_EQ(rcode, SQL_SUCCESS) << odbcHandler.GetErrorMessage(SQL_HANDLE_STMT, rcode);
    EXPECT_EQ(string(value), string(values[i]));
    SQLCloseCursor(odbcHandler.GetStatementHandle());
  }
}

// T-SQL sp_executesql with a typed parameter: the length must not follow the
// value. The declared length does not reach the TDS layer, so MAX is kept.
TEST_F(MSSQL_String_Typmod, SpExecuteSqlTypedParameter) {
  CheckColumnSize("EXEC sp_executesql N'SELECT @s', N'@s VARCHAR(30)', 'abc'", SQL_VARCHAR, 0);
  CheckColumnSize("EXEC sp_executesql N'SELECT @s', N'@s VARCHAR(30)', 'abcdefghijklmnop'", SQL_VARCHAR, 0);
}

// Temporary tables and table variables keep the declared lengths.
TEST_F(MSSQL_String_Typmod, TempTableAndTableVariable) {
  CheckColumnSize("SET NOCOUNT ON; CREATE TABLE #odbc_typmod_tt (a VARCHAR(7)); INSERT INTO #odbc_typmod_tt VALUES ('x'); "
                  "SELECT a + 'x' FROM #odbc_typmod_tt", SQL_VARCHAR, 8);
  CheckColumnSize("SET NOCOUNT ON; DECLARE @t TABLE (a VARCHAR(7)); INSERT INTO @t VALUES ('x'); SELECT LEFT(a, 3) FROM @t",
                  SQL_VARCHAR, 3);
}

#include "babelfishpg_unit.h"

/*
 * Unit tests for the bounds-aware typmod_array reader used by the C
 * implementation of sys.all_parameters / sys.parameters:
 *
 *   probin_read_typmod_array()  and  probin_typmod_array_get()
 *
 * They must behave like the legacy view's SQL expression
 *
 *   CAST(json_extract_path(CAST(probin AS json), 'typmod_array') ->> idx AS INT)
 *
 * babelfishpg_tsql is built with -fvisibility=hidden and does not export
 * these functions, so, as test_money.c does for babelfishpg_money, this file
 * compiles the source file that defines them into babelfishpg_unit.  The
 * copies are hidden in babelfishpg_unit.so, so they do not clash with the
 * ones in babelfishpg_tsql.so.
 */
#include "../babelfishpg_tsql/src/pltsql_function_probin_handler.c"

/*
 * pltsql_function_probin_handler.c calls this babelfishpg_tsql function when
 * it builds a probin for CREATE FUNCTION.  It is not exported, and the
 * reader under test never calls it, but babelfishpg_unit.so needs a
 * definition to load.  Fail loudly if it is ever reached from a test.
 */
void
pltsql_check_or_set_default_typmod_helper(TypeName *typeName, int32 *typmod,
										  bool is_cast, bool is_procedure_or_func)
{
	elog(ERROR, "pltsql_check_or_set_default_typmod_helper is not available in babelfishpg_unit");
}

/* Record the first failing case so the MESSAGE column names it. */
#define CHECK(cond, pResult, ...) \
do { \
	if (!(cond) && (pResult)->result) \
		snprintf((pResult)->testcase_message, MAX_TEST_MESSAGE_LENGTH, __VA_ARGS__); \
	TEST_ASSERT_TESTCASE(cond, pResult); \
} while (0)

#define FINISH(pResult) \
do { \
	TEST_ASSERT(all_cases_passed, pResult); \
	if (!(pResult)->result) \
		snprintf((pResult)->message, MAX_TEST_MESSAGE_LENGTH, "%s", \
				 (pResult)->testcase_message); \
} while (0)

/*
 * Call probin_read_typmod_array(), catching any error.  Returns the SQLSTATE
 * of the error, or 0 when none was raised.
 */
static int
try_read(const char *probin, int *len_out, char ***elems_out)
{
	MemoryContext oldcxt = CurrentMemoryContext;
	volatile int sqlerrcode = 0;

	*len_out = -1;
	*elems_out = NULL;

	PG_TRY();
	{
		*len_out = probin_read_typmod_array(probin, elems_out);
	}
	PG_CATCH();
	{
		ErrorData  *edata;

		MemoryContextSwitchTo(oldcxt);
		edata = CopyErrorData();
		FlushErrorState();
		sqlerrcode = edata->sqlerrcode;
		FreeErrorData(edata);
	}
	PG_END_TRY();

	return sqlerrcode;
}

/*
 * Call probin_typmod_array_get(), catching any error.  Returns the SQLSTATE
 * of the error, or 0 when none was raised.  *found is false for SQL NULL.
 */
static int
try_get(char **elems, int len, int idx, bool *found, int32 *typmod)
{
	MemoryContext oldcxt = CurrentMemoryContext;
	volatile int sqlerrcode = 0;

	*found = false;
	*typmod = -12345;

	PG_TRY();
	{
		*found = probin_typmod_array_get(elems, len, idx, typmod);
	}
	PG_CATCH();
	{
		ErrorData  *edata;

		MemoryContextSwitchTo(oldcxt);
		edata = CopyErrorData();
		FlushErrorState();
		sqlerrcode = edata->sqlerrcode;
		FreeErrorData(edata);
	}
	PG_END_TRY();

	return sqlerrcode;
}

/* Read probin and check that it yields length 0 and no elements. */
static void
check_no_array(const char *probin, TestResult *testResult)
{
	int			len;
	char	  **elems;
	int			err;
	bool		found;
	int32		typmod;

	err = try_read(probin, &len, &elems);
	CHECK(err == 0 && len == 0 && elems == NULL, testResult,
		  "probin %s: expected len 0 and no error, got len %d, error %s",
		  probin, len, err ? unpack_sql_state(err) : "none");

	err = try_get(elems, len, 0, &found, &typmod);
	CHECK(err == 0 && !found, testResult,
		  "probin %s: index 0 should be NULL", probin);
}

/* Numbers, string numerals and surrounding whitespace convert like CAST(... AS INT). */
TestResult *
test_typmod_array_numerals(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probin = "{\"version_num\": \"1\", \"typmod_array\": "
		"[\"10\", 20, \" 30 \", \"-1\", -5, \"+7\", \"2147483647\", \"-2147483648\"]}";
	int32		expected[] = {10, 20, 30, -1, -5, 7, PG_INT32_MAX, PG_INT32_MIN};
	int			nexpected = lengthof(expected);
	int			len;
	char	  **elems;
	int			err;

	testResult->result = true;

	err = try_read(probin, &len, &elems);
	CHECK(err == 0 && len == nexpected, testResult,
		  "expected len %d, got %d (error %s)", nexpected, len,
		  err ? unpack_sql_state(err) : "none");

	for (int i = 0; i < nexpected && len == nexpected; i++)
	{
		bool		found;
		int32		typmod;

		err = try_get(elems, len, i, &found, &typmod);
		CHECK(err == 0 && found && typmod == expected[i], testResult,
			  "index %d: expected %d, got found=%d typmod=%d error %s",
			  i, expected[i], found, typmod, err ? unpack_sql_state(err) : "none");
	}

	FINISH(testResult);
	return testResult;
}

/*
 * An index past the end is NULL, not an error.  Negative indexes are not
 * tested: the view only reads index n-1 with n >= 1, and SQL ->> counts a
 * negative index from the end, unlike probin_typmod_array_get().
 */
TestResult *
test_typmod_array_short(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probin = "{\"typmod_array\": [\"5\", \"6\"]}";
	int			idx_null[] = {2, 3, 100};
	int			len;
	char	  **elems;
	int			err;
	bool		found;
	int32		typmod;

	testResult->result = true;

	err = try_read(probin, &len, &elems);
	CHECK(err == 0 && len == 2, testResult, "expected len 2, got %d", len);

	err = try_get(elems, len, 1, &found, &typmod);
	CHECK(err == 0 && found && typmod == 6, testResult,
		  "index 1: expected 6, got found=%d typmod=%d", found, typmod);

	for (int i = 0; i < lengthof(idx_null); i++)
	{
		err = try_get(elems, len, idx_null[i], &found, &typmod);
		CHECK(err == 0 && !found && typmod == -12345, testResult,
			  "index %d past the end: expected NULL, got found=%d error %s",
			  idx_null[i], found, err ? unpack_sql_state(err) : "none");
	}

	FINISH(testResult);
	return testResult;
}

/*
 * Empty array, missing key, and a typmod_array that is not an array all read
 * as length 0, because ->> with an integer index returns NULL for each.
 */
TestResult *
test_typmod_array_empty_missing_not_array(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probins[] = {
		"{\"typmod_array\": []}",
		"{\"version_num\": \"1\"}",
		"{}",
		"{\"typmod_array\": null}",
		"{\"typmod_array\": \"12\"}",
		"{\"typmod_array\": 12}",
		"{\"typmod_array\": {\"0\": \"12\"}}",
		"[\"12\"]",
		"\"typmod_array\"",
		"null",
	};

	testResult->result = true;

	for (int i = 0; i < lengthof(probins); i++)
		check_no_array(probins[i], testResult);

	FINISH(testResult);
	return testResult;
}

/* A JSON null element is SQL NULL; its neighbours still convert. */
TestResult *
test_typmod_array_null_element(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probin = "{\"typmod_array\": [null, \"7\", null]}";
	int			len;
	char	  **elems;
	int			err;
	bool		found;
	int32		typmod;

	testResult->result = true;

	err = try_read(probin, &len, &elems);
	CHECK(err == 0 && len == 3, testResult, "expected len 3, got %d", len);

	err = try_get(elems, len, 0, &found, &typmod);
	CHECK(err == 0 && !found, testResult, "index 0 (null) should be NULL");

	err = try_get(elems, len, 1, &found, &typmod);
	CHECK(err == 0 && found && typmod == 7, testResult,
		  "index 1: expected 7, got found=%d typmod=%d", found, typmod);

	err = try_get(elems, len, 2, &found, &typmod);
	CHECK(err == 0 && !found, testResult, "index 2 (null) should be NULL");

	FINISH(testResult);
	return testResult;
}

/*
 * A non-integer entry raises invalid_text_representation (22P02) only when it
 * is read; reading the array and the other entries raises nothing.
 */
TestResult *
test_typmod_array_non_numeric(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probin = "{\"typmod_array\": "
		"[\"abc\", \"8\", \"1.5\", \"\", true, [1], {\"a\": 1}, \"12abc\", 1e2]}";
	int			bad_idx[] = {0, 2, 3, 4, 5, 6, 7, 8};
	int			len;
	char	  **elems;
	int			err;
	bool		found;
	int32		typmod;

	testResult->result = true;

	err = try_read(probin, &len, &elems);
	CHECK(err == 0 && len == 9, testResult,
		  "expected len 9 and no error, got len %d error %s", len,
		  err ? unpack_sql_state(err) : "none");

	/* unread bad entries do not affect a good one */
	err = try_get(elems, len, 1, &found, &typmod);
	CHECK(err == 0 && found && typmod == 8, testResult,
		  "index 1: expected 8, got found=%d typmod=%d error %s", found, typmod,
		  err ? unpack_sql_state(err) : "none");

	for (int i = 0; i < lengthof(bad_idx) && len == 9; i++)
	{
		err = try_get(elems, len, bad_idx[i], &found, &typmod);
		CHECK(err == ERRCODE_INVALID_TEXT_REPRESENTATION, testResult,
			  "index %d (\"%s\"): expected 22P02, got %s", bad_idx[i],
			  elems[bad_idx[i]] ? elems[bad_idx[i]] : "NULL",
			  err ? unpack_sql_state(err) : "no error");
	}

	FINISH(testResult);
	return testResult;
}

/* Integers outside int4 raise numeric_value_out_of_range (22003) when read. */
TestResult *
test_typmod_array_out_of_range(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probin = "{\"typmod_array\": "
		"[\"2147483648\", \"-2147483649\", 99999999999999999999, \"3\"]}";
	int			len;
	char	  **elems;
	int			err;
	bool		found;
	int32		typmod;

	testResult->result = true;

	err = try_read(probin, &len, &elems);
	CHECK(err == 0 && len == 4, testResult,
		  "expected len 4 and no error, got len %d error %s", len,
		  err ? unpack_sql_state(err) : "none");

	for (int i = 0; i < 3 && len == 4; i++)
	{
		err = try_get(elems, len, i, &found, &typmod);
		CHECK(err == ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE, testResult,
			  "index %d (\"%s\"): expected 22003, got %s", i, elems[i],
			  err ? unpack_sql_state(err) : "no error");
	}

	err = try_get(elems, len, 3, &found, &typmod);
	CHECK(err == 0 && found && typmod == 3, testResult,
		  "index 3: expected 3, got found=%d typmod=%d", found, typmod);

	FINISH(testResult);
	return testResult;
}

/* A probin that is not valid JSON raises 22P02, like CAST(probin AS json). */
TestResult *
test_typmod_array_malformed_json(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	const char *probins[] = {
		"{\"typmod_array\": [",
		"{\"typmod_array\": [\"1\",]}",
		"{typmod_array: [\"1\"]}",
		"not json",
		"",
	};

	testResult->result = true;

	for (int i = 0; i < lengthof(probins); i++)
	{
		int			len;
		char	  **elems;
		int			err;

		err = try_read(probins[i], &len, &elems);
		CHECK(err == ERRCODE_INVALID_TEXT_REPRESENTATION && elems == NULL, testResult,
			  "probin '%s': expected 22P02, got %s", probins[i],
			  err ? unpack_sql_state(err) : "no error");
	}

	FINISH(testResult);
	return testResult;
}

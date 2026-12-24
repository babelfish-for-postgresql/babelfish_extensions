#include "babelfishpg_unit.h"

#include "lib/stringinfo.h"
#include "utils/numeric.h"

/*
 * A decimal value on the wire is a sign byte and then 4, 8, 12 or 16 value
 * bytes. Some clients send only as many value bytes as the precision needs,
 * and then the bytes after the value belong to the next column or are left
 * over in the buffer. The TDS reader must use only the bytes that were sent.
 *
 * Each case puts junk bytes after the value, so reading too far gives a
 * wrong number. No TDS connection is needed.
 */

typedef Datum (*tds_numeric_to_datum_fn) (StringInfo buf, int scale);

typedef struct
{
	uint8		sign;			/* 1 is positive, 0 is negative */
	int			nbytes;			/* value bytes sent */
	uint8		value[16];		/* little endian */
	int			scale;
	const char *expected;
} TdsNumericCase;

#define TDS_NUMERIC_JUNK	0xAB

static tds_numeric_to_datum_fn
get_tds_numeric_to_datum(void)
{
	return (tds_numeric_to_datum_fn)
		load_external_function("babelfishpg_tds", "TdsTypeNumericToDatum", true, NULL);
}

/* Build a value buffer with junk after the sent bytes. */
static void
make_numeric_buf(StringInfo buf, char *data, uint8 sign, int nbytes, const uint8 *value)
{
	memset(data, TDS_NUMERIC_JUNK, 32);
	data[0] = (char) sign;
	memcpy(data + 1, value, nbytes);

	buf->data = data;
	buf->len = 1 + nbytes;
	buf->maxlen = 32;
	buf->cursor = 0;
}

TestResult *
test_tds_numeric_short_values(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	tds_numeric_to_datum_fn to_datum = get_tds_numeric_to_datum();
	static const TdsNumericCase cases[] = {
		{1, 4, {0x98, 0x3A}, 4, "1.5000"},
		{0, 4, {0xE1}, 2, "-2.25"},
		{1, 4, {0x00}, 3, "0.000"},
		{1, 4, {0x01}, 4, "0.0001"},
		{0, 8, {0x15, 0xCD, 0x5B, 0x07}, 4, "-12345.6789"},
		{1, 8, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, 0, "18446744073709551615"},
		{1, 12, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01}, 0, "18446744073709551616"},
		{1, 16, {0xFF, 0xFF, 0xFF, 0xFF, 0x3F, 0x22, 0x8A, 0x09, 0x7A, 0xC4, 0x86, 0x5A, 0xA8, 0x4C, 0x3B, 0x4B}, 0,
		"99999999999999999999999999999999999999"},
	};

	MemoryContext oldcxt = CurrentMemoryContext;

	testResult->result = true;

	for (int i = 0; i < lengthof(cases); i++)
	{
		StringInfoData buf;
		char		data[32];
		char	   *obtained = NULL;

		make_numeric_buf(&buf, data, cases[i].sign, cases[i].nbytes, cases[i].value);

		/* Reading junk can also raise an error, which is a failure too. */
		PG_TRY();
		{
			obtained = DatumGetCString(DirectFunctionCall1(numeric_out, to_datum(&buf, cases[i].scale)));
		}
		PG_CATCH();
		{
			ErrorData  *edata;

			MemoryContextSwitchTo(oldcxt);
			edata = CopyErrorData();
			FlushErrorState();
			obtained = pstrdup(edata->message);
			FreeErrorData(edata);
		}
		PG_END_TRY();

		if (strcmp(obtained, cases[i].expected) != 0)
		{
			testResult->result = false;
			snprintf(testResult->message, MAX_TEST_MESSAGE_LENGTH,
					 "case %d: expected %s, got %s", i, cases[i].expected, obtained);
			break;
		}
	}

	return testResult;
}

TestResult *
test_tds_numeric_invalid_length_errors(void)
{
	TestResult *testResult = palloc0(sizeof(TestResult));
	tds_numeric_to_datum_fn to_datum = get_tds_numeric_to_datum();
	MemoryContext oldcxt = CurrentMemoryContext;
	static const uint8 value[16] = {0x01};
	StringInfoData buf;
	char		data[32];
	bool		got_error = false;

	testResult->result = true;

	/* More than 16 value bytes cannot be a decimal. */
	make_numeric_buf(&buf, data, 1, 16, value);
	buf.len = 18;

	PG_TRY();
	{
		to_datum(&buf, 0);
	}
	PG_CATCH();
	{
		ErrorData  *edata;

		MemoryContextSwitchTo(oldcxt);
		edata = CopyErrorData();
		FlushErrorState();

		got_error = (edata->elevel == ERROR &&
					 strstr(edata->message, "Data length 18 is invalid") != NULL);
		snprintf(testResult->testcase_message, MAX_TEST_MESSAGE_LENGTH,
				 "%s", edata->message);
		FreeErrorData(edata);
	}
	PG_END_TRY();

	TEST_ASSERT_TESTCASE(got_error, testResult);
	TEST_ASSERT(got_error, testResult);

	return testResult;
}

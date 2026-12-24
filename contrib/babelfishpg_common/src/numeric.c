/*-------------------------------------------------------------------------
 *
 * numeric.c
 *	  An exact numeric data type for the Postgres database system
 *
 * Original coding 1998, Jan Wieck.  Heavily revised 2003, Tom Lane.
 *
 * Many of the algorithmic ideas are borrowed from David M. Smith's "FM"
 * multiple-precision math library, most recently published as Algorithm
 * 786: Multiple-Precision Complex Arithmetic and Functions, ACM
 * Transactions on Mathematical Software, Vol. 24, No. 4, December 1998,
 * pages 359-367.
 *
 * Copyright (c) 1998-2018, PostgreSQL Global Development Group
 *
 * IDENTIFICATION
 *	  src/backend/utils/adt/numeric.c
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"
#include "fmgr.h"
#include "varatt.h"

#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <math.h>

#include "access/hash.h"
#include "catalog/pg_type.h"
#include "common/int.h"
#include "funcapi.h"
#include "lib/hyperloglog.h"
#include "libpq/pqformat.h"
#include "miscadmin.h"
#include "nodes/nodeFuncs.h"
#include "utils/array.h"
#include "utils/builtins.h"
#include "utils/lsyscache.h"
#include "utils/guc.h"
#include "utils/numeric.h"
#include "utils/sortsupport.h"

#include "numeric.h"

/* ----------
 * Uncomment the following to enable compilation of dump_numeric()
 * and dump_var() and to get a dump of any result produced by make_result().
 * ----------
#define NUMERIC_DEBUG
 */


/* ----------
 * Local data types
 *
 * Numeric values are represented in a base-NBASE floating point format.
 * Each "digit" ranges from 0 to NBASE-1.  The type NumericDigit is signed
 * and wide enough to store a digit.  We assume that NBASE*NBASE can fit in
 * an int.  Although the purely calculational routines could handle any even
 * NBASE that's less than sqrt(INT_MAX), in practice we are only interested
 * in NBASE a power of ten, so that I/O conversions and decimal rounding
 * are easy.  Also, it's actually more efficient if NBASE is rather less than
 * sqrt(INT_MAX), so that there is "headroom" for mul_var and div_var_fast to
 * postpone processing carries.
 *
 * Values of NBASE other than 10000 are considered of historical interest only
 * and are no longer supported in any sense; no mechanism exists for the client
 * to discover the base, so every client supporting binary mode expects the
 * base-10000 format.  If you plan to change this, also note the numeric
 * abbreviation code, which assumes NBASE=10000.
 * ----------
 */

#if 0
#define NBASE		10
#define HALF_NBASE	5
#define DEC_DIGITS	1			/* decimal digits per NBASE digit */
#define MUL_GUARD_DIGITS	4	/* these are measured in NBASE digits */
#define DIV_GUARD_DIGITS	8

typedef signed char NumericDigit;
#endif

#if 0
#define NBASE		100
#define HALF_NBASE	50
#define DEC_DIGITS	2			/* decimal digits per NBASE digit */
#define MUL_GUARD_DIGITS	3	/* these are measured in NBASE digits */
#define DIV_GUARD_DIGITS	6

typedef signed char NumericDigit;
#endif

#if 1
#define NBASE		10000
#define HALF_NBASE	5000
#define DEC_DIGITS	4			/* decimal digits per NBASE digit */
#define MUL_GUARD_DIGITS	2	/* these are measured in NBASE digits */
#define DIV_GUARD_DIGITS	4

typedef int16 NumericDigit;
#endif

/*
 * The Numeric type as stored on disk.
 *
 * If the high bits of the first word of a NumericChoice (n_header, or
 * n_short.n_header, or n_long.n_sign_dscale) are NUMERIC_SHORT, then the
 * numeric follows the NumericShort format; if they are NUMERIC_POS or
 * NUMERIC_NEG, it follows the NumericLong format.  If they are NUMERIC_NAN,
 * it is a NaN.  We currently always store a NaN using just two bytes (i.e.
 * only n_header), but previous releases used only the NumericLong format,
 * so we might find 4-byte NaNs on disk if a database has been migrated using
 * pg_upgrade.  In either case, when the high bits indicate a NaN, the
 * remaining bits are never examined.  Currently, we always initialize these
 * to zero, but it might be possible to use them for some other purpose in
 * the future.
 *
 * In the NumericShort format, the remaining 14 bits of the header word
 * (n_short.n_header) are allocated as follows: 1 for sign (positive or
 * negative), 6 for dynamic scale, and 7 for weight.  In practice, most
 * commonly-encountered values can be represented this way.
 *
 * In the NumericLong format, the remaining 14 bits of the header word
 * (n_long.n_sign_dscale) represent the display scale; and the weight is
 * stored separately in n_weight.
 *
 * NOTE: by convention, values in the packed form have been stripped of
 * all leading and trailing zero digits (where a "digit" is of base NBASE).
 * In particular, if the value is zero, there will be no digits at all!
 * The weight is arbitrary in that case, but we normally set it to zero.
 */

struct NumericShort
{
	uint16		n_header;		/* Sign + display scale + weight */
	NumericDigit n_data[FLEXIBLE_ARRAY_MEMBER]; /* Digits */
};

struct NumericLong
{
	uint16		n_sign_dscale;	/* Sign + display scale */
	int16		n_weight;		/* Weight of 1st digit	*/
	NumericDigit n_data[FLEXIBLE_ARRAY_MEMBER]; /* Digits */
};

union NumericChoice
{
	uint16		n_header;		/* Header word */
	struct NumericLong n_long;	/* Long form (4-byte header) */
	struct NumericShort n_short;	/* Short form (2-byte header) */
};

struct NumericData
{
	int32		vl_len_;		/* varlena header (do not touch directly!) */
	union NumericChoice choice; /* choice of format */
};


/*
 * Interpretation of high bits.
 */

#define NUMERIC_SIGN_MASK	0xC000
#define NUMERIC_POS			0x0000
#define NUMERIC_NEG			0x4000
#define NUMERIC_SHORT		0x8000
#define NUMERIC_NAN			0xC000

#define NUMERIC_FLAGBITS(n) ((n)->choice.n_header & NUMERIC_SIGN_MASK)
#define NUMERIC_IS_NAN(n)		(NUMERIC_FLAGBITS(n) == NUMERIC_NAN)
#define NUMERIC_IS_SHORT(n)		(NUMERIC_FLAGBITS(n) == NUMERIC_SHORT)

#define NUMERIC_HDRSZ	(VARHDRSZ + sizeof(uint16) + sizeof(int16))
#define NUMERIC_HDRSZ_SHORT (VARHDRSZ + sizeof(uint16))

/*
 * If the flag bits are NUMERIC_SHORT or NUMERIC_NAN, we want the short header;
 * otherwise, we want the long one.  Instead of testing against each value, we
 * can just look at the high bit, for a slight efficiency gain.
 */
#define NUMERIC_HEADER_IS_SHORT(n)	(((n)->choice.n_header & 0x8000) != 0)
#define NUMERIC_HEADER_SIZE(n) \
	(VARHDRSZ + sizeof(uint16) + \
	 (NUMERIC_HEADER_IS_SHORT(n) ? 0 : sizeof(int16)))

/*
 * Short format definitions.
 */

#define NUMERIC_SHORT_SIGN_MASK			0x2000
#define NUMERIC_SHORT_DSCALE_MASK		0x1F80
#define NUMERIC_SHORT_DSCALE_SHIFT		7
#define NUMERIC_SHORT_DSCALE_MAX		\
	(NUMERIC_SHORT_DSCALE_MASK >> NUMERIC_SHORT_DSCALE_SHIFT)
#define NUMERIC_SHORT_WEIGHT_SIGN_MASK	0x0040
#define NUMERIC_SHORT_WEIGHT_MASK		0x003F
#define NUMERIC_SHORT_WEIGHT_MAX		NUMERIC_SHORT_WEIGHT_MASK
#define NUMERIC_SHORT_WEIGHT_MIN		(-(NUMERIC_SHORT_WEIGHT_MASK+1))

/*
 * Extract sign, display scale, weight.
 */

#define NUMERIC_DSCALE_MASK			0x3FFF

#define NUMERIC_SIGN(n) \
	(NUMERIC_IS_SHORT(n) ? \
		(((n)->choice.n_short.n_header & NUMERIC_SHORT_SIGN_MASK) ? \
		NUMERIC_NEG : NUMERIC_POS) : NUMERIC_FLAGBITS(n))
#define NUMERIC_DSCALE(n)	(NUMERIC_HEADER_IS_SHORT((n)) ? \
	((n)->choice.n_short.n_header & NUMERIC_SHORT_DSCALE_MASK) \
		>> NUMERIC_SHORT_DSCALE_SHIFT \
	: ((n)->choice.n_long.n_sign_dscale & NUMERIC_DSCALE_MASK))
#define NUMERIC_WEIGHT(n)	(NUMERIC_HEADER_IS_SHORT((n)) ? \
	(((n)->choice.n_short.n_header & NUMERIC_SHORT_WEIGHT_SIGN_MASK ? \
		~NUMERIC_SHORT_WEIGHT_MASK : 0) \
	 | ((n)->choice.n_short.n_header & NUMERIC_SHORT_WEIGHT_MASK)) \
	: ((n)->choice.n_long.n_weight))

/* ----------
 * NumericVar is the format we use for arithmetic.  The digit-array part
 * is the same as the NumericData storage format, but the header is more
 * complex.
 *
 * The value represented by a NumericVar is determined by the sign, weight,
 * ndigits, and digits[] array.
 *
 * Note: the first digit of a NumericVar's value is assumed to be multiplied
 * by NBASE ** weight.  Another way to say it is that there are weight+1
 * digits before the decimal point.  It is possible to have weight < 0.
 *
 * buf points at the physical start of the palloc'd digit buffer for the
 * NumericVar.  digits points at the first digit in actual use (the one
 * with the specified weight).  We normally leave an unused digit or two
 * (preset to zeroes) between buf and digits, so that there is room to store
 * a carry out of the top digit without reallocating space.  We just need to
 * decrement digits (and increment weight) to make room for the carry digit.
 * (There is no such extra space in a numeric value stored in the database,
 * only in a NumericVar in memory.)
 *
 * If buf is NULL then the digit buffer isn't actually palloc'd and should
 * not be freed --- see the constants below for an example.
 *
 * dscale, or display scale, is the nominal precision expressed as number
 * of digits after the decimal point (it must always be >= 0 at present).
 * dscale may be more than the number of physically stored fractional digits,
 * implying that we have suppressed storage of significant trailing zeroes.
 * It should never be less than the number of stored digits, since that would
 * imply hiding digits that are present.  NOTE that dscale is always expressed
 * in *decimal* digits, and so it may correspond to a fractional number of
 * base-NBASE digits --- divide by DEC_DIGITS to convert to NBASE digits.
 *
 * rscale, or result scale, is the target precision for a computation.
 * Like dscale it is expressed as number of *decimal* digits after the decimal
 * point, and is always >= 0 at present.
 * Note that rscale is not stored in variables --- it's figured on-the-fly
 * from the dscales of the inputs.
 *
 * While we consistently use "weight" to refer to the base-NBASE weight of
 * a numeric value, it is convenient in some scale-related calculations to
 * make use of the base-10 weight (ie, the approximate log10 of the value).
 * To avoid confusion, such a decimal-units weight is called a "dweight".
 *
 * NB: All the variable-level functions are written in a style that makes it
 * possible to give one and the same variable as argument and destination.
 * This is feasible because the digit buffer is separate from the variable.
 * ----------
 */
typedef struct NumericVar
{
	int			ndigits;		/* # of digits in digits[] - can be 0! */
	int			weight;			/* weight of first digit */
	int			sign;			/* NUMERIC_POS, NUMERIC_NEG, or NUMERIC_NAN */
	int			dscale;			/* display scale */
	NumericDigit *buf;			/* start of palloc'd space for digits[] */
	NumericDigit *digits;		/* base-NBASE digits */
} NumericVar;


/* ----------
 * Data for generate_series
 * ----------
 */
typedef struct
{
	NumericVar	current;
	NumericVar	stop;
	NumericVar	step;
}			generate_series_numeric_fctx;


/* ----------
 * Sort support.
 * ----------
 */
typedef struct
{
	void	   *buf;			/* buffer for short varlenas */
	int64		input_count;	/* number of non-null values seen */
	bool		estimating;		/* true if estimating cardinality */

	hyperLogLogState abbr_card; /* cardinality estimator */
}			NumericSortSupport;


/* ----------
 * Fast sum accumulator.
 *
 * NumericSumAccum is used to implement SUM(), and other standard aggregates
 * that track the sum of input values.  It uses 32-bit integers to store the
 * digits, instead of the normal 16-bit integers (with NBASE=10000).  This
 * way, we can safely accumulate up to NBASE - 1 values without propagating
 * carry, before risking overflow of any of the digits.  'num_uncarried'
 * tracks how many values have been accumulated without propagating carry.
 *
 * Positive and negative values are accumulated separately, in 'pos_digits'
 * and 'neg_digits'.  This is simpler and faster than deciding whether to add
 * or subtract from the current value, for each new value (see sub_var() for
 * the logic we avoid by doing this).  Both buffers are of same size, and
 * have the same weight and scale.  In accum_sum_final(), the positive and
 * negative sums are added together to produce the final result.
 *
 * When a new value has a larger ndigits or weight than the accumulator
 * currently does, the accumulator is enlarged to accommodate the new value.
 * We normally have one zero digit reserved for carry propagation, and that
 * is indicated by the 'have_carry_space' flag.  When accum_sum_carry() uses
 * up the reserved digit, it clears the 'have_carry_space' flag.  The next
 * call to accum_sum_add() will enlarge the buffer, to make room for the
 * extra digit, and set the flag again.
 *
 * To initialize a new accumulator, simply reset all fields to zeros.
 *
 * The accumulator does not handle NaNs.
 * ----------
 */
typedef struct NumericSumAccum
{
	int			ndigits;
	int			weight;
	int			dscale;
	int			num_uncarried;
	bool		have_carry_space;
	int32	   *pos_digits;
	int32	   *neg_digits;
}			NumericSumAccum;


/*
 * We define our own macros for packing and unpacking abbreviated-key
 * representations for numeric values in order to avoid depending on
 * USE_FLOAT8_BYVAL.  The type of abbreviation we use is based only on
 * the size of a datum, not the argument-passing convention for float8.
 */
#define NUMERIC_ABBREV_BITS (SIZEOF_DATUM * BITS_PER_BYTE)
#if SIZEOF_DATUM == 8
#define NumericAbbrevGetDatum(X) ((Datum) (X))
#define DatumGetNumericAbbrev(X) ((int64) (X))
#define NUMERIC_ABBREV_NAN		 NumericAbbrevGetDatum(PG_INT64_MIN)
#else
#define NumericAbbrevGetDatum(X) ((Datum) (X))
#define DatumGetNumericAbbrev(X) ((int32) (X))
#define NUMERIC_ABBREV_NAN		 NumericAbbrevGetDatum(PG_INT32_MIN)
#endif

/* ----------
 * Local functions
 * ----------
 */

#ifdef NUMERIC_DEBUG
static void dump_numeric(const char *str, Numeric num);
static void dump_var(const char *str, NumericVar *var);
#else
#define dump_numeric(s,n)
#define dump_var(s,v)
#endif

#define digitbuf_alloc(ndigits)  \
	((NumericDigit *) palloc((ndigits) * sizeof(NumericDigit)))
#define digitbuf_free(buf)	\
	do { \
		 if ((buf) != NULL) \
			 pfree(buf); \
	} while (0)

#define init_var(v)		MemSetAligned(v, 0, sizeof(NumericVar))

#define NUMERIC_DIGITS(num) (NUMERIC_HEADER_IS_SHORT(num) ? \
	(num)->choice.n_short.n_data : (num)->choice.n_long.n_data)
#define NUMERIC_NDIGITS(num) \
	((VARSIZE(num) - NUMERIC_HEADER_SIZE(num)) / sizeof(NumericDigit))
#define NUMERIC_CAN_BE_SHORT(scale,weight) \
	((scale) <= NUMERIC_SHORT_DSCALE_MAX && \
	(weight) <= NUMERIC_SHORT_WEIGHT_MAX && \
	(weight) >= NUMERIC_SHORT_WEIGHT_MIN)

static const NumericVar const_nan =
{0, 0, NUMERIC_NAN, 0, NULL, NULL};
#if DEC_DIGITS == 4
static const int round_powers[4] = {0, 1000, 100, 10};
#endif

PG_FUNCTION_INFO_V1(tsql_numeric_round);
PG_FUNCTION_INFO_V1(tsql_numeric_trunc);
PG_FUNCTION_INFO_V1(bigint_sum);
PG_FUNCTION_INFO_V1(bigint_avg);
PG_FUNCTION_INFO_V1(int4int2_sum);
PG_FUNCTION_INFO_V1(int4int2_avg);

static void alloc_var(NumericVar *var, int ndigits);
static void free_var(NumericVar *var);
static const char *set_var_from_str(const char *str, const char *cp,
									NumericVar *dest);
static Numeric make_result(const NumericVar *var);
static void strip_var(NumericVar *var);

/* ----------------------------------------------------------------------
 *
 * Local functions follow
 *
 * In general, these do not support NaNs --- callers must eliminate
 * the possibility of NaN first.  (make_result() is an exception.)
 *
 * ----------------------------------------------------------------------
 */


/*
 * alloc_var() -
 *
 *	Allocate a digit buffer of ndigits digits (plus a spare digit for rounding)
 */
static void
alloc_var(NumericVar *var, int ndigits)
{
	digitbuf_free(var->buf);
	var->buf = digitbuf_alloc(ndigits + 1);
	var->buf[0] = 0;			/* spare digit for rounding */
	var->digits = var->buf + 1;
	var->ndigits = ndigits;
}


/*
 * free_var() -
 *
 *	Return the digit buffer of a variable to the free pool
 */
static void
free_var(NumericVar *var)
{
	digitbuf_free(var->buf);
	var->buf = NULL;
	var->digits = NULL;
	var->sign = NUMERIC_NAN;
}

/*
 * set_var_from_str()
 *
 *	Parse a string and put the number into a variable
 *
 * This function does not handle leading or trailing spaces, and it doesn't
 * accept "NaN" either.  It returns the end+1 position so that caller can
 * check for trailing spaces/garbage if deemed necessary.
 *
 * cp is the place to actually start parsing; str is what to use in error
 * reports.  (Typically cp would be the same except advanced over spaces.)
 */
static const char *
set_var_from_str(const char *str, const char *cp, NumericVar *dest)
{
	bool		have_dp = false;
	int			i;
	unsigned char *decdigits;
	int			sign = NUMERIC_POS;
	int			dweight = -1;
	int			ddigits;
	int			dscale = 0;
	int			weight;
	int			ndigits;
	int			offset;
	NumericDigit *digits;

	/*
	 * We first parse the string to extract decimal digits and determine the
	 * correct decimal weight.  Then convert to NBASE representation.
	 */
	switch (*cp)
	{
		case '+':
			sign = NUMERIC_POS;
			cp++;
			break;

		case '-':
			sign = NUMERIC_NEG;
			cp++;
			break;
	}

	if (*cp == '.')
	{
		have_dp = true;
		cp++;
	}

	if (!isdigit((unsigned char) *cp))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
				 errmsg("invalid input syntax for type %s: \"%s\"",
						"numeric", str)));

	decdigits = (unsigned char *) palloc(strlen(cp) + DEC_DIGITS * 2);

	/* leading padding for digit alignment later */
	memset(decdigits, 0, DEC_DIGITS);
	i = DEC_DIGITS;

	while (*cp)
	{
		if (isdigit((unsigned char) *cp))
		{
			decdigits[i++] = *cp++ - '0';
			if (!have_dp)
				dweight++;
			else
				dscale++;
		}
		else if (*cp == '.')
		{
			if (have_dp)
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
						 errmsg("invalid input syntax for type %s: \"%s\"",
								"numeric", str)));
			have_dp = true;
			cp++;
		}
		else
			break;
	}

	ddigits = i - DEC_DIGITS;
	/* trailing padding for digit alignment later */
	memset(decdigits + i, 0, DEC_DIGITS - 1);

	/* Handle exponent, if any */
	if (*cp == 'e' || *cp == 'E')
	{
		long		exponent;
		char	   *endptr;

		cp++;
		exponent = strtol(cp, &endptr, 10);
		if (endptr == cp)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
					 errmsg("invalid input syntax for type %s: \"%s\"",
							"numeric", str)));
		cp = endptr;

		/*
		 * At this point, dweight and dscale can't be more than about
		 * INT_MAX/2 due to the MaxAllocSize limit on string length, so
		 * constraining the exponent similarly should be enough to prevent
		 * integer overflow in this function.  If the value is too large to
		 * fit in storage format, make_result() will complain about it later;
		 * for consistency use the same ereport errcode/text as make_result().
		 */
		if (exponent >= INT_MAX / 2 || exponent <= -(INT_MAX / 2))
			ereport(ERROR,
					(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
					 errmsg("value overflows numeric format")));
		dweight += (int) exponent;
		dscale -= (int) exponent;
		if (dscale < 0)
			dscale = 0;
	}

	/*
	 * Okay, convert pure-decimal representation to base NBASE.  First we need
	 * to determine the converted weight and ndigits.  offset is the number of
	 * decimal zeroes to insert before the first given digit to have a
	 * correctly aligned first NBASE digit.
	 */
	if (dweight >= 0)
		weight = (dweight + 1 + DEC_DIGITS - 1) / DEC_DIGITS - 1;
	else
		weight = -((-dweight - 1) / DEC_DIGITS + 1);
	offset = (weight + 1) * DEC_DIGITS - (dweight + 1);
	ndigits = (ddigits + offset + DEC_DIGITS - 1) / DEC_DIGITS;

	alloc_var(dest, ndigits);
	dest->sign = sign;
	dest->weight = weight;
	dest->dscale = dscale;

	i = DEC_DIGITS - offset;
	digits = dest->digits;

	while (ndigits-- > 0)
	{
#if DEC_DIGITS == 4
		*digits++ = ((decdigits[i] * 10 + decdigits[i + 1]) * 10 +
					 decdigits[i + 2]) * 10 + decdigits[i + 3];
#elif DEC_DIGITS == 2
		*digits++ = decdigits[i] * 10 + decdigits[i + 1];
#elif DEC_DIGITS == 1
		*digits++ = decdigits[i];
#else
#error unsupported NBASE
#endif
		i += DEC_DIGITS;
	}

	pfree(decdigits);

	/* Strip any leading/trailing zeroes, and normalize weight if zero */
	strip_var(dest);

	/* Return end+1 position for caller */
	return cp;
}

/*
 * make_result() -
 *
 *	Create the packed db numeric format in palloc()'d memory from
 *	a variable.
 */
static Numeric
make_result(const NumericVar *var)
{
	Numeric		result;
	NumericDigit *digits = var->digits;
	int			weight = var->weight;
	int			sign = var->sign;
	int			n;
	Size		len;

	if (sign == NUMERIC_NAN)
	{
		result = (Numeric) palloc(NUMERIC_HDRSZ_SHORT);

		SET_VARSIZE(result, NUMERIC_HDRSZ_SHORT);
		result->choice.n_header = NUMERIC_NAN;
		/* the header word is all we need */

		dump_numeric("make_result()", result);
		return result;
	}

	n = var->ndigits;

	/* truncate leading zeroes */
	while (n > 0 && *digits == 0)
	{
		digits++;
		weight--;
		n--;
	}
	/* truncate trailing zeroes */
	while (n > 0 && digits[n - 1] == 0)
		n--;

	/* If zero result, force to weight=0 and positive sign */
	if (n == 0)
	{
		weight = 0;
		sign = NUMERIC_POS;
	}

	/* Build the result */
	if (NUMERIC_CAN_BE_SHORT(var->dscale, weight))
	{
		len = NUMERIC_HDRSZ_SHORT + n * sizeof(NumericDigit);
		result = (Numeric) palloc(len);
		SET_VARSIZE(result, len);
		result->choice.n_short.n_header =
			(sign == NUMERIC_NEG ? (NUMERIC_SHORT | NUMERIC_SHORT_SIGN_MASK)
			 : NUMERIC_SHORT)
			| (var->dscale << NUMERIC_SHORT_DSCALE_SHIFT)
			| (weight < 0 ? NUMERIC_SHORT_WEIGHT_SIGN_MASK : 0)
			| (weight & NUMERIC_SHORT_WEIGHT_MASK);
	}
	else
	{
		len = NUMERIC_HDRSZ + n * sizeof(NumericDigit);
		result = (Numeric) palloc(len);
		SET_VARSIZE(result, len);
		result->choice.n_long.n_sign_dscale =
			sign | (var->dscale & NUMERIC_DSCALE_MASK);
		result->choice.n_long.n_weight = weight;
	}

	Assert(NUMERIC_NDIGITS(result) == n);
	if (n > 0)
		memcpy(NUMERIC_DIGITS(result), digits, n * sizeof(NumericDigit));

	/* Check for overflow of int16 fields */
	if (NUMERIC_WEIGHT(result) != weight ||
		NUMERIC_DSCALE(result) != var->dscale)
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("value overflows numeric format")));

	dump_numeric("make_result()", result);
	return result;
}

/*
 * strip_var
 *
 * Strip any leading and trailing zeroes from a numeric variable
 */
static void
strip_var(NumericVar *var)
{
	NumericDigit *digits = var->digits;
	int			ndigits = var->ndigits;

	/* Strip leading zeroes */
	while (ndigits > 0 && *digits == 0)
	{
		digits++;
		var->weight--;
		ndigits--;
	}

	/* Strip trailing zeroes */
	while (ndigits > 0 && digits[ndigits - 1] == 0)
		ndigits--;

	/* If it's zero, normalize the sign and weight */
	if (ndigits == 0)
	{
		var->sign = NUMERIC_POS;
		var->weight = 0;
	}

	var->digits = digits;
	var->ndigits = ndigits;
}

/*
 * Converts input string to numeric value in TDS receiver side
 */
Numeric
tsql_set_var_from_str_wrapper(const char *str)
{
	NumericVar	value;
	Numeric		res;

	init_var(&value);
	set_var_from_str(str, str, &value);
	res = make_result(&value);
	free_var(&value);
	return res;
}

/*
 * set_var_from_num() -
 * Set NumericVar from Numeric
 */
static void
set_var_from_num(Numeric num, NumericVar *dest)
{
	int			ndigits;

	ndigits = NUMERIC_NDIGITS(num);

	alloc_var(dest, ndigits);

	dest->weight = NUMERIC_WEIGHT(num);
	dest->sign = NUMERIC_SIGN(num);
	dest->dscale = NUMERIC_DSCALE(num);

	memcpy(dest->digits, NUMERIC_DIGITS(num), ndigits * sizeof(NumericDigit));
}


/*
 * tsql_round_var
 *
 * This function is similar to round_var,
 * but we check if rounding up will cause an overflow
 */
static void
tsql_round_var(NumericVar *var, int rscale)
{
	NumericDigit *digits = var->digits;
	int			di;
	int			ndigits;
	int			carry;

	var->dscale = rscale;

	/* decimal digits wanted */
	di = (var->weight + 1) * DEC_DIGITS + rscale;

	/* checking numeric overflow for TSQL */
	if (rscale < 0 && var->ndigits > 0)
	{
		int			integral_digits = di - DEC_DIGITS;
		int			leading_digits = digits[0];
		static const int32 timescales[DEC_DIGITS] = {
			1000,
			100,
			10,
			1,
		};

		for (int i = 0; i < DEC_DIGITS; i++)
		{
			if (leading_digits >= timescales[i])
			{
				integral_digits += (4 - i);
				break;
			}
		}
		/* Overflow when rounding up */
		if (integral_digits == 0)
			ereport(ERROR,
					(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
					 errmsg("value overflows for numeric format")));
		/* should lose all digits */
		else if (integral_digits < 0)
			di = -1;
	}

	/*
	 * If di < 0, the value loses all digits
	 */
	if (di < 0)
	{
		var->ndigits = 0;
		var->weight = 0;
		var->sign = NUMERIC_POS;
	}
	else
	{
		/* NBASE digits wanted */
		ndigits = (di + DEC_DIGITS - 1) / DEC_DIGITS;

		/* 0, or number of decimal digits to keep in last NBASE digit */
		di %= DEC_DIGITS;

		if (ndigits < var->ndigits ||
			(ndigits == var->ndigits && di > 0))
		{
			var->ndigits = ndigits;

#if DEC_DIGITS == 1
			/* di must be zero */
			carry = (digits[ndigits] >= HALF_NBASE) ? 1 : 0;
#else
			if (di == 0)
				carry = (digits[ndigits] >= HALF_NBASE) ? 1 : 0;
			else
			{
				/* Must round within last NBASE digit */
				int			extra,
							pow10;

#if DEC_DIGITS == 4
				pow10 = round_powers[di];
#elif DEC_DIGITS == 2
				pow10 = 10;
#else
#error unsupported NBASE
#endif
				extra = digits[--ndigits] % pow10;
				digits[ndigits] -= extra;
				carry = 0;
				if (extra >= pow10 / 2)
				{
					pow10 += digits[ndigits];
					if (pow10 >= NBASE)
					{
						pow10 -= NBASE;
						carry = 1;
					}
					digits[ndigits] = pow10;
				}
			}
#endif

			/* Propagate carry if needed */
			while (carry)
			{
				carry += digits[--ndigits];
				if (carry >= NBASE)
				{
					digits[ndigits] = carry - NBASE;
					carry = 1;
				}
				else
				{
					digits[ndigits] = carry;
					carry = 0;
				}
			}

			if (ndigits < 0)
			{
				Assert(ndigits == -1);	/* better not have added > 1 digit */
				Assert(var->digits > var->buf);
				var->digits--;
				var->ndigits++;
				var->weight++;
			}
		}
	}
}

/*
 * tsql_numeric_round() -
 *
 * compared to numeric_round(), we handle NULL input parameter in this function,
 * and calls tsql_round_var() for rounding
 */
Datum
tsql_numeric_round(PG_FUNCTION_ARGS)
{
	Numeric		num;
	int32		scale;
	Numeric		res;
	NumericVar	arg;

	/* when num or scale is NULL, return NULL */
	if (PG_ARGISNULL(0) || PG_ARGISNULL(1))
		PG_RETURN_NULL();

	num = PG_GETARG_NUMERIC(0);
	scale = PG_GETARG_INT32(1);

	/*
	 * Handle NaN
	 */
	if (NUMERIC_IS_NAN(num))
		PG_RETURN_NUMERIC(make_result(&const_nan));

	/*
	 * Limit the scale value to avoid possible overflow in calculations
	 */
	scale = Max(scale, -NUMERIC_MAX_RESULT_SCALE);
	scale = Min(scale, NUMERIC_MAX_RESULT_SCALE);

	/*
	 * Unpack the argument and round it at the proper digit position
	 */
	init_var(&arg);
	set_var_from_num(num, &arg);

	tsql_round_var(&arg, scale);

	/* We don't allow negative output dscale */
	if (scale < 0)
		arg.dscale = 0;

	/*
	 * Return the rounded result
	 */
	res = make_result(&arg);

	free_var(&arg);
	PG_RETURN_NUMERIC(res);
}

/*
 * tsql_numeric_round() -
 *
 * Directly call numeric_trunc() or
 * call tsql_numeric_round() when 'function' is 0 or null
*/
Datum
tsql_numeric_trunc(PG_FUNCTION_ARGS)
{
	Numeric		num;
	int32		scale;

	/* when num or scale is NULL, return NULL */
	if (PG_ARGISNULL(0) || PG_ARGISNULL(1))
		PG_RETURN_NULL();
	num = PG_GETARG_NUMERIC(0);
	scale = PG_GETARG_INT32(1);
	if (PG_ARGISNULL(2) || PG_GETARG_INT32(2) == 0)
		return DirectFunctionCall2(tsql_numeric_round,
								   NumericGetDatum(num),
								   Int32GetDatum(scale));


	return DirectFunctionCall2(numeric_trunc,
							   NumericGetDatum(num),
							   Int32GetDatum(scale));
}

/*
 * Get Precision & Scale from Numeric Value
 */
int32_t
tsql_numeric_get_typmod(Numeric num)
{
	int32_t		scale = NUMERIC_DSCALE(num);
	int32_t		weight = NUMERIC_WEIGHT(num);
	int32_t		precision;

	if (weight >= 0 && NUMERIC_NDIGITS(num) != 0)
	{
		static const int32 timescales[DEC_DIGITS] = {
			1000,
			100,
			10,
			1,
		};
		int			leading_digits = NUMERIC_DIGITS(num)[0];

		precision = weight * DEC_DIGITS + scale;

		for (int i = 0; i < DEC_DIGITS; i++)
		{
			if (leading_digits >= timescales[i])
			{
				precision += (4 - i);
				break;
			}
		}
	}
	else if (NUMERIC_NDIGITS(num) == 0 && scale == 0)
		/* NUMERIC_NDIGITS(num) == 0 && scale == 0 means number is 0 */
		precision = 1;
	else
		/* weight < 0 means the integral part of the number is 0 */
		precision = scale;

	return (((precision & 0xFFFF) << 16) | (scale & 0xFFFF)) + VARHDRSZ;
}

/*
 * Final function to be used by SUM(BIGINT) aggregate
 */
Datum
bigint_sum(PG_FUNCTION_ARGS)
{
	return bigint_poly_aggr_final(fcinfo, TSQL_SUM);
}

/*
 * Final function to be used by SUM(INT),SUM(SMALLINT),SUM(TINYINT) aggregates
 */
Datum
int4int2_sum(PG_FUNCTION_ARGS)
{

	int64		result;

	if (PG_ARGISNULL(0))
	{
		PG_RETURN_NULL();
	}
	else
	{
		result = PG_GETARG_INT64(0);

		if (unlikely(result < PG_INT32_MIN || result > PG_INT32_MAX))
			ereport(ERROR,
					(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
					 errmsg("Arithmetic overflow error converting expression to data type int.")));

		PG_RETURN_INT32((int32) result);
	}
}

typedef struct Int8TransTypeData
{
	int64		count;
	int64		sum;
} Int8TransTypeData;

/*
 * Final function to be used by AVGINT),AVG(SMALLINT),AVG(TINYINT) aggregates
 */
Datum
int4int2_avg(PG_FUNCTION_ARGS)
{
	ArrayType  *transarray = PG_GETARG_ARRAYTYPE_P(0);
	Int8TransTypeData *transdata;

	if (ARR_HASNULL(transarray) ||
		ARR_SIZE(transarray) != ARR_OVERHEAD_NONULLS(1) + sizeof(Int8TransTypeData))
		ereport(ERROR,
				(errcode(ERRCODE_ARRAY_SUBSCRIPT_ERROR),
				 errmsg("expected 2-element int8 array")));
	transdata = (Int8TransTypeData *) ARR_DATA_PTR(transarray);

	/* SQL defines AVG of no values to be NULL */
	if (transdata->count == 0)
		PG_RETURN_NULL();

	if (unlikely(transdata->sum < PG_INT32_MIN || transdata->sum > PG_INT32_MAX))
	{
		ereport(ERROR, (errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
						errmsg("Arithmetic overflow error converting expression to data type int.")));
	}

	PG_RETURN_INT32((int32) transdata->sum / transdata->count);
}

/*
 * Final function to be used by AVG(BIGINT) aggregate
 */
Datum
bigint_avg(PG_FUNCTION_ARGS)
{
	return bigint_poly_aggr_final(fcinfo, TSQL_AVG);
}

/* Implementation of various oprators between int4 and numeric */
PG_FUNCTION_INFO_V1(int4_numeric_cmp);
PG_FUNCTION_INFO_V1(int4_numeric_eq);
PG_FUNCTION_INFO_V1(int4_numeric_neq);
PG_FUNCTION_INFO_V1(int4_numeric_lt);
PG_FUNCTION_INFO_V1(int4_numeric_lte);
PG_FUNCTION_INFO_V1(int4_numeric_gt);
PG_FUNCTION_INFO_V1(int4_numeric_gte);

PG_FUNCTION_INFO_V1(numeric_int4_cmp);
PG_FUNCTION_INFO_V1(numeric_int4_eq);
PG_FUNCTION_INFO_V1(numeric_int4_neq);
PG_FUNCTION_INFO_V1(numeric_int4_lt);
PG_FUNCTION_INFO_V1(numeric_int4_lte);
PG_FUNCTION_INFO_V1(numeric_int4_gt);
PG_FUNCTION_INFO_V1(numeric_int4_gte);

Datum
int4_numeric_eq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_eq, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_eq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_eq, arg1_numeric, arg2_numeric);
}

Datum
int4_numeric_cmp(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_cmp, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_cmp(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_cmp, arg1_numeric, arg2_numeric);
}

Datum
int4_numeric_neq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_ne, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_neq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_ne, arg1_numeric, arg2_numeric);
}

Datum
int4_numeric_lt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_lt, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_lt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_lt, arg1_numeric, arg2_numeric);
}

Datum
int4_numeric_lte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_le, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_lte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_le, arg1_numeric, arg2_numeric);
}

Datum
int4_numeric_gt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_gt, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_gt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_gt, arg1_numeric, arg2_numeric);
}


Datum
int4_numeric_gte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_ge, arg1_numeric, arg2_numeric);
}

Datum
numeric_int4_gte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int4_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_ge, arg1_numeric, arg2_numeric);
}

/* Implementation of various oprators between int2 and numeric */
PG_FUNCTION_INFO_V1(int2_numeric_cmp);
PG_FUNCTION_INFO_V1(int2_numeric_eq);
PG_FUNCTION_INFO_V1(int2_numeric_neq);
PG_FUNCTION_INFO_V1(int2_numeric_lt);
PG_FUNCTION_INFO_V1(int2_numeric_lte);
PG_FUNCTION_INFO_V1(int2_numeric_gt);
PG_FUNCTION_INFO_V1(int2_numeric_gte);

PG_FUNCTION_INFO_V1(numeric_int2_cmp);
PG_FUNCTION_INFO_V1(numeric_int2_eq);
PG_FUNCTION_INFO_V1(numeric_int2_neq);
PG_FUNCTION_INFO_V1(numeric_int2_lt);
PG_FUNCTION_INFO_V1(numeric_int2_lte);
PG_FUNCTION_INFO_V1(numeric_int2_gt);
PG_FUNCTION_INFO_V1(numeric_int2_gte);

Datum
int2_numeric_eq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_eq, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_eq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_eq, arg1_numeric, arg2_numeric);
}

Datum
int2_numeric_cmp(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_cmp, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_cmp(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_cmp, arg1_numeric, arg2_numeric);
}

Datum
int2_numeric_neq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_ne, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_neq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_ne, arg1_numeric, arg2_numeric);
}

Datum
int2_numeric_lt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_lt, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_lt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_lt, arg1_numeric, arg2_numeric);
}

Datum
int2_numeric_lte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_le, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_lte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_le, arg1_numeric, arg2_numeric);
}

Datum
int2_numeric_gt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_gt, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_gt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_gt, arg1_numeric, arg2_numeric);
}


Datum
int2_numeric_gte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_ge, arg1_numeric, arg2_numeric);
}

Datum
numeric_int2_gte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int2_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_ge, arg1_numeric, arg2_numeric);
}

/* Implementation of various oprators between int8 and numeric */
PG_FUNCTION_INFO_V1(int8_numeric_cmp);
PG_FUNCTION_INFO_V1(int8_numeric_eq);
PG_FUNCTION_INFO_V1(int8_numeric_neq);
PG_FUNCTION_INFO_V1(int8_numeric_lt);
PG_FUNCTION_INFO_V1(int8_numeric_lte);
PG_FUNCTION_INFO_V1(int8_numeric_gt);
PG_FUNCTION_INFO_V1(int8_numeric_gte);

PG_FUNCTION_INFO_V1(numeric_int8_cmp);
PG_FUNCTION_INFO_V1(numeric_int8_eq);
PG_FUNCTION_INFO_V1(numeric_int8_neq);
PG_FUNCTION_INFO_V1(numeric_int8_lt);
PG_FUNCTION_INFO_V1(numeric_int8_lte);
PG_FUNCTION_INFO_V1(numeric_int8_gt);
PG_FUNCTION_INFO_V1(numeric_int8_gte);

Datum
int8_numeric_eq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_eq, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_eq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_eq, arg1_numeric, arg2_numeric);
}

Datum
int8_numeric_cmp(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_cmp, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_cmp(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_cmp, arg1_numeric, arg2_numeric);
}

Datum
int8_numeric_neq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_ne, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_neq(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_ne, arg1_numeric, arg2_numeric);
}

Datum
int8_numeric_lt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_lt, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_lt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_lt, arg1_numeric, arg2_numeric);
}

Datum
int8_numeric_lte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_le, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_lte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_le, arg1_numeric, arg2_numeric);
}

Datum
int8_numeric_gt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_gt, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_gt(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_gt, arg1_numeric, arg2_numeric);
}


Datum
int8_numeric_gte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(0));
	Datum arg2_numeric = PG_GETARG_DATUM(1);
	return DirectFunctionCall2(numeric_ge, arg1_numeric, arg2_numeric);
}

Datum
numeric_int8_gte(PG_FUNCTION_ARGS)
{
	Datum arg1_numeric = PG_GETARG_DATUM(0);
	Datum arg2_numeric = DirectFunctionCall1(int8_numeric, PG_GETARG_DATUM(1));
	return DirectFunctionCall2(numeric_ge, arg1_numeric, arg2_numeric);
}

/*
 * tinyint operators: the smallint operation, then the tinyint domain check,
 * as the former SQL bodies did.
 */
#define TINYINT_OP(name, func) \
	PG_FUNCTION_INFO_V1(name); \
	Datum \
	name(PG_FUNCTION_ARGS) \
	{ \
		Datum		result = func(fcinfo); \
		\
		/* out of range: raise the tinyint domain error */ \
		if (unlikely(DatumGetInt16(result) < 0 || DatumGetInt16(result) > UCHAR_MAX)) \
			domain_check(result, false, get_func_rettype(fcinfo->flinfo->fn_oid), NULL, NULL); \
		return result; \
	}

TINYINT_OP(tinyintpl, int2pl)
TINYINT_OP(tinyintmi, int2mi)
TINYINT_OP(tinyintmul, int2mul)
TINYINT_OP(tinyintdiv, int2div)
TINYINT_OP(tinyintum, int2um)

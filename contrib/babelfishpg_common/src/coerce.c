/*-------------------------------------------------------------------------
 *
 * pltsql_coerce.c
 *   Datatype Coercion Utility for Babel
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"
#include "varatt.h"

#include "access/htup_details.h"
#include "access/parallel.h"	/* InitializingParallelWorker */
#include "miscadmin.h"
#include "catalog/pg_authid.h"
#include "catalog/pg_cast.h"
#include "catalog/pg_type.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_namespace.h"
#include "executor/spi.h"
#include "mb/pg_wchar.h"
#include "parser/parse_coerce.h"
#include "parser/parse_func.h"
#include "utils/builtins.h"
#include "utils/float.h"
#include "utils/guc.h"
#include "common/int.h"
#include "utils/numeric.h"
#include "utils/memutils.h"
#include "utils/lsyscache.h"
#include "utils/syscache.h"
#include "babelfishpg_common.h" // BBF_Pragma_IgnoreFloatConversionWarning_Push
#include "typecode.h"			/* FIXEDDECIMAL_MULTIPLIER */

#include <math.h>

/*
 * Additional Casting Functions for T-SQL
 *
 * Some castings in T-SQL has different behavior with PG.
 * (i.e. real datatype to integral type - PG uses round but T-SQL uses trunc)
 */

/*  dtrunc in float.c */
inline static float8
dtrunc_(float8 arg1)
{
	float8		result;

	if (arg1 >= 0)
		result = floor(arg1);
	else
		result = -floor(-arg1);

	return result;
}

BBF_Pragma_IgnoreFloatConversionWarning_Push
inline static float4
ftrunc_(float4 arg1)
{
	float8		result;

	if (arg1 >= 0)
		result = floor(arg1);
	else
		result = -floor(-arg1);

	return result;
}
BBF_Pragma_IgnoreFloatConversionWarning_Pop

/* dtrunci8(X) = dtoi8(dtrunc(X)) */
PG_FUNCTION_INFO_V1(dtrunci8);

Datum
dtrunci8(PG_FUNCTION_ARGS)
{
	float8		num = PG_GETARG_FLOAT8(0);

	/*
	 * Get rid of any fractional part in the input.  This is so we don't fail
	 * on just-out-of-range values that would round into range.  Note
	 * assumption that rint() will pass through a NaN or Inf unchanged.
	 */
	num = rint(dtrunc_(num));

	/* Range check */
	if (unlikely(isnan(num) || !FLOAT8_FITS_IN_INT64(num)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));

	PG_RETURN_INT64((int64) num);
}


/* dtrunci4(X) = dtoi4(dtrunc(X)) */
PG_FUNCTION_INFO_V1(dtrunci4);

Datum
dtrunci4(PG_FUNCTION_ARGS)
{
	float8		num = PG_GETARG_FLOAT8(0);

	/*
	 * Get rid of any fractional part in the input.  This is so we don't fail
	 * on just-out-of-range values that would round into range.  Note
	 * assumption that rint() will pass through a NaN or Inf unchanged.
	 */
	num = rint(dtrunc_(num));

	/* Range check */
	if (unlikely(isnan(num) || !FLOAT8_FITS_IN_INT32(num)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));

	PG_RETURN_INT32((int32) num);
}


/* dtrunci2(X) = dtoi2(dtrunc(X)) */
PG_FUNCTION_INFO_V1(dtrunci2);

Datum
dtrunci2(PG_FUNCTION_ARGS)
{
	float8		num = PG_GETARG_FLOAT8(0);

	/*
	 * Get rid of any fractional part in the input.  This is so we don't fail
	 * on just-out-of-range values that would round into range.  Note
	 * assumption that rint() will pass through a NaN or Inf unchanged.
	 */
	num = rint(dtrunc_(num));

	/* Range check */
	if (unlikely(isnan(num) || !FLOAT8_FITS_IN_INT16(num)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("smallint out of range")));

	PG_RETURN_INT16((int16) num);
}


/* ftrunci8(X) = ftoi8(ftrunc(X)) */
PG_FUNCTION_INFO_V1(ftrunci8);

Datum
ftrunci8(PG_FUNCTION_ARGS)
{
	float4		num = PG_GETARG_FLOAT4(0);

	/*
	 * Get rid of any fractional part in the input.  This is so we don't fail
	 * on just-out-of-range values that would round into range.  Note
	 * assumption that rint() will pass through a NaN or Inf unchanged.
	 */
	BBF_Pragma_IgnoreFloatConversionWarning_Push
	num = rint(ftrunc_(num));
	BBF_Pragma_IgnoreFloatConversionWarning_Pop

	/* Range check */
	if (unlikely(isnan(num) || !FLOAT4_FITS_IN_INT64(num)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));

	PG_RETURN_INT64((int64) num);
}




/* ftrunci4(X) = ftoi4(ftrunc(X)) */
PG_FUNCTION_INFO_V1(ftrunci4);

Datum
ftrunci4(PG_FUNCTION_ARGS)
{
	float4		num = PG_GETARG_FLOAT4(0);

	/*
	 * Get rid of any fractional part in the input.  This is so we don't fail
	 * on just-out-of-range values that would round into range.  Note
	 * assumption that rint() will pass through a NaN or Inf unchanged.
	 */
	BBF_Pragma_IgnoreFloatConversionWarning_Push
	num = rint(ftrunc_(num));
	BBF_Pragma_IgnoreFloatConversionWarning_Pop

	/* Range check */
	if (unlikely(isnan(num) || !FLOAT4_FITS_IN_INT32(num)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));

	PG_RETURN_INT32((int32) num);
}

/* ftrunci2(X) = ftoi2(ftrunc(X)) */
PG_FUNCTION_INFO_V1(ftrunci2);

Datum
ftrunci2(PG_FUNCTION_ARGS)
{
	float4		num = PG_GETARG_FLOAT4(0);

	/*
	 * Get rid of any fractional part in the input.  This is so we don't fail
	 * on just-out-of-range values that would round into range.  Note
	 * assumption that rint() will pass through a NaN or Inf unchanged.
	 */
	BBF_Pragma_IgnoreFloatConversionWarning_Push
	num = rint(ftrunc_(num));
	BBF_Pragma_IgnoreFloatConversionWarning_Pop

	/* Range check */
	if (unlikely(isnan(num) || !FLOAT4_FITS_IN_INT16(num)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));

	PG_RETURN_INT16((int16) num);
}

/*
 * fixeddecimal -> int8/int4/int2 casts: convert to float8, round half to even
 * and range-check, as the former CAST(round(arg) AS INTn) did.
 */
#define FIXEDDECIMAL_TO_FLOAT8(arg) ((float8) (arg) / FIXEDDECIMAL_MULTIPLIER)

PG_FUNCTION_INFO_V1(fixeddecimal_round_int8);
Datum
fixeddecimal_round_int8(PG_FUNCTION_ARGS)
{
	float8		num = rint(FIXEDDECIMAL_TO_FLOAT8(PG_GETARG_INT64(0)));

	return DirectFunctionCall1(dtoi8, Float8GetDatum(num));
}

PG_FUNCTION_INFO_V1(fixeddecimal_round_int4);
Datum
fixeddecimal_round_int4(PG_FUNCTION_ARGS)
{
	float8		num = rint(FIXEDDECIMAL_TO_FLOAT8(PG_GETARG_INT64(0)));

	return DirectFunctionCall1(dtoi4, Float8GetDatum(num));
}

PG_FUNCTION_INFO_V1(fixeddecimal_round_int2);
Datum
fixeddecimal_round_int2(PG_FUNCTION_ARGS)
{
	float8		num = rint(FIXEDDECIMAL_TO_FLOAT8(PG_GETARG_INT64(0)));

	return DirectFunctionCall1(dtoi2, Float8GetDatum(num));
}

/*
 * numeric -> int8/int4/int2 casts: truncate towards zero and range-check, as
 * the former pg_catalog.intN(trunc(arg)) did.
 */
#define NUMERIC_TRUNC(arg) DirectFunctionCall2(numeric_trunc, (arg), Int32GetDatum(0))

PG_FUNCTION_INFO_V1(numeric_trunc_int8);
Datum
numeric_trunc_int8(PG_FUNCTION_ARGS)
{
	return DirectFunctionCall1(numeric_int8, NUMERIC_TRUNC(PG_GETARG_DATUM(0)));
}

PG_FUNCTION_INFO_V1(numeric_trunc_int4);
Datum
numeric_trunc_int4(PG_FUNCTION_ARGS)
{
	return DirectFunctionCall1(numeric_int4, NUMERIC_TRUNC(PG_GETARG_DATUM(0)));
}

PG_FUNCTION_INFO_V1(numeric_trunc_int2);
Datum
numeric_trunc_int2(PG_FUNCTION_ARGS)
{
	return DirectFunctionCall1(numeric_int2, NUMERIC_TRUNC(PG_GETARG_DATUM(0)));
}



PG_FUNCTION_INFO_V1(pltsql_text_name);
PG_FUNCTION_INFO_V1(pltsql_bpchar_name);

/* replace text_name() to handle t-sql identifier truncation */
Datum
pltsql_text_name(PG_FUNCTION_ARGS)
{
	text	   *s = PG_GETARG_TEXT_PP(0);
	Name		result;
	int			len;
	int 		saved_dialect = sql_dialect;

	len = VARSIZE_ANY_EXHDR(s);

	/* Truncate oversize input */
	if (len >= NAMEDATALEN)
	{
		if (cstr_to_name_hook)	/* to apply special truncation logic */
		{
			Name		n;

			PG_TRY();
			{
				/* T-SQL casting. follow T-SQL truncation rule */
				sql_dialect = SQL_DIALECT_TSQL;
				n = (*cstr_to_name_hook) (VARDATA_ANY(s), len);
			}
			PG_FINALLY();
			{
				sql_dialect = saved_dialect;
			}
			PG_END_TRY();

			PG_RETURN_NAME(n);
		}

		len = pg_mbcliplen(VARDATA_ANY(s), len, NAMEDATALEN - 1);
	}

	/* We use palloc0 here to ensure result is zero-padded */
	result = (Name) palloc0(NAMEDATALEN);
	memcpy(NameStr(*result), VARDATA_ANY(s), len);

	PG_RETURN_NAME(result);
}

/* replace bpchar_name() to handle t-sql identifier truncation */
Datum
pltsql_bpchar_name(PG_FUNCTION_ARGS)
{
	BpChar	   *s = PG_GETARG_BPCHAR_PP(0);
	char	   *s_data;
	Name		result;
	int			len;
	int 		saved_dialect = sql_dialect;

	len = VARSIZE_ANY_EXHDR(s);
	s_data = VARDATA_ANY(s);

	/* Truncate oversize input */
	if (len >= NAMEDATALEN)
	{
		if (cstr_to_name_hook)	/* to apply special truncation logic */
		{
			Name		n;

			/* Remove trailing blanks */
			while (len > 0)
			{
				if (s_data[len - 1] != ' ')
					break;
				len--;
			}

			PG_TRY();
			{
				/* T-SQL casting. follow T-SQL truncation rule */
				sql_dialect = SQL_DIALECT_TSQL;
				n = (*cstr_to_name_hook) (VARDATA_ANY(s), len);
			}
			PG_FINALLY();
			{
				sql_dialect = saved_dialect;
			}
			PG_END_TRY();
			
			PG_RETURN_NAME(n);
		}

		len = pg_mbcliplen(s_data, len, NAMEDATALEN - 1);
	}

	/* Remove trailing blanks */
	while (len > 0)
	{
		if (s_data[len - 1] != ' ')
			break;
		len--;
	}

	/* We use palloc0 here to ensure result is zero-padded */
	result = (Name) palloc0(NAMEDATALEN);
	memcpy(NameStr(*result), s_data, len);

	PG_RETURN_NAME(result);
}

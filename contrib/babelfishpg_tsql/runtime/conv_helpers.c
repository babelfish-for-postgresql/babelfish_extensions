/*-------------------------------------------------------------------------
 *
 * conv_helpers.c
 *	  CONVERT(..., [N][VAR]CHAR) helpers and money to string formatting.
 *
 * Style dependent date/time/float/binary formatting is still done by the
 * PL/pgSQL sys.babelfish_conv_to_varchar(text, anyelement, numeric, boolean).
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "catalog/namespace.h"
#include "catalog/pg_type.h"
#include "executor/executor.h"
#include "fmgr.h"
#include "mb/pg_wchar.h"
#include "nodes/makefuncs.h"
#include "nodes/params.h"
#include "optimizer/optimizer.h"
#include "parser/parse_coerce.h"
#include "parser/parse_collate.h"
#include "parser/parse_func.h"
#include "parser/parse_target.h"
#include "utils/builtins.h"
#include "utils/fmgrprotos.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/numeric.h"

#include "../src/pltsql.h"

PG_FUNCTION_INFO_V1(babelfish_conv_money_to_string);
PG_FUNCTION_INFO_V1(babelfish_conv_to_varchar_text);
PG_FUNCTION_INFO_V1(babelfish_conv_helper_to_varchar_text);
PG_FUNCTION_INFO_V1(babelfish_conv_helper_to_varchar);

/* typmods of NUMERIC(19,4) and NUMERIC(10,4) */
#define NUMERIC_TYPMOD(p, s)	((((p) << 16) | (s)) + VARHDRSZ)
#define MONEY_NUMERIC_TYPMOD		NUMERIC_TYPMOD(19, 4)
#define SMALLMONEY_NUMERIC_TYPMOD	NUMERIC_TYPMOD(10, 4)

#define CONV_MAX_PARAMS 4

/* Expression planned once per call site and evaluated on every call */
typedef struct ConvExpr
{
	bool		valid;
	ExprState  *state;
	ParamListInfo params;
} ConvExpr;

/* Per call site state, kept in fn_extra */
typedef struct ConvCache
{
	Oid			argtype;		/* type of the value being converted */
	Oid			fncollation;	/* input collation of the call */
	ExprContext *econtext;

	/* types tested by the CASE in sys.babelfish_conv_to_varchar */
	Oid			date_oid;
	Oid			time_oid;
	Oid			datetime_oid;
	Oid			float_oid;
	Oid			money_oid;
	Oid			smallmoney_oid;
	Oid			bytea_oid;
	Oid			varbinary_oid;
	Oid			binary_oid;

	ConvExpr	cast_to_varchar;	/* CAST(arg AS sys.VARCHAR) */
	ConvExpr	cast_to_numeric;	/* arg::numeric(19,4) or (10,4) */
	ConvExpr	text_to_varchar;	/* RETURN of a text value as sys.VARCHAR */
	ConvExpr	call_conv;		/* sys.babelfish_conv_to_varchar(...) */
	ConvExpr	call_try_conv;	/* sys.babelfish_try_conv_to_varchar(...) */
} ConvCache;

static text *conv_money_to_string_internal(text *p_datatype, Datum p_moneyval,
										   Numeric p_style);

/* Collation PL/pgSQL gives a variable of this type (plpgsql_build_datatype) */
static Oid
conv_var_collation(Oid type, Oid fncollation)
{
	Oid			typcoll = get_typcollation(type);

	if (!OidIsValid(typcoll))
		return InvalidOid;
	return OidIsValid(fncollation) ? fncollation : typcoll;
}

static Param *
conv_make_param(int paramid, Oid type, Oid collation)
{
	Param	   *p = makeNode(Param);

	p->paramkind = PARAM_EXTERN;
	p->paramid = paramid;
	p->paramtype = type;
	p->paramtypmod = -1;
	p->paramcollid = collation;
	p->location = -1;
	return p;
}

/* Plan and initialize expr, whose parameters have the given types */
static void
conv_expr_init(ConvExpr *ce, Node *expr, int nparams, const Oid *paramtypes)
{
	int			i;

	assign_expr_collations(NULL, expr);
	expr = (Node *) expression_planner((Expr *) expr);

	ce->params = makeParamList(nparams);
	ce->params->numParams = nparams;
	for (i = 0; i < nparams; i++)
	{
		ce->params->params[i].ptype = paramtypes[i];
		ce->params->params[i].pflags = PARAM_FLAG_CONST;
	}
	ce->state = ExecInitExprWithParams((Expr *) expr, ce->params);
	ce->valid = true;
}

/* Evaluate expr; the result is in per-tuple memory */
static Datum
conv_expr_eval(ConvCache *cache, ConvExpr *ce, const Datum *values,
			   const bool *nulls, bool *isnull)
{
	int			i;

	for (i = 0; i < ce->params->numParams; i++)
	{
		ce->params->params[i].value = values[i];
		ce->params->params[i].isnull = nulls[i];
	}
	cache->econtext->ecxt_param_list_info = ce->params;
	return ExecEvalExprSwitchContext(ce->state, cache->econtext, isnull);
}

/* Build an explicit CAST(param AS target), or an assignment cast */
static void
conv_init_cast(ConvExpr *ce, Oid srctype, Oid srccollation, Oid targettype,
			   int32 targettypmod, bool explicit_cast)
{
	Node	   *param = (Node *) conv_make_param(1, srctype, srccollation);
	Node	   *expr;

	expr = coerce_to_target_type(NULL, param, srctype,
								 targettype, targettypmod,
								 explicit_cast ? COERCION_EXPLICIT : COERCION_ASSIGNMENT,
								 explicit_cast ? COERCE_EXPLICIT_CAST : COERCE_IMPLICIT_CAST,
								 -1);
	if (expr == NULL)
	{
		if (explicit_cast)
			ereport(ERROR,
					(errcode(ERRCODE_CANNOT_COERCE),
					 errmsg("cannot cast type %s to %s",
							format_type_be(srctype),
							format_type_be(targettype))));

		/* PL/pgSQL falls back to I/O conversion for assignments */
		expr = (Node *) makeNode(CoerceViaIO);
		((CoerceViaIO *) expr)->arg = (Expr *) param;
		((CoerceViaIO *) expr)->resulttype = targettype;
		((CoerceViaIO *) expr)->resultcollid = InvalidOid;
		((CoerceViaIO *) expr)->coerceformat = COERCE_IMPLICIT_CAST;
		((CoerceViaIO *) expr)->location = -1;
	}

	if (explicit_cast && handle_type_and_collation_hook)
		handle_type_and_collation_hook(expr, targettype, InvalidOid);

	conv_expr_init(ce, expr, 1, &srctype);
}

/* Build a call of the PL/pgSQL function sys.<name>(argtypes) */
static void
conv_init_call(ConvExpr *ce, const char *name, int nargs,
			   const Oid *argtypes, const Oid *actualtypes, Oid fncollation)
{
	List	   *funcname = list_make2(makeString("sys"), makeString(pstrdup(name)));
	Oid			funcid = LookupFuncName(funcname, nargs, argtypes, false);
	List	   *args = NIL;
	FuncExpr   *call;
	int			i;

	for (i = 0; i < nargs; i++)
		args = lappend(args, conv_make_param(i + 1, actualtypes[i],
											 conv_var_collation(actualtypes[i], fncollation)));

	call = makeFuncExpr(funcid, get_func_rettype(funcid), args,
						InvalidOid, InvalidOid, COERCE_EXPLICIT_CALL);
	conv_expr_init(ce, (Node *) call, nargs, actualtypes);
}

static Oid
conv_regtype(const char *name)
{
	return DatumGetObjectId(DirectFunctionCall1(regtypein, CStringGetDatum(name)));
}

/* Get (creating if needed) the per call site cache */
static ConvCache *
conv_get_cache(FunctionCallInfo fcinfo, Oid argtype)
{
	ConvCache  *cache = (ConvCache *) fcinfo->flinfo->fn_extra;
	MemoryContext oldcxt;

	if (cache != NULL && cache->argtype == argtype &&
		cache->fncollation == PG_GET_COLLATION())
		return cache;

	oldcxt = MemoryContextSwitchTo(fcinfo->flinfo->fn_mcxt);

	cache = (ConvCache *) palloc0(sizeof(ConvCache));
	cache->argtype = argtype;
	cache->fncollation = PG_GET_COLLATION();
	cache->econtext = CreateStandaloneExprContext();

	/* resolved as the 'name'::regtype literals of the PL/pgSQL CASE */
	cache->date_oid = conv_regtype("date");
	cache->time_oid = conv_regtype("time");
	cache->datetime_oid = conv_regtype("sys.datetime");
	cache->float_oid = conv_regtype("float");
	cache->money_oid = conv_regtype("sys.money");
	cache->smallmoney_oid = conv_regtype("sys.smallmoney");
	cache->bytea_oid = conv_regtype("bytea");
	cache->varbinary_oid = conv_regtype("sys.varbinary");
	cache->binary_oid = conv_regtype("sys.binary");

	MemoryContextSwitchTo(oldcxt);

	fcinfo->flinfo->fn_extra = cache;
	return cache;
}

/* Initialize ce under the call site's memory context */
#define CONV_INIT(fcinfo, ce, init_call) \
	do { \
		if (!(ce)->valid) \
		{ \
			MemoryContext conv_oldcxt = MemoryContextSwitchTo((fcinfo)->flinfo->fn_mcxt); \
			init_call; \
			MemoryContextSwitchTo(conv_oldcxt); \
		} \
	} while (0)

/* Copy a varlena result to the caller's context and reset per-tuple memory */
static Datum
conv_finish(ConvCache *cache, Datum result, bool isnull, FunctionCallInfo fcinfo)
{
	if (!isnull)
		result = PointerGetDatum(PG_DETOAST_DATUM_COPY(result));
	ResetExprContext(cache->econtext);
	fcinfo->isnull = isnull;
	return isnull ? (Datum) 0 : result;
}

/* CAST(arg AS sys.VARCHAR) for an argument of type argtype */
static Datum
conv_cast_to_varchar(FunctionCallInfo fcinfo, ConvCache *cache, Datum arg, bool argnull)
{
	Datum		result;
	bool		isnull;

	CONV_INIT(fcinfo, &cache->cast_to_varchar,
			  conv_init_cast(&cache->cast_to_varchar, cache->argtype,
							 conv_var_collation(cache->argtype, cache->fncollation),
							 get_sys_varcharoid(), -1, true));
	result = conv_expr_eval(cache, &cache->cast_to_varchar, &arg, &argnull, &isnull);
	return conv_finish(cache, result, isnull, fcinfo);
}

/* money/smallmoney to sys.VARCHAR via babelfish_conv_money_to_string */
static Datum
conv_money_to_varchar(FunctionCallInfo fcinfo, ConvCache *cache, bool smallmoney,
					  bool default_style)
{
	Datum		arg = PG_GETARG_DATUM(1);
	bool		argnull = PG_ARGISNULL(1);
	Datum		num;
	bool		numnull;
	Numeric		style;
	text	   *str;
	Datum		textval;
	Datum		result;
	bool		isnull;

	CONV_INIT(fcinfo, &cache->cast_to_numeric,
			  conv_init_cast(&cache->cast_to_numeric, cache->argtype,
							 conv_var_collation(cache->argtype, cache->fncollation),
							 NUMERICOID,
							 smallmoney ? SMALLMONEY_NUMERIC_TYPMOD : MONEY_NUMERIC_TYPMOD,
							 true));
	num = conv_expr_eval(cache, &cache->cast_to_numeric, &arg, &argnull, &numnull);

	/* sys.babelfish_conv_money_to_string is RETURNS NULL ON NULL INPUT */
	if (PG_ARGISNULL(0) || numnull || (!default_style && PG_ARGISNULL(3)))
	{
		ResetExprContext(cache->econtext);
		PG_RETURN_NULL();
	}

	style = default_style ? int64_to_numeric(0) : PG_GETARG_NUMERIC(3);
	str = conv_money_to_string_internal(PG_GETARG_TEXT_PP(0), num, style);
	ResetExprContext(cache->econtext);

	CONV_INIT(fcinfo, &cache->text_to_varchar,
			  conv_init_cast(&cache->text_to_varchar, TEXTOID,
							 get_typcollation(TEXTOID),
							 get_sys_varcharoid(), -1, false));
	textval = PointerGetDatum(str);
	isnull = false;
	result = conv_expr_eval(cache, &cache->text_to_varchar, &textval, &isnull, &isnull);
	return conv_finish(cache, result, isnull, fcinfo);
}

/*
 * sys.babelfish_conv_helper_to_varchar(typename, arg anyelement, try, p_style,
 * p_style_specified): money and plain casts here, the rest in PL/pgSQL.
 */
Datum
babelfish_conv_helper_to_varchar(PG_FUNCTION_ARGS)
{
	Oid			argtype = get_fn_expr_argtype(fcinfo->flinfo, 1);
	ConvCache  *cache;
	bool		try = !PG_ARGISNULL(2) && PG_GETARG_BOOL(2);
	bool		style_null = PG_ARGISNULL(3);
	int16		style = 0;
	bool		default_style;

	if (!OidIsValid(argtype))
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("could not determine actual argument type for babelfish_conv_helper_to_varchar")));

	cache = conv_get_cache(fcinfo, argtype);

	if (!try)
	{
		/* v_style := floor(p_style)::SMALLINT, done before the type CASE */
		if (!style_null)
			style = DatumGetInt16(DirectFunctionCall1(numeric_int2,
													  DirectFunctionCall1(numeric_floor,
																		  PG_GETARG_DATUM(3))));

		if (argtype == cache->money_oid || argtype == cache->smallmoney_oid)
		{
			/* NOT p_style_specified AND v_style = -1 */
			default_style = !PG_ARGISNULL(4) && !PG_GETARG_BOOL(4) &&
				!style_null && style == -1;
			return conv_money_to_varchar(fcinfo, cache,
										 argtype == cache->smallmoney_oid,
										 default_style);
		}

		if (argtype != cache->date_oid &&
			argtype != cache->time_oid &&
			argtype != cache->datetime_oid &&
			argtype != cache->float_oid &&
			argtype != cache->bytea_oid &&
			argtype != cache->varbinary_oid &&
			argtype != cache->binary_oid)
			return conv_cast_to_varchar(fcinfo, cache, PG_GETARG_DATUM(1),
										PG_ARGISNULL(1));
	}

	/* TRY_CONVERT or style dependent type: call the PL/pgSQL function */
	{
		static const Oid declared[4] = {TEXTOID, ANYELEMENTOID, NUMERICOID, BOOLOID};
		/* helper argument passed as each callee argument */
		static const int argno[4] = {0, 1, 3, 4};
		ConvExpr   *ce = try ? &cache->call_try_conv : &cache->call_conv;
		Oid			actual[4];
		Datum		values[4];
		bool		nulls[4];
		Datum		result;
		bool		isnull;
		int			i;

		actual[0] = TEXTOID;
		actual[1] = argtype;
		actual[2] = NUMERICOID;
		actual[3] = BOOLOID;
		for (i = 0; i < 4; i++)
		{
			nulls[i] = PG_ARGISNULL(argno[i]);
			values[i] = nulls[i] ? (Datum) 0 : PG_GETARG_DATUM(argno[i]);
		}

		CONV_INIT(fcinfo, ce,
				  conv_init_call(ce,
								 try ? "babelfish_try_conv_to_varchar" : "babelfish_conv_to_varchar",
								 4, declared, actual, cache->fncollation));
		result = conv_expr_eval(cache, ce, values, nulls, &isnull);
		return conv_finish(cache, result, isnull, fcinfo);
	}
}

/*
 * sys.babelfish_conv_helper_to_varchar(typename TEXT, arg TEXT, try BOOL,
 *		p_style NUMERIC DEFAULT -1, p_style_specified BOOLEAN DEFAULT FALSE)
 */
Datum
babelfish_conv_helper_to_varchar_text(PG_FUNCTION_ARGS)
{
	ConvCache  *cache = conv_get_cache(fcinfo, TEXTOID);
	bool		try = !PG_ARGISNULL(2) && PG_GETARG_BOOL(2);

	if (!try)
		/* sys.babelfish_conv_to_varchar(typename, arg, p_style): a plain cast */
		return conv_cast_to_varchar(fcinfo, cache, PG_GETARG_DATUM(1), PG_ARGISNULL(1));

	/* sys.babelfish_try_conv_to_varchar(typename, arg, p_style) */
	{
		static const Oid types[3] = {TEXTOID, TEXTOID, NUMERICOID};
		Datum		values[3];
		bool		nulls[3];
		Datum		result;
		bool		isnull;

		nulls[0] = PG_ARGISNULL(0);
		values[0] = nulls[0] ? (Datum) 0 : PG_GETARG_DATUM(0);
		nulls[1] = PG_ARGISNULL(1);
		values[1] = nulls[1] ? (Datum) 0 : PG_GETARG_DATUM(1);
		nulls[2] = PG_ARGISNULL(3);
		values[2] = nulls[2] ? (Datum) 0 : PG_GETARG_DATUM(3);

		CONV_INIT(fcinfo, &cache->call_try_conv,
				  conv_init_call(&cache->call_try_conv, "babelfish_try_conv_to_varchar",
								 3, types, types, cache->fncollation));
		result = conv_expr_eval(cache, &cache->call_try_conv, values, nulls, &isnull);
		return conv_finish(cache, result, isnull, fcinfo);
	}
}

/*
 * sys.babelfish_conv_to_varchar(typename TEXT, arg TEXT, p_style NUMERIC DEFAULT -1)
 *
 * RETURN CAST(arg AS sys.VARCHAR)
 */
Datum
babelfish_conv_to_varchar_text(PG_FUNCTION_ARGS)
{
	ConvCache  *cache = conv_get_cache(fcinfo, TEXTOID);

	return conv_cast_to_varchar(fcinfo, cache, PG_GETARG_DATUM(1), PG_ARGISNULL(1));
}

/* First "(digits)" or "(MAX)" in p_datatype, or NULL */
static char *
conv_varchar_length(const char *datatype)
{
	const char *p;

	for (p = datatype; *p; p++)
	{
		const char *q;

		if (*p != '(')
			continue;
		q = p + 1;
		while (*q >= '0' && *q <= '9')
			q++;
		if (q > p + 1 && *q == ')')
			return pnstrdup(p + 1, q - (p + 1));
		if (strncmp(p + 1, "MAX)", 4) == 0)
			return pstrdup("MAX");
	}
	return NULL;
}

/* lower(p_datatype) LIKE '%varchar%(%' OR lower(p_datatype) LIKE '%char%(%' */
static bool
conv_is_sized_char_type(const char *datatype)
{
	char	   *lower = pstrdup(datatype);
	char	   *p;
	bool		result;

	for (p = lower; *p; p++)
		*p = pg_ascii_tolower((unsigned char) *p);
	p = strstr(lower, "char");
	result = (p != NULL && strchr(p + 4, '(') != NULL);
	pfree(lower);
	return result;
}

/* Body of sys.babelfish_conv_money_to_string */
static text *
conv_money_to_string_internal(text *p_datatype, Datum p_moneyval, Numeric p_style)
{
	Datum		moneyval;
	Datum		moneysign;
	Datum		moneyabs;
	bool		moneyneg;
	int16		style;
	int			digits;
	int			decimal_digits = 0;
	bool		decimal_digits_null;
	int			integral_digits;
	char	   *format;
	char	   *result;
	char	   *datatype;

	/* DECLARE: NUMERIC(19,4) variables */
	moneyval = DirectFunctionCall2(numeric, p_moneyval,
								   Int32GetDatum(MONEY_NUMERIC_TYPMOD));
	moneysign = DirectFunctionCall2(numeric,
									DirectFunctionCall1(numeric_sign, moneyval),
									Int32GetDatum(MONEY_NUMERIC_TYPMOD));
	moneyabs = DirectFunctionCall2(numeric,
								   DirectFunctionCall1(numeric_abs, moneyval),
								   Int32GetDatum(MONEY_NUMERIC_TYPMOD));

	/* v_style := floor(p_style)::SMALLINT */
	style = DatumGetInt16(DirectFunctionCall1(numeric_int2,
											  DirectFunctionCall1(numeric_floor,
																  NumericGetDatum(p_style))));

	/* v_digits := length(v_moneyabs::TEXT) */
	digits = pg_mbstrlen(DatumGetCString(DirectFunctionCall1(numeric_out, moneyabs)));

	/* v_decimal_digits := scale(v_moneyabs); NULL for NaN and infinity */
	decimal_digits_null = numeric_is_nan(DatumGetNumeric(moneyabs)) ||
		numeric_is_inf(DatumGetNumeric(moneyabs));
	if (!decimal_digits_null)
		decimal_digits = DatumGetInt32(DirectFunctionCall1(numeric_scale, moneyabs));

	/* IF (scale(p_style) > 0) */
	if (!numeric_is_nan(p_style) && !numeric_is_inf(p_style) &&
		DatumGetInt32(DirectFunctionCall1(numeric_scale, NumericGetDatum(p_style))) > 0)
		ereport(ERROR,
				(errcode(ERRCODE_RAISE_EXCEPTION),
				 errmsg("Argument data type numeric is invalid for argument 3 of convert function."),
				 errdetail("Use of incorrect \"style\" parameter value during conversion process."),
				 errhint("Change \"style\" parameter to the proper value and try again.")));

	if (!decimal_digits_null && decimal_digits > 0)
		integral_digits = digits - decimal_digits - 1;
	else
		integral_digits = digits;

	if (style == 0 || style == 2 || style == 126)
	{
		/* (pow(10, v_integral_digits) - 10)::TEXT || 'D99' or 'D9999' */
		Datum		pow10 = DirectFunctionCall2(dpow, Float8GetDatum(10.0),
												Float8GetDatum((float8) integral_digits));
		Datum		digitmask = DirectFunctionCall2(float8mi, pow10, Float8GetDatum(10.0));

		format = psprintf("%s%s", DatumGetCString(DirectFunctionCall1(float8out, digitmask)),
						  style == 0 ? "D99" : "D9999");
	}
	else
		format = pstrdup("999,999,999,999,990.99");

	/* pg_catalog.btrim(to_char(v_moneyval, v_format)), v_format COLLATE "C" */
	result = TextDatumGetCString(DirectFunctionCall1(btrim1,
													 DirectFunctionCall2Coll(numeric_to_char,
																			 C_COLLATION_OID,
																			 moneyval,
																			 CStringGetTextDatum(format))));

	/* Fix the sign */
	moneyneg = DatumGetBool(DirectFunctionCall2(numeric_eq, moneysign,
												NumericGetDatum(int64_to_numeric(-1))));
	if (moneyneg && result[0] != '-')
		result = psprintf("-%s", result);
	else if (!moneyneg && result[0] == '-')
	{
		/* pg_catalog.ltrim(v_result, '-') */
		while (*result == '-')
			result++;
	}

	/* check the result fits the requested [n][var]char length */
	datatype = text_to_cstring(p_datatype);
	if (conv_is_sized_char_type(datatype))
	{
		char	   *varchar_length = conv_varchar_length(datatype);

		if (varchar_length != NULL && strcmp(varchar_length, "MAX") != 0 &&
			pg_mbstrlen(result) > DatumGetInt16(DirectFunctionCall1(int2in,
																	CStringGetDatum(varchar_length))))
			ereport(ERROR,
					(errcode(ERRCODE_RAISE_EXCEPTION),
					 errmsg("There is insufficient result space to convert a money value to varchar."),
					 errdetail("The converted money value exceeds the specified varchar length."),
					 errhint("Use a larger varchar size or a different conversion style.")));
	}

	return cstring_to_text(result);
}

/*
 * sys.babelfish_conv_money_to_string(p_datatype TEXT, p_moneyval NUMERIC,
 *		p_style NUMERIC DEFAULT 0)
 */
Datum
babelfish_conv_money_to_string(PG_FUNCTION_ARGS)
{
	PG_RETURN_TEXT_P(conv_money_to_string_internal(PG_GETARG_TEXT_PP(0),
												   PG_GETARG_DATUM(1),
												   PG_GETARG_NUMERIC(2)));
}

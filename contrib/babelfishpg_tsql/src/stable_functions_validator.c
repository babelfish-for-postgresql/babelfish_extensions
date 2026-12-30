/*-------------------------------------------------------------------------
 *
 * stable_functions_validator.c
 *	  Argument-dependent validators for whitelisted STABLE functions.
 *
 * Validators in this file must fail closed when a call argument cannot be
 * identified or reduced to the form required for deterministic evaluation.
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include "catalog/namespace.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "funcapi.h"
#include "nodes/nodeFuncs.h"
#include "optimizer/optimizer.h"
#include "utils/fmgrprotos.h"
#include "utils/lsyscache.h"
#include "utils/numeric.h"
#include "utils/syscache.h"

#include "stable_functions_validator.h"

/* Resolve a type in the requested schema without retaining its OID. */
static Oid
get_validator_type_oid(const char *nspname, const char *typname)
{
	Oid			nspoid = get_namespace_oid(nspname, true);

	if (!OidIsValid(nspoid))
		return InvalidOid;

	return GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
						   CStringGetDatum(typname),
						   ObjectIdGetDatum(nspoid));
}

/*
 * Return the FuncExpr input position for a named parameter.  OUT and TABLE
 * parameters have no corresponding FuncExpr argument and are not counted.
 */
static int
find_input_arg_position(HeapTuple procTup, const char *argname)
{
	Form_pg_proc proc = (Form_pg_proc) GETSTRUCT(procTup);
	Oid		   *argtypes;
	char	  **argnames;
	char	   *argmodes;
	int			nargs;
	int			input_pos = 0;

	if (OidIsValid(proc->provariadic))
		return -1;

	nargs = get_func_arg_info(procTup, &argtypes, &argnames, &argmodes);
	if (argnames == NULL)
		return -1;

	for (int i = 0; i < nargs; i++)
	{
		char		mode = argmodes == NULL ? PROARGMODE_IN : argmodes[i];

		if (mode == PROARGMODE_OUT || mode == PROARGMODE_TABLE)
			continue;

		if (argnames[i] != NULL && strcmp(argnames[i], argname) == 0)
			return input_pos;

		input_pos++;
	}

	return -1;
}

/* Return the call expression for a named input argument, or NULL. */
static Node *
get_func_arg(HeapTuple procTup, FuncExpr *f, const char *argname)
{
	int			pos;

	if (f == NULL || argname == NULL)
		return NULL;

	pos = find_input_arg_position(procTup, argname);
	if (pos < 0 || list_length(f->args) <= pos)
		return NULL;

	return (Node *) list_nth(f->args, pos);
}

/*
 * T-SQL restricts deterministic temporal-to-character CONVERT calls to
 * constant styles 20, 21, and styles greater than 100 other than 106, 107,
 * 109, and 113.  Other source types do not need an explicit style.
 */
bool
validate_convert_to_varchar(HeapTuple procTup, FuncExpr *f)
{
	static const char *temporal_type_names[] = {
		"datetime", "datetime2", "datetimeoffset", "smalldatetime"
	};
	Node	   *source_arg;
	Node	   *style_arg;
	Node	   *folded_style;
	Node	   *style_node;
	Node	   *style_specified_arg;
	Const	   *style_const;
	Const	   *style_specified_const;
	Oid			source_type;
	bool		temporal = false;
	int32		style;
	bool		conversion_error = false;

	source_arg = get_func_arg(procTup, f, "arg");
	if (source_arg == NULL)
		return false;

	source_type = getBaseType(exprType(source_arg));
	if (source_type == DATEOID || source_type == TIMEOID)
		temporal = true;
	else
	{
		for (int i = 0; i < lengthof(temporal_type_names); i++)
		{
			Oid			temporal_type;

			temporal_type = get_validator_type_oid("sys",
												   temporal_type_names[i]);
			if (source_type == temporal_type)
			{
				temporal = true;
				break;
			}
		}
	}

	if (!temporal)
		return true;

	style_specified_arg = get_func_arg(procTup, f, "p_style_specified");
	if (style_specified_arg == NULL || !IsA(style_specified_arg, Const))
		return false;

	style_specified_const = (Const *) style_specified_arg;
	if (style_specified_const->constisnull ||
		!DatumGetBool(style_specified_const->constvalue))
		return false;

	style_arg = get_func_arg(procTup, f, "p_style");
	if (style_arg == NULL)
		return false;

	style_node = strip_implicit_coercions(style_arg);
	if (!IsA(style_node, Const))
		return false;

	/* Fold only the implicit cast around the already-verified literal. */
	folded_style = eval_const_expressions(NULL, style_arg);
	if (!IsA(folded_style, Const))
		return false;

	style_const = (Const *) folded_style;
	if (style_const->constisnull || style_const->consttype != NUMERICOID)
		return false;

	/* Reject out-of-range NUMERIC styles without throwing an error. */
	style = numeric_int4_opt_error(
								   DatumGetNumeric(DirectFunctionCall1(numeric_floor,
															   style_const->constvalue)),
								   &conversion_error);
	if (conversion_error)
		return false;

	return (style == 20 || style == 21 ||
			(style > 100 && style != 106 && style != 107 &&
			 style != 109 && style != 113));
}

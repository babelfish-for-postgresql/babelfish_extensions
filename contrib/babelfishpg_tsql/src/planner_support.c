/*-------------------------------------------------------------------------
 *
 * planner_support.c
 *	  Planner support functions for babelfishpg_tsql functions.
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "access/heapam.h"
#include "access/htup_details.h"
#include "access/skey.h"
#include "access/stratnum.h"
#include "access/table.h"
#include "access/tableam.h"
#include "catalog/namespace.h"
#include "catalog/pg_statistic.h"
#include "fmgr.h"
#include "nodes/makefuncs.h"
#include "nodes/supportnodes.h"
#include "optimizer/clauses.h"
#include "optimizer/optimizer.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/lsyscache.h"
#include "utils/rel.h"
#include "utils/selfuncs.h"

#include "catalog.h"
#include "pltsql.h"
#include "session.h"

/* number of existing schemas registered for the database */
static int
count_db_namespaces(int16 dbid)
{
	Relation	rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	ScanKeyData key;
	int			count = 0;

	rel = table_open(namespace_ext_oid, AccessShareLock);
	ScanKeyInit(&key, Anum_namespace_ext_dbid,
				BTEqualStrategyNumber, F_INT2EQ, Int16GetDatum(dbid));
	scan = table_beginscan_catalog(rel, 1, &key);
	while (HeapTupleIsValid(tuple = heap_getnext(scan, ForwardScanDirection)))
	{
		bool		isnull;
		Datum		name;

		name = heap_getattr(tuple, Anum_namespace_ext_namespace,
							RelationGetDescr(rel), &isnull);
		if (!isnull && OidIsValid(get_namespace_oid(NameStr(*DatumGetName(name)), true)))
			count++;
	}
	table_endscan(scan);
	table_close(rel, AccessShareLock);
	return count;
}

/*
 * Share of rows whose schema column value is a schema of the database:
 * the MCV frequencies of matching schemas, plus, for schemas of the database
 * that are not in the MCV list, an equal share of the remaining rows.  This
 * assumes every schema of the database holds rows of the column, so schemas
 * with no rows make the estimate high.
 */
static Selectivity
current_db_namespace_selectivity(PlannerInfo *root, Node *arg, int varRelid)
{
	VariableStatData vardata;
	int16		dbid = get_effective_db_id();
	int			ndbns;
	bool		isdefault;
	double		nd;
	Selectivity selec;

	if (!DbidIsValid(dbid))
		return 0.0;

	ndbns = count_db_namespaces(dbid);
	examine_variable(root, arg, varRelid, &vardata);
	nd = get_variable_numdistinct(&vardata, &isdefault);

	if (HeapTupleIsValid(vardata.statsTuple) &&
		statistic_proc_security_check(&vardata, F_OIDEQ))
	{
		Form_pg_statistic stats = (Form_pg_statistic) GETSTRUCT(vardata.statsTuple);
		AttStatsSlot sslot;
		double		mcv_match = 0.0;
		double		mcv_total = 0.0;
		int			nmcv = 0;
		int			nmatch = 0;

		if (get_attstatsslot(&sslot, vardata.statsTuple, STATISTIC_KIND_MCV,
							 InvalidOid, ATTSTATSSLOT_VALUES | ATTSTATSSLOT_NUMBERS))
		{
			nmcv = sslot.nvalues;
			for (int i = 0; i < sslot.nvalues; i++)
			{
				mcv_total += sslot.numbers[i];
				if (is_schema_from_db(DatumGetObjectId(sslot.values[i]), dbid))
				{
					mcv_match += sslot.numbers[i];
					nmatch++;
				}
			}
			free_attstatsslot(&sslot);
		}

		selec = mcv_match;
		if (ndbns > nmatch && nd > nmcv)
		{
			double		other = 1.0 - stats->stanullfrac - mcv_total;

			selec += Max(other, 0.0) * Min(1.0, (ndbns - nmatch) / (nd - nmcv));
		}
	}
	else
		selec = (double) ndbns / Max(nd, (double) ndbns);

	ReleaseVariableStats(vardata);
	CLAMP_PROBABILITY(selec);
	return selec;
}

/*
 * is_current_db_namespace_support(internal)
 *
 * Planner support function of sys.is_current_db_namespace(oid).  It answers
 * SupportRequestSelectivity for a restriction clause and returns NULL for
 * every other request.
 */
PG_FUNCTION_INFO_V1(is_current_db_namespace_support);
Datum
is_current_db_namespace_support(PG_FUNCTION_ARGS)
{
	Node	   *rawreq = (Node *) PG_GETARG_POINTER(0);

	if (IsA(rawreq, SupportRequestSelectivity))
	{
		SupportRequestSelectivity *req = (SupportRequestSelectivity *) rawreq;

		if (req->is_join || list_length(req->args) != 1)
			PG_RETURN_POINTER(NULL);

		req->selectivity = current_db_namespace_selectivity(req->root,
															linitial(req->args),
															req->varRelid);
		PG_RETURN_POINTER(req);
	}

	PG_RETURN_POINTER(NULL);
}

/*
 * babelfish_datepart_support(internal)
 *
 * Planner support function of sys.year, sys.month and sys.day.  It replaces
 * the call with a direct call of the C function sys.datepart_internal(), so
 * that no SQL or PL/pgSQL function runs for each row.
 */
PG_FUNCTION_INFO_V1(babelfish_datepart_support);

Datum
babelfish_datepart_support(PG_FUNCTION_ARGS)
{
	SupportRequestSimplify *req = (SupportRequestSimplify *) PG_GETARG_POINTER(0);
	List	   *funcname = list_make2(makeString("sys"), makeString("datepart_internal"));
	Oid			argtypes[3] = {TEXTOID, InvalidOid, INT4OID};
	Oid			funcid;
	Node	   *arg;
	Node	   *tzarg;
	bool		is_datetimeoffset;

	if (!IsA(req, SupportRequestSimplify) || list_length(req->fcall->args) != 1)
		PG_RETURN_POINTER(NULL);

	/* sys.datepart_internal(text, <argument type>, int4) */
	arg = (Node *) linitial(req->fcall->args);
	argtypes[1] = exprType(arg);
	is_datetimeoffset = (*common_utility_plugin_ptr->is_tsql_datetimeoffset_datatype) (argtypes[1]);
	funcid = LookupFuncName(funcname, 3, argtypes, true);
	if (!OidIsValid(funcid) && get_typtype(argtypes[1]) == TYPTYPE_DOMAIN)
	{
		argtypes[1] = getBaseType(argtypes[1]);
		funcid = LookupFuncName(funcname, 3, argtypes, true);
		arg = (Node *) makeRelabelType((Expr *) arg, argtypes[1], -1, exprCollation(arg),
									   COERCE_IMPLICIT_CAST);
	}
	if (!OidIsValid(funcid))
		PG_RETURN_POINTER(NULL);

	/* sys.datepart() passes the offset for datetimeoffset, not for a domain over it */
	if (is_datetimeoffset)
	{
		Oid			tzfuncid = LookupFuncName(list_make2(makeString("sys"),
														 makeString("babelfish_get_datetimeoffset_tzoffset")),
											  1, &argtypes[1], true);

		/* The argument is used twice, so it must give the same value twice */
		if (!OidIsValid(tzfuncid) || contain_volatile_functions(arg) || contain_subplans(arg))
			PG_RETURN_POINTER(NULL);

		/* sys.babelfish_get_datetimeoffset_tzoffset(arg)::int4 */
		tzarg = (Node *) makeFuncExpr(tzfuncid, INT2OID, list_make1(copyObject(arg)),
									  InvalidOid, InvalidOid, COERCE_EXPLICIT_CALL);
		tzarg = (Node *) makeFuncExpr(F_INT4_INT2, INT4OID, list_make1(tzarg),
									  InvalidOid, InvalidOid, COERCE_EXPLICIT_CAST);
	}
	else
		tzarg = (Node *) makeConst(INT4OID, -1, InvalidOid, sizeof(int32),
								   Int32GetDatum(0), false, true);

	/* The name of the function is the name of the datepart */
	PG_RETURN_POINTER(makeFuncExpr(funcid, INT4OID,
								   list_make3(makeConst(TEXTOID, -1, DEFAULT_COLLATION_OID, -1,
														CStringGetTextDatum(get_func_name(req->fcall->funcid)),
														false, false),
											  arg, tzarg),
								   InvalidOid, DEFAULT_COLLATION_OID, COERCE_EXPLICIT_CALL));
}

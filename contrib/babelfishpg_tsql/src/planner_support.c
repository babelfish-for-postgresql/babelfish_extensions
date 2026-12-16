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
#include "nodes/supportnodes.h"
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

/*-------------------------------------------------------------------------
 *
 * pltsql_identity.c		- Identity for PL/tsql
 *
 * IDENTIFICATION
 *	  contrib/pgtsql/src/pltsql_identity.c
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "fmgr.h"
#include "miscadmin.h"

#include "access/relation.h"
#include "access/tupdesc.h"
#include "catalog/dependency.h"
#include "catalog/namespace.h"
#include "catalog/pg_sequence.h"
#include "commands/defrem.h"
#include "commands/sequence.h"
#include "parser/analyze.h"
#include "parser/parse_relation.h"
#include "parser/parser.h"
#include "utils/acl.h"
#include "utils/builtins.h"
#include "utils/rel.h"
#include "utils/relcache.h"
#include "utils/lsyscache.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "utils/syscache.h"

#include "catalog.h"
#include "multidb.h"
#include "pltsql.h"
#include "pltsql-2.h"
#include "session.h"

typedef struct SeqTableIdentityData
{
	Oid			relid;			/* pg_class OID of this sequence (hash key) */
	bool		last_identity_valid;	/* check value validity */
	int64		last_identity;	/* sequence identity value */
} SeqTableIdentityData;

typedef struct ScopeIdentityStack
{
	struct ScopeIdentityStack *prev;	/* previous stack item if any */
	int			nest_level;		/* nesting depth at which we made entry */
	SeqTableIdentityData last_used_seq_identity_in_scope;	/* current scope
															 * identity value */
} ScopeIdentityStack;

/*
 * By default, it is set to false.  This is set to true only when we want setval
 * to set the max/min(current identity value, new identity value to be inserted.
 */
bool		pltsql_setval_identity_mode = false;

static HTAB *seqhashtabidentity = NULL;

static SeqTableIdentityData *last_used_seq_identity = NULL;

Oid	get_table_identity(Oid tableOid);

static ScopeIdentityStack *last_used_scope_seq_identity = NULL;
static int	PltsqlScopeIdentityNestLevel = 0;
static void update_scope_identity_stack(SeqTableIdentityData *elm);

PG_FUNCTION_INFO_V1(get_identity_param);

/*
 * Given a table name with an identity column and a sequence option name,
 * fetch the identity sequence parameter value. Return NULL on error.
 */
Datum
get_identity_param(PG_FUNCTION_ARGS)
{
	text	   *tablename = PG_GETARG_TEXT_PP(0);
	text	   *optionname = PG_GETARG_TEXT_PP(1);
	int			prev_sql_dialect = sql_dialect;

	sql_dialect = SQL_DIALECT_TSQL;

	PG_TRY();
	{
		RangeVar   *tablerv;
		Oid			tableOid;
		Oid			seqid;
		List	   *seq_options;
		ListCell   *seq_lc;
		char	   *cur_db_name;
		const char *table = text_to_cstring(tablename);
		const char *option = text_to_cstring(optionname);

		tablerv = pltsqlMakeRangeVarFromName(table);
		cur_db_name = get_cur_db_name();

		if (tablerv->schemaname && cur_db_name)
			tablerv->schemaname = get_physical_schema_name(cur_db_name,
														   tablerv->schemaname);

		/* Look up table name. Can't lock it - we might not have privileges. */
		tableOid = RangeVarGetRelid(tablerv, NoLock, false);

		/* Check permissions */
		if (pg_class_aclcheck(tableOid, GetUserId(), ACL_SELECT | ACL_USAGE) != ACLCHECK_OK)
		{
			sql_dialect = prev_sql_dialect;
			PG_RETURN_NULL();
		}

		seqid = get_table_identity(tableOid);
		seq_options = sequence_options(seqid);

		foreach(seq_lc, seq_options)
		{
			DefElem    *defel = (DefElem *) lfirst(seq_lc);

			if (strcmp(defel->defname, option) == 0)
			{
				sql_dialect = prev_sql_dialect;
				PG_RETURN_INT64(defGetInt64(defel));
			}
		}
	}
	PG_CATCH();
	{
		FlushErrorState();
	}
	PG_END_TRY();

	sql_dialect = prev_sql_dialect;

	PG_RETURN_NULL();
}

PG_FUNCTION_INFO_V1(get_identity_current);

/*
 * Given a table name with an identity column, fetch the last identity sequence
 * value stored in the pg_sequences catalog. If not set, return the seed value
 * instead. Return NULL on error.
 */
Datum
get_identity_current(PG_FUNCTION_ARGS)
{
	text	   *tablename = PG_GETARG_TEXT_PP(0);
	const char *table = text_to_cstring(tablename);
	RangeVar   *tablerv;
	Oid			tableOid;
	Oid			seqid = InvalidOid;
	List	   *seq_options;
	ListCell   *seq_lc;
	int			prev_sql_dialect = sql_dialect;
	char	   *cur_db_name;

	sql_dialect = SQL_DIALECT_TSQL;

	PG_TRY();
	{
		tablerv = pltsqlMakeRangeVarFromName(table);
		cur_db_name = get_cur_db_name();

		if (tablerv->schemaname && cur_db_name)
			tablerv->schemaname = get_physical_schema_name(cur_db_name,
														   tablerv->schemaname);

		/* Look up table name. Can't lock it - we might not have privileges. */
		tableOid = RangeVarGetRelid(tablerv, NoLock, false);

		/* Check permissions */
		if (pg_class_aclcheck(tableOid, GetUserId(), ACL_SELECT | ACL_USAGE) != ACLCHECK_OK)
		{
			sql_dialect = prev_sql_dialect;
			PG_RETURN_NULL();
		}

		seqid = get_table_identity(tableOid);

		PG_TRY(2);
		{
			/* Check the tuple directly. Catch error if NULL */
			sql_dialect = prev_sql_dialect;
			return DirectFunctionCall1(pg_sequence_last_value,
									   ObjectIdGetDatum(seqid));
		}
		PG_CATCH(2);
		{
			FlushErrorState();
			sql_dialect = SQL_DIALECT_TSQL;
		}
		PG_END_TRY(2);

		/* If the relation exists, return the seed */
		if (seqid != InvalidOid)
		{
			seq_options = sequence_options(seqid);

			foreach(seq_lc, seq_options)
			{
				DefElem    *defel = (DefElem *) lfirst(seq_lc);

				if (strcmp(defel->defname, "start") == 0)
				{
					sql_dialect = prev_sql_dialect;
					PG_RETURN_INT64(defGetInt64(defel));
				}
			}
		}
	}
	PG_CATCH();
	{
		FlushErrorState();
	}
	PG_END_TRY();

	sql_dialect = prev_sql_dialect;

	PG_RETURN_NULL();
}

/*
 * Get the table's identity sequence OID.
 */
Oid
get_table_identity(Oid tableOid)
{
	Relation	rel;
	TupleDesc	tupdesc;
	AttrNumber	attnum;
	Oid			seqid = InvalidOid;

	rel = RelationIdGetRelation(tableOid);
	tupdesc = RelationGetDescr(rel);

	for (attnum = 0; attnum < tupdesc->natts; attnum++)
	{
		Form_pg_attribute attr = TupleDescAttr(tupdesc, attnum);

		if (attr->attidentity)
		{
			seqid = getIdentitySequence(rel, attnum + 1, false);
			break;
		}
	}

	RelationClose(rel);

	return seqid;
}

/*
 * Set the last identity value and update last_used_seq.
 */
void
pltsql_update_last_identity(Oid seqid, int64 val)
{
	SeqTableIdentityData *elm;
	bool		found;

	if (seqhashtabidentity == NULL)
	{
		HASHCTL		ctl;

		memset(&ctl, 0, sizeof(ctl));
		ctl.keysize = sizeof(Oid);
		ctl.entrysize = sizeof(SeqTableIdentityData);

		seqhashtabidentity = hash_create("Sequence values",
										 16,
										 &ctl,
										 HASH_ELEM | HASH_BLOBS);
	}

	/* Find or create an entry */
	elm = (SeqTableIdentityData *) hash_search(seqhashtabidentity,
											   &seqid,
											   HASH_ENTER,
											   &found);

	elm->last_identity_valid = true;
	elm->last_identity = val;

	last_used_seq_identity = elm;

	/* Also update the scope identity */
	update_scope_identity_stack(elm);
}

int64
last_identity_value(void)
{
	/* Check if set and exists */
	if (last_used_seq_identity == NULL ||
		!SearchSysCacheExists1(RELOID,
							   ObjectIdGetDatum(last_used_seq_identity->relid)))
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("last identity not yet defined in this session")));

	if (!last_used_seq_identity->last_identity_valid)
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("last identity not valid")));

	return last_used_seq_identity->last_identity;
}

int64
last_scope_identity_value(void)
{
	SeqTableIdentityData *curr_seq_identity = NULL;

	/*
	 * scope_identity is not defined or defined but it is not on the same
	 * level as the current scope
	 */
	if (last_used_scope_seq_identity == NULL ||
		last_used_scope_seq_identity->nest_level != PltsqlScopeIdentityNestLevel)
	{
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("last scope identity not yet defined in this session")));
	}

	/* Check the current identity in the scope */
	curr_seq_identity = &last_used_scope_seq_identity->last_used_seq_identity_in_scope;
	if (!curr_seq_identity->relid ||
		!SearchSysCacheExists1(RELOID, ObjectIdGetDatum(curr_seq_identity->relid)))
	{
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("last scope identity not yet defined in this session")));
	}

	if (!curr_seq_identity->last_identity_valid)
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("last identity not valid")));

	/* There better be a Global last_used_seq_identity */
	Assert(last_used_seq_identity && last_used_seq_identity->last_identity);

	return curr_seq_identity->last_identity;
}

void
pltsql_nextval_identity(Oid seqid, int64 val)
{
	if (prev_pltsql_nextval_hook)
		prev_pltsql_nextval_hook(seqid, val);

	if (sql_dialect == SQL_DIALECT_TSQL)
		pltsql_update_last_identity(seqid, val);
}

void
pltsql_resetcache_identity()
{
	if (prev_pltsql_resetcache_hook)
		prev_pltsql_resetcache_hook();

	if (seqhashtabidentity)
	{
		hash_destroy(seqhashtabidentity);
		seqhashtabidentity = NULL;
	}

	last_used_seq_identity = NULL;

	while (last_used_scope_seq_identity)
	{
		ScopeIdentityStack *prev = last_used_scope_seq_identity->prev;

		pfree(last_used_scope_seq_identity);

		last_used_scope_seq_identity = prev;
	}
	Assert(last_used_scope_seq_identity == NULL);

}

/*
 * BABELFISH: In T-SQL, with identity_insert=on, sequence value is set as
 * max(value to be inserted, last used sequence value) when increment is
 * positive. Min value is set with a negative increment.
 * We need to calculate the max/min and set the value without releasing
 * the lock so that other backends can't overwrite the value concurrently.
 */
int64
pltsql_setval_identity(Oid seqid, int64 val, int64 last_val)
{
	if (sql_dialect == SQL_DIALECT_TSQL && pltsql_setval_identity_mode)
	{
		ListCell   *seq_lc;
		List	   *seq_options;
		int64		seq_incr = 0;

		seq_options = sequence_options(seqid);

		foreach(seq_lc, seq_options)
		{
			DefElem    *defel = (DefElem *) lfirst(seq_lc);

			if (strcmp(defel->defname, "increment") == 0)
				seq_incr = defGetInt64(defel);

		}

		if (seq_incr > 0)
			val = val > last_val ? val : last_val;
		else
			val = val < last_val ? val : last_val;
	}

	return val;
}


static void
update_scope_identity_stack(SeqTableIdentityData *elm)
{
	ScopeIdentityStack *scope_identity = NULL;

	/*
	 * If current elm is in the same scope (same nest_level) as the current
	 * top element in the stack, then update the top element to point to elm.
	 * Otherwise, push elm to the stack and make it the new scope identity
	 * value in the new scope.
	 */
	if (last_used_scope_seq_identity && last_used_scope_seq_identity->nest_level == PltsqlScopeIdentityNestLevel)
	{
		/* Make a deep copy of elm. We do not know where elm came from */
		memcpy((void *) &last_used_scope_seq_identity->last_used_seq_identity_in_scope,
			   (void *) elm, sizeof(SeqTableIdentityData));
		return;
	}

	/* The previous nest_level should be less than the one we are adding */
	Assert(!last_used_scope_seq_identity || last_used_scope_seq_identity->nest_level < PltsqlScopeIdentityNestLevel);

	scope_identity = (ScopeIdentityStack *) MemoryContextAllocZero(TopMemoryContext,
																   sizeof(ScopeIdentityStack));

	scope_identity->prev = last_used_scope_seq_identity;
	scope_identity->nest_level = PltsqlScopeIdentityNestLevel;

	/* Make a deep copy of elm. We do not know where elm came from */
	memcpy((void *) &scope_identity->last_used_seq_identity_in_scope,
		   (void *) elm, sizeof(SeqTableIdentityData));

	last_used_scope_seq_identity = scope_identity;
}

int
pltsql_new_scope_identity_nest_level(void)
{
	return ++PltsqlScopeIdentityNestLevel;
}

void
pltsql_revert_last_scope_identity(int nest_level)
{
	ScopeIdentityStack *old_top = NULL;

	if (last_used_scope_seq_identity == NULL ||
		last_used_scope_seq_identity->nest_level != PltsqlScopeIdentityNestLevel)
	{
		PltsqlScopeIdentityNestLevel = nest_level - 1;
		return;
	}

	PltsqlScopeIdentityNestLevel = nest_level - 1;
	old_top = last_used_scope_seq_identity;
	last_used_scope_seq_identity = old_top->prev;
	pfree(old_top);
}

void
reseed_identity_post_select_into(Oid relid)
{
	Oid            relowner;
	Oid            save_userid;
	int            save_sec_context;
	int            saved_sql_dialect;
	bool           is_identity_increasing = false;
	const char     *schema_name = NULL;
	const char     *table_name = NULL;
	const char     *seq_name = NULL;
	const char     *identity_colname = NULL;
	Relation       rel;
	TupleDesc      tupdesc;
	StringInfoData querybuf;

	rel = RelationIdGetRelation(relid);

	relowner = rel->rd_rel->relowner;
	schema_name = quote_identifier(get_namespace_name_or_temp(RelationGetNamespace(rel)));
	table_name = quote_identifier(RelationGetRelationName(rel));

	tupdesc = RelationGetDescr(rel);

	for (AttrNumber attnum = 1; attnum <= RelationGetNumberOfAttributes(rel); attnum++)
	{
		Form_pg_attribute attr = TupleDescAttr(tupdesc, attnum - 1);
		Oid               seq_relid;
		HeapTuple         pgstuple;

		if (!attr->attidentity)
			continue;

		seq_relid = getIdentitySequence(rel, attnum, false);

		pgstuple = SearchSysCache1(SEQRELID, ObjectIdGetDatum(seq_relid));
		if (!HeapTupleIsValid(pgstuple))
			elog(ERROR, "cache lookup failed for sequence %u", relid);

		is_identity_increasing = ((Form_pg_sequence) GETSTRUCT(pgstuple))->seqincrement > 0;
		seq_name = quote_identifier(get_rel_name(seq_relid));
		identity_colname = quote_identifier(NameStr(attr->attname));

		ReleaseSysCache(pgstuple);
		break;
	}

	RelationClose(rel);

	if (!identity_colname)
		return;
	if (!OidIsValid(relowner))
		elog(ERROR, "Invalid owner for relation with oid %u", relid);

	initStringInfo(&querybuf);

	appendStringInfo(&querybuf,
					 "SELECT pg_catalog.setval('%s.%s', (SELECT pg_catalog.%s(%s) FROM %s.%s))",
					 schema_name,
					 seq_name,
					 is_identity_increasing ? "max" : "min",
					 identity_colname,
					 schema_name,
					 table_name);

	saved_sql_dialect = sql_dialect;
	GetUserIdAndSecContext(&save_userid, &save_sec_context);

	PG_TRY();
	{
		int 	rc;

		sql_dialect = SQL_DIALECT_PG;

		if ((rc = SPI_connect()) < 0)
			elog(ERROR, "SPI_connect() failed in SELECT INTO "
					"with return code %d", rc);

		/* The new table could already be transferred to schema owner and current user may not have privs for it */
		SetUserIdAndSecContext(relowner, save_sec_context | SECURITY_RESTRICTED_OPERATION);

		rc = SPI_execute(querybuf.data, false, 0);
		if (rc != SPI_OK_SELECT)
			elog(ERROR, "SPI_connect() failed in SELECT INTO "
						"with return code %d", rc);

		if (SPI_finish() != SPI_OK_FINISH)
			elog(ERROR, "SPI_finish failed");
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
		sql_dialect = saved_sql_dialect;
	}
	PG_END_TRY();

	pfree(querybuf.data);
}

/*
 * The checks below are for the INSERT and UPDATE actions of a MERGE whose
 * target has a T-SQL IDENTITY column.
 */

/*
 * Error 8101: an INSERT without a column list into a table with an identity
 * column gives one value more than the columns it fills; T-SQL leaves the
 * identity column out of that list. Checked before the parser compares the
 * counts, whose error is meant for a table without an identity column. name is
 * the target as the statement wrote it.  Returns the number of columns such an
 * INSERT fills.
 */
int
pltsql_check_insert_identity_without_column_list(Relation rel, int nvalues, const char *name)
{
	TupleDesc	tupdesc = RelationGetDescr(rel);
	bool		has_identity = false;
	int			ncols = 0;

	for (int i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute attr = TupleDescAttr(tupdesc, i);

		if (attr->attisdropped)
			continue;
		if (attr->attidentity == ATTRIBUTE_IDENTITY_ALWAYS)
			has_identity = true;
		else if (!attr->attgenerated)
			ncols++;
	}

	if (has_identity && nvalues > ncols)
		ereport(ERROR,
				(errcode(ERRCODE_GENERATED_ALWAYS),
				 errmsg("An explicit value for the identity column in table '%s' can only be specified when a column list is used and IDENTITY_INSERT is ON.",
						name)));

	return ncols;
}

/* The target as the statement wrote it, for error 8101: its alias if it has one */
char *
pltsql_identity_target_name(RangeVar *relation)
{
	if (relation->alias != NULL)
		return relation->alias->aliasname;
	if (relation->schemaname != NULL)
	{
		const char *schema = get_logical_schema_name(relation->schemaname, true);

		return psprintf("%s.%s", schema ? schema : relation->schemaname, relation->relname);
	}
	return relation->relname;
}

/*
 * The value an INSERT action gives the identity column: the DEFAULT keyword or
 * a NULL literal gives error 339, and any other value gives error 544 unless
 * IDENTITY_INSERT is ON for the table.  A NULL from the MERGE source is a
 * run-time value, which gives error 515.
 */
void
pltsql_check_identity_insert_value(Node *expr, bool identity_insert_on, const char *rel_name)
{
	Node	   *node = strip_implicit_coercions(expr);

	if (node != NULL &&
		(IsA(node, SetToDefault) || (IsA(node, Const) && ((Const *) node)->constisnull)))
		ereport(ERROR,
				(errcode(ERRCODE_GENERATED_ALWAYS),
				 errmsg("DEFAULT or NULL are not allowed as explicit identity values.")));
	if (!identity_insert_on)
		ereport(ERROR,
				(errcode(ERRCODE_GENERATED_ALWAYS),
				 errmsg("Cannot insert explicit value for identity column in table '%s' when IDENTITY_INSERT is set to OFF.",
						rel_name)));
}

/* T-SQL does not allow SET on an identity column, not even SET id = DEFAULT */
void
pltsql_check_identity_column_update(List *targetList, TupleDesc tupdesc)
{
	foreach_node(TargetEntry, tle, targetList)
	{
		Form_pg_attribute attr;

		if (tle->resjunk || tle->resno <= 0 || tle->resno > tupdesc->natts)
			continue;
		attr = TupleDescAttr(tupdesc, tle->resno - 1);
		if (attr->attidentity == ATTRIBUTE_IDENTITY_ALWAYS)
			ereport(ERROR,
					(errcode(ERRCODE_GENERATED_ALWAYS),
					 errmsg("Cannot update identity column '%s'.", NameStr(attr->attname))));
	}
}

extern char *construct_unique_index_name(char *index_name, char *relation_name);

/*
 * Name of the source row number column of a MERGE whose target has
 * IDENTITY_INSERT ON, with a hash in it so that it cannot clash with a column
 * of the statement, as for the FOR XML subquery.
 */
const char *
pltsql_merge_source_row_column(void)
{
	static char *name = NULL;

	if (name == NULL)
	{
		MemoryContext oldcxt = MemoryContextSwitchTo(TopMemoryContext);

		name = construct_unique_index_name("source_row", "tsql_merge");
		MemoryContextSwitchTo(oldcxt);
	}
	return name;
}

/* Source columns a MERGE refers to, for the wrapper of a table source */
typedef struct merge_source_columns_context
{
	const char *alias;			/* the source's alias */
	List	   *names;			/* column names referred to (String nodes) */
	bool		all;			/* a whole-row reference: keep every column */
} merge_source_columns_context;

static bool
merge_source_columns_walker(Node *node, merge_source_columns_context *ctx)
{
	if (node == NULL)
		return false;
	if (IsA(node, ColumnRef))
	{
		List	   *fields = ((ColumnRef *) node)->fields;
		int			n = list_length(fields);
		Node	   *last = llast(fields);

		if (IsA(last, A_Star))
		{
			if (n == 1 || (n == 2 && IsA(linitial(fields), String) &&
						   strcmp(strVal(linitial(fields)), ctx->alias) == 0))
				ctx->all = true;
		}
		else if (n == 1)
		{
			/* The alias alone is a whole-row reference */
			if (strcmp(strVal(last), ctx->alias) == 0)
				ctx->all = true;
			ctx->names = lappend(ctx->names, last);
		}
		else if (IsA(list_nth(fields, n - 2), String) &&
				 strcmp(strVal(list_nth(fields, n - 2)), ctx->alias) == 0)
			ctx->names = lappend(ctx->names, last);
		return false;
	}
	return raw_expression_tree_walker(node, merge_source_columns_walker, (void *) ctx);
}

/*
 * The columns of a table source that the MERGE refers to, as a target list,
 * so that the wrapper checks SELECT on those columns only, as the MERGE does
 * without it.  A name the table does not have refers to the target or is an
 * error, which the parser reports as before.  Returns false when the wrapper
 * has to keep SELECT *.
 */
static bool
merge_source_target_list(MergeStmt *stmt, RangeVar *source, List **targets)
{
	merge_source_columns_context ctx = {0};
	Oid			relid;
	Relation	rel;
	TupleDesc	tupdesc;

	*targets = NIL;
	if (source->alias->colnames != NIL)
		return false;
	/* A CTE of the statement is not a table, whatever tables share its name */
	if (source->schemaname == NULL && stmt->withClause != NULL)
	{
		foreach_node(CommonTableExpr, cte, stmt->withClause->ctes)
		{
			if (strcmp(cte->ctename, source->relname) == 0)
				return false;
		}
	}
	ctx.alias = source->alias->aliasname;

	(void) merge_source_columns_walker(stmt->joinCondition, &ctx);
	foreach_node(MergeWhenClause, mwc, stmt->mergeWhenClauses)
	{
		(void) merge_source_columns_walker(mwc->condition, &ctx);
		(void) merge_source_columns_walker((Node *) mwc->targetList, &ctx);
		(void) merge_source_columns_walker((Node *) mwc->values, &ctx);
	}
	if (ctx.all)
		return false;

	relid = RangeVarGetRelid(source, AccessShareLock, true);
	if (!OidIsValid(relid))
		return false;
	rel = relation_open(relid, NoLock);
	tupdesc = RelationGetDescr(rel);
	for (int i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute attr = TupleDescAttr(tupdesc, i);
		String	   *name = makeString(NameStr(attr->attname));
		ColumnRef  *cref;
		ResTarget  *rt;

		if (attr->attisdropped || !list_member(ctx.names, name))
			continue;
		cref = makeNode(ColumnRef);
		cref->fields = list_make1(makeString(pstrdup(NameStr(attr->attname))));
		cref->location = -1;
		rt = makeNode(ResTarget);
		rt->val = (Node *) cref;
		rt->location = -1;
		rt->name_location = -1;
		*targets = lappend(*targets, rt);
	}
	relation_close(rel, NoLock);

	return true;
}

/*
 * Number the source rows of a MERGE into a table with IDENTITY_INSERT ON, so
 * that SCOPE_IDENTITY() and @@IDENTITY take the value of the last source row
 * the MERGE inserted.  Without it they take the last row of the join, whose
 * order follows the plan.  The source becomes
 *	(SELECT <columns>, row_number() OVER () AS <row column> FROM <source>) AS <alias>
 * <columns> is * for a derived table, and for a table the columns the MERGE
 * refers to.  This is done only for a derived table, which T-SQL always names,
 * and for an aliased table: the statement can then refer to the source only by
 * that name, which the new subquery keeps.  Other sources have no defined
 * order.
 */
void
pltsql_number_merge_source_rows(MergeStmt *stmt)
{
	Node	   *source = stmt->sourceRelation;
	Alias	   *alias = NULL;
	List	   *targets = NIL;
	ResTarget  *rt_row = makeNode(ResTarget);
	FuncCall   *row_number;
	WindowDef  *over = makeNode(WindowDef);
	SelectStmt *select = makeNode(SelectStmt);
	RangeSubselect *subselect = makeNode(RangeSubselect);

	if (IsA(source, RangeSubselect) && ((RangeSubselect *) source)->alias != NULL &&
		!((RangeSubselect *) source)->lateral)
		alias = ((RangeSubselect *) source)->alias;
	else if (IsA(source, RangeVar) && ((RangeVar *) source)->alias != NULL)
		alias = ((RangeVar *) source)->alias;
	else
		return;

	if (!IsA(source, RangeVar) ||
		!merge_source_target_list(stmt, (RangeVar *) source, &targets))
	{
		ColumnRef  *star = makeNode(ColumnRef);
		ResTarget  *rt_star = makeNode(ResTarget);

		star->fields = list_make1(makeNode(A_Star));
		star->location = -1;
		rt_star->val = (Node *) star;
		rt_star->location = -1;
		rt_star->name_location = -1;
		targets = list_make1(rt_star);
	}

	over->frameOptions = FRAMEOPTION_DEFAULTS;
	over->location = -1;
	row_number = makeFuncCall(SystemFuncName("row_number"), NIL, COERCE_EXPLICIT_CALL, -1);
	row_number->over = over;
	rt_row->name = pstrdup(pltsql_merge_source_row_column());
	/* No position in the statement text, so the name is not taken from it */
	rt_row->name_location = -1;
	rt_row->val = (Node *) row_number;
	rt_row->location = -1;

	select->targetList = lappend(targets, rt_row);
	select->fromClause = list_make1(source);

	subselect->subquery = (Node *) select;
	subselect->alias = makeAlias(alias->aliasname, NIL);
	stmt->sourceRelation = (Node *) subselect;
}

/*
 * A RETURNING * target, which the INSERT and MERGE IDENTITY_INSERT paths add
 * so that pltsql_update_identity_insert_sequence() sees the inserted rows.
 */
ResTarget *
pltsql_make_returning_star(int location)
{
	ColumnRef  *n = makeNode(ColumnRef);
	ResTarget  *rt = makeNode(ResTarget);

	n->fields = list_make1(makeNode(A_Star));
	n->location = location;

	rt->name = NULL;
	rt->indirection = NIL;
	rt->val = (Node *) n;
	rt->location = location;

	return rt;
}

/*
 * Error 8101 for MERGE, once the schema names above are physical.  Also
 * the check of check_insert_row() for too few values, which the parser
 * runs only for INSERT.
 */
void
pltsql_merge_identity_pre_parse(MergeStmt *stmt)
{
	int			nvalues = -1;
	int			min_nvalues = INT_MAX;
	bool		has_insert = false;
	Oid			relid;

	foreach_node(MergeWhenClause, mwc, stmt->mergeWhenClauses)
	{
		if (mwc->commandType != CMD_INSERT)
			continue;
		has_insert = true;
		if (mwc->targetList == NIL && mwc->values != NIL)
		{
			nvalues = Max(nvalues, list_length(mwc->values));
			min_nvalues = Min(min_nvalues, list_length(mwc->values));
		}
	}

	/* MERGE's own lock on its target, to avoid an upgrade */
	relid = has_insert ? RangeVarGetRelid(stmt->relation, RowExclusiveLock, true) : InvalidOid;

	if (nvalues > 0 && OidIsValid(relid) &&
		(get_rel_relkind(relid) == RELKIND_RELATION ||
		 get_rel_relkind(relid) == RELKIND_PARTITIONED_TABLE))
	{
		Relation	rel = relation_open(relid, NoLock);
		int			ncols;

		ncols = pltsql_check_insert_identity_without_column_list(rel, nvalues,
																 pltsql_identity_target_name(stmt->relation));
		relation_close(rel, NoLock);
		if (min_nvalues < ncols)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("Number of given values does not match target table definition")));
	}

	if (OidIsValid(relid) && tsql_identity_insert.valid &&
		relid == tsql_identity_insert.rel_oid)
		pltsql_number_merge_source_rows(stmt);
}

/*
 * The INSERT and UPDATE identity rules for each action of a MERGE, and the
 * RETURNING list through which pltsql_update_identity_insert_sequence() sees
 * the rows the MERGE inserted.
 */
void
pltsql_merge_identity_post_parse(ParseState *pstate, Query *query)
{
	Relation	target = pstate->p_target_relation;
	TupleDesc	tupdesc = RelationGetDescr(target);
	bool		identity_insert_on = tsql_identity_insert.valid &&
		RelationGetRelid(target) == tsql_identity_insert.rel_oid;
	bool		has_insert = false;

	/*
	 * The identity rules of INSERT and UPDATE, for each action of the MERGE:
	 * the engine takes OVERRIDING from each merge action, not from the query.
	 */
	foreach_node(MergeAction, action, query->mergeActionList)
	{
		bool		has_ident = false;

		if (action->commandType == CMD_UPDATE)
		{
			pltsql_check_identity_column_update(action->targetList, tupdesc);
			continue;
		}
		if (action->commandType != CMD_INSERT)
			continue;

		foreach_node(TargetEntry, tle, action->targetList)
		{
			Form_pg_attribute attr = TupleDescAttr(tupdesc, tle->resno - 1);

			if (attr->attidentity)
			{
				has_ident = true;
				if (attr->attidentity == ATTRIBUTE_IDENTITY_ALWAYS &&
					action->override == OVERRIDING_NOT_SET)
					pltsql_check_identity_insert_value((Node *) tle->expr, identity_insert_on,
													   RelationGetRelationName(target));
			}
		}

		if (!identity_insert_on)
			continue;

		/* Also INSERT DEFAULT VALUES, which has an empty target list */
		if (!has_ident)
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_COLUMN),
					 errmsg("Explicit value must be specified for identity column in table '%s' when IDENTITY_INSERT is set to ON",
							RelationGetRelationName(target))));

		action->override = OVERRIDING_SYSTEM_VALUE;
		has_insert = true;
	}

	/*
	 * Return the rows and merge_action(), so that
	 * pltsql_update_identity_insert_sequence() moves the identity seed and
	 * sets SCOPE_IDENTITY() from the inserted rows only.
	 */
	if (has_insert)
	{
		MergeSupportFunc *action_func;
		ResTarget  *rt;
		ResTarget  *rt_action;
		ReturningClause *returningClause = NULL;
		ParseNamespaceItem *source_nsitem = NULL;
		List	   *exprs;

		rt = pltsql_make_returning_star(query->stmt_location);
		exprs = list_make1(rt);

		/* The source row number from pltsql_number_merge_source_rows() */
		foreach_ptr(ParseNamespaceItem, nsitem, pstate->p_namespace)
		{
			if (nsitem != pstate->p_target_nsitem &&
				list_length(nsitem->p_rte->eref->colnames) > 0 &&
				strcmp(strVal(llast(nsitem->p_rte->eref->colnames)),
					   pltsql_merge_source_row_column()) == 0)
				source_nsitem = nsitem;
		}
		if (source_nsitem != NULL)
		{
			ColumnRef  *cref = makeNode(ColumnRef);
			ResTarget  *rt_row = makeNode(ResTarget);

			cref->fields = list_make2(makeString(pstrdup(source_nsitem->p_names->aliasname)),
									  makeString(pstrdup(pltsql_merge_source_row_column())));
			cref->location = query->stmt_location;
			rt_row->val = (Node *) cref;
			rt_row->location = query->stmt_location;
			rt_row->name_location = -1;
			exprs = lappend(exprs, rt_row);
		}

		/* merge_action(), last in the list */
		action_func = makeNode(MergeSupportFunc);
		action_func->msftype = TEXTOID;
		action_func->msfcollid = InvalidOid;
		action_func->location = query->stmt_location;

		rt_action = makeNode(ResTarget);
		rt_action->name = NULL;
		rt_action->indirection = NIL;
		rt_action->val = (Node *) action_func;
		rt_action->location = query->stmt_location;

		returningClause = makeNode(ReturningClause);
		returningClause->exprs = lappend(exprs, rt_action);
		returningClause->options = NIL;

		pstate->p_namespace = NIL;
		addNSItemToQuery(pstate, pstate->p_target_nsitem, false, true, true);

		/*
		 * The source by its name only, so that RETURNING * still returns just
		 * the target's columns.
		 */
		if (source_nsitem != NULL)
			addNSItemToQuery(pstate, source_nsitem, false, true, false);
		transformReturningClause(pstate, query,
								 returningClause,
								 EXPR_KIND_MERGE_RETURNING);
	}

	/* Double check the validity to avoid redundant checks, as for INSERT */
	if (tsql_identity_insert.valid && !identity_insert_on &&
		!get_rel_name(tsql_identity_insert.rel_oid))
		tsql_identity_insert.valid = false;
}

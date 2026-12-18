/*-------------------------------------------------------------------------
 *
 * stable_func_persisted.c
 * Support deterministic STABLE functions in PERSISTED computed columns.
 *
 * Enables whitelisted STABLE functions to be used in PERSISTED generated
 * columns by bypassing PG's IMMUTABLE-only restriction. Enforces SET-option
 * requirements during DDL and re-evaluates the expression at SELECT time
 * when session options differ from the required values.
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include "access/genam.h"
#include "access/relation.h"
#include "access/table.h"
#include "catalog/dependency.h"
#include "catalog/heap.h"
#include "catalog/pg_attrdef.h"
#include "catalog/pg_depend.h"
#include "catalog/pg_operator.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "catalog/namespace.h"
#include "optimizer/optimizer.h"
#include "optimizer/placeholder.h"
#include "parser/parsetree.h"
#include "rewrite/rewriteHandler.h"
#include "rewrite/rewriteManip.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/hsearch.h"
#include "utils/inval.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/rel.h"
#include "utils/syscache.h"

#include "pltsql.h"
#include "guc.h"
#include "stable_func_persisted.h"
#include "stable_functions_validator.h"

extern bool babelfish_dump_restore;
extern persisted_col_hook_type prev_persisted_col_hook;

/* GUC variables */
extern bool pltsql_quoted_identifier;
extern bool pltsql_concat_null_yields_null;
extern bool pltsql_ansi_nulls;
extern bool pltsql_ansi_padding;
extern bool pltsql_ansi_warnings;
extern bool pltsql_arithabort;
extern bool pltsql_numeric_roundabort;

#define PG_TYPE(type_name) {"pg_catalog", type_name}
#define SYS_TYPE(type_name) {"sys", type_name}

/*
 * To onboard a STABLE function:
 * 1. Verify that it is deterministic under every SET option enforced by
 *    has_mismatched_set_options(); do not whitelist session-dependent overloads.
 * 2. Add the exact schema/function signature below.  If determinism depends
 *    on call arguments, add a validator that fails closed for non-literals.
 * 3. Add tests for accepted and rejected calls, DDL/DML with mismatched SET
 *    options, and SELECT re-evaluation under mismatched options.
 */
static FuncEntry whitelist[] =
{
	/* String concatenation */
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			PG_TYPE("text"), PG_TYPE("text")
		}, NULL
	},
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			SYS_TYPE("varchar"), SYS_TYPE("varchar")
		}, NULL
	},
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			SYS_TYPE("nvarchar"), SYS_TYPE("nvarchar")
		}, NULL
	},
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			SYS_TYPE("bpchar"), SYS_TYPE("bpchar")
		}, NULL
	},
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			SYS_TYPE("nchar"), SYS_TYPE("nchar")
		}, NULL
	},
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			SYS_TYPE("varchar"), SYS_TYPE("nvarchar")
		}, NULL
	},
	{
		"babelfish_concat_wrapper", "sys", 2,
		{
			SYS_TYPE("nvarchar"), SYS_TYPE("varchar")
		}, NULL
	},
	{
		"babelfish_concat_wrapper_outer", "sys", 2,
		{
			PG_TYPE("text"), PG_TYPE("text")
		}, NULL
	},
	{
		"concat", "sys", 1,
		{
			SYS_TYPE("_varchar")
		}, NULL
	},
	{
		"concat", "sys", 1,
		{
			SYS_TYPE("_nvarchar")
		}, NULL
	},
	{
		"concat", "sys", 1,
		{
			PG_TYPE("_text")
		}, NULL
	},
	{
		"concat_ws", "sys", 2,
		{
			SYS_TYPE("varchar"), SYS_TYPE("_varchar")
		}, NULL
	},
	{
		"concat_ws", "sys", 2,
		{
			SYS_TYPE("nvarchar"), SYS_TYPE("_nvarchar")
		}, NULL
	},
	{
		"concat_ws", "sys", 2,
		{
			PG_TYPE("text"), PG_TYPE("_text")
		}, NULL
	},

	/* Conversion functions — temporal inputs require a deterministic style */
	{
		"babelfish_conv_helper_to_varchar", "sys", 5,
		{
			PG_TYPE("text"), PG_TYPE("text"), PG_TYPE("bool"),
			PG_TYPE("numeric"), PG_TYPE("bool")
		},
		validate_convert_to_varchar
	},
	{
		"babelfish_conv_helper_to_varchar", "sys", 5,
		{
			PG_TYPE("text"), PG_TYPE("anyelement"), PG_TYPE("bool"),
			PG_TYPE("numeric"), PG_TYPE("bool")
		},
		validate_convert_to_varchar
	},

	/* Numeric casting/rounding */
	{
		"babelfish_cast_floor_int", "sys", 1,
		{
			PG_TYPE("text")
		}, NULL
	},
	{
		"babelfish_cast_floor_int", "sys", 1,
		{
			PG_TYPE("anyelement")
		}, NULL
	},
	{
		"babelfish_cast_floor_bigint", "sys", 1,
		{
			PG_TYPE("text")
		}, NULL
	},
	{
		"babelfish_cast_floor_bigint", "sys", 1,
		{
			PG_TYPE("anyelement")
		}, NULL
	},
	{
		"babelfish_cast_floor_smallint", "sys", 1,
		{
			PG_TYPE("text")
		}, NULL
	},
	{
		"babelfish_cast_floor_smallint", "sys", 1,
		{
			PG_TYPE("anyelement")
		}, NULL
	},
	{
		"_round_fixeddecimal_to_int2", "sys", 1,
		{
			SYS_TYPE("fixeddecimal")
		}, NULL
	},
	{
		"_round_fixeddecimal_to_int4", "sys", 1,
		{
			SYS_TYPE("fixeddecimal")
		}, NULL
	},
	{
		"_round_fixeddecimal_to_int8", "sys", 1,
		{
			SYS_TYPE("fixeddecimal")
		}, NULL
	},
	{
		"_trunc_numeric_to_int2", "sys", 1,
		{
			PG_TYPE("numeric")
		}, NULL
	},
	{
		"_trunc_numeric_to_int4", "sys", 1,
		{
			PG_TYPE("numeric")
		}, NULL
	},
	{
		"_trunc_numeric_to_int8", "sys", 1,
		{
			PG_TYPE("numeric")
		}, NULL
	},

	/* Date functions */
	{
		"eomonth", "sys", 2,
		{
			PG_TYPE("date"), PG_TYPE("int4")
		}, NULL
	},
	{
		"datetrunc", "sys", 2,
		{
			PG_TYPE("text"), PG_TYPE("anyelement")
		}, NULL
	},

	{
		NULL, NULL, 0,
		{
			{
				NULL, NULL
			}
		}, NULL
	}
};

/*
 * Resolve an expected argument type through the syscache.  We intentionally do
 * not retain the OID: extension upgrades can drop and recreate Babelfish types,
 * while syscache lookups remain cheap and catalog-invalidation safe.
 */
static Oid
get_whitelist_type_oid(const WhitelistArgType *argtype)
{
	Oid			nspoid = get_namespace_oid(argtype->nspname, true);

	if (!OidIsValid(nspoid))
		return InvalidOid;

	return GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
						   CStringGetDatum(argtype->typname),
						   ObjectIdGetDatum(nspoid));
}

/* Match the exact declared argument types from pg_proc. */
static bool
whitelist_signature_matches(Form_pg_proc proc, const FuncEntry *entry)
{
	if (proc->pronargs != entry->nargs)
		return false;

	for (int i = 0; i < entry->nargs; i++)
	{
		Oid			expected_type = get_whitelist_type_oid(&entry->argtypes[i]);

		if (!OidIsValid(expected_type) ||
			proc->proargtypes.values[i] != expected_type)
			return false;
	}

	return true;
}

/* Find an exact schema, function name and argument-type match. */
static FuncEntry *
find_in_whitelist(Form_pg_proc proc)
{
	for (int i = 0; whitelist[i].funcname != NULL; i++)
	{
		Oid			nspoid;

		if (strcmp(NameStr(proc->proname), whitelist[i].funcname) != 0)
			continue;

		nspoid = get_namespace_oid(whitelist[i].nspname, true);
		if (OidIsValid(nspoid) && proc->pronamespace == nspoid &&
			whitelist_signature_matches(proc, &whitelist[i]))
			return &whitelist[i];
	}
	return NULL;
}

/*
 * Does the session differ from the SET options required for PERSISTED computed
 * columns?  Returns true when at least one of them is not at its required
 * value, i.e. when the stored values cannot be trusted to match what the
 * session would compute now.
 */
bool
has_mismatched_set_options(void)
{
	return !(pltsql_quoted_identifier &&
			 pltsql_arithabort &&
			 pltsql_concat_null_yields_null &&
			 pltsql_ansi_nulls &&
			 pltsql_ansi_padding &&
			 pltsql_ansi_warnings &&
			 !pltsql_numeric_roundabort);
}

/*
 * Append one option name to a comma-separated list.  The separator goes before
 * every entry except the first, so there is never a trailing one to trim; an
 * empty buffer means nothing has been appended yet.
 */
static void
append_mismatched_option(StringInfo buf, const char *name)
{
	if (buf->len > 0)
		appendStringInfoString(buf, ", ");
	appendStringInfoString(buf, name);
}

/* Get comma-separated list of mismatched GUCs */
char *
get_mismatched_persisted_gucs(void)
{
	StringInfoData buf;

	initStringInfo(&buf);

	if (!pltsql_quoted_identifier)
		append_mismatched_option(&buf, "QUOTED_IDENTIFIER");
	if (!pltsql_arithabort)
		append_mismatched_option(&buf, "ARITHABORT");
	if (!pltsql_concat_null_yields_null)
		append_mismatched_option(&buf, "CONCAT_NULL_YIELDS_NULL");
	if (!pltsql_ansi_nulls)
		append_mismatched_option(&buf, "ANSI_NULLS");
	if (!pltsql_ansi_padding)
		append_mismatched_option(&buf, "ANSI_PADDING");
	if (!pltsql_ansi_warnings)
		append_mismatched_option(&buf, "ANSI_WARNINGS");
	if (pltsql_numeric_roundabort)
		append_mismatched_option(&buf, "NUMERIC_ROUNDABORT");

	return buf.data;
}

/*
 * Is this function safe to persist?  IMMUTABLE always is; STABLE only if
 * whitelisted and its validator agrees.  f is the call site, NULL when the
 * function came from a node with no argument list (validators then fail closed).
 */
static bool
funcid_is_safe(Oid funcid, FuncExpr *f, bool *is_whitelisted_stable)
{
	HeapTuple	tup;
	Form_pg_proc proc;
	bool		safe = false;

	if (is_whitelisted_stable != NULL)
		*is_whitelisted_stable = false;

	tup = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(tup))
	{
		/*
		 * Should not happen: the OID was resolved from the catalog during
		 * parse analysis in this transaction.  Defer to PG's own immutability
		 * check rather than vouch for a function we cannot inspect.
		 */
		return false;
	}

	proc = (Form_pg_proc) GETSTRUCT(tup);

	if (proc->provolatile == PROVOLATILE_IMMUTABLE)
		safe = true;
	else if (proc->provolatile == PROVOLATILE_STABLE)
	{
		FuncEntry  *entry = find_in_whitelist(proc);

		if (entry != NULL)
		{
			safe = (entry->validate == NULL) || entry->validate(tup, f);
			if (safe && is_whitelisted_stable != NULL)
				*is_whitelisted_stable = true;
		}
	}

	ReleaseSysCache(tup);
	return safe;
}

typedef struct PersistedFuncWalkContext
{
	bool		found_unsafe;
	bool		found_whitelisted_stable;
} PersistedFuncWalkContext;

/*
 * Callback for check_functions_in_node().  Returns true to stop the scan, so
 * true means "unsafe".  Used for node types that carry a function OID but no
 * argument list we could hand to a validator.
 */
static bool
persisted_funcid_checker(Oid funcid, void *context)
{
	PersistedFuncWalkContext *ctx = (PersistedFuncWalkContext *) context;
	bool		is_whitelisted_stable;

	if (!funcid_is_safe(funcid, NULL, &is_whitelisted_stable))
	{
		ctx->found_unsafe = true;
		return true;
	}

	if (is_whitelisted_stable)
		ctx->found_whitelisted_stable = true;

	return false;
}

/*
 * Returns true if the expression contains a function that is unsafe to persist,
 * i.e. neither IMMUTABLE nor whitelisted.
 *
 * Operators and type I/O coercions carry a function OID too, not just FuncExpr,
 * so use check_functions_in_node() for the same node coverage PG's
 * contain_mutable_functions_walker() has.
 */
static bool
contain_non_deterministic_func_walker(Node *node, void *context)
{
	PersistedFuncWalkContext *ctx = (PersistedFuncWalkContext *) context;

	if (node == NULL)
		return false;

	/*
	 * FuncExpr is handled separately so that argument-sensitive whitelist
	 * entries (e.g. CONVERT with an explicit style) can inspect the call
	 * site.
	 */
	if (IsA(node, FuncExpr))
	{
		bool		is_whitelisted_stable;

		if (!funcid_is_safe(((FuncExpr *) node)->funcid, (FuncExpr *) node,
							&is_whitelisted_stable))
		{
			ctx->found_unsafe = true;
			return true;
		}
		if (is_whitelisted_stable)
			ctx->found_whitelisted_stable = true;
	}
	else if (check_functions_in_node(node, persisted_funcid_checker, ctx))
		return true;

	/* Stable or volatile by definition, with no function OID to inspect */
	if (IsA(node, SQLValueFunction) || IsA(node, NextValueExpr))
	{
		ctx->found_unsafe = true;
		return true;
	}

	return expression_tree_walker(node, contain_non_deterministic_func_walker, context);
}

/* Hook: returns NULL to skip immutability check, expr to let PG handle */
Node *
stable_persisted_hook(Node *expr)
{
	PersistedFuncWalkContext ctx = {false, false};

	if (expr == NULL)
		return NULL;

	if (prev_persisted_col_hook)
	{
		expr = prev_persisted_col_hook(expr);
		if (expr == NULL)
			return NULL;
	}

	/*
	 * If feature is off or not TSQL dialect then let PostgreSQL allow only
	 * IMMUTABLE expressions.  Dump/restore always continues, so restored
	 * tables with whitelisted STABLE functions can be recreated.
	 */
	if (!babelfish_dump_restore &&
		(!pltsql_enable_stable_func_persisted || sql_dialect != SQL_DIALECT_TSQL))
		return expr;

	/*
	 * Check if expression only has safe functions ie Immutable or
	 * stable(whitelisted)
	 */
	contain_non_deterministic_func_walker(expr, &ctx);

	if (ctx.found_unsafe)
		return expr;

	/* Let PostgreSQL handle ordinary IMMUTABLE expressions as before. */
	if (!ctx.found_whitelisted_stable)
		return expr;

	/* Enforce SET options only for DDL admitted through the STABLE whitelist. */
	if (!babelfish_dump_restore && has_mismatched_set_options())
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_OBJECT_DEFINITION),
				 errmsg("CREATE/ALTER TABLE failed because the following SET options have incorrect settings: '%s'",
						get_mismatched_persisted_gucs())));

	return NULL;
}

/*
 * Return true when an expression contains at least one approved STABLE
 * function and no function that is unsafe for a PERSISTED computed column.
 * The custom-plan classifier and SELECT rewrite use the same check.
 */
bool
expression_uses_whitelisted_stable(Node *expr)
{
	PersistedFuncWalkContext ctx = {false, false};

	if (expr == NULL)
		return false;

	contain_non_deterministic_func_walker(expr, &ctx);
	return !ctx.found_unsafe && ctx.found_whitelisted_stable;
}

/* Track the current and parent queries while resolving nested Var references. */
typedef struct StableColumnRefContext
{
	Query	   *query;
	struct StableColumnRefContext *parent;
} StableColumnRefContext;

typedef struct StableColumnCacheKey
{
	Oid			relid;
	AttrNumber	attnum;
} StableColumnCacheKey;

typedef struct StableColumnCacheEntry
{
	StableColumnCacheKey key;
	bool		uses_whitelisted_stable;
} StableColumnCacheEntry;

static HTAB *stable_column_cache = NULL;
static uint64 stable_column_cache_generation = 0;

/* Use catalog-backed generated #temp tables only while the feature is enabled. */
bool
use_catalog_for_generated_temp_table(void)
{
	return pltsql_enable_stable_func_persisted &&
		sql_dialect == SQL_DIALECT_TSQL;
}

/* Discard cached dependency classifications after catalog invalidation. */
static void
reset_stable_column_cache(void)
{
	stable_column_cache_generation++;
	if (stable_column_cache != NULL)
	{
		hash_destroy(stable_column_cache);
		stable_column_cache = NULL;
	}
}

static void
stable_column_relcache_callback(Datum arg, Oid relid)
{
	(void) arg;
	(void) relid;
	reset_stable_column_cache();
}

static void
stable_column_syscache_callback(Datum arg, int cacheid, uint32 hashvalue)
{
	(void) arg;
	(void) cacheid;
	(void) hashvalue;
	reset_stable_column_cache();
}

/* Register invalidation callbacks for cached pg_depend classifications. */
void
initialize_stable_persisted_cache(void)
{
	CacheRegisterRelcacheCallback(stable_column_relcache_callback, (Datum) 0);
	CacheRegisterSyscacheCallback(PROCOID, stable_column_syscache_callback,
								  (Datum) 0);
	CacheRegisterSyscacheCallback(OPEROID, stable_column_syscache_callback,
								  (Datum) 0);
}

static void
ensure_stable_column_cache(void)
{
	HASHCTL		ctl;

	if (stable_column_cache != NULL)
		return;

	MemSet(&ctl, 0, sizeof(ctl));
	ctl.keysize = sizeof(StableColumnCacheKey);
	ctl.entrysize = sizeof(StableColumnCacheEntry);
	ctl.hcxt = TopMemoryContext;
	stable_column_cache = hash_create("STABLE computed-column dependencies",
								 64, &ctl,
								 HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);
}

/* Check whether a catalog dependency resolves to an approved STABLE function. */
static bool
dependency_uses_whitelisted_stable(Form_pg_depend dependency)
{
	Oid			funcid = InvalidOid;
	HeapTuple	tuple;
	Form_pg_proc proc;
	bool		found;

	if (dependency->refclassid == ProcedureRelationId)
		funcid = dependency->refobjid;
	else if (dependency->refclassid == OperatorRelationId)
	{
		Form_pg_operator oper;

		tuple = SearchSysCache1(OPEROID,
								ObjectIdGetDatum(dependency->refobjid));
		if (!HeapTupleIsValid(tuple))
			return false;
		oper = (Form_pg_operator) GETSTRUCT(tuple);
		funcid = oper->oprcode;
		ReleaseSysCache(tuple);
	}

	if (!OidIsValid(funcid))
		return false;

	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(tuple))
		return false;

	proc = (Form_pg_proc) GETSTRUCT(tuple);
	found = proc->provolatile == PROVOLATILE_STABLE &&
		find_in_whitelist(proc) != NULL;
	ReleaseSysCache(tuple);
	return found;
}

/* Check one generated column's pg_depend rows for an approved function. */
static bool
scan_attribute_dependencies(Relation rel, AttrNumber attnum)
{
	Oid			attrdef_oid;
	Relation	depend_rel;
	ScanKeyData keys[3];
	SysScanDesc scan;
	HeapTuple	tuple;
	bool		found = false;

	attrdef_oid = GetAttrDefaultOid(RelationGetRelid(rel), attnum);
	if (!OidIsValid(attrdef_oid))
		return false;

	depend_rel = table_open(DependRelationId, AccessShareLock);
	ScanKeyInit(&keys[0],
				Anum_pg_depend_classid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(AttrDefaultRelationId));
	ScanKeyInit(&keys[1],
				Anum_pg_depend_objid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(attrdef_oid));
	ScanKeyInit(&keys[2],
				Anum_pg_depend_objsubid,
				BTEqualStrategyNumber, F_INT4EQ,
				Int32GetDatum(0));

	scan = systable_beginscan(depend_rel, DependDependerIndexId, true,
							  NULL, 3, keys);
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		Form_pg_depend dependency = (Form_pg_depend) GETSTRUCT(tuple);

		if (dependency->deptype == DEPENDENCY_NORMAL &&
			dependency_uses_whitelisted_stable(dependency))
		{
			found = true;
			break;
		}
	}

	systable_endscan(scan);
	table_close(depend_rel, AccessShareLock);
	return found;
}

/* Return the cached exact-whitelist classification for one generated column. */
static bool
relation_attribute_depends_on_whitelisted_stable(Relation rel,
											   AttrNumber attnum)
{
	StableColumnCacheKey key;
	StableColumnCacheEntry *entry;
	Form_pg_attribute attr;
	bool		found;
	uint64		generation;

	if (attnum <= 0 || attnum > RelationGetDescr(rel)->natts)
		return false;

	attr = TupleDescAttr(RelationGetDescr(rel), attnum - 1);
	if (attr->attisdropped ||
		attr->attgenerated != ATTRIBUTE_GENERATED_STORED)
		return false;

	key.relid = RelationGetRelid(rel);
	key.attnum = attnum;
	ensure_stable_column_cache();
	entry = hash_search(stable_column_cache, &key, HASH_FIND, NULL);
	if (entry != NULL)
		return entry->uses_whitelisted_stable;

	generation = stable_column_cache_generation;
	found = scan_attribute_dependencies(rel, attnum);
	if (generation != stable_column_cache_generation)
		return found;

	entry = hash_search(stable_column_cache, &key, HASH_ENTER, NULL);
	entry->uses_whitelisted_stable = found;
	return found;
}

/* Check whether a relation has an affected computed column using pg_depend. */
static bool
relation_uses_whitelisted_stable(Relation rel)
{
	TupleDesc	tupdesc = RelationGetDescr(rel);

	for (int i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute attr = TupleDescAttr(tupdesc, i);

		if (!attr->attisdropped &&
			attr->attgenerated == ATTRIBUTE_GENERATED_STORED &&
			relation_attribute_depends_on_whitelisted_stable(rel,
												 attr->attnum))
			return true;
	}

	return false;
}

/* Report a SET-option mismatch for DML on an affected relation. */
pg_noreturn static void
guc_check_dml_error(const char *cmd)
{
	ereport(ERROR,
			(errcode(ERRCODE_INVALID_OBJECT_DEFINITION),
			 errmsg("%s failed because the following SET options have incorrect settings: '%s'",
					cmd, get_mismatched_persisted_gucs()),
			 errhint("Verify that SET options are correct for use with indexed views and/or indexes on computed columns.")));
}

/* Check one DML target relation for an affected computed column. */
static void
check_dml_target(Oid relid, const char *cmd)
{
	Relation	rel;
	bool		affected;

	rel = relation_open(relid, AccessShareLock);
	affected = relation_uses_whitelisted_stable(rel);
	relation_close(rel, AccessShareLock);

	if (affected)
		guc_check_dml_error(cmd);
}

/* Validate the SET options used by the TDS bulk-copy execution path. */
void
guc_check_bulk_copy(Relation rel)
{
	if (sql_dialect != SQL_DIALECT_TSQL || babelfish_dump_restore ||
		!has_mismatched_set_options())
		return;

	if (relation_uses_whitelisted_stable(rel))
		guc_check_dml_error("INSERT");
}

/* Validate DML execution while the STABLE-function feature is enabled. */
void
guc_check_dml(PlannedStmt *pstmt)
{
	const char *cmd = NULL;
	ListCell   *lc;

	if (pstmt == NULL || pstmt->resultRelations == NIL ||
		!has_mismatched_set_options())
		return;

	switch (pstmt->commandType)
	{
		case CMD_INSERT:
			cmd = "INSERT";
			break;
		case CMD_UPDATE:
			cmd = "UPDATE";
			break;
		case CMD_DELETE:
			cmd = "DELETE";
			break;
		case CMD_MERGE:
			cmd = "MERGE";
			break;
		default:
			return;
	}

	foreach(lc, pstmt->resultRelations)
	{
		Index		rti = lfirst_int(lc);
		RangeTblEntry *rte = rt_fetch(rti, pstmt->rtable);

		if (rte->rtekind == RTE_RELATION)
			check_dml_target(rte->relid, cmd);
	}
}

/*
 * Walk a cached query and identify Vars that reference PERSISTED computed
 * columns using whitelisted STABLE functions.  varlevelsup is followed through
 * the parent contexts so correlated references resolve against the query that
 * owns their range table.
 */
static bool
query_uses_whitelisted_stable_walker(Node *node, void *context)
{
	StableColumnRefContext *ctx = (StableColumnRefContext *) context;

	if (node == NULL)
		return false;

	if (IsA(node, Query))
	{
		StableColumnRefContext child;

		child.query = (Query *) node;
		child.parent = ctx;
		return query_tree_walker(child.query,
								 query_uses_whitelisted_stable_walker,
								 &child, 0);
	}

	if (IsA(node, Var))
	{
		Var		   *var = (Var *) node;
		StableColumnRefContext *level = ctx;
		RangeTblEntry *rte;
		Relation	rel;
		bool		found;

		for (Index i = 0; i < var->varlevelsup && level != NULL; i++)
			level = level->parent;

		if (level == NULL || level->query == NULL ||
			var->varno <= 0 ||
			var->varno > list_length(level->query->rtable))
			return false;

		rte = rt_fetch(var->varno, level->query->rtable);
		if (rte->rtekind != RTE_RELATION)
			return false;
		rel = relation_open(rte->relid, AccessShareLock);
		found = relation_attribute_depends_on_whitelisted_stable(rel,
												 var->varattno);
		relation_close(rel, AccessShareLock);
		return found;
	}

	return expression_tree_walker(node,
								  query_uses_whitelisted_stable_walker,
								  context);
}

/*
 * Classify a cached statement for custom planning.  Temporary allocations
 * made while rebuilding generation expressions are isolated from the cached
 * plan's memory context and released when classification completes.
 */
bool
query_uses_whitelisted_stable_persisted(List *query_list)
{
	MemoryContext temp_context;
	MemoryContext old_context;
	ListCell   *lc;
	bool		found = false;

	temp_context = AllocSetContextCreate(CurrentMemoryContext,
										 "persisted computed column classifier",
										 ALLOCSET_DEFAULT_SIZES);
	old_context = MemoryContextSwitchTo(temp_context);

	foreach(lc, query_list)
	{
		Query	   *query = lfirst_node(Query, lc);

		if (query_uses_whitelisted_stable_walker((Node *) query, NULL))
		{
			found = true;
			break;
		}
	}

	MemoryContextSwitchTo(old_context);
	MemoryContextDelete(temp_context);
	return found;
}

/*
 * Replace references to one stored generated column with its generation
 * expression, so the value is recomputed instead of read from the heap.
 *
 * Only reached when the session's SET options differ from the ones the stored
 * value was computed under; see pltsql_rewrite_stable_persisted_columns().
 * Matches only
 * Vars at the current query level have varlevelsup zero.  For correlated
 * references inside nested queries, sublevels_up tracks the nesting depth so
 * the outer Var and every Var in its replacement keep the correct query level.
 */
static Node *
query_rewrite_helper(Node *node, void *context)
{
	RewriteCtx *ctx = (RewriteCtx *) context;

	if (node == NULL)
		return NULL;

	if (IsA(node, Query))
	{
		Query	   *query;

		ctx->sublevels_up++;
		query = query_tree_mutator((Query *) node,
								   query_rewrite_helper,
								   context,
								   QTW_DONT_COPY_QUERY);
		ctx->sublevels_up--;

		return (Node *) query;
	}

	if (IsA(node, Var))
	{
		Var		   *v = (Var *) node;

		if (v->varno == ctx->varno &&
			v->varattno == ctx->varattno &&
			v->varlevelsup == ctx->sublevels_up)
		{
			Node	   *replacement = copyObject(ctx->expr);

			if (ctx->sublevels_up > 0)
				IncrementVarSublevelsUp(replacement, ctx->sublevels_up, 0);

			/*
			 * The original computed-column Var may be nullable because its
			 * relation is below an outer join.  The replacement expression
			 * must be nulled as a whole above that join; marking only its
			 * input Vars is insufficient for expressions such as NULL +
			 * 'suffix'.
			 */
			if (!bms_is_empty(v->varnullingrels))
			{
				PlaceHolderVar *phv;
				Relids		phrels;

				phrels = pull_varnos_of_level(ctx->root, replacement,
											  v->varlevelsup);
				if (bms_is_empty(phrels))
					phrels = bms_make_singleton(v->varno);

				phv = make_placeholder_expr(ctx->root,
											(Expr *) replacement,
											phrels);
				phv->phlevelsup = v->varlevelsup;
				phv->phnullingrels = bms_copy(v->varnullingrels);
				replacement = (Node *) phv;
			}

			return replacement;
		}
		return node;
	}

	return expression_tree_mutator(node, query_rewrite_helper, context);
}

/*
 * Replace references to whitelisted STABLE PERSISTED computed columns with
 * their generation expressions.  This is invoked while building the custom
 * plan, leaving the cached generic plan unchanged.
 */
void
query_rewrite_persisted(PlannerInfo *root, Query *parse)
{
	ListCell   *lc;
	int			rindex = 0;

	foreach(lc, parse->rtable)
	{
		RangeTblEntry *rte = (RangeTblEntry *) lfirst(lc);
		Relation	rel;
		TupleDesc	tupdesc;

		rindex++;

		if (rte->rtekind != RTE_RELATION)
			continue;

		rel = relation_open(rte->relid, AccessShareLock);
		tupdesc = RelationGetDescr(rel);

		for (int i = 0; i < tupdesc->natts; i++)
		{
			Form_pg_attribute attr = TupleDescAttr(tupdesc, i);
			Node	   *expr_generated;
			RewriteCtx	ctx;

			if (attr->attisdropped || attr->attgenerated != ATTRIBUTE_GENERATED_STORED)
				continue;

			if (!relation_attribute_depends_on_whitelisted_stable(rel,
													  attr->attnum))
				continue;

			expr_generated = build_column_default(rel, attr->attnum);
			if (expr_generated == NULL)
				continue;

			ChangeVarNodes(expr_generated, 1, rindex, 0);

			ctx.varno = rindex;
			ctx.varattno = attr->attnum;
			ctx.sublevels_up = 0;
			ctx.root = root;
			ctx.expr = expr_generated;

			query_tree_mutator(parse, query_rewrite_helper, &ctx, QTW_DONT_COPY_QUERY);
		}
		relation_close(rel, AccessShareLock);
	}
}

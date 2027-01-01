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

#include "access/relation.h"
#include "access/table.h"
#include "catalog/heap.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "executor/executor.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "catalog/namespace.h"
#include "optimizer/optimizer.h"
#include "optimizer/placeholder.h"
#include "parser/parsetree.h"
#include "rewrite/rewriteHandler.h"
#include "rewrite/rewriteManip.h"
#include "utils/builtins.h"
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
extern persisted_col_dml_hook_type prev_persisted_col_dml_hook;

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
static const FuncEntry whitelist[] =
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
static const FuncEntry *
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

typedef enum PersistedFuncSafety
{
	PERSISTED_FUNC_UNSAFE,
	PERSISTED_FUNC_IMMUTABLE,
	PERSISTED_FUNC_STABLE
} PersistedFuncSafety;

/* Classify one function for DDL validation or runtime rewriting. */
static PersistedFuncSafety
get_persisted_func_safety(Oid funcid, FuncExpr *f,
						  bool require_runtime_safe)
{
	HeapTuple	tup;
	Form_pg_proc proc;
	PersistedFuncSafety result = PERSISTED_FUNC_UNSAFE;

	tup = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(tup))
	{
		/*
		 * Should not happen: the OID was resolved from the catalog during
		 * parse analysis in this transaction.  Defer to PG's own immutability
		 * check rather than vouch for a function we cannot inspect.
		 */
		return PERSISTED_FUNC_UNSAFE;
	}

	proc = (Form_pg_proc) GETSTRUCT(tup);

	if (proc->provolatile == PROVOLATILE_IMMUTABLE)
	{
		if (!require_runtime_safe ||
			is_namespace_sys_or_pg_catalog(proc->pronamespace))
			result = PERSISTED_FUNC_IMMUTABLE;
	}
	else if (proc->provolatile == PROVOLATILE_STABLE)
	{
		const FuncEntry *entry = find_in_whitelist(proc);

		if (entry != NULL &&
			(entry->validate == NULL || entry->validate(tup, f)))
			result = PERSISTED_FUNC_STABLE;
	}

	ReleaseSysCache(tup);
	return result;
}

/* Return true when a type belongs to a namespace trusted for runtime rewrite. */
static bool
type_is_in_trusted_namespace(Oid typeid)
{
	HeapTuple	tup;
	Form_pg_type typeform;
	bool		trusted = false;

	tup = SearchSysCache1(TYPEOID, ObjectIdGetDatum(typeid));
	if (!HeapTupleIsValid(tup))
		return false;

	typeform = (Form_pg_type) GETSTRUCT(tup);
	trusted = is_namespace_sys_or_pg_catalog(typeform->typnamespace);
	ReleaseSysCache(tup);

	return trusted;
}

/*
 * Callback for check_functions_in_node().  Returns true to stop the scan, so
 * true means "unsafe".  Used for node types that carry a function OID but no
 * argument list we could hand to a validator.
 */
static bool
persisted_funcid_checker(Oid funcid, void *context)
{
	StableExpressionCheckContext *ctx =
		(StableExpressionCheckContext *) context;
	PersistedFuncSafety safety;

	safety = get_persisted_func_safety(funcid, NULL,
									 ctx->require_runtime_safe);
	if (safety == PERSISTED_FUNC_UNSAFE)
		return true;

	if (safety == PERSISTED_FUNC_STABLE)
		ctx->found_approved_stable = true;

	return false;
}

/*
 * Return true when the expression is unsafe for persistence or runtime
 * rewriting.  Operators and type I/O coercions carry function OIDs too, so
 * use check_functions_in_node() for the same node coverage as PostgreSQL's
 * contain_mutable_functions_walker().
 */
static bool
persisted_expression_is_unsafe_walker(Node *node, void *context)
{
	StableExpressionCheckContext *ctx =
		(StableExpressionCheckContext *) context;

	if (node == NULL)
		return false;

	/*
	 * Rewriting a stored column causes its expression to run with the
	 * reader's privileges.  Do not substitute expressions that coerce to a
	 * user-defined domain; domain constraints could execute owner-written
	 * code that a plain read of the stored value would not execute.
	 */
	if (ctx->require_runtime_safe && IsA(node, CoerceToDomain) &&
		!type_is_in_trusted_namespace(((CoerceToDomain *) node)->resulttype))
		return true;

	/*
	 * FuncExpr is handled separately so that argument-sensitive whitelist
	 * entries (e.g. CONVERT with an explicit style) can inspect the call
	 * site.
	 */
	if (IsA(node, FuncExpr))
	{
		FuncExpr   *f = (FuncExpr *) node;
		PersistedFuncSafety safety;

		/*
		 * Validate arguments before the outer function.  An argument-sensitive
		 * validator must not inspect or fold an unsafe argument before the
		 * walker has rejected it.
		 */
		if (expression_tree_walker(node,
								  persisted_expression_is_unsafe_walker,
								  context))
			return true;

		safety = get_persisted_func_safety(f->funcid, f,
										ctx->require_runtime_safe);
		if (safety == PERSISTED_FUNC_UNSAFE)
			return true;
		if (safety == PERSISTED_FUNC_STABLE)
			ctx->found_approved_stable = true;

		return false;
	}
	else if (check_functions_in_node(node, persisted_funcid_checker, ctx))
		return true;

	/* Stable or volatile by definition, with no function OID to inspect */
	if (IsA(node, SQLValueFunction) || IsA(node, NextValueExpr))
		return true;

	return expression_tree_walker(node, persisted_expression_is_unsafe_walker,
								  context);
}

/* Hook: returns NULL to skip immutability check, expr to let PG handle */
Node *
stable_persisted_hook(Node *expr)
{
	StableExpressionCheckContext ctx = {false, false};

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

	/* Accept only IMMUTABLE or explicitly approved STABLE functions. */
	if (persisted_expression_is_unsafe_walker(expr, &ctx))
		return expr;

	/* Let PostgreSQL handle ordinary IMMUTABLE expressions as before. */
	if (!ctx.found_approved_stable)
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
 * Return true when an expression uses an approved STABLE function and has no
 * unsafe function.  Runtime rewriting additionally rejects owner-defined
 * functions and domains because it executes the expression as the reader.
 */
static bool
is_approved_stable_expression(Node *expr, bool require_runtime_safe)
{
	StableExpressionCheckContext ctx = {false, require_runtime_safe};

	if (expr == NULL)
		return false;

	if (persisted_expression_is_unsafe_walker(expr, &ctx))
		return false;

	return ctx.found_approved_stable;
}

/*
 * Return the validated expression for one stored generated column using an
 * approved STABLE function, or NULL when the column is not affected.
 */
static Node *
get_approved_stable_column_expr(Relation rel, AttrNumber attnum,
								bool require_runtime_safe)
{
	Form_pg_attribute attr;
	Node	   *expr;

	if (attnum <= 0 || attnum > RelationGetDescr(rel)->natts)
		return NULL;

	attr = TupleDescAttr(RelationGetDescr(rel), attnum - 1);
	if (attr->attisdropped ||
		attr->attgenerated != ATTRIBUTE_GENERATED_STORED)
		return NULL;

	expr = build_column_default(rel, attnum);
	if (!is_approved_stable_expression(expr, require_runtime_safe))
		return NULL;

	return expr;
}

/* Check whether a relation has an affected computed column. */
static bool
relation_has_approved_stable_column(Relation rel)
{
	TupleDesc	tupdesc = RelationGetDescr(rel);

	for (int i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute attr = TupleDescAttr(tupdesc, i);

		if (get_approved_stable_column_expr(rel, attr->attnum,
										false) != NULL)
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

/* Validate an already-open DML target relation. */
void
guc_check_dml_relation(Relation rel, CmdType operation)
{
	const char *cmd = NULL;

	if (prev_persisted_col_dml_hook)
		prev_persisted_col_dml_hook(rel, operation);

	if (!pltsql_enable_stable_func_persisted ||
		sql_dialect != SQL_DIALECT_TSQL || babelfish_dump_restore ||
		!has_mismatched_set_options() ||
		!relation_has_approved_stable_column(rel))
		return;

	switch (operation)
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

	guc_check_dml_error(cmd);
}

/*
 * Walk a cached query and identify Vars that reference PERSISTED computed
 * columns using approved STABLE functions.  The query stack resolves
 * varlevelsup for correlated references against the query that owns their
 * range table.
 */
static bool
query_references_approved_stable_column_walker(Node *node, void *context)
{
	List	  **query_stack = (List **) context;

	if (node == NULL)
		return false;

	if (IsA(node, Query))
	{
		bool		found;

		*query_stack = lcons(node, *query_stack);
		found = query_tree_walker((Query *) node,
								  query_references_approved_stable_column_walker,
								  query_stack, 0);
		*query_stack = list_delete_first(*query_stack);
		return found;
	}

	if (IsA(node, Var))
	{
		Var		   *var = (Var *) node;
		Query	   *query;
		RangeTblEntry *rte;
		Relation	rel;
		bool		found;

		if (var->varlevelsup >= list_length(*query_stack))
			return false;

		query = (Query *) list_nth(*query_stack, var->varlevelsup);
		if (var->varno <= 0 || var->varno > list_length(query->rtable))
			return false;

		rte = rt_fetch(var->varno, query->rtable);
		if (rte->rtekind != RTE_RELATION)
			return false;

		rel = relation_open(rte->relid, AccessShareLock);
		found = get_approved_stable_column_expr(rel, var->varattno,
										 true) != NULL;
		relation_close(rel, AccessShareLock);
		return found;
	}

	return expression_tree_walker(node,
								  query_references_approved_stable_column_walker,
								  context);
}

/*
 * Classify a cached statement for custom planning.  Temporary allocations
 * made while rebuilding generation expressions are isolated from the cached
 * plan's memory context and released when classification completes.
 */
bool
query_references_approved_stable_column(List *query_list)
{
	MemoryContext temp_context;
	MemoryContext old_context;
	List	   *query_stack = NIL;
	ListCell   *lc;
	bool		found = false;

	temp_context = AllocSetContextCreate(CurrentMemoryContext,
										 "persisted computed column classifier",
										 ALLOCSET_DEFAULT_SIZES);
	old_context = MemoryContextSwitchTo(temp_context);

	foreach(lc, query_list)
	{
		Query	   *query = lfirst_node(Query, lc);
		bool		query_found;

		query_found = query_references_approved_stable_column_walker(
			(Node *) query, &query_stack);
		Assert(query_stack == NIL);
		if (query_found)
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
 * Replace references to approved STABLE PERSISTED computed columns with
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

			expr_generated = get_approved_stable_column_expr(rel,
													attr->attnum,
													true);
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

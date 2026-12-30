
/*-------------------------------------------------------------------------
 *
 * stable_func_persisted.h
 *	  Support deterministic STABLE functions in PERSISTED computed columns.
 *
 *-------------------------------------------------------------------------
 */
#ifndef STABLE_FUNC_PERSISTED_H
#define STABLE_FUNC_PERSISTED_H

#include "postgres.h"
#include "nodes/parsenodes.h"
#include "nodes/pathnodes.h"
#include "utils/relcache.h"

#define MAX_WHITELIST_FUNC_ARGS 5

/* Extra validation for functions deterministic only for certain arguments. */
typedef bool (*whitelist_validator) (HeapTuple procTup, FuncExpr *f);

typedef struct WhitelistArgType
{
	const char *nspname;
	const char *typname;
} WhitelistArgType;

/* One exact function signature approved for a PERSISTED expression. */
typedef struct FuncEntry
{
	const char *funcname;
	const char *nspname;
	int			nargs;
	WhitelistArgType argtypes[MAX_WHITELIST_FUNC_ARGS];
	whitelist_validator validate;	/* NULL: nothing beyond volatility */
} FuncEntry;

/* State retained while validating a generated-column expression. */
typedef struct StableExpressionCheckContext
{
	bool		found_approved_stable;
	/* Apply the stricter security rules used by SELECT-time rewriting. */
	bool		require_runtime_safe;
} StableExpressionCheckContext;

/* State used while replacing one computed-column Var in a query tree. */
typedef struct RewriteCtx
{
	PlannerInfo *root;
	int			varno;
	int			varattno;
	int			sublevels_up;
	Node	   *expr;
} RewriteCtx;

/* Hook for PERSISTED computed columns with whitelisted STABLE functions */
extern Node *stable_persisted_hook(Node *expr);

/* GUC check functions for PERSISTED computed columns */
extern bool has_mismatched_set_options(void);
extern char *get_mismatched_persisted_gucs(void);
extern void guc_check_dml_relation(Relation rel, CmdType operation);

/* Classify cached queries that need SET-sensitive rewriting */
extern bool query_references_approved_stable_column(List *query_list);

/* Rewrite STABLE computed-column references in SELECT when SET options differ */
extern void query_rewrite_persisted(PlannerInfo *root, Query *parse);

#endif							/* STABLE_FUNC_PERSISTED_H */

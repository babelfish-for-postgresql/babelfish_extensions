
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

/* Extra validation for functions deterministic only for certain arguments. */
typedef bool (*whitelist_validator) (HeapTuple procTup, FuncExpr *f);

#define MAX_WHITELIST_FUNC_ARGS 5

typedef struct
{
	const char *nspname;
	const char *typname;
} WhitelistArgType;

/* Entry for exact whitelisted function signature lookup */
typedef struct
{
	const char *funcname;
	const char *nspname;
	int			nargs;
	WhitelistArgType argtypes[MAX_WHITELIST_FUNC_ARGS];
	whitelist_validator validate;	/* NULL: nothing beyond volatility */
} FuncEntry;

typedef struct
{
	PlannerInfo *root;
	int			varno;
	int			varattno;
	int			sublevels_up;
	Node	   *expr;
} RewriteCtx;

/* Hook for PERSISTED computed columns with whitelisted STABLE functions */
extern Node *stable_persisted_hook(Node *expr);
extern void initialize_stable_persisted_cache(void);
extern bool use_catalog_for_generated_temp_table(void);

/* GUC check functions for PERSISTED computed columns */
extern bool has_mismatched_set_options(void);
extern char *get_mismatched_persisted_gucs(void);
extern void guc_check_dml(PlannedStmt *pstmt);
extern void guc_check_bulk_copy(Relation rel);

/* Classify expressions and cached queries that need SET-sensitive rewriting */
extern bool expression_uses_whitelisted_stable(Node *expr);
extern bool query_uses_whitelisted_stable_persisted(List *query_list);

/* Rewrite STABLE computed-column references in SELECT when SET options differ */
extern void query_rewrite_persisted(PlannerInfo *root, Query *parse);

#endif							/* STABLE_FUNC_PERSISTED_H */

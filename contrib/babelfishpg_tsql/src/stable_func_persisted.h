
#ifndef STABLE_FUNC_PERSISTED_H
#define STABLE_FUNC_PERSISTED_H

#include "postgres.h"
#include "nodes/parsenodes.h"
#include "nodes/pathnodes.h"
#include "nodes/plannodes.h"
#include "utils/relcache.h"

/*
 * Extra condition for functions that are only deterministic for certain
 * arguments.  argname is the parameter to inspect, from the whitelist entry.
 * f is the call site, and is NULL when there are no arguments to look at (an
 * operator or a type I/O coercion), so such rules must fail closed.
 */
typedef bool (*whitelist_validator) (HeapTuple procTup, FuncExpr *f,
                                     const char *argname);

#define MAX_WHITELIST_FUNC_ARGS 5

typedef struct
{
    const char *nspname;
    const char *typname;
} WhitelistArgType;

/* Entry for exact whitelisted function signature lookup */
typedef struct
{
    const char          *funcname;
    const char          *nspname;
    int                  nargs;
    WhitelistArgType     argtypes[MAX_WHITELIST_FUNC_ARGS];
    whitelist_validator  validate;      /* NULL: nothing beyond volatility */
    const char          *validate_arg;  /* parameter the validator inspects */
} FuncEntry;

typedef struct
{
    PlannerInfo *root;
    int   varno;
    int   varattno;
    int   sublevels_up;
    Node  *expr;
} RewriteCtx;

/* Hook for PERSISTED computed columns with whitelisted STABLE functions */
extern Node *stable_persisted_hook(Node *expr);

/* GUC check functions for PERSISTED computed columns */
extern bool has_mismatched_set_options(void);
extern char *get_mismatched_persisted_gucs(void);

/* Check if table has PERSISTED computed columns */
extern bool table_has_persisted_computed_cols(Oid relid);

/*
 * Check GUCs for DML into tables with PERSISTED computed columns.
 * Called from ExecutorStart so that cached plans are still checked.
 */
extern void guc_check_dml(PlannedStmt *pstmt);

/* Check SET options before TDS bulk copy into an open target relation */
extern void guc_check_bulk_copy(Relation rel);

/* Classify expressions and cached queries that need SET-sensitive rewriting */
extern bool expression_uses_whitelisted_stable(Node *expr);
extern bool query_uses_whitelisted_stable_persisted(List *query_list);

/* Rewrite computed column references in SELECT when GUCs don't match */
extern void query_rewrite_persisted(PlannerInfo *root, Query *parse);

#endif /* STABLE_FUNC_PERSISTED_H */

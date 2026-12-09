#ifndef TSQL_ANALYZE_H
#define TSQL_ANALYZE_H

#include "nodes/nodes.h"
#include "nodes/parsenodes.h"
#include "nodes/pathnodes.h"
#include "nodes/pg_list.h"
#include "nodes/primnodes.h"
#include "postgres.h"
#include "optimizer/prep.h"
#include "parser/parse_node.h"
#include "utils/ruleutils.h"
#include "utils/relcache.h"

extern RangeVar *pltsql_get_target_table(RangeVar *orig_target, List *fromClause);
extern void pltsql_update_query_result_relation(Query *qry, Relation target_rel, List *rtable);
extern void handle_rowversion_target_in_update_stmt(RangeVar *target_table, UpdateStmt *stmt);
extern void rewrite_update_outer_join(Node *stmt, CmdType command, RangeVar *target);
extern void pre_transform_setop_tree(SelectStmt *stmt, SelectStmt *leftmostSelect);
extern void pre_transform_setop_sort_clause(ParseState *pstate, Query *qry, List *sortClause, Query *leftmostQuery);
extern List *tsql_setop_child_tlist(PlannerInfo *root, List *colTypes,
									List *colCollations, Index varno,
									bool hack_constants, List *input_tlist,
									List *refnames_tlist, bool *trivial_tlist);
extern Query *tsql_deparse_setop_query(Query *query);

/* hook values saved when Babelfish installs its hooks (hooks.c) */
extern setop_child_tlist_hook_type prev_setop_child_tlist_hook;
extern deparse_setop_query_hook_type prev_deparse_setop_query_hook;

#endif							/* TSQL_ANALYZE_H */

/*-------------------------------------------------------------------------
 *
 * tsql_analyze.c
 * 	 functions for query parse analyzing
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "catalog/namespace.h"
#include "miscadmin.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "nodes/nodes.h"
#include "nodes/parsenodes.h"
#include "nodes/pg_list.h"
#include "nodes/primnodes.h"
#include "optimizer/optimizer.h"
#include "optimizer/prep.h"
#include "parser/analyze.h"
#include "parser/parse_clause.h"
#include "parser/parse_coerce.h"
#include "parser/parse_collate.h"
#include "parser/parsetree.h"
#include "rewrite/rewriteManip.h"
#include "utils/lsyscache.h"
#include "utils/rel.h"
#include "utils/syscache.h"

#include "pltsql.h"
#include "tsql_analyze.h"

static RangeVar *find_matching_table(RangeVar *target, Node *tblref);

/*
 * If a table alias is used when specifying the target table, we need to refer to the
 * FROM clause for table reference.
 * Example:
 * UPDATE tt SET tt.a = 1 FROM t AS tt WHERE tt.b = 2
 *
 * We also need to refer to the FROM clause for schema info.
 * Example:
 * UPDATE t SET t.a = 1 FROM sch.t WHERE t.b = 2
 */
RangeVar *
pltsql_get_target_table(RangeVar *orig_target, List *fromClause)
{
	ListCell   *lc;

	if (!orig_target || !fromClause || !IsA(orig_target, RangeVar) || orig_target->alias)
		return NULL;

	/*
	 * For each table reference in fromClause, check if the table name or
	 * table alias name matches the target table. If yes, we'll return the
	 * table reference.
	 */
	foreach(lc, fromClause)
	{
		Node	   *n = lfirst(lc);
		RangeVar   *rv = find_matching_table(orig_target, n);

		if (rv)
			return rv;
	}

	return NULL;
}

static RangeVar *
find_matching_table(RangeVar *target, Node *tblref)
{
	/*
	 * If the table refenrence is a JoinExpr, recursively check the join
	 * tree's left child and right child.
	 */
	if (IsA(tblref, JoinExpr))
	{
		JoinExpr   *je = (JoinExpr *) tblref;
		RangeVar   *rv = NULL;

		rv = find_matching_table(target, (Node *) je->larg);

		if (!rv)
			rv = find_matching_table(target, (Node *) je->rarg);

		return rv;
	}

	/*
	 * If the table reference is an actual table (RangeVar), check if the
	 * table name or table alias is the same as the target table name. Return
	 * the matching table if exists.
	 */
	else if (IsA(tblref, RangeVar))
	{
		RangeVar   *rv = (RangeVar *) tblref;

		if (pg_strcasecmp(target->relname, rv->relname) == 0)
		{
			if (target->schemaname &&
				(!rv->schemaname || pg_strcasecmp(target->schemaname, rv->schemaname) != 0))
			{
				ereport(ERROR,
						(errcode(ERRCODE_SYNTAX_ERROR),
						 errmsg("The objects \"%s.%s\" and \"%s\" in the FROM clause have the same exposed names. " \
								"Use correlation names to distinguish them.",
								target->schemaname, target->relname, rv->relname)));
			}
			return rv;
		}
		else if (rv->alias && pg_strcasecmp(target->relname, rv->alias->aliasname) == 0)
		{
			if (target->schemaname)
				ereport(ERROR,
						(errcode(ERRCODE_SYNTAX_ERROR),
						 errmsg("The correlation name \'%s\' has the same exposed name as table \'%s.%s\'.",
								rv->alias->aliasname, target->schemaname, target->relname)));
			return rv;
		}
	}

	/*
	 * Currently we only consider RangeVar and JoinExpr cases. In the future,
	 * if there are concrete use cases, we'll add support for more table
	 * reference types
	 */
	return NULL;
}

void
pltsql_update_query_result_relation(Query *qry, Relation target_rel, List *rtable)
{
	Oid			target_relid = RelationGetRelid(target_rel);

	for (int i = 0; i < list_length(rtable); i++)
	{
		RangeTblEntry *rte = (RangeTblEntry *) list_nth(rtable, i);

		if (rte->relid == target_relid && rte->rtekind != RTE_NAMEDTUPLESTORE)
		{
			qry->resultRelation = i + 1;
			return;
		}
	}
}

void
handle_rowversion_target_in_update_stmt(RangeVar *target_table, UpdateStmt *stmt)
{
	Oid			relid;
	Relation	rel;
	TupleDesc	tupdesc;
	AttrNumber	attr_num;

	relid = RangeVarGetRelid(target_table, NoLock, false);
	rel = RelationIdGetRelation(relid);
	tupdesc = RelationGetDescr(rel);

	/*
	 * If target table contains a rowversion column, add a new ResTarget node
	 * with a SetToDefault expression into statement's targetList. This will
	 * ensure that the rows which are going to be updated will have new
	 * rowversion value.
	 */
	for (attr_num = 0; attr_num < tupdesc->natts; attr_num++)
	{
		Form_pg_attribute attr;

		attr = TupleDescAttr(tupdesc, attr_num);

		if (attr->attisdropped)
			continue;

		if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (attr->atttypid))
		{
			SetToDefault *def = makeNode(SetToDefault);
			ResTarget  *res;

			def->typeId = attr->atttypid;
			def->typeMod = attr->atttypmod;
			def->collation = attr->attcollation;
			res = makeNode(ResTarget);
			res->name = pstrdup(NameStr(attr->attname));
			res->name_location = -1;
			res->indirection = NIL;
			res->val = (Node *) def;
			res->location = -1;
			stmt->targetList = lappend(stmt->targetList, res);
			break;
		}
	}

	RelationClose(rel);
}

static bool
search_join_recursive(Node *expr, RangeVar *target, bool outside_outer)
{
	JoinExpr   *join_expr;
	RangeVar   *arg;

	if (!expr)
		return false;
	else if (IsA(expr, RangeVar))
		/* Base condition */
	{
		arg = (RangeVar *) expr;
		return outside_outer && strcmp(arg->relname, target->relname) == 0;
	}
	else if (!IsA(expr, JoinExpr))
		return false;
	join_expr = (JoinExpr *) expr;

	/*
	 * Check if 'target' is on the 'outside' of a join, i.e. right on a left
	 * join or left on a right join
	 */
	switch (join_expr->jointype)
	{
		case JOIN_INNER:
			return search_join_recursive(join_expr->larg, target, outside_outer)
				|| search_join_recursive(join_expr->rarg, target, outside_outer);
		case JOIN_LEFT:
			return search_join_recursive(join_expr->larg, target, outside_outer)
				|| search_join_recursive(join_expr->rarg, target, true);
		case JOIN_RIGHT:
			return search_join_recursive(join_expr->larg, target, true)
				|| search_join_recursive(join_expr->rarg, target, outside_outer);
		case JOIN_FULL:
			return search_join_recursive(join_expr->larg, target, true)
				|| search_join_recursive(join_expr->rarg, target, true);
		default:
			return false;
	}
}

static bool
target_in_outer_join(List *fromClause, RangeVar *target)
{
	bool result = false;
	ListCell   *lc;

	foreach(lc, fromClause)
	{
		Node	   *node = lfirst(lc);
		result	  |=search_join_recursive(node, target, false);
	}

	return result;
}

static void
add_target_ctid_not_null_clause(Node **where_clause, RangeVar *target)
{
	NullTest   *new_clause;
	ColumnRef  *col_ref;
	char	   *rel_name = target->relname;

	new_clause = makeNode(NullTest);
	new_clause->nulltesttype = IS_NOT_NULL;
	new_clause->argisrow = false;
	new_clause->location = -1;

	if (target->alias && target->alias->aliasname)
		rel_name = target->alias->aliasname;
	col_ref = makeNode(ColumnRef);
	col_ref->location = -1;
	col_ref->fields = list_make2(makeString(rel_name), makeString("ctid"));
	new_clause->arg = (Expr *) col_ref;

	if (!*where_clause)
		*where_clause = (Node *) new_clause;
	else
	{
		BoolExpr   *bool_expr = makeNode(BoolExpr);;
		bool_expr->boolop = AND_EXPR;
		bool_expr->location = -1;
		bool_expr->args = list_make2(*where_clause, new_clause);
		*where_clause = (Node *) bool_expr;
	}

}

void
rewrite_update_outer_join(Node *stmt, CmdType command, RangeVar *target)
{
	switch (command)
	{
		case CMD_UPDATE:
			{
				UpdateStmt *update_stmt = (UpdateStmt *) stmt;
				List	   *fromClause = update_stmt->fromClause;

				if (fromClause && target_in_outer_join(fromClause, target))
					add_target_ctid_not_null_clause(&update_stmt->whereClause, target);
				break;
			}
		case CMD_DELETE:
			{
				DeleteStmt *delete_stmt = (DeleteStmt *) stmt;
				List	   *fromClause = delete_stmt->usingClause;

				if (fromClause && target_in_outer_join(fromClause, target))
					add_target_ctid_not_null_clause(&delete_stmt->whereClause, target);
				break;
			}
		default:
			return;
	}
}

/* 
 * Prior to analysis of the setop (i.e. UNION) tree, move the ORDER BY clause
 * down to the leftmost SELECT statement. This is to account for T-SQL behavior,
 * where UNION ORDER BY names are resolved according to the leftmost select.
 */
void
pre_transform_setop_tree(SelectStmt *stmt, SelectStmt *leftmostSelect)
{
	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	leftmostSelect->sortClause = stmt->sortClause;
}

/*
 * Append the target lists of the leaf queries under a set operation node.
 */
static List *
get_setop_leaf_tlists(ParseState *pstate, Node *node, List *tlists)
{
	check_stack_depth();

	if (IsA(node, SetOperationStmt))
	{
		SetOperationStmt *op = (SetOperationStmt *) node;

		tlists = get_setop_leaf_tlists(pstate, op->larg, tlists);
		return get_setop_leaf_tlists(pstate, op->rarg, tlists);
	}
	else if (IsA(node, RangeTblRef))
	{
		RangeTblRef *rtref = (RangeTblRef *) node;
		RangeTblEntry *rte;

		if (rtref->rtindex <= 0 ||
			rtref->rtindex > list_length(pstate->p_rtable))
			elog(ERROR, "invalid RangeTblRef %d", rtref->rtindex);
		rte = rt_fetch(rtref->rtindex, pstate->p_rtable);
		return lappend(tlists, rte->subquery->targetList);
	}
	elog(ERROR, "unrecognized node type: %d", (int) nodeTag(node));
	return NIL;
}

/*
 * Whether a set operation leaf query groups, removes duplicates, sorts or
 * partitions a window on the target entry.
 */
static bool
setop_leaf_sorts_on(Query *leaf, TargetEntry *tle)
{
	Index		ref = tle->ressortgroupref;
	ListCell   *lc;

	if (ref == 0)
		return false;
	if (get_sortgroupref_clause_noerr(ref, leaf->groupClause) ||
		get_sortgroupref_clause_noerr(ref, leaf->distinctClause) ||
		get_sortgroupref_clause_noerr(ref, leaf->sortClause))
		return true;
	foreach(lc, leaf->windowClause)
	{
		WindowClause *wc = (WindowClause *) lfirst(lc);

		if (get_sortgroupref_clause_noerr(ref, wc->partitionClause) ||
			get_sortgroupref_clause_noerr(ref, wc->orderClause))
			return true;
	}
	return false;
}

/*
 * Cast a leaf query's target list to its parent node's types in place, except
 * for a column whose type changes and that the leaf groups, sorts, removes
 * duplicates or partitions a window on (setop_leaf_sorts_on): its
 * SortGroupClause operators belong to the old type, so the planner casts it
 * above the leaf instead (tsql_setop_child_tlist). float and real results are
 * also left to the planner, so that the leaf aggregates and groups on the
 * values before the cast. A same-type length change (char(5) under char(10))
 * is always cast in place: grouping on the wider value gives the same groups,
 * and a UNION ALL of same-type leaves can be flattened into an append
 * relation that never reaches the planner hook.
 */
static void
fix_setop_leaf_typmods(ParseState *pstate, Node *leaf, SetOperationStmt *op)
{
	Query	   *leafq;
	ListCell   *lc;
	ListCell   *typl;
	ListCell   *typmodl;

	Assert(IsA(leaf, RangeTblRef));
	leafq = rt_fetch(((RangeTblRef *) leaf)->rtindex,
					 pstate->p_rtable)->subquery;

	forthree(lc, leafq->targetList, typl, op->colTypes,
			 typmodl, op->colTypmods)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);
		Node	   *expr = (Node *) tle->expr;
		Oid			type = lfirst_oid(typl);
		int32		typmod = lfirst_int(typmodl);
		Node	   *coerced;

		if (exprType(expr) == type)
		{
			if (exprTypmod(expr) == typmod)
				continue;
		}
		else if (setop_leaf_sorts_on(leafq, tle) ||
				 type == FLOAT8OID || type == FLOAT4OID)
			continue;

		coerced = coerce_to_target_type(pstate, expr, exprType(expr),
										type, typmod, COERCION_IMPLICIT,
										COERCE_IMPLICIT_CAST, -1);
		if (coerced)
		{
			/* the leaf may group on it */
			assign_expr_collations(pstate, coerced);
			tle->expr = (Expr *) coerced;
		}
	}
}

/*
 * Set the T-SQL result type, typmod and collation of a set operation node and
 * of the nodes under it. As in T-SQL, each node gets its own type, chosen from
 * all the leaves under it at once (PG compares two at a time, which differs
 * for example when both are NULL), and the planner casts each child to its
 * parent's type after the child's GROUP BY / DISTINCT / ORDER BY
 * (generate_setop_tlist, tsql_setop_child_tlist). An inner node takes its
 * parent's type when it is a UNION ALL (it removes no duplicates, and T-SQL
 * converts its rows straight to the parent's type), a UNION under a UNION
 * (T-SQL runs a chain of UNIONs as one node) or all its leaves are untyped,
 * and its parent's typmod when it has the parent's type.
 */
static void
fix_setop_node_types(ParseState *pstate, SetOperationStmt *op,
					 SetOperationStmt *parent, bool recursive)
{
	List	   *tlists;
	List	   *types = NIL;
	List	   *typmods = NIL;
	List	   *colls = NIL;
	List	   *groupClauses = NIL;
	int			ncols = list_length(op->colTypes);

	check_stack_depth();
	tlists = get_setop_leaf_tlists(pstate, (Node *) op, NIL);

	for (int i = 0; i < ncols; i++)
	{
		List	   *exprs = NIL;
		List	   *coerced = NIL;
		ListCell   *lc;
		bool		untyped = true;
		Oid			type;
		int32		typmod;
		Oid			coll;

		foreach(lc, tlists)
		{
			TargetEntry *tle = list_nth((List *) lfirst(lc), i);

			exprs = lappend(exprs, tle->expr);
			if (exprType((Node *) tle->expr) != UNKNOWNOID)
				untyped = false;
		}

		if (parent &&
			(untyped ||
			 (op->op == SETOP_UNION &&
			  (op->all || (parent->op == SETOP_UNION && !parent->all)))))
		{
			type = list_nth_oid(parent->colTypes, i);
			typmod = list_nth_int(parent->colTypmods, i);
			coll = list_nth_oid(parent->colCollations, i);
		}
		else
		{
			type = select_common_type(pstate, exprs,
									  "UNION/INTERSECT/EXCEPT", NULL);
			typmod = select_common_typmod(pstate, exprs, type);
			if (parent && type == list_nth_oid(parent->colTypes, i))
				typmod = list_nth_int(parent->colTypmods, i);

			/* only to choose the collation */
			foreach(lc, exprs)
			{
				Node	   *expr = (Node *) lfirst(lc);
				Node	   *c;

				c = coerce_to_target_type(pstate, expr, exprType(expr),
										  type, typmod, COERCION_IMPLICIT,
										  COERCE_IMPLICIT_CAST, -1);

				coerced = lappend(coerced, c ? c : expr);
			}
			coll = select_common_collation(pstate, coerced, false);
		}

		/* duplicate removal must use the operators of the node's type */
		if (op->groupClauses)
			groupClauses = lappend(groupClauses,
								   type == list_nth_oid(op->colTypes, i) ?
								   list_nth(op->groupClauses, i) :
								   makeSortGroupClauseForSetOp(type, recursive));

		types = lappend_oid(types, type);
		typmods = lappend_int(typmods, typmod);
		colls = lappend_oid(colls, coll);
		list_free(exprs);
		list_free(coerced);
	}

	op->colTypes = types;
	op->colTypmods = typmods;
	op->colCollations = colls;
	if (op->groupClauses)
		op->groupClauses = groupClauses;
	list_free(tlists);

	if (IsA(op->larg, SetOperationStmt))
		fix_setop_node_types(pstate, (SetOperationStmt *) op->larg, op, false);
	else
		fix_setop_leaf_typmods(pstate, op->larg, op);
	if (IsA(op->rarg, SetOperationStmt))
		fix_setop_node_types(pstate, (SetOperationStmt *) op->rarg, op, false);
	else
		fix_setop_leaf_typmods(pstate, op->rarg, op);
}

/*
 * Fix the types of a T-SQL set operation tree and of the top-level target
 * list that reads its result.
 */
static void
fix_setop_typmods(ParseState *pstate, Query *qry)
{
	SetOperationStmt *top = (SetOperationStmt *) qry->setOperations;
	bool		recursive;
	ListCell   *tlistl;
	ListCell   *typl;
	ListCell   *typmodl;
	ListCell   *colll;

	recursive = pstate->p_parent_cte && pstate->p_parent_cte->cterecursive;
	fix_setop_node_types(pstate, top, NULL, recursive);

	forfour(tlistl, qry->targetList, typl, top->colTypes,
			typmodl, top->colTypmods, colll, top->colCollations)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(tlistl);
		Var		   *var = (Var *) tle->expr;

		Assert(IsA(var, Var));
		tle->expr = (Expr *) makeVar(var->varno, var->varattno, lfirst_oid(typl),
									 lfirst_int(typmodl), lfirst_oid(colll), 0);
	}
}

/* 
 * This hook is called for set operations after the tree has been analyzed
 * and before any ORDER BYs are handled
 * 
 * First, all target lists are re-processed to reflect the 
 * correct types and typmods
 * 
 * To support sort clauses with table names and aliases, we moved the sortclause
 * into the leftmost select in pre_transform_setop_tree. Now, rebuild
 * the sort clause using column index numbers. This will ensure the correct
 * sort operators are used if the column's type has changed.
 */
void 
pre_transform_setop_sort_clause(ParseState *pstate, Query *qry, List *sortClause, Query *leftmostQuery)
{
	ListCell *leftsort_lc, *topsort_lc, *leftlist_lc;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	forboth(leftsort_lc, leftmostQuery->sortClause, topsort_lc, sortClause)
	{
		SortGroupClause *left_sortcl = (SortGroupClause*) lfirst(leftsort_lc);
		SortBy			*top_sortby = (SortBy*) lfirst(topsort_lc);
		A_Const			*n = makeNode(A_Const);

		/* Find the index of the corresponding TLE */
		foreach(leftlist_lc, leftmostQuery->targetList)
		{
			TargetEntry *tle = (TargetEntry*) lfirst(leftlist_lc);
			
			if (tle->ressortgroupref != left_sortcl->tleSortGroupRef)
				continue;

			/* Throw an error if the entry was not explicitly included in the select list */
			if (tle->resjunk)
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						errmsg("ORDER BY items must appear in the select list if the statement contains a UNION, INTERSECT or EXCEPT operator."),
						parser_errposition(pstate, exprLocation((Node*)tle->expr))));
			
			n->val.ival.type = T_Integer;
			n->val.ival.ival = foreach_current_index(leftlist_lc) + 1;
			n->location = -1;
			break;
		}
		top_sortby->node = (Node*) n;
	}

	/* the ORDER BY belongs to the set operation, not to its leftmost leaf */
	leftmostQuery->sortClause = NIL;

	fix_setop_typmods(pstate, qry);
}

/*
 * Find the set operation node whose colTypes list is the given list.
 * fix_setop_node_types gives every node its own list, and the planner passes
 * the parent node's list when it casts a child, so pointer equality
 * identifies that node.
 */
static SetOperationStmt *
find_setop_by_coltypes(Node *node, List *colTypes)
{
	SetOperationStmt *op;
	SetOperationStmt *found;

	check_stack_depth();
	if (!node || !IsA(node, SetOperationStmt))
		return NULL;
	op = (SetOperationStmt *) node;
	if (op->colTypes == colTypes)
		return op;
	found = find_setop_by_coltypes(op->larg, colTypes);
	return found ? found : find_setop_by_coltypes(op->rarg, colTypes);
}

/*
 * Whether PostgreSQL analysis could have given a set operation child of
 * these column types this parent. PostgreSQL only unites types of one
 * category with an implicit cast to the result type, so a child outside
 * those rules belongs to a tree that T-SQL analysis built.
 */
static bool
setop_child_follows_pg_rules(List *colTypes, List *input_tlist)
{
	ListCell   *typl;
	ListCell   *lc;

	forboth(typl, colTypes, lc, input_tlist)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);
		Oid			target = lfirst_oid(typl);
		Oid			source = exprType((Node *) tle->expr);

		if (source == target || source == UNKNOWNOID)
			continue;
		if (TypeCategory(getBaseType(source)) !=
			TypeCategory(getBaseType(target)) ||
			!can_coerce_type(1, &source, &target, COERCION_IMPLICIT))
			return false;
	}
	return true;
}

/*
 * The planner's target list for a set operation child: the previous hook's,
 * or generate_setop_tlist()'s.
 */
static List *
build_setop_child_tlist(PlannerInfo *root, List *colTypes,
						List *colCollations, Index varno,
						bool hack_constants, List *input_tlist,
						List *refnames_tlist, bool *trivial_tlist)
{
	if (prev_setop_child_tlist_hook)
		return (*prev_setop_child_tlist_hook) (root, colTypes, colCollations,
											   varno, hack_constants,
											   input_tlist, refnames_tlist,
											   trivial_tlist);
	return generate_setop_tlist(colTypes, colCollations, varno,
								hack_constants, input_tlist,
								refnames_tlist, trivial_tlist);
}

/*
 * setop_child_tlist_hook: builds the target list that casts a set operation
 * child (a leaf query or a nested set operation) to its parent's types, in
 * place of generate_setop_tlist().
 *
 * root is the planner state of the query that owns the set operation tree,
 * colTypes and colCollations are the parent node's column lists, varno is
 * the range table index the child's Vars use (0 for a nested node),
 * hack_constants copies leaf constants up as generate_setop_tlist() does,
 * input_tlist is the child's target list and refnames_tlist gives the
 * column names. *trivial_tlist is an output: it is set to false when any
 * column needs a cast or relabel, and the caller then adds a projection.
 *
 * The planner casts with typmod -1; this applies the parent's T-SQL typmod
 * chosen by fix_setop_node_types (e.g. the length of char(5) UNION
 * nchar(10)). A PostgreSQL-parsed set operation only has a result typmod
 * when every input already has that type and typmod, so this never changes
 * it.
 */
List *
tsql_setop_child_tlist(PlannerInfo *root, List *colTypes,
					   List *colCollations, Index varno,
					   bool hack_constants, List *input_tlist,
					   List *refnames_tlist, bool *trivial_tlist)
{
	SetOperationStmt *op;
	List	   *tlist;
	List	   *result = NIL;
	ListCell   *lc;
	ListCell   *typl;
	ListCell   *typmodl;
	ListCell   *colll;

	/*
	 * A PostgreSQL-dialect statement can read a set operation tree that
	 * T-SQL analysis built (a T-SQL view); its casts need the T-SQL rules.
	 */
	if (!tsql_coercion_rules_apply() &&
		!setop_child_follows_pg_rules(colTypes, input_tlist))
	{
		push_tsql_setop_planner_casts();
		PG_TRY();
		{
			tlist = build_setop_child_tlist(root, colTypes, colCollations,
											varno, hack_constants,
											input_tlist, refnames_tlist,
											trivial_tlist);
		}
		PG_FINALLY();
		{
			pop_tsql_setop_planner_casts();
		}
		PG_END_TRY();
	}
	else
		tlist = build_setop_child_tlist(root, colTypes, colCollations,
										varno, hack_constants, input_tlist,
										refnames_tlist, trivial_tlist);

	op = find_setop_by_coltypes(root->parse->setOperations, colTypes);
	if (!op || list_length(op->colTypmods) != list_length(tlist))
		return tlist;

	forfour(lc, tlist, typl, op->colTypes, typmodl, op->colTypmods,
			colll, op->colCollations)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);
		Node	   *expr = (Node *) tle->expr;
		Oid			type = lfirst_oid(typl);
		int32		typmod = lfirst_int(typmodl);
		Oid			coll = lfirst_oid(colll);
		Node	   *newexpr = NULL;

		if (typmod >= 0 && exprType(expr) == type &&
			exprTypmod(expr) != typmod)
			newexpr = coerce_to_target_type(NULL, expr, type, type, typmod,
											COERCION_IMPLICIT,
											COERCE_IMPLICIT_CAST, -1);
		if (newexpr)
		{
			if (exprCollation(newexpr) != coll)
				newexpr = (Node *) applyRelabelType(newexpr, type, typmod,
													coll,
													COERCE_IMPLICIT_CAST,
													-1, false);
			tle = flatCopyTargetEntry(tle);
			tle->expr = (Expr *) newexpr;
			*trivial_tlist = false;
		}
		result = lappend(result, tle);
	}
	return result;
}

/*
 * Whether a set operation child's output type, or its typmod when the parent
 * has one, differs from its parent's. The child's columns are a leaf query's
 * non-junk target list or a nested node's column lists.
 */
static bool
setop_child_type_differs(Query *query, Node *child, SetOperationStmt *parent)
{
	ListCell   *typl = list_head(parent->colTypes);
	ListCell   *typmodl = list_head(parent->colTypmods);
	ListCell   *lc;

	if (IsA(child, SetOperationStmt))
	{
		SetOperationStmt *op = (SetOperationStmt *) child;
		ListCell   *ctypmodl;

		forboth(lc, op->colTypes, ctypmodl, op->colTypmods)
		{
			if (lfirst_oid(lc) != lfirst_oid(typl) ||
				(lfirst_int(typmodl) >= 0 &&
				 lfirst_int(ctypmodl) != lfirst_int(typmodl)))
				return true;
			typl = lnext(parent->colTypes, typl);
			typmodl = lnext(parent->colTypmods, typmodl);
		}
		return false;
	}

	foreach(lc, rt_fetch(((RangeTblRef *) child)->rtindex,
						 query->rtable)->subquery->targetList)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);

		if (tle->resjunk)
			continue;
		if (exprType((Node *) tle->expr) != lfirst_oid(typl) ||
			(lfirst_int(typmodl) >= 0 &&
			 exprTypmod((Node *) tle->expr) != lfirst_int(typmodl)))
			return true;
		typl = lnext(parent->colTypes, typl);
		typmodl = lnext(parent->colTypmods, typmodl);
	}
	return false;
}

/*
 * Range table index of the leftmost leaf under a set operation node.
 */
static int
setop_leftmost_rtindex(Node *node)
{
	while (IsA(node, SetOperationStmt))
		node = ((SetOperationStmt *) node)->larg;
	return ((RangeTblRef *) node)->rtindex;
}

/*
 * Explicit cast of expr to the type, typmod and collation of column col of
 * a set operation node. Returns expr when no cast exists.
 */
static Node *
make_setop_cast(Node *expr, SetOperationStmt *op, int col)
{
	Oid			coll = list_nth_oid(op->colCollations, col);
	Node	   *cast;

	cast = coerce_to_target_type(NULL, expr, exprType(expr),
								 list_nth_oid(op->colTypes, col),
								 list_nth_int(op->colTypmods, col),
								 COERCION_EXPLICIT, COERCE_EXPLICIT_CAST, -1);
	if (!cast)
		return expr;
	/* the collation that parse analysis derives for the printed cast */
	assign_expr_collations(NULL, cast);
	if (OidIsValid(coll) && exprCollation(cast) != coll)
	{
		CollateExpr *collate = makeNode(CollateExpr);

		collate->arg = (Expr *) cast;
		collate->collOid = coll;
		collate->location = -1;
		cast = (Node *) collate;
	}
	return cast;
}

/*
 * Make the query SELECT CAST(c1 AS <type>) AS c1, ... FROM (<child>) AS
 * <alias>, which casts each column of child to its parent's type and typmod.
 */
static Query *
make_setop_cast_query(Query *child, const char *alias,
					  SetOperationStmt *parent)
{
	Query	   *query = makeNode(Query);
	RangeTblEntry *rte = makeNode(RangeTblEntry);
	RangeTblRef *rtr = makeNode(RangeTblRef);
	List	   *colnames = NIL;
	ListCell   *lc;
	int			col = 0;
	AttrNumber	attno = 0;
	Expr	   *cast;

	foreach(lc, child->targetList)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);
		Node	   *expr;
		char	   *name;

		if (tle->resjunk)
			continue;
		name = pstrdup(tle->resname ? tle->resname : "?column?");
		colnames = lappend(colnames, makeString(name));
		/* parse analysis resolves an untyped subquery column to text */
		if (exprType((Node *) tle->expr) == UNKNOWNOID)
			expr = (Node *) makeVar(1, ++attno, TEXTOID, -1,
									DEFAULT_COLLATION_OID, 0);
		else
			expr = (Node *) makeVar(1, ++attno, exprType((Node *) tle->expr),
									exprTypmod((Node *) tle->expr),
									exprCollation((Node *) tle->expr), 0);
		cast = (Expr *) make_setop_cast(expr, parent, col++);
		query->targetList = lappend(query->targetList,
									makeTargetEntry(cast, attno, name, false));
	}

	rte->rtekind = RTE_SUBQUERY;
	rte->subquery = child;
	rte->alias = makeAlias(alias, NIL);
	rte->eref = makeAlias(alias, colnames);
	rte->inFromCl = true;
	rtr->rtindex = 1;

	query->commandType = CMD_SELECT;
	query->querySource = QSRC_ORIGINAL;
	query->canSetTag = true;
	query->rtable = list_make1(rte);
	query->jointree = makeFromExpr(list_make1(rtr), NULL);
	return query;
}

/*
 * Make a query that reads a nested set operation node. Its range table is a
 * shallow copy of the outer one, so the node's RangeTblRefs keep their
 * indexes.
 */
static Query *
make_setop_node_query(Query *outer, SetOperationStmt *op)
{
	Query	   *query = makeNode(Query);
	int			leftmost = setop_leftmost_rtindex((Node *) op);
	Query	   *leftq = rt_fetch(leftmost, outer->rtable)->subquery;
	ListCell   *lc;
	ListCell   *typl = list_head(op->colTypes);
	ListCell   *typmodl = list_head(op->colTypmods);
	ListCell   *colll = list_head(op->colCollations);
	AttrNumber	attno = 0;

	foreach(lc, leftq->targetList)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);
		Var		   *var;
		char	   *name;

		if (tle->resjunk)
			continue;
		name = pstrdup(tle->resname ? tle->resname : "?column?");
		var = makeVar(leftmost, ++attno, lfirst_oid(typl),
					  lfirst_int(typmodl), lfirst_oid(colll), 0);
		query->targetList = lappend(query->targetList,
									makeTargetEntry((Expr *) var, attno,
													name, false));
		typl = lnext(op->colTypes, typl);
		typmodl = lnext(op->colTypmods, typmodl);
		colll = lnext(op->colCollations, colll);
	}

	query->commandType = CMD_SELECT;
	query->querySource = QSRC_ORIGINAL;
	query->canSetTag = true;
	query->rtable = list_copy(outer->rtable);
	query->jointree = makeFromExpr(NIL, NULL);
	query->setOperations = (Node *) op;
	return query;
}

/*
 * Add delta to the outer references of the leaf queries under a set
 * operation node that moved delta levels down the query tree.
 */
static void
setop_leaves_sublevels_up(Query *query, Node *node, int delta)
{
	check_stack_depth();
	if (IsA(node, SetOperationStmt))
	{
		setop_leaves_sublevels_up(query, ((SetOperationStmt *) node)->larg,
								  delta);
		setop_leaves_sublevels_up(query, ((SetOperationStmt *) node)->rarg,
								  delta);
		return;
	}
	IncrementVarSublevelsUp((Node *) rt_fetch(((RangeTblRef *) node)->rtindex,
											  query->rtable)->subquery,
							delta, 1);
}

/*
 * Wrap a set operation child in make_setop_cast_query when its type differs
 * from its parent's, after doing the same for the child's own children. A
 * leaf query is wrapped inside its range table entry. A nested node becomes a
 * leaf that reads it, stored in the range table slot of its leftmost leaf,
 * which the outer tree no longer references.
 */
static Node *
deparse_setop_child(Query *query, Node *child, SetOperationStmt *parent)
{
	RangeTblEntry *rte;
	int			rtindex;

	check_stack_depth();
	if (IsA(child, SetOperationStmt))
	{
		SetOperationStmt *op = (SetOperationStmt *) child;

		op->larg = deparse_setop_child(query, op->larg, op);
		op->rarg = deparse_setop_child(query, op->rarg, op);
	}
	else
	{
		ListCell   *lc;
		int			col = 0;

		/* an untyped NULL prints as NULL::unknown, which no type accepts */
		foreach(lc, rt_fetch(((RangeTblRef *) child)->rtindex,
							 query->rtable)->subquery->targetList)
		{
			TargetEntry *tle = (TargetEntry *) lfirst(lc);

			if (tle->resjunk)
				continue;
			if (IsA(tle->expr, Const) && tle->ressortgroupref == 0 &&
				((Const *) tle->expr)->consttype == UNKNOWNOID &&
				((Const *) tle->expr)->constisnull)
				tle->expr = (Expr *) make_setop_cast((Node *) tle->expr,
													 parent, col);
			col++;
		}
	}
	if (!setop_child_type_differs(query, child, parent))
		return child;

	rtindex = setop_leftmost_rtindex(child);
	rte = rt_fetch(rtindex, query->rtable);
	if (IsA(child, SetOperationStmt))
	{
		RangeTblEntry *newrte = copyObject(rte);
		RangeTblRef *rtr = makeNode(RangeTblRef);
		Query	   *nodeq;

		nodeq = make_setop_node_query(query, (SetOperationStmt *) child);
		setop_leaves_sublevels_up(nodeq, child, 2);
		newrte->subquery = make_setop_cast_query(nodeq, "s", parent);
		list_nth_cell(query->rtable, rtindex - 1)->ptr_value = newrte;
		rtr->rtindex = rtindex;
		return (Node *) rtr;
	}
	IncrementVarSublevelsUp((Node *) rte->subquery, 1, 1);
	rte->subquery = make_setop_cast_query(rte->subquery, "s", parent);
	return child;
}

/*
 * deparse_setop_query_hook: a T-SQL set operation node has its own type, and
 * the planner casts each child to its parent's type (tsql_setop_child_tlist),
 * so a child's type can differ from its parent's in a way that PostgreSQL's
 * set operation rules do not derive from the printed query, e.g. varchar
 * UNION int or char(5) UNION nchar(10). Print each such child as a query that
 * casts it to its parent's type, so that pg_dump and major version upgrade
 * recreate a view with the same column types and rows. A query whose children
 * all have their parent's types prints unchanged.
 */
Query *
tsql_deparse_setop_query(Query *query)
{
	SetOperationStmt *top;

	if (prev_deparse_setop_query_hook)
		query = (*prev_deparse_setop_query_hook) (query);
	if (query->setOperations == NULL)
		return query;

	query = copyObject(query);
	top = (SetOperationStmt *) query->setOperations;
	top->larg = deparse_setop_child(query, top->larg, top);
	top->rarg = deparse_setop_child(query, top->rarg, top);
	return query;
}

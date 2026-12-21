#include "postgres.h"

#include <unistd.h>

#include "access/genam.h"
#include "access/heapam.h"
#include "access/htup.h"
#include "access/relation.h"
#include "access/reloptions.h"
#include "access/stratnum.h"
#include "access/table.h"
#include "access/transam.h"
#include "access/xact.h"
#include "catalog/catalog.h"
#include "catalog/dependency.h"
#include "catalog/heap.h"
#include "catalog/namespace.h"
#include "catalog/objectaccess.h"
#include "catalog/pg_aggregate.h"
#include "catalog/pg_attrdef_d.h"
#include "catalog/pg_attrdef.h"
#include "catalog/pg_authid.h"
#include "catalog/pg_constraint.h"
#include "catalog/pg_database.h"
#include "catalog/pg_db_role_setting.h"
#include "catalog/pg_depend.h"	/* Required in handle_bbf_view_binding_on_object_drop to access pg_rewrite dependencies */
#include "catalog/pg_namespace.h"
#include "catalog/pg_operator.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_rewrite.h"
#include "catalog/pg_sequence.h"
#include "catalog/pg_tablespace.h"
#include "catalog/pg_trigger.h"
#include "catalog/pg_trigger_d.h"
#include "catalog/pg_type.h"
#include "commands/comment.h"
#include "commands/copy.h"
#include "commands/dbcommands.h"
#include "commands/explain.h"
#include "commands/extension.h"
#include "commands/proclang.h"
#include "commands/tablecmds.h"
#include "commands/trigger.h"
#include "commands/view.h"
#include "common/logging.h"
#include "executor/execExpr.h"
#include "executor/nodeFunctionscan.h"
#include "executor/spi.h"
#include "executor/spi_priv.h"
#include "common/hashfn.h"
#include "funcapi.h"
#include "libpq/libpq.h"
#include "miscadmin.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "optimizer/clauses.h"
#include "optimizer/optimizer.h"
#include "optimizer/paths.h"
#include "optimizer/planner.h"
#include "optimizer/restrictinfo.h"
#include "parser/analyze.h"
#include "parser/parse_clause.h"
#include "parser/parse_coerce.h"
#include "parser/parse_expr.h"
#include "parser/parse_func.h"
#include "parser/parse_oper.h"
#include "parser/parse_param.h"
#include "parser/parse_relation.h"
#include "parser/parse_target.h"
#include "parser/parse_type.h"
#include "parser/parsetree.h"
#include "parser/parse_utilcmd.h"
#include "parser/parser.h"
#include "parser/scanner.h"
#include "parser/scansup.h"
#include "replication/logical.h"
#include "rewrite/rewriteHandler.h"
#include "rewrite/rewriteSupport.h"
#include "storage/lock.h"
#include "storage/sinvaladt.h"
#include "tcop/utility.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/inval.h"
#include "utils/lsyscache.h"
#include "utils/numeric.h"
#include "utils/pg_locale.h"
#include "utils/queryenvironment.h"
#include "utils/rel.h"
#include "utils/relcache.h"
#include "utils/ruleutils.h"
#include "utils/snapmgr.h"
#include "utils/syscache.h"
#include "utils/xml.h"
#include <math.h>
#include "pgstat.h"
#include "backend_parser/scanner.h"
#include "hooks.h"
#include "pltsql.h"
#include "guc.h"
#include "pltsql_node/pltsql_serialize.h"
#include "pltsql_permissions.h"
#include "pl_explain.h"
#include "catalog.h"
#include "babelfish_version.h"
#include "antlr_batch_parse_cache.h"
#include "dbcmds.h"
#include "rolecmds.h"
#include "session.h"
#include "multidb.h"
#include "tsql_analyze.h"
#include "table_variable_mvcc.h"
#include "bbf_parallel_query.h"
#include "extendedproperty.h"

#ifdef USE_LIBXML
#include <libxml/tree.h>
#include <libxml/xpath.h>
#include <libxml/xpathInternals.h>
#endif							/* USE_LIBXML */

#define TDS_NUMERIC_MAX_PRECISION	38
#define MAX_BINARY_SIZE 8000

/* Constants for UNPIVOT info list structure */
#define UNPIVOT_TAG_INDEX           0  /* "UNPIVOT" string tag */
#define UNPIVOT_ALIAS_INDEX         1  /* Alias name for the unpivot operation */
#define UNPIVOT_DIMENSION_COL_INDEX 2  /* Dimension column name */
#define UNPIVOT_MEASURE_COL_INDEX   3  /* Measure column name */
#define UNPIVOT_SOURCE_ALIAS_INDEX  4  /* Source table alias */
#define UNPIVOT_SOURCE_COLS_INDEX   5  /* List of source columns */
#define UNPIVOT_NODE_INDEX          6  /* Transformed node (JoinExpr) */

extern bool babelfish_dump_restore;
extern char *babelfish_dump_restore_min_oid;
extern bool pltsql_quoted_identifier;
extern bool pltsql_ansi_nulls;

typedef enum PltsqlInitPrivsOptions
{
	SAVE_INIT_PRIVS,
	DISCARD_INIT_PRIVS,
	ERROR_INIT_PRIVS
} PltsqlInitPrivsOptions;


/*****************************************
 * 			General Hooks
 *****************************************/

static bool is_bbf_tds_connection(void);

/*****************************************
 * 			Catalog Hooks
 *****************************************/
IsExtendedCatalogHookType PrevIsExtendedCatalogHook = NULL;
IsToastRelationHookType PrevIsToastRelationHook = NULL;
IsToastClassHookType PrevIsToastClassHook = NULL;

static bool PlTsqlMatchNamedCall(HeapTuple proctup, int nargs, List *argnames,
								 bool include_out_arguments, int pronargs,
								 int **argnumbers, List **defaults);
static bool match_pltsql_func_call(HeapTuple proctup, int nargs, List *argnames,
								   bool include_out_arguments, int **argnumbers,
								   List **defaults, bool expand_defaults, bool expand_variadic,
								   bool *use_defaults, bool *any_special,
								   bool *variadic, Oid *va_elem_type);
static ObjectAddress get_trigger_object_address(List *object, Relation *relp, bool missing_ok, bool object_from_input);
Oid			get_tsql_trigger_oid(List *object, const char *tsql_trigger_name, bool object_from_input);
static Node *transform_like_in_add_constraint(Node *node);
char** fetch_func_input_arg_names(HeapTuple func_tuple);

/*****************************************
 * 			Analyzer Hooks
 *****************************************/
static int	pltsql_set_target_table_alternative(ParseState *pstate, Node *stmt, CmdType command);
static Node *pltsql_transform_update_qual(ParseState *pstate, UpdateStmt *stmt, Query *query);
static void post_transform_delete(ParseState *pstate, DeleteStmt *stmt, Query *query);
static void handle_returning_qualifiers(Query *query, ReturningClause *returningClause, ParseState *pstate);
static void check_insert_row(List *icolumns, List *exprList, Oid relid);
static void pltsql_post_transform_column_definition(ParseState *pstate, RangeVar *relation, ColumnDef *column, List **alist);
static void pltsql_post_transform_table_definition(ParseState *pstate, RangeVar *relation, char *relname, List **alist);
static void pre_transform_target_entry(ResTarget *res, ParseState *pstate, ParseExprKind exprKind);
static void pltsql_post_transform_target_entry(TargetEntry *te, ResTarget *res, ParseState *pstate, ParseExprKind exprKind);
static bool tle_name_comparison(const char *tlename, const char *identifier);
static void resolve_target_list_unknowns(ParseState *pstate, List *targetlist);
static inline bool is_identifier_char(unsigned char c);
static int	find_attr_by_name_from_relation(Relation rd, const char *attname, bool sysColOK);
static void pre_transform_insert(ParseState *pstate, InsertStmt *stmt, Query *query);
static void modify_RangeTblFunction_tupdesc(char *funcname, Node *expr, TupleDesc *tupdesc);
static void sort_nulls_first(SortGroupClause * sortcl, bool reverse);
static int getDefaultPosition(const List *default_positions, const ListCell *def_idx, int argPosition);
static List* replace_pltsql_function_defaults(HeapTuple func_tuple, List *defaults, List *fargs);
static Node* optimize_explicit_cast(ParseState *pstate, Node *node);

static ResTarget* make_restarget_from_cstr_list(List * l);
static SortByNulls unique_constraint_nulls_ordering(ConstrType constraint_type,
													SortByDir ordering);
static void transform_pivot_clause(ParseState *pstate, SelectStmt *stmt);
static void transform_unpivot_clause(ParseState *pstate, SelectStmt *stmt);
static bool transform_unpivot_clause_recursive(Node **node, List **measure_cols, List **unpivot_src_cols);
static void transform_tsql_select_statement(ParseState *pstate, SelectStmt *stmt);
static void transform_percent_clause(ParseState *pstate, SelectStmt *stmt);
static SelectStmt *handle_group_by_percent_count(SelectStmt *stmt);
static List* filter_star_targetlist_for_unpivot(ParseState *pstate, SelectStmt *stmt, List **source_cols);
static bool repair_broken_views(Query *parsetree);

/*****************************************
 * 			Commands Hooks
 *****************************************/
static int	find_attr_by_name_from_column_def_list(const char *attributeName, const List *columns);
static void pltsql_drop_func_default_positions(Oid objectId);
static void fill_missing_values_in_copyfrom(Relation rel, Datum *values, bool *nulls);

/*****************************************
 * 			Utility Hooks
 *****************************************/
static void pltsql_report_proc_not_found_error(List *names, List *fargs, List *argnames, Oid *input_typeids, int nargs, ParseState *pstate, int location, bool proc_call);
extern PLtsql_execstate *get_outermost_tsql_estate(int *nestlevel);
extern PLtsql_execstate *get_current_tsql_estate();
static void pltsql_store_view_definition(const char *queryString, ObjectAddress address);
static void pltsql_drop_view_definition(Oid objectId);
static void preserve_view_constraints_from_base_table(ColumnDef *col, Oid tableOid, AttrNumber colId);
static bool pltsql_detect_numeric_overflow(int weight, int dscale, int first_block, int numeric_base);
static void insert_pltsql_function_defaults(HeapTuple func_tuple, List *defaults, Node **argarray);
static int	print_pltsql_function_arguments(StringInfo buf, HeapTuple proctup, bool print_table_args, bool print_defaults);
static void pltsql_validate_var_datatype_scale(const TypeName *typeName, Type typ);
static bool pltsql_bbfCustomProcessUtility(ParseState *pstate,
									  PlannedStmt *pstmt,
									  const char *queryString,
									  ProcessUtilityContext context,
									  ParamListInfo params, QueryCompletion *qc);
extern void pltsql_bbfSelectIntoUtility(ParseState *pstate, PlannedStmt *pstmt, const char *queryString, 
					QueryEnvironment *queryEnv, ParamListInfo params, QueryCompletion *qc, ObjectAddress *address);
static void handle_grantstmt_for_dbsecadmin(ObjectType objType, Oid objId, Oid ownerId, AclMode privileges, Oid *grantorId, AclMode *grantOptions);

/*****************************************
 * 			Executor Hooks
 *****************************************/
static void pltsql_ExecutorStart(QueryDesc *queryDesc, int eflags);
static void pltsql_ExecutorRun(QueryDesc *queryDesc, ScanDirection direction, uint64 count);
static void pltsql_ExecutorFinish(QueryDesc *queryDesc);
static void pltsql_ExecutorEnd(QueryDesc *queryDesc);
static bool pltsql_bbfViewHasInsteadofTrigger(Relation view, CmdType event);
static Datum adjust_numeric_result(Plan *plan, Node *expr, Datum result, bool result_isnull, Oid result_type, int32 result_typmod);
static void pltsql_ExecUpdateResultTypeTL(PlanState *planstate, TupleDesc desc);

static bool plsql_TriggerRecursiveCheck(ResultRelInfo *resultRelInfo);
static bool bbf_check_rowcount_hook(int es_processed);

extern bool called_for_tsql_itvf_func();
static void is_function_pg_stat_valid(FunctionCallInfo fcinfo,
									  PgStat_FunctionCallUsage *fcu,
									  char prokind, bool finalize);
static AclResult pltsql_ExecFuncProc_AclCheck(Oid funcid, Expr *expr);
static bool allow_storing_init_privs(Oid objoid, Oid classoid, int objsubid);
static bool pltsql_validateCachedPlanSearchPath(SPIPlanPtr plan);

/*****************************************
 * 			Replication Hooks
 *****************************************/
static void logicalrep_modify_slot(Relation rel, EState *estate, TupleTableSlot *slot);

/*****************************************
 * 			Object Access Hook
 *****************************************/
static object_access_hook_type prev_object_access_hook = NULL;
static void bbf_object_access_hook(ObjectAccessType access, Oid classId, Oid objectId, int subId, void *arg);
static void revoke_func_permission_from_public(Oid objectId);
static bool is_partitioned_table_reloptions_allowed(Datum reloptions);
static Oid pltsql_get_object_owner(Oid namespaceId, Oid ownerId);
static bool is_bbf_db_ddladmin_operation(Oid namespaceId);

/*****************************************
 * 			Planner Hook
 *****************************************/
static PlannedStmt *pltsql_planner_hook(Query *parse, const char *query_string, int cursorOptions, ParamListInfo boundParams);

/*****************************************
 * 			parser Hook
 *****************************************/
static Oid set_param_collation(Param *param);
static Oid default_collation_for_builtin_type(Type typ, bool handle_text);
static char* pltsql_get_object_identity_event_trigger(ObjectAddress *addr);
static const char *remove_db_name_in_schema(const char *schema_name, const char *object_type);
static int32 pltsql_exprTypmod(Plan *plan, Node *expr);
static Node* pltsql_post_transform_expr_recurse(ParseState *pstate, Node *expr);
static Oid get_domain_typmodin(Type typ);
static void pre_transform_openxml_columns(ParseState *pstate, RangeTableFunc *rtf);
#ifdef USE_LIBXML
static void openxml_set_namespaces(xmlXPathContext *xpathctx, PgXmlErrorContext *xmlerrcxt, char *doc_id_str);
#endif

/***************************************************
 * 			Temp Table Related Declarations + Hooks
 ***************************************************/
#define OID_TO_BUFFER_START(oid) 		((oid) + INT_MIN)
#define BUFFER_START_TO_OID 			((Oid) (temp_oid_buffer_start) - INT_MIN)

/* For unit testing, to avoid concurrent heap update issues. */
bool TEST_persist_temp_oid_buffer_start_disable_catalog_update = false;

static void pltsql_GetNewObjectId(VariableCache variableCache);
static Oid  pltsql_GetNewTempObjectId(void);
static Oid 	pltsql_GetNewTempOidWithIndex(Relation relation, Oid indexId, AttrNumber oidcolumn);
static XLogRecPtr pltsql_GetNextAttributeVersion(char relpersistence);
static bool set_and_persist_temp_oid_buffer_start(Oid new_oid);
static bool pltsql_is_local_only_inval_msg(const SharedInvalidationMessage *msg);
static EphemeralNamedRelation find_object_in_enr(Oid catalog_oid, Oid object_id, QueryEnvironment *qe);
static bool is_enr_to_sys_object_dependency(const ObjectAddress *depender, const ObjectAddress *referenced);
static bool verify_stmt_alterdatabaseset(Node* n, const char* dbname, const char* config);
PG_FUNCTION_INFO_V1(persist_temp_oid_buffer_start_internal);

/*********************************************************
 * 			Weak Binding Views Related Declarations
 *********************************************************/
static bool bbf_view_is_broken(Oid viewOid);
static char *bbf_view_get_definition(Oid viewOid);
static bool bbf_view_set_broken(Oid viewOid, bool mark_broken);
static void find_all_view_references(Node *node, List **view_oids);
static Query *create_dummy_view_query_for_broken_view(Oid viewOid);
static bool repair_broken_view_recursive(Oid viewOid, List *visitedViews);
static bool is_dummy_view(Oid viewOid);
static bool update_bbf_view_flags(Oid viewOid, uint64 flags_to_set, uint64 flags_to_clear, bool update_validity);
static Oid get_view_oid_from_rule(Oid ruleOid);

/* Save hook values in case of unload */
static core_yylex_hook_type prev_core_yylex_hook = NULL;
static pre_transform_returning_hook_type prev_pre_transform_returning_hook = NULL;
static pre_transform_insert_hook_type prev_pre_transform_insert_hook = NULL;
static post_transform_insert_row_hook_type prev_post_transform_insert_row_hook = NULL;
static pre_transform_setop_tree_hook_type prev_pre_transform_setop_tree_hook = NULL;
static pre_transform_setop_sort_clause_hook_type prev_pre_transform_setop_sort_clause_hook = NULL;
static pre_transform_target_entry_hook_type prev_pre_transform_target_entry_hook = NULL;
static tle_name_comparison_hook_type prev_tle_name_comparison_hook = NULL;
static get_trigger_object_address_hook_type prev_get_trigger_object_address_hook = NULL;
static remove_db_name_in_schema_hook_type prev_remove_db_name_in_schema_hook = NULL;
static resolve_target_list_unknowns_hook_type prev_resolve_target_list_unknowns_hook = NULL;
static find_attr_by_name_from_column_def_list_hook_type prev_find_attr_by_name_from_column_def_list_hook = NULL;
static find_attr_by_name_from_relation_hook_type prev_find_attr_by_name_from_relation_hook = NULL;
static report_proc_not_found_error_hook_type prev_report_proc_not_found_error_hook = NULL;
static store_view_definition_hook_type prev_store_view_definition_hook = NULL;
static logicalrep_modify_slot_hook_type prev_logicalrep_modify_slot_hook = NULL;
static is_tsql_rowversion_or_timestamp_datatype_hook_type prev_is_tsql_rowversion_or_timestamp_datatype_hook = NULL;
static ExecutorStart_hook_type prev_ExecutorStart = NULL;
static ExecutorRun_hook_type prev_ExecutorRun = NULL;
static ExecutorFinish_hook_type prev_ExecutorFinish = NULL;
static ExecutorEnd_hook_type prev_ExecutorEnd = NULL;

/* True while a foreign key query runs (see ri_PerformCheck) */
static bool in_fk_query = false;

static GetNewObjectId_hook_type prev_GetNewObjectId_hook = NULL;
static GetNewTempObjectId_hook_type prev_GetNewTempObjectId_hook = NULL;
static GetNewTempOidWithIndex_hook_type prev_GetNewTempOidWithIndex_hook = NULL;
static GetNextAttributeVersion_hook_type prev_GetNextAttributeVersion_hook = NULL;
static pltsql_is_local_only_inval_msg_hook_type prev_pltsql_is_local_only_inval_msg_hook = NULL;
static find_object_in_enr_hook_type prev_find_object_in_enr_hook = NULL;
static is_enr_to_sys_object_dependency_hook_type prev_is_enr_to_sys_object_dependency_hook = NULL;
static inherit_view_constraints_from_table_hook_type prev_inherit_view_constraints_from_table = NULL;
static bbfViewHasInsteadofTrigger_hook_type prev_bbfViewHasInsteadofTrigger_hook = NULL;
static adjust_numeric_result_hook_type prev_adjust_numeric_result_hook = NULL;
static ExecUpdateResultTypeTL_hook_type prev_ExecUpdateResultTypeTL_hook = NULL;
static detect_numeric_overflow_hook_type prev_detect_numeric_overflow_hook = NULL;
static match_pltsql_func_call_hook_type prev_match_pltsql_func_call_hook = NULL;
static insert_pltsql_function_defaults_hook_type prev_insert_pltsql_function_defaults_hook = NULL;
static replace_pltsql_function_defaults_hook_type prev_replace_pltsql_function_defaults_hook = NULL;
static exprTypmod_hook_type prev_exprTypmod_hook = NULL;
static post_transform_expr_recurse_hook_type prev_post_transform_expr_recurse_hook = NULL;
static pre_transform_openxml_columns_hook_type prev_pre_transform_openxml_columns_hook = NULL;
static print_pltsql_function_arguments_hook_type prev_print_pltsql_function_arguments_hook = NULL;
static pltsql_substitute_simple_column_names_hook_type prev_pltsql_substitute_simple_column_names_hook = NULL;
static planner_hook_type prev_planner_hook = NULL;
static transform_check_constraint_expr_hook_type prev_transform_check_constraint_expr_hook = NULL;
static validate_var_datatype_scale_hook_type prev_validate_var_datatype_scale_hook = NULL;
static modify_RangeTblFunction_tupdesc_hook_type prev_modify_RangeTblFunction_tupdesc_hook = NULL;
static fill_missing_values_in_copyfrom_hook_type prev_fill_missing_values_in_copyfrom_hook = NULL;
static check_rowcount_hook_type prev_check_rowcount_hook = NULL;
static bbfCustomProcessUtility_hook_type prev_bbfCustomProcessUtility_hook = NULL;
static bbfSelectIntoUtility_hook_type prev_bbfSelectIntoUtility_hook = NULL;
static sortby_nulls_hook_type prev_sortby_nulls_hook = NULL;
static optimize_explicit_cast_hook_type prev_optimize_explicit_cast_hook = NULL;
static table_variable_satisfies_visibility_hook_type prev_table_variable_satisfies_visibility = NULL;
static table_variable_satisfies_update_hook_type prev_table_variable_satisfies_update = NULL;
static table_variable_satisfies_vacuum_hook_type prev_table_variable_satisfies_vacuum = NULL;
static table_variable_satisfies_vacuum_horizon_hook_type prev_table_variable_satisfies_vacuum_horizon = NULL;
static drop_relation_refcnt_hook_type prev_drop_relation_refcnt_hook = NULL;
static bbf_get_sysadmin_oid_hook_type prev_bbf_get_sysadmin_oid_hook = NULL;
static get_bbf_admin_oid_hook_type prev_get_bbf_admin_oid_hook = NULL;
static transform_pivot_clause_hook_type pre_transform_pivot_clause_hook = NULL;
static transform_tsql_select_stmt_hook_type pre_transform_tsql_select_stmt_hook = NULL;
static called_for_tsql_itvf_func_hook_type prev_called_for_tsql_itvf_func_hook = NULL;
static exec_tsql_cast_value_hook_type pre_exec_tsql_cast_value_hook = NULL;
static pltsql_pgstat_end_function_usage_hook_type prev_pltsql_pgstat_end_function_usage_hook = NULL;
static pltsql_unique_constraint_nulls_ordering_hook_type prev_pltsql_unique_constraint_nulls_ordering_hook = NULL;
static pltsql_strpos_non_determinstic_hook_type prev_pltsql_strpos_non_determinstic_hook = NULL;
static pltsql_replace_non_determinstic_hook_type prev_pltsql_replace_non_determinstic_hook = NULL;
static pltsql_is_partitioned_table_reloptions_allowed_hook_type prev_pltsql_is_partitioned_table_reloptions_allowed_hook = NULL;
static ExecFuncProc_AclCheck_hook_type prev_ExecFuncProc_AclCheck_hook = NULL;
static bbf_execute_grantstmt_as_dbsecadmin_hook_type prev_bbf_execute_grantstmt_as_dbsecadmin_hook = NULL;
static bbf_check_member_has_direct_priv_to_grant_role_hook_type prev_bbf_check_member_has_direct_priv_to_grant_role_hook = NULL;
static validateCachedPlanSearchPath_hook_type prev_validateCachedPlanSearchPath_hook = NULL;
static pre_QueryRewrite_hook_type prev_pre_QueryRewrite_hook = NULL;
ExecInitParallelPlan_hook_type prev_ExecInitParallelPlan_hook = NULL;
ParallelQueryMain_hook_type prev_ParallelQueryMain_hook = NULL;
#ifdef USE_LIBXML
static openxml_set_namespaces_hook_type prev_openxml_set_namespaces_hook = NULL;
#endif
static match_opclause_to_indexcol_hook_type prev_match_opclause_to_indexcol_hook = NULL;
static IndexClause *match_oid_cast_to_indexcol(PlannerInfo *root, RestrictInfo *rinfo, int indexcol, IndexOptInfo *index, Node *cast_arg, Node *val_arg, Oid opfamily);
static IndexClause *bbf_match_opclause_to_indexcol(PlannerInfo *root, RestrictInfo *rinfo, int indexcol, IndexOptInfo *index);

/*****************************************
 * 			Install / Uninstall
 *****************************************/
void
InstallExtendedHooks(void)
{
	if (IsExtendedCatalogHook)
		PrevIsExtendedCatalogHook = IsExtendedCatalogHook;
	IsExtendedCatalogHook = &IsPLtsqlExtendedCatalog;

	prev_object_access_hook = object_access_hook;
	object_access_hook = bbf_object_access_hook;

	prev_core_yylex_hook = core_yylex_hook;
	core_yylex_hook = pgtsql_core_yylex;

	set_target_table_alternative_hook = pltsql_set_target_table_alternative;
	pre_output_clause_transformation_hook = pltsql_transform_update_qual;

	post_transform_delete_hook = post_transform_delete;

	prev_pre_transform_returning_hook = pre_transform_returning_hook;
	pre_transform_returning_hook = handle_returning_qualifiers;

	prev_pre_transform_insert_hook = pre_transform_insert_hook;
	pre_transform_insert_hook = pre_transform_insert;

	prev_post_transform_insert_row_hook = post_transform_insert_row_hook;
	post_transform_insert_row_hook = check_insert_row;

	prev_pre_transform_setop_tree_hook = pre_transform_setop_tree_hook;
	pre_transform_setop_tree_hook = pre_transform_setop_tree;
	prev_pre_transform_setop_sort_clause_hook = pre_transform_setop_sort_clause_hook;
	pre_transform_setop_sort_clause_hook = pre_transform_setop_sort_clause;

	post_transform_column_definition_hook = pltsql_post_transform_column_definition;

	post_transform_table_definition_hook = pltsql_post_transform_table_definition;

	prev_pre_transform_target_entry_hook = pre_transform_target_entry_hook;
	pre_transform_target_entry_hook = pre_transform_target_entry;

	post_transform_target_entry_hook = pltsql_post_transform_target_entry;

	prev_tle_name_comparison_hook = tle_name_comparison_hook;
	tle_name_comparison_hook = tle_name_comparison;

	prev_get_trigger_object_address_hook = get_trigger_object_address_hook;
	get_trigger_object_address_hook = get_trigger_object_address;

	prev_remove_db_name_in_schema_hook = remove_db_name_in_schema_hook;
	remove_db_name_in_schema_hook = remove_db_name_in_schema;

	prev_resolve_target_list_unknowns_hook = resolve_target_list_unknowns_hook;
	resolve_target_list_unknowns_hook = resolve_target_list_unknowns;

	prev_find_attr_by_name_from_column_def_list_hook = find_attr_by_name_from_column_def_list_hook;
	find_attr_by_name_from_column_def_list_hook = find_attr_by_name_from_column_def_list;

	prev_find_attr_by_name_from_relation_hook = find_attr_by_name_from_relation_hook;
	find_attr_by_name_from_relation_hook = find_attr_by_name_from_relation;

	prev_report_proc_not_found_error_hook = report_proc_not_found_error_hook;
	report_proc_not_found_error_hook = pltsql_report_proc_not_found_error;

	prev_store_view_definition_hook = store_view_definition_hook;
	store_view_definition_hook = pltsql_store_view_definition;

	prev_logicalrep_modify_slot_hook = logicalrep_modify_slot_hook;
	logicalrep_modify_slot_hook = logicalrep_modify_slot;

	prev_is_tsql_rowversion_or_timestamp_datatype_hook = is_tsql_rowversion_or_timestamp_datatype_hook;
	is_tsql_rowversion_or_timestamp_datatype_hook = common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype;

	prev_ExecutorStart = ExecutorStart_hook;
	ExecutorStart_hook = pltsql_ExecutorStart;

	prev_ExecutorRun = ExecutorRun_hook;
	ExecutorRun_hook = pltsql_ExecutorRun;

	prev_ExecutorFinish = ExecutorFinish_hook;
	ExecutorFinish_hook = pltsql_ExecutorFinish;

	prev_ExecutorEnd = ExecutorEnd_hook;
	ExecutorEnd_hook = pltsql_ExecutorEnd;

	prev_GetNewObjectId_hook = GetNewObjectId_hook;
	GetNewObjectId_hook = pltsql_GetNewObjectId;

	prev_GetNewTempObjectId_hook = GetNewTempObjectId_hook;
	GetNewTempObjectId_hook = pltsql_GetNewTempObjectId;

	prev_GetNewTempOidWithIndex_hook = GetNewTempOidWithIndex_hook;
	GetNewTempOidWithIndex_hook = pltsql_GetNewTempOidWithIndex;

	prev_GetNextAttributeVersion_hook = GetNextAttributeVersion_hook;
	GetNextAttributeVersion_hook = pltsql_GetNextAttributeVersion;

	prev_pltsql_is_local_only_inval_msg_hook = pltsql_is_local_only_inval_msg_hook;
	pltsql_is_local_only_inval_msg_hook = pltsql_is_local_only_inval_msg;

	prev_find_object_in_enr_hook = find_object_in_enr_hook;
	find_object_in_enr_hook = find_object_in_enr;

	prev_is_enr_to_sys_object_dependency_hook = is_enr_to_sys_object_dependency_hook;
	is_enr_to_sys_object_dependency_hook = is_enr_to_sys_object_dependency;

	prev_inherit_view_constraints_from_table = inherit_view_constraints_from_table_hook;
	inherit_view_constraints_from_table_hook = preserve_view_constraints_from_base_table;
	TriggerRecuresiveCheck_hook = plsql_TriggerRecursiveCheck;

	prev_bbfViewHasInsteadofTrigger_hook = bbfViewHasInsteadofTrigger_hook;
	bbfViewHasInsteadofTrigger_hook = pltsql_bbfViewHasInsteadofTrigger;

	prev_adjust_numeric_result_hook = adjust_numeric_result_hook;
	adjust_numeric_result_hook = adjust_numeric_result;

	prev_ExecUpdateResultTypeTL_hook = ExecUpdateResultTypeTL_hook;
	ExecUpdateResultTypeTL_hook = pltsql_ExecUpdateResultTypeTL;

	prev_detect_numeric_overflow_hook = detect_numeric_overflow_hook;
	detect_numeric_overflow_hook = pltsql_detect_numeric_overflow;

	prev_match_pltsql_func_call_hook = match_pltsql_func_call_hook;
	match_pltsql_func_call_hook = match_pltsql_func_call;

	prev_insert_pltsql_function_defaults_hook = insert_pltsql_function_defaults_hook;
	insert_pltsql_function_defaults_hook = insert_pltsql_function_defaults;

	prev_replace_pltsql_function_defaults_hook = replace_pltsql_function_defaults_hook;
	replace_pltsql_function_defaults_hook = replace_pltsql_function_defaults;

	prev_exprTypmod_hook = exprTypmod_hook;
	exprTypmod_hook = pltsql_exprTypmod;

	prev_post_transform_expr_recurse_hook = post_transform_expr_recurse_hook;
	post_transform_expr_recurse_hook = pltsql_post_transform_expr_recurse;

	prev_pre_transform_openxml_columns_hook = pre_transform_openxml_columns_hook;
	pre_transform_openxml_columns_hook = pre_transform_openxml_columns;

	#ifdef USE_LIBXML
	prev_openxml_set_namespaces_hook = openxml_set_namespaces_hook;
	openxml_set_namespaces_hook = openxml_set_namespaces;
	#endif

	prev_print_pltsql_function_arguments_hook = print_pltsql_function_arguments_hook;
	print_pltsql_function_arguments_hook = print_pltsql_function_arguments;

	prev_pltsql_substitute_simple_column_names_hook = pltsql_substitute_simple_column_names_hook;
	pltsql_substitute_simple_column_names_hook = pltsql_substitute_computed_column_names;

	prev_planner_hook = planner_hook;
	planner_hook = pltsql_planner_hook;
	prev_transform_check_constraint_expr_hook = transform_check_constraint_expr_hook;
	transform_check_constraint_expr_hook = transform_like_in_add_constraint;

	prev_validate_var_datatype_scale_hook = validate_var_datatype_scale_hook;
	validate_var_datatype_scale_hook = pltsql_validate_var_datatype_scale;

	prev_modify_RangeTblFunction_tupdesc_hook = modify_RangeTblFunction_tupdesc_hook;
	modify_RangeTblFunction_tupdesc_hook = modify_RangeTblFunction_tupdesc;

	prev_fill_missing_values_in_copyfrom_hook = fill_missing_values_in_copyfrom_hook;
	fill_missing_values_in_copyfrom_hook = fill_missing_values_in_copyfrom;
	prev_check_rowcount_hook = check_rowcount_hook;
	check_rowcount_hook = bbf_check_rowcount_hook;

	prev_bbfCustomProcessUtility_hook = bbfCustomProcessUtility_hook;
	bbfCustomProcessUtility_hook = pltsql_bbfCustomProcessUtility;

	prev_bbfSelectIntoUtility_hook = bbfSelectIntoUtility_hook;
	bbfSelectIntoUtility_hook = pltsql_bbfSelectIntoUtility; 

	prev_sortby_nulls_hook = sortby_nulls_hook;
	sortby_nulls_hook = sort_nulls_first;

	prev_table_variable_satisfies_update = table_variable_satisfies_update_hook;
	table_variable_satisfies_update_hook = TVHeapTupleSatisfiesUpdate;

	prev_table_variable_satisfies_visibility = table_variable_satisfies_visibility_hook;
	table_variable_satisfies_visibility_hook = TVHeapTupleSatisfiesVisibility;

	prev_table_variable_satisfies_vacuum = table_variable_satisfies_vacuum_hook;
	table_variable_satisfies_vacuum_hook = TVHeapTupleSatisfiesVacuum;

	prev_table_variable_satisfies_vacuum_horizon = table_variable_satisfies_vacuum_horizon_hook;
	table_variable_satisfies_vacuum_horizon_hook = TVHeapTupleSatisfiesVacuumHorizon;

	PrevIsToastRelationHook = IsToastRelationHook;
	IsToastRelationHook = IsPltsqlToastRelationHook;

	PrevIsToastClassHook = IsToastClassHook;
	IsToastClassHook = IsPltsqlToastClassHook;

	prev_drop_relation_refcnt_hook = drop_relation_refcnt_hook;
	drop_relation_refcnt_hook = pltsql_drop_relation_refcnt_hook;

	prev_bbf_get_sysadmin_oid_hook = bbf_get_sysadmin_oid_hook;
	bbf_get_sysadmin_oid_hook = get_sysadmin_oid;

	get_bbf_admin_oid_hook = get_bbf_role_admin_oid;

	pre_transform_pivot_clause_hook = transform_pivot_clause_hook;
	transform_pivot_clause_hook = transform_pivot_clause;

	pre_transform_tsql_select_stmt_hook = transform_tsql_select_stmt_hook;
	transform_tsql_select_stmt_hook = transform_tsql_select_statement;

	prev_optimize_explicit_cast_hook = optimize_explicit_cast_hook;
	optimize_explicit_cast_hook = optimize_explicit_cast;

	prev_called_for_tsql_itvf_func_hook = called_for_tsql_itvf_func_hook;
	called_for_tsql_itvf_func_hook = called_for_tsql_itvf_func;

	pre_exec_tsql_cast_value_hook = exec_tsql_cast_value_hook;
	exec_tsql_cast_value_hook = pltsql_exec_tsql_cast_value;

	bbf_InitializeParallelDSM_hook = babelfixedparallelstate_insert;
	bbf_ParallelWorkerMain_hook = babelfixedparallelstate_restore;

	prev_pltsql_pgstat_end_function_usage_hook = pltsql_pgstat_end_function_usage_hook;
	pltsql_pgstat_end_function_usage_hook = is_function_pg_stat_valid;

	prev_pltsql_unique_constraint_nulls_ordering_hook = pltsql_unique_constraint_nulls_ordering_hook;
	pltsql_unique_constraint_nulls_ordering_hook = unique_constraint_nulls_ordering;

	prev_pltsql_strpos_non_determinstic_hook = pltsql_strpos_non_determinstic_hook;
	pltsql_strpos_non_determinstic_hook = pltsql_strpos_non_determinstic;

	prev_pltsql_replace_non_determinstic_hook = pltsql_replace_non_determinstic_hook;
	pltsql_replace_non_determinstic_hook = pltsql_replace_non_determinstic;

	prev_pltsql_is_partitioned_table_reloptions_allowed_hook = pltsql_is_partitioned_table_reloptions_allowed_hook;
	pltsql_is_partitioned_table_reloptions_allowed_hook = is_partitioned_table_reloptions_allowed;

	handle_param_collation_hook = set_param_collation;
	handle_default_collation_hook = default_collation_for_builtin_type;

	prev_ExecFuncProc_AclCheck_hook  = ExecFuncProc_AclCheck_hook;
	ExecFuncProc_AclCheck_hook = pltsql_ExecFuncProc_AclCheck;

	prev_bbf_execute_grantstmt_as_dbsecadmin_hook = bbf_execute_grantstmt_as_dbsecadmin_hook;
	bbf_execute_grantstmt_as_dbsecadmin_hook = handle_grantstmt_for_dbsecadmin;

	prev_bbf_check_member_has_direct_priv_to_grant_role_hook = bbf_check_member_has_direct_priv_to_grant_role_hook;
	bbf_check_member_has_direct_priv_to_grant_role_hook = bbf_check_member_has_direct_priv_to_grant_role;
	
	pltsql_get_object_identity_event_trigger_hook = pltsql_get_object_identity_event_trigger;

	pltsql_get_object_owner_hook = pltsql_get_object_owner;

	is_bbf_db_ddladmin_operation_hook = is_bbf_db_ddladmin_operation;

	pltsql_allow_storing_init_privs_hook = allow_storing_init_privs;

	prev_validateCachedPlanSearchPath_hook = validateCachedPlanSearchPath_hook;
	validateCachedPlanSearchPath_hook = pltsql_validateCachedPlanSearchPath;
	is_bbf_tds_connection_hook = is_bbf_tds_connection;

	prev_ParallelQueryMain_hook = ParallelQueryMain_hook;
	ParallelQueryMain_hook = bbf_ParallelQueryMain;

	prev_ExecInitParallelPlan_hook = ExecInitParallelPlan_hook;
	ExecInitParallelPlan_hook = bbf_ExecInitParallelPlan;

	ExecCheckOneRelPerms_hook = bbf_ExecCheckOneRelPerms;

	get_domain_typmodin_hook = get_domain_typmodin;

	prev_pre_QueryRewrite_hook = pre_QueryRewrite_hook;
	pre_QueryRewrite_hook = repair_broken_views;

	walk_view_rule_hook = mark_nodes_inside_view;

	handle_target_view_hook = tsql_handle_target_view_hook;

	prev_match_opclause_to_indexcol_hook = match_opclause_to_indexcol_hook;
	match_opclause_to_indexcol_hook = bbf_match_opclause_to_indexcol;
}

void
UninstallExtendedHooks(void)
{
	IsExtendedCatalogHook = PrevIsExtendedCatalogHook;

	object_access_hook = prev_object_access_hook;

	core_yylex_hook = prev_core_yylex_hook;
	pre_transform_returning_hook = prev_pre_transform_returning_hook;
	pre_transform_insert_hook = prev_pre_transform_insert_hook;
	post_transform_insert_row_hook = prev_post_transform_insert_row_hook;
	pre_transform_setop_tree_hook = prev_pre_transform_setop_tree_hook;
	pre_transform_setop_sort_clause_hook = prev_pre_transform_setop_sort_clause_hook;
	pre_transform_target_entry_hook = prev_pre_transform_target_entry_hook;
	tle_name_comparison_hook = prev_tle_name_comparison_hook;
	get_trigger_object_address_hook = prev_get_trigger_object_address_hook;
	remove_db_name_in_schema_hook = prev_remove_db_name_in_schema_hook;
	resolve_target_list_unknowns_hook = prev_resolve_target_list_unknowns_hook;
	find_attr_by_name_from_column_def_list_hook = prev_find_attr_by_name_from_column_def_list_hook;
	find_attr_by_name_from_relation_hook = prev_find_attr_by_name_from_relation_hook;
	report_proc_not_found_error_hook = prev_report_proc_not_found_error_hook;
	store_view_definition_hook = prev_store_view_definition_hook;
	logicalrep_modify_slot_hook = prev_logicalrep_modify_slot_hook;
	is_tsql_rowversion_or_timestamp_datatype_hook = prev_is_tsql_rowversion_or_timestamp_datatype_hook;
	ExecutorStart_hook = prev_ExecutorStart;
	ExecutorRun_hook = prev_ExecutorRun;
	ExecutorFinish_hook = prev_ExecutorFinish;
	ExecutorEnd_hook = prev_ExecutorEnd;
	GetNewObjectId_hook = prev_GetNewObjectId_hook;
	GetNewTempObjectId_hook = prev_GetNewTempObjectId_hook;
	GetNewTempOidWithIndex_hook = prev_GetNewTempOidWithIndex_hook;
	GetNextAttributeVersion_hook = prev_GetNextAttributeVersion_hook;
	find_object_in_enr_hook = prev_find_object_in_enr_hook;
	is_enr_to_sys_object_dependency_hook = prev_is_enr_to_sys_object_dependency_hook;
	inherit_view_constraints_from_table_hook = prev_inherit_view_constraints_from_table;
	bbfViewHasInsteadofTrigger_hook = prev_bbfViewHasInsteadofTrigger_hook;
	adjust_numeric_result_hook = prev_adjust_numeric_result_hook;
	ExecUpdateResultTypeTL_hook = prev_ExecUpdateResultTypeTL_hook;
	detect_numeric_overflow_hook = prev_detect_numeric_overflow_hook;
	match_pltsql_func_call_hook = prev_match_pltsql_func_call_hook;
	insert_pltsql_function_defaults_hook = prev_insert_pltsql_function_defaults_hook;
	replace_pltsql_function_defaults_hook = prev_replace_pltsql_function_defaults_hook;
	exprTypmod_hook = prev_exprTypmod_hook;
	post_transform_expr_recurse_hook = prev_post_transform_expr_recurse_hook;
	pre_transform_openxml_columns_hook = prev_pre_transform_openxml_columns_hook;
	print_pltsql_function_arguments_hook = prev_print_pltsql_function_arguments_hook;
	pltsql_substitute_simple_column_names_hook = prev_pltsql_substitute_simple_column_names_hook;
	planner_hook = prev_planner_hook;
	transform_check_constraint_expr_hook = prev_transform_check_constraint_expr_hook;
	validate_var_datatype_scale_hook = prev_validate_var_datatype_scale_hook;
	modify_RangeTblFunction_tupdesc_hook = prev_modify_RangeTblFunction_tupdesc_hook;
	fill_missing_values_in_copyfrom_hook = prev_fill_missing_values_in_copyfrom_hook;
	check_rowcount_hook = prev_check_rowcount_hook;
	bbfCustomProcessUtility_hook = prev_bbfCustomProcessUtility_hook;
	bbfSelectIntoUtility_hook = prev_bbfSelectIntoUtility_hook;
	sortby_nulls_hook = prev_sortby_nulls_hook;
	table_variable_satisfies_visibility_hook = prev_table_variable_satisfies_visibility;
	table_variable_satisfies_update_hook = prev_table_variable_satisfies_update;
	table_variable_satisfies_vacuum_hook = prev_table_variable_satisfies_vacuum;
	table_variable_satisfies_vacuum_horizon_hook = prev_table_variable_satisfies_vacuum_horizon;
	IsToastRelationHook = PrevIsToastRelationHook;
	IsToastClassHook = PrevIsToastClassHook;
	drop_relation_refcnt_hook = prev_drop_relation_refcnt_hook;
	bbf_get_sysadmin_oid_hook = prev_bbf_get_sysadmin_oid_hook;
	get_bbf_admin_oid_hook = prev_get_bbf_admin_oid_hook;
	transform_pivot_clause_hook = pre_transform_pivot_clause_hook;
	transform_tsql_select_stmt_hook = pre_transform_tsql_select_stmt_hook;
	optimize_explicit_cast_hook = prev_optimize_explicit_cast_hook;
	called_for_tsql_itvf_func_hook = prev_called_for_tsql_itvf_func_hook;
	pltsql_pgstat_end_function_usage_hook = prev_pltsql_pgstat_end_function_usage_hook;
	pltsql_unique_constraint_nulls_ordering_hook = prev_pltsql_unique_constraint_nulls_ordering_hook;
	pltsql_strpos_non_determinstic_hook = prev_pltsql_strpos_non_determinstic_hook;
	pltsql_replace_non_determinstic_hook = prev_pltsql_replace_non_determinstic_hook;
	pltsql_is_partitioned_table_reloptions_allowed_hook = prev_pltsql_is_partitioned_table_reloptions_allowed_hook;	
	ExecFuncProc_AclCheck_hook = prev_ExecFuncProc_AclCheck_hook;
	bbf_execute_grantstmt_as_dbsecadmin_hook = prev_bbf_execute_grantstmt_as_dbsecadmin_hook;
	bbf_check_member_has_direct_priv_to_grant_role_hook = prev_bbf_check_member_has_direct_priv_to_grant_role_hook;
	validateCachedPlanSearchPath_hook = prev_validateCachedPlanSearchPath_hook;
	pre_QueryRewrite_hook = prev_pre_QueryRewrite_hook;
	#ifdef USE_LIBXML
	openxml_set_namespaces_hook = prev_openxml_set_namespaces_hook;
	#endif

	bbf_InitializeParallelDSM_hook = NULL;
	bbf_ParallelWorkerMain_hook = NULL;
	handle_param_collation_hook = NULL;
	handle_default_collation_hook = NULL;
	pltsql_get_object_identity_event_trigger_hook = NULL;
	pltsql_allow_storing_init_privs_hook = NULL;
	is_bbf_tds_connection_hook = NULL;
	ParallelQueryMain_hook = prev_ParallelQueryMain_hook;
	ExecInitParallelPlan_hook = prev_ExecInitParallelPlan_hook;
	ExecCheckOneRelPerms_hook = NULL;
	get_domain_typmodin_hook = NULL;
	walk_view_rule_hook = NULL;
	handle_target_view_hook = NULL;
	match_opclause_to_indexcol_hook = prev_match_opclause_to_indexcol_hook;
}

/*****************************************
 * 			Hook Functions
 *****************************************/
static bool
pltsql_bbfCustomProcessUtility(ParseState *pstate, PlannedStmt *pstmt, const char *queryString, ProcessUtilityContext context, 
						  ParamListInfo params, QueryCompletion *qc)
{	
	Node	   *parsetree = pstmt->utilityStmt;

	switch (nodeTag(parsetree))
	{
		case T_CreateFunctionStmt:
	 	{
			return pltsql_createFunction(pstate, pstmt, queryString, context, params);
			break;
		}
		case T_CreatedbStmt:
		{
			if (sql_dialect == SQL_DIALECT_TSQL)
			{
				create_bbf_db(pstate, (CreatedbStmt *) parsetree);
				return true;
			}
			break;
		}
		case T_DropdbStmt:
		{
			if (sql_dialect == SQL_DIALECT_TSQL)
			{
				DropdbStmt *stmt = (DropdbStmt *) parsetree;
				drop_bbf_db(stmt->dbname, stmt->missing_ok, false);
				return true;
			}
			break;
		}
		case T_TransactionStmt:
		{
			if (NestedTranCount > 0 || (sql_dialect == SQL_DIALECT_TSQL && !IsTransactionBlockActive()))
			{
				PLTsqlProcessTransaction(parsetree, params, qc);
				return true;
			}
			break;
		}
		default:
			return false;
			break;
	}
	return false;
}									  

Oid prev_cache_collid;
pg_locale_t *prev_locale = NULL;

pg_locale_t *
collation_cache_entry_hook_function(Oid collid, pg_locale_t *locale)
{
	if(!locale)
	{
		if(prev_locale && prev_cache_collid==collid)
		{
			return prev_locale;
		}
	}
	else
	{
		prev_cache_collid = collid;
		prev_locale = locale;
	}
	return NULL;
}			

static void
pltsql_GetNewObjectId(VariableCache variableCache)
{
	Oid			minOid;

	if (!babelfish_dump_restore || !babelfish_dump_restore_min_oid)
		return;

	minOid = atooid(babelfish_dump_restore_min_oid);
	Assert(OidIsValid(minOid));
	if (TransamVariables->nextOid >= minOid + 1)
		return;

	TransamVariables->nextOid = minOid + 1;
	TransamVariables->oidCount = 0;
}

static Oid
pltsql_GetNewTempObjectId()
{
	Oid			result;
	Oid			tempOidStart;
	static Oid 	nextTempOid = InvalidOid;

	/* safety check, we should never get this far in a HS standby */
	if (RecoveryInProgress())
		elog(ERROR, "cannot assign OIDs during recovery");

	/*
	 * temp_oid_buffer_size = 0 would indicate that the feature is 
	 * disabled, so we shouldn't even reach this code.
	 */
	if (temp_oid_buffer_size <= 0)
		elog(ERROR, "temp_oid_buffer use is disabled");

	if (!OidIsValid(BUFFER_START_TO_OID)) /* InvalidOid means it needs assigning */
	{
		/* First check to see if another connection has already picked a start, then update. */
		LWLockAcquire(OidGenLock, LW_EXCLUSIVE);
		if (OidIsValid(TransamVariables->tempOidStart))
		{
			/*
			 * Persist the newfound value of temp_oid_buffer_start to disk (via pg_settings).
			 *
			 * If for whatever reason this fails, we will fallback to manually updating the GUC,
			 * which won't be crash-resilient, but won't cause loss of functionality.
			 */
			if (!set_and_persist_temp_oid_buffer_start(TransamVariables->tempOidStart))
			{
				elog(WARNING, "unable to persist temp_oid_buffer_start");
				temp_oid_buffer_start = OID_TO_BUFFER_START(TransamVariables->tempOidStart);
			}
			nextTempOid = TransamVariables->tempOidStart;
		}
		else
		{
			/* We need to pick a new start for the buffer range. */
			tempOidStart = TransamVariables->nextOid;

			/*
			 * Decrement TransamVariables->oidCount to take into account the new buffer we're allocating
			 */
			if (TransamVariables->oidCount < temp_oid_buffer_size)
				TransamVariables->oidCount = 0;
			else
				TransamVariables->oidCount -= temp_oid_buffer_size;

			/*
			 * If TransamVariables->nextOid is below FirstNormalObjectId then 
			 * we can start at FirstNormalObjectId here and
			 * GetNewObjectId will return the right value on the next call.  
			 */
			if (tempOidStart < FirstNormalObjectId)
			{
				/* 
				 * This situation should not be reached in an ideal state 
				 * since oid < FirstNormalObjectId is during bootstrapping
				 * or when the regular oid has also gone into a wraparound.
				 * However, if it does we simply start from FirstNormalObjectId 
				 */
				elog(LOG, "TransamVariables->nextOid is below FirstNormalObjectId");
				tempOidStart = FirstNormalObjectId;
			}

			/* If the OID range would wraparound, start from beginning instead. */
			if (tempOidStart + temp_oid_buffer_size < tempOidStart)
			{
				/* Raise a notice */
				elog(LOG, "Temp OID range wraparound reached while trying to allocate OIDs for tsql temp objects. This will lead to nextOid being assigned < FirstNormalObjectId");

				/* Dump essential values like oid start and temp oid buffer size */
				elog(LOG, "tempOidStart: %u, buffer_size: %u", tempOidStart, temp_oid_buffer_size);

				tempOidStart = FirstNormalObjectId;

				/* As in GetNewObjectId - wraparound in standalone mode (unlikely but possible) */
				TransamVariables->oidCount = 0;
			}

			if (!set_and_persist_temp_oid_buffer_start(tempOidStart))
			{
				elog(WARNING, "unable to persist temp_oid_buffer_start");
				temp_oid_buffer_start = OID_TO_BUFFER_START(TransamVariables->tempOidStart);
			}
			TransamVariables->tempOidStart = tempOidStart;

			nextTempOid = (Oid) tempOidStart;

			/* Skip nextOid ahead to end of range here as well. */
			TransamVariables->nextOid = (Oid) (tempOidStart + temp_oid_buffer_size);
		}

		/*
		 * Invariant checks:
		 * 	- We should not be in the restricted OID range
		 *	- We should be continuous (IE the end of the buffer shouldn't wrap around to restricted OID range)
		 * 	- We should be separate from the normal OID range
		 */
		if ((BUFFER_START_TO_OID < FirstNormalObjectId)
		 || (((Oid) (BUFFER_START_TO_OID + temp_oid_buffer_size)) < BUFFER_START_TO_OID))
			elog(ERROR, "OID buffer start is invalid");
		if (TransamVariables->nextOid < ((Oid) (BUFFER_START_TO_OID + temp_oid_buffer_size)) && TransamVariables->nextOid > BUFFER_START_TO_OID)
			elog(ERROR, "Normal OID range and Temp OID buffer intersect");

		/* If we run out of logged for use oids then we must log more */
		if (TransamVariables->oidCount == 0)
		{
			XLogPutNextOid(TransamVariables->nextOid + GetVarOidPrefetch());
			TransamVariables->oidCount = GetVarOidPrefetch();
		}
		
		LWLockRelease(OidGenLock);
	}

	/*
	 * Check for wraparound of the temp OID buffer.
	 */
	if (nextTempOid >= (Oid) (BUFFER_START_TO_OID + temp_oid_buffer_size) 
			|| nextTempOid < BUFFER_START_TO_OID)
	{
		/*
		 * Invariant checks:
		 * 	- We should not be in the restricted OID range
		 *	- We should be continuous (IE the end of the buffer shouldn't wrap around to restricted OID range)
		 * 	- We should be separate from the normal OID range
		 */
		Assert(BUFFER_START_TO_OID >= FirstNormalObjectId);
		Assert(((Oid) (BUFFER_START_TO_OID + temp_oid_buffer_size)) > BUFFER_START_TO_OID);
		Assert(BUFFER_START_TO_OID != TransamVariables->nextOid);
	
		nextTempOid = BUFFER_START_TO_OID;
	}

	result = nextTempOid;
	nextTempOid++;

	return result;
}

Datum
persist_temp_oid_buffer_start_internal(PG_FUNCTION_ARGS)
{
	/*
	 * If we are not rdsadmin, we will not proceed.
	 * persistence of temp_oid_buffer_start now happens during bbf 
	 * initialization and upgrades by rdsadmin
	 */
	if (!superuser())
		ereport(ERROR,
                (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
                 (errmsg("must be superuser to use this function"))));

	/* safety check, we should never get here during persisting in a Hot standby */
	if (RecoveryInProgress())
		elog(ERROR, "temp oid initialization cannot happen during recovery");
	
	/*
	 * If temp_oid_buffer_start is already persisted, it will be loaded as GUC and
	 * BUFFER_START_TO_OID will be valid. In such case, we can skip persisting and
	 * simply return.
	 */
	if (OidIsValid(BUFFER_START_TO_OID))
		PG_RETURN_BOOL(true);

	/*
	 * temp_oid_buffer_size = 0 would indicate that the feature is 
	 * disabled, so persisting oid start is triggered from an upgrade.
	 * 
	 * This is unlikely because if temp_oid_buffer_size = 0, this should mean that 
	 * the operator did this for the cluster in case of temp table related issue, 
	 * which should also mean that the oid_start is persisted in that cluster.
	 *
	 * If an upgrade fails at this point, it means that temp tables weren't used
	 * but temp_oid_buffer was disabled. Since this case is theoretically possible
	 * we will not fail the upgrade here, and simply return.
	 */
	if (temp_oid_buffer_size <= 0)
		PG_RETURN_BOOL(true);

	/*
	 * This means tempOidStart was changed but the GUC temp_oid_buffer_start was not
	 * changed/persisted. We should avoid moving forward and error out to avoid persisting 
	 * incorrect start.
	 *
	 * If a create/upgrade fails at this point, it means the the GUC value was not persisted
	 * in the catalog. 
	 * In this case, for mitigation, the operator can call the persist_temp_oid_buffer_start
	 * procedure again.
	 */
	if (OidIsValid(TransamVariables->tempOidStart) && !OidIsValid(BUFFER_START_TO_OID))
		ereport(ERROR,
                (errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
                 (errmsg("tempOidStart is already set in shmem. temp oid initialization cannot be done."))));

	/*
	 * In order to persist the setting, we can simply call pltsql_GetNewTempObjectId.
	 * If during upgrade, we find that the temp_oid_buffer_start is already persisted,
	 * then pltsql_GetNewTempObjectId will not try to persist it again.
	 *
	 * If the persistence fails, then temp_oid_buffer_start is initialized to INT_MIN
	 */
	pltsql_GetNewTempObjectId();

	/*
	 * This means that the persistence of temp_oid_buffer_start failed
	 *
	 * If a create/upgrade fails at this point, it means the the GUC value was not persisted
	 * in the catalog. 
	 * In this case, for mitigation, the operator can call the persist_temp_oid_buffer_start
	 * procedure again.
	 */
	if (!OidIsValid(BUFFER_START_TO_OID))
		elog(ERROR, "unable to persist temp_oid_buffer_start in pg_db_role_setting");

	PG_RETURN_BOOL(true);
}

Oid
pltsql_GetNewTempOidWithIndex(Relation relation, Oid indexId, AttrNumber oidcolumn)
{
	Oid			newOid;
	SysScanDesc scan;
	ScanKeyData key;
	bool		collides;
	uint64		retries = 0;

	/* Only system relations are supported */
	Assert(IsSystemRelation(relation));

	/*
	 * We should never be asked to generate a new pg_type OID during
	 * pg_upgrade; doing so would risk collisions with the OIDs it wants to
	 * assign.  Hitting this assert means there's some path where we failed to
	 * ensure that a type OID is determined by commands in the dump script.
	 */
	Assert(!IsBinaryUpgrade);

	/*
	 * temp_oid_buffer_size = 0 would indicate that the feature is 
	 * disabled, so we shouldn't even reach this code.
	 */
	Assert(temp_oid_buffer_size > 0);

	/*
	 * debug level logs when trying to generate a new temp object oid from the given catalog.
	 */
	elog(DEBUG1, "Generating new oid for tsql temp object from system catalog with oid: %u and relfilenode: %u", relation->rd_id, relation->rd_rel->relfilenode);

	/* Generate new OIDs until we find one not in the table */
	do
	{
		CHECK_FOR_INTERRUPTS();

		/*
		 * We do not expect a lot of collision, so this log should be fine
		 */
		if (retries > 0)
		{
			elog(LOG, "There is a collision with oid %u when determing oid for a temp object from system catalog with oid: %u", newOid, relation->rd_id);
		}

		newOid = pltsql_GetNewTempObjectId();

		ScanKeyInit(&key,
					oidcolumn,
					BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(newOid));

		/* see notes above about using SnapshotAny */
		scan = systable_beginscan(relation, indexId, true,
								  SnapshotAny, 1, &key);

		collides = HeapTupleIsValid(systable_getnext(scan));

		systable_endscan(scan);

		/*
		 * Provide a useful error message about temp table OID usage if the entire buffer is used. 
		 */
		if (retries >= temp_oid_buffer_size)
			ereport(ERROR,
				(errmsg("Unable to allocate oid for temp table. Drop some temporary tables or start a new session.")));

		retries++;
	} while (collides);

	return newOid;
}

/*
 * Supply the attribute version for a T-SQL temp table or table variable.
 *
 * The engine's own source cannot serve these relations on either node type.
 * On a read replica it is not available at all: no LSN is allocated there, so
 * asking for one aborts the backend. On a writer it is available but does not
 * advance for them, because their catalog rows live in session memory and are
 * never WAL-logged; two temp DDLs with no WAL in between would be handed the
 * same version and fail the monotonicity check.
 *
 * Such a relation, its rowtype and every datum of that rowtype belong to one
 * session and die with it. So a counter private to the backend gives all the
 * guarantees versions need: it never repeats, it only grows (a rollback does
 * not reset it, which is what keeps a datum left over from a dropped relation
 * that reused a rowtype OID detectable), and its values are never compared
 * with versions from another backend.
 *
 * Any other relation is the engine's to version, so decline those.
 */
static XLogRecPtr
pltsql_GetNextAttributeVersion(char relpersistence)
{
	static XLogRecPtr tsql_temp_attversion = InvalidXLogRecPtr;

	if (!IsTsqlTempTable(relpersistence))
		return InvalidXLogRecPtr;

	return ++tsql_temp_attversion;
}

static AclResult
pltsql_ExecFuncProc_AclCheck(Oid funcid, Expr *expr)
{
	Oid userid = GetUserId();

	/*
	 * In TDS client, the permissions might need to be checked against session user.
	 * Do not do this when in SECURITY_RESTRICTED_OPERATION because in this context
	 * we temprorarily switch to a different user to execute some internal subcommands.
	 * For example see reseed_identity_post_select_into
	 */
	if (IS_TDS_CLIENT() && !InSecurityRestrictedOperation())
	{
		Oid schema_id = get_func_namespace(funcid);

		if (OidIsValid(schema_id))
		{
			char *nspname = get_namespace_name(schema_id);

			/*
			 * Check if function's schema is from a different logical database and
			 * it is not a shared schema. If yes, then set userid to session user
			 * to allow cross database access.
			 */
			if (nspname != NULL && !is_shared_schema(nspname) &&
				!is_schema_from_db(schema_id, get_cur_db_id()))
			{
				userid = GetSessionUserId();
			}
			else
			{
				/*
				 * A foreign key query runs as the table owner (see
				 * ri_PerformCheck). Check a function it runs against the
				 * login, like the tables it reads.
				 */
				if (in_fk_query)
					userid = GetSessionUserId();

				/* If user already has the permission then return */
				if (object_aclcheck(ProcedureRelationId, funcid, userid, ACL_EXECUTE) == ACLCHECK_OK)
					return ACLCHECK_OK;
				/*
				 * Ownership Chaining Logic for object references inside function/procedures.
				 * Only applicable for same-db ownership chaining cases.
				 * check if we have ownership chaining enabled.
				 */
				if (pltsql_enable_ownership_chaining && IsA(expr, FuncExpr) && OidIsValid(get_current_func_oid()) &&
				   is_valid_func_ownership_chain(expr, get_func_owner(((FuncExpr *)expr)->funcid)))
				{
					if (nspname)
						pfree(nspname);
					return ACLCHECK_OK;
				}
			}
			if (nspname)
				pfree(nspname);
		}
	}
	else if (prev_ExecFuncProc_AclCheck_hook)
		return prev_ExecFuncProc_AclCheck_hook(funcid, expr);

	return object_aclcheck(ProcedureRelationId, funcid, userid, ACL_EXECUTE);
}

typedef bool (*plan_tree_walker_callback) (Plan *plan, void *context);

typedef struct WalkSubplanContext
{
	plan_tree_walker_callback plan_walker;
	void *plan_context;
	List *allplans;
} WalkSubplanContext;

static bool expr_walk_subplan(Node *node, void *context)
{
	struct WalkSubplanContext* sc = (struct WalkSubplanContext*)context;
	if (node && IsA(node, SubPlan) &&
		sc->plan_walker(list_nth(sc->allplans,
			((SubPlan *) node)->plan_id - 1), sc->plan_context))
	{
		return true;
	}
	return expression_tree_walker(node, expr_walk_subplan, context);
}

static bool
plan_walk_members(List *plans, plan_tree_walker_callback walker, void *context)
{
	ListCell   *l;
	foreach(l, plans)
	{
		if (walker((Plan *) lfirst(l), context))
			return true;
	}

	return false;
}

static bool
plan_walk_subplans(List *plans, List *allplans,
				   plan_tree_walker_callback walker,
				   void *context)
{
	ListCell   *lc;

	foreach(lc, plans)
	{
		SubPlan *sp = (SubPlan *) lfirst(lc);

		Assert(IsA(sp, SubPlan));
		if (walker(list_nth(allplans, sp->plan_id - 1),
					context))
			return true;
	}

	return false;
}

static bool
plan_tree_walker(Plan *plan, List *allplans, plan_tree_walker_callback walker, void *context)
{
	struct WalkSubplanContext sc = { walker, context, allplans };

	/* lefttree and righttree are intentionally visited first here so that
	 * join inners can be determined from a single flat plans array in the
	 * outline. The inners will always be in the 2nd array element.
	 */

	/* lefttree */
	if (plan->lefttree)
	{
		if (walker(plan->lefttree, context))
			return true;
	}

	/* righttree */
	if (plan->righttree)
	{
		if (walker(plan->righttree, context))
			return true;
	}

	/* initPlan-s */
	if (plan_walk_subplans(plan->initPlan, allplans, walker, context))
		return true;

	/* special child plans */
	switch (nodeTag(plan))
	{
		case T_Append:
			if (plan_walk_members(((Append *) plan)->appendplans,
						walker, context))
				return true;
			break;
		case T_MergeAppend:
			if (plan_walk_members(((MergeAppend *) plan)->mergeplans,
						walker, context))
				return true;
			break;
		case T_BitmapAnd:
			if (plan_walk_members(((BitmapAnd *) plan)->bitmapplans,
						walker, context))
				return true;
			break;
		case T_BitmapOr:
			if (plan_walk_members(((BitmapOr *) plan)->bitmapplans,
						walker, context))
				return true;
			break;
		case T_SubqueryScan:
			if (walker(((SubqueryScan *) plan)->subplan, context))
				return true;
			break;
		case T_CustomScan:
			if (plan_walk_members(((CustomScan *) plan)->custom_plans,
						walker, context))
				return true;
			break;
		case T_HashJoin:
			if(expression_tree_walker((Node*)(((HashJoin*)plan)->hashclauses), expr_walk_subplan, &sc))
				return true;
			break;
		case T_Result:
			if(expression_tree_walker((Node*)(((Result*)plan)->resconstantqual), expr_walk_subplan, &sc))
				return true;
			break;
		default:
			break;
	}

	if(expression_tree_walker((Node*)(plan->qual), expr_walk_subplan, &sc))
		return true;
	if(expression_tree_walker((Node*)(plan->targetlist), expr_walk_subplan, &sc))
		return true;

	return false;
}

/* Context for param replacement in quals */
typedef struct ParamReplaceContext
{
	bool		in_qual;		/* Are we currently in a qual? */
	QueryDesc  *queryDesc;		/* Original QueryDesc */
} ParamReplaceContext;

/*
 * Expression tree mutator that replaces Param nodes with Const nodes when in a qual.
 */
static Node *
replace_params_mutator(Node *node, ParamReplaceContext *context)
{
	if (node == NULL)
		return NULL;

	/* Handle Param nodes when we're in a qual */
	if (IsA(node, Param) && context->in_qual)
	{
		ParamListInfo	paramLI = context->queryDesc->params;
		PlannerInfo		root;
		Node		   *ret;

		root.glob = makeNode(PlannerGlobal);
		root.glob->boundParams = paramLI;

		ret = eval_const_expressions(&root, node);

		pfree(root.glob);
		return ret;
	}

	/* Handle SubPlan - unset qual flag when entering subquery */
	if (IsA(node, SubPlan))
	{
		SubPlan	   *newsubplan;
		bool		save_in_qual = context->in_qual;
		
		context->in_qual = false;
		
		newsubplan = (SubPlan *) expression_tree_mutator(node, replace_params_mutator, context);
		
		context->in_qual = save_in_qual;
		
		return (Node *) newsubplan;
	}

	return expression_tree_mutator(node, replace_params_mutator, context);
}

/*
 * Recursively walk the plan tree and replace params in quals.
 */
static bool
replace_params_in_plan_tree(Plan *plan, void *arg)
{
	ParamReplaceContext *context = (ParamReplaceContext *) arg;

	if (plan == NULL)
		return false;

	if (plan->qual != NIL)
	{
		bool	save_in_qual = context->in_qual;
		
		context->in_qual = true;
		plan->qual = (List *) replace_params_mutator((Node *) plan->qual, context);
		context->in_qual = save_in_qual;
	}

	return plan_tree_walker(plan, context->queryDesc->plannedstmt->subplans,
							replace_params_in_plan_tree, context);
}

static void
pltsql_ExecutorStart(QueryDesc *queryDesc, int eflags)
{
	int			ef = pltsql_explain_only ? EXEC_FLAG_EXPLAIN_ONLY : eflags;
	bool		save_in_fk_query = in_fk_query;

	if (pltsql_explain_analyze)
	{
		PLtsql_execstate *estate = get_current_tsql_estate();

		Assert(estate != NULL);
		INSTR_TIME_SET_CURRENT(estate->execution_start);
	}

	if (is_explain_analyze_mode())
	{
		if (pltsql_explain_timing)
			queryDesc->instrument_options |= INSTRUMENT_TIMER;
		else
			queryDesc->instrument_options |= INSTRUMENT_ROWS;
		if (pltsql_explain_buffers)
			queryDesc->instrument_options |= INSTRUMENT_BUFFERS;
		if (pltsql_explain_wal)
			queryDesc->instrument_options |= INSTRUMENT_WAL;
	}

	/*
	 * In TDS client, the RTE permissions might need to be checked against login mapped to given checkAsUser,
	 * if it is valid, otherwise permissions are checked against session user (current login).
	 * For SECURITY_RESTRICTED_OPERATION handling see comments in pltsql_ExecFuncProc_AclCheck
	 */
	if (IS_TDS_CLIENT() && queryDesc->plannedstmt != NULL && !InSecurityRestrictedOperation())
	{
		ListCell	*lc;

		/*
		 * A foreign key check that starts inside a foreign key query is
		 * checked against the login, like any query there. Change a copy, so
		 * that the login does not stay in the cached plan of that check.
		 */
		if (in_fk_query)
			queryDesc->plannedstmt = copyObject(queryDesc->plannedstmt);

		foreach(lc, queryDesc->plannedstmt->permInfos)
		{
			RTEPermissionInfo	*perminfo = lfirst_node(RTEPermissionInfo, lc);
			Oid             	relOid = perminfo->relid;

			if (OidIsValid(relOid))
			{
				Oid schema_id = get_rel_namespace(relOid);

				if (OidIsValid(schema_id))
				{
					char *nspname = get_namespace_name(schema_id);

					/*
					 * Check if relation's schema is valid and is not a shared schema. If yes,
					 * then replace checkAsUser to its mapped login if present otherwise replace
					 * with session user (current login).
					 * We do not blindly want to check the permissions against session user (current login)
					 * since permissions of RTEs inside a view are checked against that view's owner
					 * which can very well be a user of some different database. So if we blindly check
					 * permission against session user instead of view's owner then it would break view's
					 * ownership behavior. Instead, we will replace checkAsUser with it's corresponding mapped
					 * login if present and only in cases where checkAsUser is not set, we will replace it
					 * with session user (login). We are using login to allow cross database queries since login
					 * can access all its objects across the databases.
					 */
					if (nspname != NULL && !is_shared_schema(nspname))
					{
						Oid relOwner = get_rel_owner(relOid);

						/*
						 * A foreign key check runs as the owner of the table
						 * it queries (see ri_PerformCheck); checkAsUser stays
						 * unset for that table. A query that runs inside the
						 * foreign key query is checked as usual.
						 */
						bool is_fk_check = InNoForceRLSOperation() && !in_fk_query &&
							relOwner == GetUserId();

						if (OidIsValid(perminfo->checkAsUser) && !isTempNamespace(schema_id))
						{
							Oid loginId = get_login_for_user(perminfo->checkAsUser, nspname);
							if (OidIsValid(loginId))
								perminfo->checkAsUser = loginId;
						}
						else if (!is_fk_check)
							perminfo->checkAsUser = GetSessionUserId();
						if (pltsql_enable_ownership_chaining && is_valid_func_ownership_chain(perminfo, relOwner))
						{
							perminfo->checkAsUser = relOwner;
						}
					}
					/* Inside a foreign key query, a shared schema is checked against the login too */
					else if (nspname != NULL && in_fk_query && !OidIsValid(perminfo->checkAsUser))
						perminfo->checkAsUser = GetSessionUserId();
					if (nspname)
						pfree(nspname);
				}
			}
		}
	}

	if (queryDesc->plannedstmt
		&& queryDesc->plannedstmt->planTree
		&& queryDesc->params
		&& queryDesc->params->numParams > 0)
	{
		ParamReplaceContext context;

		/* Copy the plannedstmt so that changing it won't affect the cached plan */
		queryDesc->plannedstmt = copyObject(queryDesc->plannedstmt);
		
		context.in_qual = false;
		context.queryDesc = queryDesc;

		replace_params_in_plan_tree(queryDesc->plannedstmt->planTree, &context);
	}

	/* Starting a query can run user code too, such as a reloaded domain CHECK */
	if (InNoForceRLSOperation())
		in_fk_query = true;
	PG_TRY();
	{
		if (prev_ExecutorStart)
			prev_ExecutorStart(queryDesc, ef);
		else
			standard_ExecutorStart(queryDesc, ef);
	}
	PG_FINALLY();
	{
		in_fk_query = save_in_fk_query;
	}
	PG_END_TRY();

	if (is_explain_analyze_mode() && !queryDesc->totaltime)
	{
		/*
		 * Set up to track total elapsed time in ExecutorRun. Make sure the
		 * space is allocated in the per-query context so it will go away at
		 * ExecutorEnd.
		 */
		MemoryContext oldcxt;

		oldcxt = MemoryContextSwitchTo(queryDesc->estate->es_query_cxt);
		queryDesc->totaltime = InstrAlloc(1, INSTRUMENT_ALL, false);
		MemoryContextSwitchTo(oldcxt);
	}
}

static void
pltsql_ExecutorRun(QueryDesc *queryDesc, ScanDirection direction, uint64 count)
{
	bool		save_in_fk_query = in_fk_query;

	if (pltsql_explain_only)
	{
		EState	   *estate;
		CmdType		operation;
		DestReceiver *dest;
		MemoryContext oldcontext;

		Assert(queryDesc != NULL);
		estate = queryDesc->estate;
		Assert(estate != NULL);

		oldcontext = MemoryContextSwitchTo(estate->es_query_cxt);
		operation = queryDesc->operation;
		dest = queryDesc->dest;

		/*
		 * startup tuple receiver, if we will be emitting tuples
		 */
		estate->es_processed = 0;
		if (operation == CMD_SELECT || queryDesc->plannedstmt->hasReturning)
		{
			dest->rStartup(dest, operation, queryDesc->tupDesc);
			dest->rShutdown(dest);
		}

		MemoryContextSwitchTo(oldcontext);
		return;
	}

	if ((count == 0 || (count > pltsql_rowcount && pltsql_rowcount != 0))
		 && queryDesc->operation == CMD_SELECT
		 && sql_dialect == SQL_DIALECT_TSQL)
		count = pltsql_rowcount;

	if (InNoForceRLSOperation())
		in_fk_query = true;
	PG_TRY();
	{
		if (prev_ExecutorRun)
			prev_ExecutorRun(queryDesc, direction, count);
		else
			standard_ExecutorRun(queryDesc, direction, count);
	}
	PG_FINALLY();
	{
		in_fk_query = save_in_fk_query;
	}
	PG_END_TRY();
}

static void
pltsql_ExecutorFinish(QueryDesc *queryDesc)
{
	bool		save_in_fk_query = in_fk_query;

	if (pltsql_explain_only)
		return;

	if (InNoForceRLSOperation())
		in_fk_query = true;
	PG_TRY();
	{
		if (prev_ExecutorFinish)
			prev_ExecutorFinish(queryDesc);
		else
			standard_ExecutorFinish(queryDesc);
	}
	PG_FINALLY();
	{
		in_fk_query = save_in_fk_query;
	}
	PG_END_TRY();
}

static void
pltsql_ExecutorEnd(QueryDesc *queryDesc)
{
	append_explain_info(queryDesc, NULL);

	if (prev_ExecutorEnd)
		prev_ExecutorEnd(queryDesc);
	else
		standard_ExecutorEnd(queryDesc);
}

/**
 * @brief
 *  the function will depend on PLtsql_execstate to find whether
 *  the trigger is called before on this query stack, so that's why we
 *  have to add a hook into Postgres code to callback into babel code,
 *  since we need to get access to PLtsql_execstate to iterate the
 *  stack triggers
 *
 *  return true if it's a recursive call of trigger
 *  return false if it's not
 *
 * @param resultRelInfo
 * @return true
 * @return false
 */
static bool
plsql_TriggerRecursiveCheck(ResultRelInfo *resultRelInfo)
{
	int			i;
	PLExecStateCallStack *cur;
	PLtsql_execstate *estate;

	if (resultRelInfo->ri_TrigDesc == NULL)
		return false;
	if (pltsql_recursive_triggers)
		return false;
	cur = exec_state_call_stack;
	while (cur != NULL)
	{
		estate = cur->estate;
		if (estate->trigdata != NULL && estate->trigdata->tg_trigger != NULL
			&& resultRelInfo->ri_TrigDesc != NULL
			&& (resultRelInfo->ri_TrigDesc->trig_insert_instead_statement
				|| resultRelInfo->ri_TrigDesc->trig_delete_instead_statement
				|| resultRelInfo->ri_TrigDesc->trig_update_instead_statement))
		{
			for (i = 0; i < resultRelInfo->ri_TrigDesc->numtriggers; ++i)
			{
				Trigger    *trigger = &resultRelInfo->ri_TrigDesc->triggers[i];

				if (trigger->tgoid == estate->trigdata->tg_trigger->tgoid)
				{
					return true;
				}
			}
		}
		cur = cur->next;
	}
	return false;
}

/**
 * Hook function to skip rewriting VIEW with base table if the VIEW has an instead of trigger
 * Checks if view have an INSTEAD OF trigger at statement level
 * If it does, we don't want to treat it as auto-updatable.
 * This function also does error checking for recursive triggers
 * Reference - src/backend/rewrite/rewriteHandler.c view_has_instead_trigger
 */
static bool
pltsql_bbfViewHasInsteadofTrigger(Relation view, CmdType event)
{
	TriggerDesc *trigDesc = view->trigdesc;
	if (trigDesc && triggerInvocationSequence)
	{
		int i;
		for (i = 0; i < trigDesc->numtriggers; i++)
		{
			Trigger *trigger = &trigDesc->triggers[i];
			Oid current_tgoid = trigger->tgoid;
			Oid prev_tgoid = InvalidOid;
			prev_tgoid = lfirst_oid(list_tail(triggerInvocationSequence));
			if (prev_tgoid == current_tgoid)
			{
				return false; /** Loop trigger call by itself*/
			}
			else if (list_length(triggerInvocationSequence) > TRIGGER_MAX_NEST_LEVEL || list_member_oid(triggerInvocationSequence, current_tgoid))
			{
				/** Loop trigger call by another trigger */
				ereport(ERROR,
						(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
						 errmsg("Maximum stored procedure, function, trigger, or view nesting level exceeded (limit %d)", TRIGGER_MAX_NEST_LEVEL)));
			}
		}
	}

	switch (event)
	{
		case CMD_INSERT:
			if (trigDesc && trigDesc->trig_insert_instead_statement)
				return true;
			break;
		case CMD_UPDATE:
			if (trigDesc && trigDesc->trig_update_instead_statement)
				return true;
			break;
		case CMD_DELETE:
			if (trigDesc && trigDesc->trig_delete_instead_statement)
				return true;
			break;
		case CMD_MERGE:
			/*
			 * T-SQL INSTEAD OF triggers are not supported on MERGE; return
			 * false so the rewriter takes the auto-updatable view path. Its
			 * rewriteTargetView() then calls this hook again for each merge
			 * action with the action's INSERT/UPDATE/DELETE command type and
			 * rejects the statement with "cannot merge into view" when a
			 * T-SQL INSTEAD OF trigger exists, so the trigger can never be
			 * bypassed.
			 */
			break;
		default:
			elog(ERROR, "unrecognized CmdType: %d", (int)event);
			break;
	}
	return false;
}

/*
 * contains_truncation_functions_checker
 *  For Numeric Division and Numeric Average, truncation of
 *  results needs to be done. Following function identifies 
 *  all such functions which requires result truncation.
 */
static bool
contains_truncation_functions_checker(Oid func_id, void *context)
{
	return (func_id == F_NUMERIC_DIV || func_id == F_AVG_NUMERIC);
	
}

/*
 * adjust_numeric_result
 *  truncates/rounds the result value to the correct scale based on result_typmod.
 *  for result_typmod = -1, computes the result_typmod using pltsql_exprTypmod function.
 */
static Datum
adjust_numeric_result(Plan *plan, Node *expr, Datum result, bool result_isnull, Oid result_type, int32 result_typmod)
{
	if (sql_dialect != SQL_DIALECT_TSQL || result_isnull)
		return result;

	if (!OidIsValid(result_type))
		result_type = exprType(expr);

	if (result && OidIsValid(result_type) && getBaseType(result_type) == NUMERICOID)
	{
		if (expr != NULL && result_typmod == -1)
			result_typmod = pltsql_exprTypmod(plan, expr);

		if (result_typmod != -1)
		{
			int32		scale,
					precision,
					val_scale = 0,
					val_precision = 0,
					val_typmod = -1,
					target_precision = 0;
			Numeric		result_numeric_val;

			scale = (result_typmod - VARHDRSZ) & 0xffff; 
			precision = ((result_typmod - VARHDRSZ) >> 16) & 0xffff;
			/*
			 * For Numeric Division and Numeric Average, 
			 * we need to do a truncation and for rest we need to do rounding
			 */
			if (check_functions_in_node(expr, contains_truncation_functions_checker, NULL))
				result = DirectFunctionCall2(numeric_trunc, result, Int32GetDatum(scale));
			else
				result = DirectFunctionCall2(numeric_round, result, Int32GetDatum(scale));
			
			/*
			 * For the result, we need to check if the precision is within
			 * the limit. If not, we need to throw an error. We need to throw this 
			 * error in execution stage because if we don't throw error at this stage, it
			 * will try to throw error after setting metadata which is not correct.
			 */
			result_numeric_val = DatumGetNumeric(result);
			val_typmod = (*common_utility_plugin_ptr->tsql_numeric_get_typmod) (result_numeric_val);

			val_scale = (val_typmod - VARHDRSZ) & 0xffff;
			val_precision = ((val_typmod - VARHDRSZ) >> 16) & 0xffff;
			
			target_precision = val_precision + (scale - val_scale);
			if (target_precision > TDS_NUMERIC_MAX_PRECISION ||
				target_precision > precision)
				ereport(ERROR, (errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
								errmsg("Arithmetic overflow error for data type numeric.")));
		}
	}

	return result;
}

/*
 * Wrapper function that calls the initilization function.
 * Calls the pre function call hook on the procname 
 * before invoking the initilization function. Performing a 
 * system cache search in case fcinfo isnull for getting the procname
 */

static char *
replace_with_underscore(const char *s)
{
	int			i,
				n = strlen(s);
	char	   *s_copy = palloc(n + 1);

	s_copy[0] = '\0';
	strncat(s_copy, s, n);

	for (i = 0; i < n; i++)
	{
		if (s_copy[i] == '.')
			s_copy[i] = '_';
	}

	return s_copy;
}

void
pre_wrapper_pgstat_init_function_usage(const char *funcName)
{
	if ((pltsql_instr_plugin_ptr &&
		 (*pltsql_instr_plugin_ptr) &&
		 (*pltsql_instr_plugin_ptr)->pltsql_instr_increment_func_metric))
	{
		char	   *prefix = "instr_tsql_";
		char	   *funcname_edited = replace_with_underscore(funcName);
		StringInfoData metricName;

		initStringInfo(&metricName);

		appendStringInfoString(&metricName, prefix);
		appendStringInfoString(&metricName, funcname_edited);

		if (!(*pltsql_instr_plugin_ptr)->pltsql_instr_increment_func_metric(metricName.data))
		{
			/* check with "unsupported" in prefix */
			prefix = "instr_unsupported_tsql_";

			resetStringInfo(&metricName);
			appendStringInfoString(&metricName, prefix);
			appendStringInfoString(&metricName, funcname_edited);
			(*pltsql_instr_plugin_ptr)->pltsql_instr_increment_func_metric(metricName.data);
		}

		if (funcname_edited != NULL)
			pfree(funcname_edited);
		if (metricName.data != NULL)
			pfree(metricName.data);
	}
}

void
pgstat_init_function_usage_wrapper(FunctionCallInfo fcinfo,
						   PgStat_FunctionCallUsage *fcusageptr, char *procname)
{

	if (IsTransactionState())
	{
		if(!(fcinfo->isnull))
		{
			pre_wrapper_pgstat_init_function_usage((procname));
		}
		else
		{
			HeapTuple proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(fcinfo->flinfo->fn_oid));
			if (HeapTupleIsValid(proctup))
			{
				Form_pg_proc proc = (Form_pg_proc) GETSTRUCT(proctup);
				pre_wrapper_pgstat_init_function_usage(NameStr(proc->proname));
				ReleaseSysCache(proctup);
			}
		}
	}
}

static Node *
pltsql_transform_update_qual(ParseState *pstate, UpdateStmt *stmt, Query *query)
{
	Node	   *qual;

	qual = transformWhereClause(pstate, stmt->whereClause,
								EXPR_KIND_WHERE, "WHERE");

	if (sql_dialect != SQL_DIALECT_TSQL)
		return qual;

	/* Support Update w/ TOP */
	query->limitCount = transformLimitClause(pstate, stmt->limitCount,
								EXPR_KIND_LIMIT, "LIMIT",
								LIMIT_OPTION_COUNT);
	query->limitOption = LIMIT_OPTION_COUNT;

	/*
	 * The engine calls pre_transform_returning_hook only for INSERT and
	 * DELETE, so UPDATE handles OUTPUT here. handle_returning_qualifiers()
	 * hides tables named inserted and deleted; analyzing RETURNING here lets
	 * us show them again before the SET list is analyzed. Setting
	 * returningClause to NULL keeps the engine from analyzing it again.
	 */
	handle_returning_qualifiers(query, stmt->returningClause, pstate);

	/* SET is analyzed after RETURNING; show the tables hidden above again */
	transformReturningClause(pstate, query, stmt->returningClause, EXPR_KIND_RETURNING);
	stmt->returningClause = NULL;
	foreach_ptr(ParseNamespaceItem, nsitem, pstate->p_namespace)
	{
		if (strcmp(nsitem->p_names->aliasname, "inserted") == 0 ||
			strcmp(nsitem->p_names->aliasname, "deleted") == 0)
			nsitem->p_rel_visible = true;
	}
	return qual;
}

static void
post_transform_delete(ParseState *pstate, DeleteStmt *stmt, Query *query)
{
	if (sql_dialect != SQL_DIALECT_TSQL)
		return;


	/* Handle DELETE TOP */
	query->limitCount = transformLimitClause(pstate, stmt->limitCount,
										EXPR_KIND_LIMIT, "LIMIT",
										LIMIT_OPTION_COUNT);
	query->limitOption = LIMIT_OPTION_COUNT;
}

/* Is colname a column of nsitem? Its system columns do not count. */
static bool
nsitem_has_column(ParseNamespaceItem *nsitem, const char *colname)
{
	foreach_node(String, name, nsitem->p_names->colnames)
	{
		if (strcmp(strVal(name), colname) == 0)
			return true;
	}
	return false;
}

/*
 * Reject what PostgreSQL's RETURNING allows but T-SQL's OUTPUT does not:
 * subqueries, whole-row references, system columns, the default old and new
 * aliases and, in OUTPUT INTO, t.col for the target t.
 */
static bool
output_expr_walker(Node *node, ParseState *pstate)
{
	if (node == NULL)
		return false;
	if (IsA(node, SubLink))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Subqueries are not allowed in the OUTPUT clause.")));
	if (IsA(node, ColumnRef))
	{
		List	   *fields = ((ColumnRef *) node)->fields;
		int			nfields = list_length(fields);
		char	   *last = IsA(llast(fields), String) ? strVal(llast(fields)) : NULL;

		/* the table name or alias in front of the column; for a name alone, that name */
		char	   *qual = nfields > 1 ? strVal(list_nth(fields, nfields - 2)) : last;
		bool		pseudo = qual && (strcmp(qual, "inserted") == 0 || strcmp(qual, "deleted") == 0);
		ParseNamespaceItem *nsitem = qual ? refnameNamespaceItem(pstate, NULL, qual, -1, NULL) : NULL;
		bool		is_column = true;

		/* inserted and deleted have the columns of the target */
		if (last && nfields > 1 && (nsitem || pseudo))
			is_column = nsitem_has_column(nsitem ? nsitem : pstate->p_target_nsitem, last);
		else if (last && nfields == 1)
		{
			is_column = false;
			foreach_ptr(ParseNamespaceItem, item, pstate->p_namespace)
				is_column = is_column || (item->p_cols_visible && nsitem_has_column(item, last));
		}

		/* a system column, or a table name alone, which would be a whole row */
		if (!is_column && (SystemAttributeByName(last) != NULL || (nfields == 1 && (nsitem || pseudo))))
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_COLUMN),
					 errmsg("Invalid column name '%s'.", last)));

		/* old.col and new.col, and the target's t.col in OUTPUT INTO, which is analyzed as a CTE */
		if (nfields == 2 &&
			(nsitem == NULL ? (strcmp(qual, "old") == 0 || strcmp(qual, "new") == 0) :
			 (pstate->p_parent_cte != NULL && nsitem->p_rte == pstate->p_target_nsitem->p_rte)))
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_TABLE),
					 errmsg("The multi-part identifier \"%s\" could not be bound.",
							NameListToString(fields))));
		return false;
	}
	return raw_expression_tree_walker(node, output_expr_walker, pstate);
}

static void
handle_returning_qualifiers(Query *query, ReturningClause *returningClause, ParseState *pstate)
{
	CmdType		command = query->commandType;

	if (prev_pre_transform_returning_hook)
		prev_pre_transform_returning_hook(query, returningClause, pstate);

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/*
	 * For UPDATE/DELETE statement, we'll need to update the result relation
	 * index after analyzing FROM clause and getting the final range table
	 * entries. post_parse_analyze hook, won't be triggered by CTE parse
	 * analyze. So we perform the operation here instead, which will be
	 * triggered by all INSERT/UPDATE/DELETE statements.
	 */
	if (command == CMD_DELETE || command == CMD_UPDATE)
		pltsql_update_query_result_relation(query, pstate);

	/*
	 * MERGE never reaches this hook: T-SQL OUTPUT on MERGE is rejected up
	 * front, and the engine calls pre_transform_returning_hook only from
	 * transformInsertStmt() and transformDeleteStmt(); the UPDATE path
	 * arrives through pltsql_transform_update_qual() instead.
	 * transformMergeStmt() has no such call, so OUTPUT for MERGE needs an
	 * engine-side hook call first, and this function would then have to
	 * map the inserted and deleted pseudo-tables onto the new and old rows
	 * of each merge action for CMD_MERGE.
	 */
	if (returningClause == NULL)
		return;

	/* UPDATE or DELETE t ... FROM tbl t: build OLD and NEW from that FROM entry */
	if (pstate->p_target_nsitem->p_rte != rt_fetch(query->resultRelation, pstate->p_rtable))
	{
		ParseNamespaceItem *nsitem = GetNSItemByRangeTablePosn(pstate, query->resultRelation, 0);
		ParseNamespaceItem *target = palloc(sizeof(ParseNamespaceItem));

		*target = *pstate->p_target_nsitem;
		target->p_rte = nsitem->p_rte;
		target->p_rtindex = nsitem->p_rtindex;
		target->p_nscolumns = nsitem->p_nscolumns;
		pstate->p_target_nsitem = target;
	}

	/*
	 * Drop deleted in INSERT and inserted in DELETE.  OUTPUT inserted and
	 * deleted win over a table of that name, so hide such a table.
	 */
	foreach_node(ReturningOption, option, returningClause->options)
	{
		ParseNamespaceItem *nsitem;

		if ((command == CMD_INSERT && option->option == RETURNING_OPTION_OLD) ||
			(command == CMD_DELETE && option->option == RETURNING_OPTION_NEW))
			returningClause->options = foreach_delete_current(returningClause->options, option);
		else if ((nsitem = refnameNamespaceItem(pstate, NULL, option->value, -1, NULL)) != NULL)
			nsitem->p_rel_visible = false;
	}

	/* SET @var = ... also arrives as RETURNING; only OUTPUT has options */
	if (returningClause->options != NIL)
		output_expr_walker((Node *) returningClause->exprs, pstate);
}

static void
check_insert_row(List *icolumns, List *exprList, Oid relid)
{
	/* Do not allow more target columns than expressions */
	if (exprList != NIL && list_length(exprList) < list_length(icolumns))
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Number of given values does not match target table definition")));
}

char *
extract_identifier(const char *start, int *last_pos)
{
	/*
	 * We will extract original identifier from source query string. 'start'
	 * is a char potiner to start of identifier, which is provided from caller
	 * based on location of each token. The remaning task is to find the end
	 * position of identifier. For this, we will mimic the lexer rule. This
	 * includes plain identifier (and un-reserved keyword) as well as
	 * delimited by double-quote and squared bracket (T-SQL).
	 *
	 * Please note that, this function assumes that identifier is already
	 * valid. (otherwise, syntax error should be already thrown).
	 */

	bool		dq = false;
	bool		sqb = false;
	bool		sq = false;
	int			i = 0;
	char	   *original_name = NULL;
	bool		valid = false;
	bool		found_escaped_in_dq = false;
	bool		found_escaped_in_sq = false;

	/* check identifier is delimited */
	Assert(start);
	if (start[0] == '"')
		dq = true;
	else if (start[0] == '[')
		sqb = true;
	else if (start[0] == '\'')
		sq = true;
	++i;						/* advance cursor by one. As it is already a
								 * valid identiifer, its length should be
								 * greater than 1 */

	/*
	 * Reaching here implies of valid identifier. It means we can reach
	 * identifier's end in both the cases of single and multibyte characters.
	 * If the identifier is not valid, the scanner should have already reported a syntax error.
	 */
	while (true)
	{
		char		c = start[i];

		if (!dq && !sqb && !sq)		/* normal case */
		{
			/* please see {tsql_ident_cont} in scan-tsql-decl.l */
			valid = is_identifier_char(c);
			if (!valid)
			{
				original_name = palloc(i + 1);
				memcpy(original_name, start, i);
				original_name[i] = '\0';
				if (last_pos)
					*last_pos = i;
				return original_name;
			}
		}
		else if (dq)
		{
			/* please see xdinside in scan.l */
			valid = (c != '"');
			if (!valid && start[i + 1] == '"')	/* escaped */
			{
				++i;
				++i;			/* advance two characters */
				found_escaped_in_dq = true;
				continue;
			}

			if (!valid)
			{
				if (last_pos)
					*last_pos = i + 1;
				if (!found_escaped_in_dq)
				{
					/* no escaped character. copy whole string at once */
					original_name = palloc(i);	/* exclude first/last double
												 * quote */
					memcpy(original_name, start + 1, i - 1);
					original_name[i - 1] = '\0';
					return original_name;
				}
				else
				{
					/*
					 * there is escaped character. copy one by one to handle
					 * escaped character
					 */
					int			rcur = 1;	/* read-cursor */
					int			wcur = 0;	/* write-cursor */

					original_name = palloc(i);	/* exclude first/last double
												 * quote */
					for (; rcur < i; ++rcur, ++wcur)
					{
						original_name[wcur] = start[rcur];
						if (start[rcur] == '"')
							++rcur; /* skip next character */
					}
					original_name[wcur] = '\0';
					return original_name;
				}
			}
		}
		else if (sq)
		{
			/* please see xdinside in scan.l */
			valid = (c != '\'');
			if (!valid && start[i + 1] == '\'')	/* escaped */
			{
				++i;
				++i;			/* advance two characters */
				found_escaped_in_sq = true;
				continue;
			}

			if (!valid)
			{
				if (last_pos)
					*last_pos = i + 1;
				if (!found_escaped_in_sq)
				{
					/* no escaped character. copy whole string at once */
					original_name = palloc(i);	/* exclude first/last single
												 * quote */
					memcpy(original_name, start + 1, i - 1);
					original_name[i - 1] = '\0';
					return original_name;
				}
				else
				{
					/*
					 * there is escaped character. copy one by one to handle
					 * escaped character
					 */
					int			rcur = 1;	/* read-cursor */
					int			wcur = 0;	/* write-cursor */

					original_name = palloc(i);	/* exclude first/last single
												 * quote */
					for (; rcur < i; ++rcur, ++wcur)
					{
						original_name[wcur] = start[rcur];
						if (start[rcur] == '\'')
							++rcur; /* skip next character */
					}
					original_name[wcur] = '\0';
					return original_name;
				}
			}
		}
		else if (sqb)
		{
			/* please see xbrinside in scan-tsql-decl.l */
			valid = (c != ']');
			if (!valid)
			{
				original_name = palloc(i);	/* exclude first/last square
											 * bracket */
				memcpy(original_name, start + 1, i - 1);
				original_name[i - 1] = '\0';
				if (last_pos)
					*last_pos = i + 1;
				return original_name;
			}
		}

		++i;
	}

	return NULL;
}

/*
 * extract_multipart_identifier_name
 *    Return name of a multipart SQL identifier, whose starting position
 *    is given as 'start'. This helper function basically returns the
 *    last part of the multipart identifier.
 */
char *
extract_multipart_identifier_name(const char *start)
{
	int 	identifier_len = strlen(start);
	int 	last_pos = 0;
	char	*name = extract_identifier(start, &last_pos);

	/* Loop until we find the last part of the identifier */
	while (last_pos < identifier_len)
	{
		int cur_pos = 0;
		if (isspace(start[last_pos]))
		{
			last_pos++;
			continue;
		}
		if (start[last_pos] != '.')
			break;

		last_pos++;
		while (isspace(start[last_pos]))
			last_pos++;
		pfree(name);
		name = extract_identifier(start + last_pos, &cur_pos);
		last_pos += cur_pos;
	}

	return name;
}

static void
pltsql_post_transform_column_definition(ParseState *pstate, RangeVar *relation, ColumnDef *column, List **alist)
{
	/*
	 * add "ALTER TABLE ALTER COLUMN SET (bbf_original_name=<original_name>)"
	 * to alist so that original_name will be stored in
	 * pg_attribute.attoptions
	 */

	AlterTableStmt *stmt;
	AlterTableCmd *cmd;
	char	   *original_name;
	const char *column_name_start;

	if (column->location < 0)
		return;

	/*
	 * To get original column name, utilize location of ColumnDef and query
	 * string.
	 */
	column_name_start = pstate->p_sourcetext + column->location;
	original_name = extract_identifier(column_name_start, NULL);

	if (original_name == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("can't extract original column name")));


	cmd = makeNode(AlterTableCmd);
	cmd->subtype = AT_SetOptions;
	cmd->name = column->colname;
	cmd->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_ORIGINAL_NAME), (Node *) makeString(pstrdup(original_name)), column->location));
	cmd->behavior = DROP_RESTRICT;
	cmd->missing_ok = false;

	stmt = makeNode(AlterTableStmt);
	stmt->relation = relation;
	stmt->cmds = NIL;
	stmt->objtype = OBJECT_TABLE;
	stmt->cmds = lappend(stmt->cmds, cmd);

	(*alist) = lappend(*alist, stmt);
}


static void
pltsql_post_transform_table_definition(ParseState *pstate, RangeVar *relation, char *relname, List **alist)
{
	AlterTableStmt *stmt;
	AlterTableCmd *cmd_orig_name;
	AlterTableCmd *cmd_crdate;
	char	   *curr_datetime;

	/*
	 * To get original column name, utilize location of relation and query
	 * string.
	 */
	char	   *table_name_start,
			   *original_name;

	/*
	 * Skip during restore since reloptions are also dumped using separate
	 * ALTER command
	 */
	if (babelfish_dump_restore)
		return;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	table_name_start = (char *) pstate->p_sourcetext + relation->location;

	original_name = extract_multipart_identifier_name(table_name_start);
	if (original_name == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("can't extract original table name")));

	stmt = makeNode(AlterTableStmt);
	stmt->relation = relation;
	stmt->cmds = NIL;
	stmt->objtype = OBJECT_TABLE;

	/*
	 * Only store original_name when it differs from the internal relname
	 * (either due to case difference or truncation).
	 */
	if (strcmp(relname, original_name) != 0)
	{
		/*
		 * add "ALTER TABLE SET (bbf_original_table_name=<original_name>)" to
		 * alist so that original_name will be stored in pg_class.reloptions
		 */
		cmd_orig_name = makeNode(AlterTableCmd);
		cmd_orig_name->subtype = AT_SetRelOptions;
		cmd_orig_name->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_ORIGINAL_TABLE_NAME), (Node *) makeString(pstrdup(original_name)), -1));
		cmd_orig_name->behavior = DROP_RESTRICT;
		cmd_orig_name->missing_ok = false;
		stmt->cmds = lappend(stmt->cmds, cmd_orig_name);
	}

	/*
	 * add "ALTER TABLE SET (bbf_rel_create_date=<datetime>)" to alist so that
	 * create_date will be stored in pg_class.reloptions
	 */
	curr_datetime = DatumGetCString(DirectFunctionCall1(timestamp_out, TimestampGetDatum(GetSQLLocalTimestamp(3))));
	cmd_crdate = makeNode(AlterTableCmd);
	cmd_crdate->subtype = AT_SetRelOptions;
	cmd_crdate->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_TABLE_CREATE_DATE), (Node *) makeString(pstrdup(curr_datetime)), -1));
	cmd_crdate->behavior = DROP_RESTRICT;
	cmd_crdate->missing_ok = false;
	stmt->cmds = lappend(stmt->cmds, cmd_crdate);

	(*alist) = lappend(*alist, stmt);
}

static void
resolve_target_list_unknowns(ParseState *pstate, List *targetlist)
{
	ListCell   *l;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	foreach(l, targetlist)
	{
		Const	   *con;
		TargetEntry *tle = (TargetEntry *) lfirst(l);
		Oid			restype = exprType((Node *) tle->expr);

		if (restype != UNKNOWNOID)
			continue;

		if (!IsA(tle->expr, Const))
			continue;

		con = (Const *) tle->expr;
		if (con->constisnull)
		{
			/*
			 * In T-SQL, NULL const (without explicit datatype) should be
			 * resolved as INT4
			 */
			tle->expr = (Expr *) coerce_type(pstate, (Node *) con,
											 restype, INT4OID, -1,
											 COERCION_IMPLICIT,
											 COERCE_IMPLICIT_CAST,
											 -1);
		}
		else
		{
			Oid			sys_varchartypoid = get_sys_varcharoid();

			tle->expr = (Expr *) coerce_type(pstate, (Node *) con,
											 restype, sys_varchartypoid, -1,
											 COERCION_IMPLICIT,
											 COERCE_IMPLICIT_CAST,
											 -1);
		}
	}
}

static inline bool
is_identifier_char(unsigned char c)
{
	/* please see {tsql_ident_cont} in scan-tsql-decl.l */
	bool		valid = ((c >= 'A' && c <= 'Z') ||
						 (c >= 'a' && c <= 'z') ||
						 (c >= 0200 && c <= 0377) ||
						 (c >= '0' && c <= '9') ||
						 c == '_' || c == '$' || c == '#');

	return valid;
}

static int
find_attr_by_name_from_column_def_list(const char *attributeName, const List *columns)
{
	char	   *attrname = downcase_identifier(attributeName, strlen(attributeName), false, false);
	int			attrlen = strlen(attrname);
	int			i = 1;
	ListCell   *s;

	foreach(s, columns)
	{
		ColumnDef  *def = lfirst(s);

		if (strlen(def->colname) == attrlen)
		{
			char	   *defname;

			if (strcmp(attributeName, def->colname) == 0)
				/* compare with original strings */
				return i;

			defname = downcase_identifier(def->colname, strlen(def->colname), false, false);
			if (strncmp(attrname, defname, attrlen) == 0)
				/* compare with downcased strings */
				return i;
		}
		i++;
	}

	return InvalidAttrNumber;
}

/* specialAttNum()
 *
 * Check attribute name to see if it is "special", e.g. "xmin".
 * - thomas 2000-02-07
 *
 * Note: this only discovers whether the name could be a system attribute.
 * Caller needs to ensure that it really is an attribute of the rel.
 */
static int
specialAttNum(const char *attname)
{
	const FormData_pg_attribute *sysatt;

	sysatt = SystemAttributeByName(attname);
	if (sysatt != NULL)
		return sysatt->attnum;
	return InvalidAttrNumber;
}

static int
find_attr_by_name_from_relation(Relation rd, const char *attname, bool sysColOK)
{
	int			i;

	for (i = 0; i < RelationGetNumberOfAttributes(rd); i++)
	{
		Form_pg_attribute att = TupleDescAttr(rd->rd_att, i);
		const char *origname = NameStr(att->attname);
		int			rdattlen = strlen(origname);
		const char *rdattname;

		if (strlen(attname) == rdattlen && !att->attisdropped)
		{
			if (namestrcmp(&(att->attname), attname) == 0)
				/* compare with original strings */
				return i + 1;

			/*
			 * Currently, we don't have any cases where attname needs to be
			 * downcased If exists, we have to take a deeper look whether the
			 * downcasing is needed here or gram.y
			 */
			rdattname = downcase_identifier(origname, rdattlen, false, false);
			if (strcmp(rdattname, attname) == 0)
				/* compare with downcased strings */
				return i + 1;
		}
	}

	if (sysColOK)
	{
		if ((i = specialAttNum(attname)) != InvalidAttrNumber)
			return i;
	}

	/* on failure */
	return InvalidAttrNumber;
}

static void
pre_transform_target_entry(ResTarget *res, ParseState *pstate,
						   ParseExprKind exprKind)
{
	if (prev_pre_transform_target_entry_hook)
		(*prev_pre_transform_target_entry_hook) (res, pstate, exprKind);

	/*
	 * In the TSQL dialect construct an AS clause for each target list item
	 * that is a column using the capitalization from the sourcetext.
	 */
	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	if (exprKind == EXPR_KIND_SELECT_TARGET)
	{
		int			alias_len = 0;
		const char *colname_start = NULL;
		const char *identifier_name = NULL;
		int			open_square_bracket = 0;
		int			double_quotes = 0;
		const char *last_dot;

		if (res->name == NULL && res->location != -1 &&
			IsA(res->val, ColumnRef))
		{
			ColumnRef  *cref = (ColumnRef *) res->val;

			/*
			 * If no alias is specified on a ColumnRef, then get the length of
			 * the name from the ColumnRef and copy the column name from the
			 * sourcetext. To prevent the server crash, res->location for queries
			 * with join statement should not be zero.
			 */
			if (res->location != 0 && (list_length(cref->fields) == 1 &&
				IsA(linitial(cref->fields), String)))
			{
				identifier_name = strVal(linitial(cref->fields));
				alias_len = strlen(identifier_name);
				colname_start = pstate->p_sourcetext + res->location;
			}
			/*
			 * This condition will preserve the case of column name when there are more than
			 * one cref->fields. For instance, Queries like 
			 * 1. select [database].[schema].[table].[column] from table.
			 * 2. select [schema].[table].[column] from table.
			 * 3. select [t].[column] from table as t
			 * Case 1: Handle the cases when column name is passed with no delimiters
			 * For example, select ABC from table
			 * Case 2: Handle the cases when column name is delimited with dq.
			 * In such cases, we are checking if no. of dq are even or not. When dq are odd,
			 * we are not tracing number of sqb and sq within dq.
			 * For instance, Queries like select "AF bjs'vs] " from table.
			 * Case 3: Handle the case when column name is delimited with sqb. When number of sqb
			 * are zero, it means we are out of sqb.
			 */
			else if(res->location != 0 && (list_length(cref->fields) > 1 &&
				IsA(llast(cref->fields), String)))
			{
				identifier_name = strVal(llast(cref->fields));
				alias_len = strlen(identifier_name);
				colname_start = pstate->p_sourcetext + res->location;
				last_dot = colname_start;
				while(*colname_start != '\0')
				{
					/*
					 * comment follow up with column like : 
					 *
					 * 'SELECT table1.c2--table1.REPGETTEXT('
					 * 
					 * will cause crash if we don't break the searching
					 * for the last_dot position
					 */
					if (*colname_start == '-' && *(colname_start+1) == '-')
					{
						last_dot++;
						colname_start = last_dot;
						break;
					}
					if(open_square_bracket == 0 && *colname_start == '"')
					{
						double_quotes++;
					}
					/* To check how many open sqb are present in sourcetext. */
					else if(double_quotes % 2 == 0 && *colname_start == '[')
					{
						open_square_bracket++;
					}
					else if(double_quotes % 2 == 0 && *colname_start == ']')
					{
						open_square_bracket--;
					}
					/*
					 * last_dot pointer is to trace the last dot in the sourcetext,
					 * as last dot indicates the starting of column name.
					 */
					else if(open_square_bracket == 0 && double_quotes % 2 == 0 && *colname_start == '.')
					{
						last_dot = colname_start;
					}
					/* 
					 * If there is no open sqb, there are even no. of sq or dq and colname_start is at
					 * space or comma, it means colname_start is at the end of column name.
					 */
					else if(open_square_bracket == 0 && double_quotes % 2 == 0 && (scanner_isspace(*colname_start) || *colname_start == ','))
					{
						last_dot++;
						colname_start = last_dot;
						break;
					}
					colname_start++;
				}
			}
		}
		else if (res->name != NULL && res->name_location != -1)
		{
			identifier_name = res->name;
			alias_len = strlen(res->name);
			colname_start = pstate->p_sourcetext + res->name_location;
		}
		else if (res->name == NULL && IsA(res->val, FuncCall) ){
			FuncCall *fc = (FuncCall *) res->val;
			if (strcasecmp(strVal(llast(fc->funcname)), "identity_into_bigint") == 0)
			{
				// throw error if Select Into-identity function is called without a column name
				ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR), errmsg("Incorrect syntax near the keyword 'INTO'"),
						parser_errposition(pstate, res->location)));
			}
		}

		/*
		 * Case 1 : Handle both singlebyte and multibyte aliases when delimited by 
		 * square bracket(sqb) and double quoutes(dq) and single quotes(sq).
		 * For instance, queries like : SELECT 1 AS "您对“数据一览“中的车型，颜色，内饰，选选装";
		 * Case 2 : Preserve the case of aliases with ascii characters when there is no sq, sqb and dq.
		 * For instance, queries like: SELECT 1 AS ABCD;
		 * Case 3 : Handle both singlebyte and multibyte aliases whose length is
		 * more than or equals to 63 when not delimited by sq, sqb and dq.
		 * For example, queries like : SELECT 1 AS 您对您对您对您对您对您对您对您对您对您对您对您对您对;
		 */
		if (alias_len > 0)
		{
			char	   *alias = palloc0(alias_len + 1);
			const char	*original_name = NULL;
			int actual_alias_len = 0;

			/* To handle queries like SELECT ((<column_name>)) from <table_name> */
			while(*colname_start != '\0' && (*colname_start == '(' || scanner_isspace(*colname_start)))
			{
				colname_start++;
			}

			/* To extract the identifier name from the query.*/
			original_name = extract_identifier(colname_start, NULL);
			actual_alias_len = strlen(original_name);

			/* 
			 * Maximum alias_len can be 63 (i.e. NAMEDATALEN-1), 
			 * and minimun alias_len can be 32 (MD5_HASH_LEN) after truncation. 
			 * Identifier is truncated if actual_alias_len is more than NAMEDATALEN
			 * and it's last 32 bytes would be MD5 hash. So we only need to replace 
			 * first (alias_len - MD5_HASH_LEN) bytes with its original name
			 */
			if (actual_alias_len >= NAMEDATALEN)
			{
				/* Sanity checks */
				Assert(actual_alias_len > alias_len && alias_len >= 32);

				/* First 32 characters of original_name are assigned to alias. */
				/* cppcheck-suppress invalidFunctionArg */
				memcpy(alias, original_name, (alias_len - 32));

				/* Last 32 characters of identifier_name are assigned to alias, as actual alias is truncated. */
				memcpy(alias + (alias_len - 32),
					   identifier_name + (alias_len - 32), 
	   				   32);

				alias[alias_len] = '\0';
			}
			else
			{
				/* 
				 * Identifier is not truncated, but might have been 
				 * replaced (i.e. "Character" -> "bpchar") in some cases.
				 */
				if (actual_alias_len == alias_len)
					memcpy(alias, original_name, actual_alias_len);
				else
				{
					pfree(alias);
					alias = palloc0(Min(NAMEDATALEN-1, actual_alias_len) + 1);
					memcpy(alias, original_name, Min(NAMEDATALEN-1, actual_alias_len));
				}
			}
			res->name = alias;
		}
	}
	/* Update table set qualified column name, resolve qualifiers here */
	else if (exprKind == EXPR_KIND_UPDATE_SOURCE && res->indirection)
	{
		Oid			relid = InvalidOid;
		Oid			targetRelid = InvalidOid;
		char	   *relname = NULL;
		char	   *schemaname = NULL;

		switch (list_length(res->indirection))
		{
			case 1:
				/* update t set x.y, try to resolve as t.c if it's not x[i] */
				if (!IsA(linitial(res->indirection), A_Indices))
				{
					relname = res->name;
				}
				break;
			case 2:
				/* if it's set x.y[i], try to resolve as t.c[i] */
				if (IsA(lsecond(res->indirection), A_Indices))
				{
					relname = res->name;
				}

				/*
				 * otherwise try to resolve as s.t.c. Do not resolve as t.c.f
				 * because we don't want to extend the legacy case c.f to have
				 * qualifiers.
				 */
				else
				{
					schemaname = res->name;
					relname = strVal(linitial(res->indirection));
				}
				break;
			case 3:

				/*
				 * if it's set x.y.z[i], try to resolve as s.t.c[i]. Do not
				 * resolve as t.c.f.ff because we don't want to extend the
				 * legecy case c.f.ff to have qualifiers.
				 */
				if (IsA(lthird(res->indirection), A_Indices))
				{
					schemaname = res->name;
					relname = strVal(linitial(res->indirection));
				}
				break;
			default:
				break;
		}

		/* Get relid either by s.t or t */
		if (schemaname && relname)
		{
			/* Get physical schema name from logical schema name */
			char *physical_schema_name = get_physical_schema_name(get_cur_db_name(), schemaname);
			/* Get relid using physical schema name and relname */
			relid = RangeVarGetRelid(makeRangeVar(physical_schema_name, relname, res->location),
									 NoLock,
									 true);
			pfree(physical_schema_name);
		}
		else if (relname)
		{
			/* 
			 * In case of schema name is not specified, To get the relid of table
			 * we will search for the table in schema of target relation.
			 */
			
			/* Get physical schema name of target relation */
			char *physical_schema_name = get_namespace_name(RelationGetNamespace(pstate->p_target_relation));
			/* Get relid using physical schema name and relname */
			relid = RangeVarGetRelid(makeRangeVar(physical_schema_name, relname, res->location),
									 NoLock,
									 true);
			pfree(physical_schema_name);
		}
		targetRelid = RelationGetRelid(pstate->p_target_relation);
		/* If relid matches or alias matches, try to resolve the qualifiers */
		if (relname
		/* relid matches */
			&& (targetRelid == relid
		/* or alias name matches */
				|| (!schemaname
					&& strcmp(pstate->p_target_nsitem->p_rte->eref->aliasname, relname) == 0)))
		{
			/*
			 * If set x.y... happens to match legacy case set c.f..., treat it
			 * as c.f... for backward compatability.
			 */
			AttrNumber	x_attnum = get_attnum(targetRelid, res->name);
			bool		isLegacy = false;
			Oid			atttype = get_atttype(targetRelid, x_attnum);

			/* If x is a column of target table t and x is a composite type */
			if (x_attnum != InvalidAttrNumber
				&& get_typtype(atttype) == TYPTYPE_COMPOSITE)
			{
				char	   *subfield = strVal(linitial(res->indirection));
				Oid			x_relid = get_typ_typrelid(atttype);
				AttrNumber	y_attnum = get_attnum(x_relid, subfield);

				/* Check if y is a subfield of composite type column x */
				if (y_attnum != InvalidAttrNumber)
				{
					/* set c.f.z, further check if it is c.f.ff */
					if (schemaname)
					{
						atttype = get_atttype(x_relid, y_attnum);
						/* If y is composite type */
						if (get_typtype(atttype) == TYPTYPE_COMPOSITE)
						{
							char	   *subsubfield = strVal(lsecond(res->indirection));
							Oid			y_relid = get_typ_typrelid(atttype);
							AttrNumber	z_attnum = get_attnum(y_relid, subsubfield);

							/* if z is a subfield of y */
							if (z_attnum != InvalidAttrNumber)
							{
								/*
								 * if z is also a column of the target table,
								 * then we face an ambiguity here: should do
								 * we interpret it (x.y.z) as s.t.z or c.f.ff?
								 * We don't know, log an ERROR to avoid silent
								 * data corruption.
								 */
								z_attnum = get_attnum(targetRelid, subsubfield);
								if (z_attnum != InvalidAttrNumber)
								{
									ereport(ERROR,
											(errcode(ERRCODE_AMBIGUOUS_COLUMN),
											 errmsg("\"%s\" can be interpreted either as a schema name or a column name.",
													res->name),
											 errdetail("\"%s.%s\" has column \"%s\" that is a composite type with \"%s\" as a subfield, " \
													   "which is a composite type with \"%s\" as a subfield, as well as column \"%s\".",
													   res->name,
													   subfield,
													   res->name,
													   subfield,
													   subsubfield,
													   res->name),
											 errhint("Use a table alias other than \"%s.%s\" to remove the ambiguity.",
													 res->name,
													 subfield),
											 parser_errposition(pstate, exprLocation((Node *) res))));
								}
								else
								{
									elog(DEBUG1,
										 "\"%s\" will be interpreted as a column name because it has a composite type and \"%s\" is a subfield "
										 "of \"%s\" and \"%s\" is a subfield of \"%s\".",
										 res->name, subfield, res->name, subsubfield, subfield);
									isLegacy = true;
								}
							}
						}
					}
					/* c.f */
					else
					{
						/*
						 * if y is also a column of the target table, then we
						 * face an ambiguity here: should do we interpret it
						 * (x.y) as t.y or c.y? We don't know, log an ERROR to
						 * avoid silent data corruption.
						 */
						y_attnum = get_attnum(targetRelid, subfield);
						if (y_attnum != InvalidAttrNumber)
						{
							ereport(ERROR,
									(errcode(ERRCODE_AMBIGUOUS_COLUMN),
									 errmsg("\"%s\" can be interpreted either as a table name or a column name.",
											res->name),
									 errdetail("\"%s\" has column \"%s\" that is a composite type with \"%s\" as a subfield, " \
											   "as well as column \"%s\".",
											   res->name,
											   res->name,
											   subfield,
											   subfield),
									 errhint("Use a table alias other than \"%s\" to remove the ambiguity.",
											 res->name),
									 parser_errposition(pstate, exprLocation((Node *) res))));
						}
						else
						{
							elog(DEBUG1,
								 "\"%s\" will be interpreted as a column name because it has a composite type and \"%s\" is a subfield of \"%s\".",
								 res->name, subfield, res->name);
							isLegacy = true;
						}
					}
				}
			}

			/*
			 * If it's not the legacy case then it's safe to resolve x.y... as
			 * qualified name
			 */
			if (!isLegacy)
			{
				if (schemaname)
				{
					res->name = strVal(lsecond(res->indirection));
					res->indirection = list_copy_tail(res->indirection, 2);
				}
				else
				{
					res->name = strVal(linitial(res->indirection));
					res->indirection = list_copy_tail(res->indirection, 1);
				}
			}
		}
		/* Otherwise keep the ResTarget as is */
	}
}

/*
 * pltsql_post_transform_target_entry
 *
 * Post-transform hook: after a TargetEntry is created, set resorigname to
 * the full (untruncated) original identifier from the query source text
 * when the identifier was longer than NAMEDATALEN.
 *
 * Handles:
 *   1. Explicit aliases (res->name_location >= 0)
 *   2. Column references without alias - looks up bbf_original_name from
 *      pg_attribute attoptions via the resolved Var.
 */
static void
pltsql_post_transform_target_entry(TargetEntry *te, ResTarget *res,
								   ParseState *pstate, ParseExprKind exprKind)
{
	const char *sourcetext;
	char	   *original_name;
	size_t		qlen;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	sourcetext = pstate->p_sourcetext;
	if (!sourcetext || !res || !te || !te->resname)
		return;

	/*
	 * Fast path: a result column name shorter than the truncation boundary
	 * cannot be a truncated long identifier, so there is no original name to
	 * recover.
	 */
	if (strlen(te->resname) < BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		return;

	/* Case 1: Explicit alias with a known location */
	if (res->name_location >= 0)
	{
		qlen = strlen(sourcetext);
		if ((size_t) res->name_location >= qlen)
			return;

		original_name = extract_identifier(sourcetext + res->name_location, NULL);
		if (original_name && strlen(original_name) >= NAMEDATALEN)
		{
			te->resorigname = original_name;
		}
		else if (original_name)
			pfree(original_name);
		return;
	}

	/*
	 * Case 2: Column reference - look up the original name
	 * from pg_attribute.attoptions (bbf_original_name) via the resolved Var.
	 */
	if (te->expr && IsA(te->expr, Var))
	{
		Var		   *var = (Var *) te->expr;
		char	   *orig;

		/*
		 * Resolve the original name following the same chain PostgreSQL uses
		 * to propagate a column name outward (base relation, subquery, CTE,
		 * or join). This handles queries like
		 *   SELECT LongCol FROM (SELECT LongCol FROM t) sub
		 *   WITH cte AS (SELECT LongCol FROM t) SELECT LongCol FROM cte
		 * Only the truncated case needs resorigname; short identifiers already
		 * fit in resname as-is.
		 */
		orig = pltsql_resolve_var_original_name(pstate, var);
		if (orig)
		{
			if (strlen(orig) >= NAMEDATALEN)
				te->resorigname = orig;
			else
				pfree(orig);
		}
	}
}

static bool
tle_name_comparison(const char *tlename, const char *identifier)
{
	if (sql_dialect == SQL_DIALECT_TSQL)
	{
		int			tlelen = strlen(tlename);

		if (tlelen != strlen(identifier))
			return false;

		if (pltsql_case_insensitive_identifiers)
			return (0 == strcmp(downcase_identifier(tlename, tlelen, false, false),
								downcase_identifier(identifier, tlelen, false, false)));
		else
			return (0 == strcmp(tlename, identifier));
	}
	else if (prev_tle_name_comparison_hook)
		return (*prev_tle_name_comparison_hook) (tlename, identifier);
	else
		return (0 == strcmp(tlename, identifier));
}

Oid
get_tsql_trigger_oid(List *object, const char *tsql_trigger_name, bool object_from_input)
{
	Oid			trigger_rel_oid = InvalidOid;
	Relation	tgrel;
	ScanKeyData key;
	SysScanDesc tgscan;
	HeapTuple	tuple;
	Oid			reloid;
	Relation	relation = NULL;
	const char *pg_trigger_physical_schema = NULL;
	const char *cur_physical_schema = NULL;
	const char *tsql_trigger_physical_schema = NULL;
	const char *tsql_trigger_logical_schema = NULL;
	List	   *search_path = fetch_search_path(false);

	if (list_length(object) == 1)
	{
		cur_physical_schema = get_namespace_name(linitial_oid(search_path));
		list_free(search_path);
	}
	else
	{
		if (object_from_input)
			tsql_trigger_logical_schema = ((String *) linitial(object))->sval;
		else
		{
			tsql_trigger_physical_schema = ((String *) linitial(object))->sval;
			tsql_trigger_logical_schema = get_logical_schema_name(tsql_trigger_physical_schema, true);
		}
		cur_physical_schema = get_physical_schema_name(get_cur_db_name(), tsql_trigger_logical_schema);
	}

	/*
	 * Get the table name of the trigger from pg_trigger. We know that trigger
	 * names are forced to be unique in the tsql dialect, so we can rely on
	 * searching for trigger name and schema name to find the corresponding
	 * relation name.
	 */
	tgrel = table_open(TriggerRelationId, AccessShareLock);
	ScanKeyInit(&key,
				Anum_pg_trigger_tgname,
				BTEqualStrategyNumber, F_NAMEEQ,
				CStringGetDatum(tsql_trigger_name));

	tgscan = systable_beginscan(tgrel, TriggerRelidNameIndexId, false,
								NULL, 1, &key);
	while (HeapTupleIsValid(tuple = systable_getnext(tgscan)))
	{
		Form_pg_trigger pg_trigger = (Form_pg_trigger) GETSTRUCT(tuple);

		if (!OidIsValid(pg_trigger->tgrelid))
		{
			break;
		}

		if (namestrcmp(&(pg_trigger->tgname), tsql_trigger_name) == 0)
		{
			reloid = pg_trigger->tgrelid;
			relation = RelationIdGetRelation(reloid);
			pg_trigger_physical_schema = get_namespace_name(get_rel_namespace(pg_trigger->tgrelid));
			if (pg_trigger_physical_schema == NULL)
			{
				return InvalidOid;
			}
			if (strcasecmp(pg_trigger_physical_schema, cur_physical_schema) == 0)
			{
				trigger_rel_oid = reloid;
				RelationClose(relation);
				break;
			}
			RelationClose(relation);
		}
	}

	systable_endscan(tgscan);
	table_close(tgrel, AccessShareLock);

	if (!OidIsValid(trigger_rel_oid))
	{
		relation = NULL;		/* department of accident prevention */
		return InvalidOid;
	}
	return trigger_rel_oid;
}

/*
* A special case of the get_object_address_relobject() function, specifically
* for the case of triggers in tsql dialect. We add a pg_trigger lookup to search
* for the relation that the trigger is associated with, since the relation name
* is not supplied by the user, and thus not a part of the *object list.
*/
static ObjectAddress
get_trigger_object_address(List *object, Relation *relp, bool missing_ok, bool object_from_input)
{
	ObjectAddress address;
	const char *depname;
	Oid			trigger_rel_oid = InvalidOid;


	address.classId = TriggerRelationId;
	address.objectId = InvalidOid;
	address.objectSubId = InvalidAttrNumber;

	if (sql_dialect != SQL_DIALECT_TSQL)
	{
		return address;
	}
	/* Extract name of dependent object. */
	depname = strVal(llast(object));

	if (prev_get_trigger_object_address_hook)
		return (*prev_get_trigger_object_address_hook) (object, relp, missing_ok, object_from_input);

	trigger_rel_oid = get_tsql_trigger_oid(object, depname, object_from_input);

	if (!OidIsValid(trigger_rel_oid))
		return address;

	address.objectId = get_trigger_oid(trigger_rel_oid, depname, missing_ok);
	address.objectSubId = 0;

	*relp = RelationIdGetRelation(trigger_rel_oid);
	RelationClose(*relp);
	return address;
}

/* Generate similar error message with SQL Server when function/procedure is not found if possible. */
void
pltsql_report_proc_not_found_error(List *names, List *fargs, List *given_argnames, Oid *input_typeids, int nargs, ParseState *pstate, int location, bool proc_call)
{
	FuncCandidateList candidates = NULL,
				current_candidate = NULL;
	int			max_nargs = -1;
	int			min_nargs = INT_MAX;
	int			ncandidates = 0;
	bool		found = false;
	char	   *schemaname;
	char	   *funcname;
	const char *obj_type = proc_call ? "procedure" : "function";

	candidates = FuncnameGetCandidates(names, -1, NIL, false, false, false, true);	/* search all possible
																					 * candidate regardless
																					 * of the # of arguments */
	if (candidates == NULL)
		return;					/* no candidates at all. let backend handle
								 * the proc-not-found error */

	for (current_candidate = candidates; current_candidate != NULL; current_candidate = current_candidate->next)
	{
		if (current_candidate->nargs == nargs)	/* Found the proc/func having
												 * the same number of
												 * arguments. */
			found = true;

		ncandidates++;
		min_nargs = (current_candidate->nargs < min_nargs) ? current_candidate->nargs : min_nargs;
		max_nargs = (current_candidate->nargs > max_nargs) ? current_candidate->nargs : max_nargs;
	}

	if (max_nargs == -1 || min_nargs == INT_MAX)	/* Unexpected number of
													 * arguments, let PG
													 * backend handle the
													 * error message */
		return;

	if (ncandidates > 1)		/* More than one candidates exist, throwing an
								 * error message with possible number of
								 * arguments */
	{
		const char *arg_str = (max_nargs < 2) ? "argument" : "arguments";

		if (!proc_call)
		{
			/* deconstruct the names list */
			DeconstructQualifiedName(names, &schemaname, &funcname);

			/* 
			 * Check whether function is an special function or not, and 
			 * report appropriate error if applicable 
			 */
			validate_special_function(schemaname, funcname, nargs, found);
		}
		
		/*
		 * Found the proc/func having the same number of arguments. possibly
		 * data-type mistmatch.
		 */
		if (found)
		{
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_FUNCTION),
					 errmsg("The %s %s is found but cannot be used. Possibly due to datatype mismatch and implicit casting is not allowed.", obj_type, NameListToString(names))),
					parser_errposition(pstate, location));
		}

		if (max_nargs == min_nargs)
		{
			if (max_nargs == 0)
			{
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_FUNCTION),
						 errmsg("%s %s has too many arguments specified.", obj_type, NameListToString(names))),
						parser_errposition(pstate, location));
			}
			else
			{
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_FUNCTION),
						 errmsg("The %s %s requires %d %s", NameListToString(names), obj_type, max_nargs, arg_str)),
						parser_errposition(pstate, location));
			}
		}
		else
		{
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_FUNCTION),
					 errmsg("The %s %s requires %d to %d %s", NameListToString(names), obj_type, min_nargs, max_nargs, arg_str)),
					parser_errposition(pstate, location));
		}
	}
	else						/* Only one candidate exists, */
	{
		HeapTuple	tup;
		bool		isnull;

		tup = SearchSysCache1(PROCOID, ObjectIdGetDatum(candidates->oid));
		if (HeapTupleIsValid(tup))
		{
			(void) SysCacheGetAttr(PROCOID, tup,
								   Anum_pg_proc_proargnames,
								   &isnull);

			if (!isnull)
			{
				Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(tup);
				HeapTuple	bbffunctuple;
				int			pronargs = procform->pronargs;
				int			first_arg_with_default = pronargs - procform->pronargdefaults;
				int			pronallargs;
				int			ap;
				int			pp;
				int			numposargs = nargs - list_length(given_argnames);
				Oid		   *p_argtypes;
				char	  **p_argnames;
				char	   *p_argmodes;
				char	   *first_unknown_argname = NULL;
				bool		arggiven[FUNC_MAX_ARGS];
				bool		default_positions_available = false;
				List	   *default_positions = NIL;
				ListCell   *lc;
				char	   *langname = get_language_name(procform->prolang, true);

				if (nargs > pronargs)	/* Too many parameters provided. */
				{
					ereport(ERROR,
							(errcode(ERRCODE_UNDEFINED_FUNCTION),
							 errmsg("%s %s has too many arguments specified.", obj_type, NameListToString(names))),
							parser_errposition(pstate, location));
				}

				pronallargs = get_func_arg_info(tup,
												&p_argtypes,
												&p_argnames,
												&p_argmodes);
				memset(arggiven, false, pronargs * sizeof(bool));

				/* there are numposargs positional args before the named args */
				for (ap = 0; ap < numposargs; ap++)
					arggiven[ap] = true;

				foreach(lc, given_argnames)
				{
					char	   *argname = (char *) lfirst(lc);
					bool		match_found;
					int			i;

					pp = 0;
					match_found = false;
					for (i = 0; i < pronallargs; i++)
					{
						/* consider only input parameters */
						if (p_argmodes &&
							(p_argmodes[i] != FUNC_PARAM_IN &&
							 p_argmodes[i] != FUNC_PARAM_INOUT &&
							 p_argmodes[i] != FUNC_PARAM_VARIADIC))
							continue;
						if (p_argnames[i] && strcmp(p_argnames[i], argname) == 0)
						{
							arggiven[pp] = true;
							match_found = true;
							break;
						}
						/* increase pp only for input parameters */
						pp++;
					}
					/* Store first unknown parameter name. */
					if (!match_found && first_unknown_argname == NULL)
						first_unknown_argname = argname;
				}

				if (langname && pg_strcasecmp("pltsql", langname) == 0 && nargs < pronargs)
				{
					bbffunctuple = get_bbf_function_tuple_from_proctuple(tup);

					if (HeapTupleIsValid(bbffunctuple))
					{
						Datum		arg_default_positions;
						char	   *str;

						/* Fetch default positions */
						arg_default_positions = SysCacheGetAttr(PROCNAMENSPSIGNATURE,
																bbffunctuple,
																Anum_bbf_function_ext_default_positions,
																&isnull);

						if (!isnull)
						{
							str = TextDatumGetCString(arg_default_positions);
							default_positions = castNode(List, stringToNode(str));
							lc = list_head(default_positions);
							default_positions_available = true;
							pfree(str);
						}
						else
							heap_freetuple(bbffunctuple);
					}
				}

				/*
				 * Traverse arggiven list to check if a non-default parameter
				 * is not supplied.
				 */
				for (pp = numposargs; pp < pronargs; pp++)
				{
					if (arggiven[pp])
						continue;

					/*
					 * If the positions of default arguments are available
					 * then we need special handling. Look into
					 * default_positions list to find out the default
					 * expression for pp'th argument.
					 */
					if (default_positions_available)
					{
						bool		has_default = false;

						/*
						 * Iterate over argdefaults list to find out the
						 * default expression for current argument.
						 */
						while (lc != NULL)
						{
							int			position = intVal((Node *) lfirst(lc));

							if (position == pp)
							{
								has_default = true;
								lc = lnext(default_positions, lc);
								break;
							}
							else if (position > pp)
								break;
							lc = lnext(default_positions, lc);
						}

						if (!has_default)
							ereport(ERROR,
									(errcode(ERRCODE_UNDEFINED_FUNCTION),
									 errmsg("%s %s expects parameter \"%s\", which was not supplied.", obj_type, NameListToString(names), p_argnames[pp])),
									parser_errposition(pstate, location));
					}
					else if (pp < first_arg_with_default)
					{
						ereport(ERROR,
								(errcode(ERRCODE_UNDEFINED_FUNCTION),
								 errmsg("%s %s expects parameter \"%s\", which was not supplied.", obj_type, NameListToString(names), p_argnames[pp])),
								parser_errposition(pstate, location));
					}
				}

				/*
				 * Default arguments are also supplied but parameter name is
				 * unknown.
				 */
				if (first_unknown_argname)
				{
					ereport(ERROR,
							(errcode(ERRCODE_UNDEFINED_FUNCTION),
							 errmsg("\"%s\" is not an parameter for %s %s.", first_unknown_argname, obj_type, NameListToString(names))),
							parser_errposition(pstate, location));
				}

				/*
				 * Still no issue with the arguments provided, possibly
				 * data-type mistmatch.
				 */
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_FUNCTION),
						 errmsg("The %s %s is found but cannot be used. Possibly due to datatype mismatch and implicit casting is not allowed.", obj_type, NameListToString(names))),
						parser_errposition(pstate, location));

				if (default_positions_available)
				{
					heap_freetuple(bbffunctuple);
				}
				pfree(langname);
			}
			else if (nargs > 0) /* proargnames is NULL. Procedure/function has
								 * no parameters but arguments are specified. */
			{
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_FUNCTION),
						 errmsg("%s %s has no parameters and arguments were supplied.", obj_type, NameListToString(names))),
						parser_errposition(pstate, location));
			}
			ReleaseSysCache(tup);
		}
	}
}

/*
 * Perform necessary modification on a slot which is going to be inserted/updated
 * in the target relation by logical replication worker.
 */
static void
logicalrep_modify_slot(Relation rel, EState *estate, TupleTableSlot *slot)
{
	TupleDesc	desc = RelationGetDescr(rel);
	int			attnum;
	ExprContext *econtext;

	econtext = GetPerTupleExprContext(estate);

	for (attnum = 0; attnum < desc->natts; attnum++)
	{
		Form_pg_attribute attr = TupleDescAttr(desc, attnum);

		if (attr->attisdropped || attr->attgenerated)
			continue;

		/*
		 * If it is rowversion/timestamp column, then re-evaluate the column
		 * default and replace the slot with this new value.
		 */
		if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (attr->atttypid))
		{
			Expr	   *defexpr;
			ExprState  *def;

			defexpr = (Expr *) build_column_default(rel, attnum + 1);

			if (defexpr != NULL)
			{
				/* Run the expression through planner */
				defexpr = expression_planner(defexpr);
				def = ExecInitExpr(defexpr, NULL);
				slot->tts_values[attnum] = ExecEvalExpr(def, econtext, &slot->tts_isnull[attnum]);

				/*
				 * No need to check for other columns since we can only have
				 * one rowversion/timestamp column in a table.
				 */
				break;
			}
		}
	}
}

static void
bbf_object_access_hook(ObjectAccessType access, Oid classId, Oid objectId, int subId, void *arg)
{
	/* Call previous hook if exists */
	if (prev_object_access_hook)
		(*prev_object_access_hook) (access, classId, objectId, subId, arg);

	if (access == OAT_DROP && classId == RelationRelationId)
	{	
		char relkind;
		relkind = get_rel_relkind(objectId);

		pltsql_drop_view_definition(objectId);
		
		/* Handle view dependencies for tables and views */
		if (sql_dialect == SQL_DIALECT_TSQL && IS_TDS_CONN() &&
			(relkind == RELKIND_RELATION || relkind == RELKIND_VIEW))
		{
			ObjectAddress obj;

			obj.classId = RelationRelationId;
			obj.objectId = objectId;
			obj.objectSubId = subId;

			/* Call view dependency handling function */
			handle_bbf_view_binding_on_object_drop(&obj, false);
		}
	}
	if (access == OAT_DROP && classId == ProcedureRelationId)
	{
		if(subId != -1)
			pltsql_drop_func_default_positions(objectId);

		/* Handle view dependencies for functions */
		if (sql_dialect == SQL_DIALECT_TSQL && IS_TDS_CONN() && subId == -1)
		{
			ObjectAddress obj;
			
			obj.classId = ProcedureRelationId;
			obj.objectId = objectId;
			obj.objectSubId = 0;
			
			/* Call view dependency handling for functions */
			handle_bbf_view_binding_on_object_drop(&obj, false);
		}
	}
	if (sql_dialect != SQL_DIALECT_TSQL)
	{
		if (access == OAT_DROP && classId == RelationRelationId)
			delete_bbf_ident_mapping_on_drop(objectId, subId, arg);
		return;
	}

	if (access == OAT_DROP && classId == AuthIdRelationId)
		drop_bbf_roles(access, classId, objectId, subId, arg);

	if (access == OAT_POST_CREATE && classId == ProcedureRelationId)
	{
		revoke_func_permission_from_public(objectId);
		exec_internal_grant_on_function(objectId);
	}

	if (access == OAT_POST_CREATE)
		change_object_owner_if_db_owner();

	/*
	 * Detect schema changes to the INSERT EXEC target table and record them
	 * via a flag rather than failing directly. This hook fires inside the DDL
	 * execution context, not inside INSERT EXEC. Raising an error
	 * here would propagate through the DDL stack and could be caught by a
	 * TRY/CATCH block in the executing procedure, silently suppressing it.
	 * The flag is checked at flush time in flush_insert_exec_temp_table, which
	 * runs outside the procedure's execution context where the error cannot
	 * be suppressed.
	 */
	if ((access == OAT_POST_ALTER || access == OAT_DROP) && classId == RelationRelationId)
	{
		if (insert_exec_ctx != NULL &&
			OidIsValid(insert_exec_ctx->target_rel_oid) &&
			objectId == insert_exec_ctx->target_rel_oid)
			insert_exec_ctx->is_target_relation_modified = true;
	}
}

static void
revoke_func_permission_from_public(Oid objectId)
{
	char	   *query;
	List	   *res;
	GrantStmt  *revoke;
	PlannedStmt *wrapper;
	const char *obj_name;
	Oid			phy_sch_oid;
	const char *phy_sch_name;
	const char *arg_list;
	char        kind;
	Oid         save_userid;
	int         save_sec_context;
	HeapTuple   proc_tuple;
	Form_pg_proc procedureStruct;

	/* TSQL specific behavior */
	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/* Advance command counter so new tuple can be seen by validator */
	CommandCounterIncrement();

	proc_tuple = SearchSysCache1(PROCOID,
								ObjectIdGetDatum(objectId));
	if (!HeapTupleIsValid(proc_tuple))
		elog(ERROR, "cache lookup failed for function %u", objectId);

	procedureStruct = (Form_pg_proc) GETSTRUCT(proc_tuple);

	/* get properties */
	obj_name = NameStr(procedureStruct->proname);
	phy_sch_oid = procedureStruct->pronamespace;
	phy_sch_name = get_namespace_name(phy_sch_oid);
	kind = procedureStruct->prokind;
	arg_list = gen_func_arg_list(objectId);

	/* prepare subcommand */
	if (kind == PROKIND_PROCEDURE)
		query = psprintf("REVOKE ALL ON PROCEDURE [%s].[%s](%s) FROM PUBLIC", phy_sch_name, obj_name, arg_list);
	else
		query = psprintf("REVOKE ALL ON FUNCTION [%s].[%s](%s) FROM PUBLIC", phy_sch_name, obj_name, arg_list);

	res = raw_parser(query, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(res))));

	revoke = (GrantStmt *) parsetree_nth_stmt(res, 0);

	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = (Node *) revoke;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = 0;

	GetUserIdAndSecContext(&save_userid, &save_sec_context);

	PG_TRY();
	{
		/*
		 * babelfish routines could be transferred to schema owner during creation so
		 * current user may not have grant privilege on this routine when we reach here
		 */
		SetUserIdAndSecContext(procedureStruct->proowner, save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

		ProcessUtility(wrapper,
					INTERNAL_REVOKE_ALL_ON_ROUTINE,
					false,
					PROCESS_UTILITY_SUBCOMMAND,
					NULL,
					NULL,
					None_Receiver,
					NULL);
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
	}
	PG_END_TRY();

	pfree(query);
	ReleaseSysCache(proc_tuple);

	/* Command Counter will be increased by validator */
}

char *
gen_func_arg_list(Oid objectId)
{
	Oid		   *argtypes;
	int			nargs = 0;
	StringInfoData arg_list;

	initStringInfo(&arg_list);

	get_func_signature(objectId, &argtypes, &nargs);

	for (int i = 0; i < nargs; i++)
	{
		Oid			typoid = argtypes[i];
		char	   *nsp_name;
		char	   *type_name;
		HeapTuple	typeTuple;

		typeTuple = SearchSysCache1(TYPEOID, ObjectIdGetDatum(typoid));

		if (!HeapTupleIsValid(typeTuple))
			return NULL;

		type_name = pstrdup(NameStr(((Form_pg_type) GETSTRUCT(typeTuple))->typname));
		nsp_name = get_namespace_name(((Form_pg_type) GETSTRUCT(typeTuple))->typnamespace);
		ReleaseSysCache(typeTuple);

		appendStringInfoString(&arg_list, nsp_name);
		appendStringInfoString(&arg_list, ".");
		appendStringInfoString(&arg_list, type_name);
		if (i < nargs - 1)
			appendStringInfoString(&arg_list, ", ");
	}

	return arg_list.data;
}

char * 
gen_func_arg_list_from_params(List* parameters)
{
	int	nargs = list_length(parameters);
	int i = 0;
	ListCell *l;
	StringInfoData arg_list;

	initStringInfo(&arg_list);


	foreach (l, parameters)
	{
		FunctionParameter	*fp = lfirst(l);
		TypeName 	*tn = fp->argType;

		appendStringInfoString(&arg_list, TypeNameToString(tn));
		if (i < nargs - 1)
			appendStringInfoString(&arg_list, ", ");
		i++;
	}
	return arg_list.data;
}

/*
* This function adds column names to the insert target relation in rewritten
* CTE for OUTPUT INTO clause.
*/
static void
modify_insert_stmt(InsertStmt *stmt, Oid relid)
{
	Relation	pg_attribute;
	ScanKeyData scankey;
	SysScanDesc scan;
	HeapTuple	tuple;
	List	   *insert_col_list = NIL,
			   *temp_col_list;
	char		relkind = get_rel_relkind(relid);

	if(relkind == RELKIND_VIEW || relkind == RELKIND_MATVIEW)
	{
		ereport(ERROR,
				(errcode(ERRCODE_WRONG_OBJECT_TYPE),
				 errmsg("The target '%s' of the OUTPUT INTO clause cannot be a view or common table expression.", stmt->relation->relname)));
	}

	if (!output_into_insert_transformation)
		return;

	if (stmt->cols != NIL)
		return;

	/* Get column names from the relation */
	ScanKeyInit(&scankey,
				Anum_pg_attribute_attrelid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(relid));

	pg_attribute = table_open(AttributeRelationId, AccessShareLock);

	scan = systable_beginscan(pg_attribute, AttributeRelidNumIndexId, true,
							  NULL, 1, &scankey);

	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		ResTarget  *col = makeNode(ResTarget);
		Form_pg_attribute att = (Form_pg_attribute) GETSTRUCT(tuple);

		temp_col_list = NIL;

		/*
		 * We must skip the generated or identity columns while inserting.
		 * Note that in case of IDENTITY_INSERT Explicit col-name must be specified
		 * so stmt->col will be NOT NULL.
		 */
		if (att->attnum > 0
			&& !(att->attgenerated || att->attidentity == ATTRIBUTE_IDENTITY_ALWAYS))
		{
			/*
 			* Do a deep copy of attname because tuple is a pointer 
 			* to a shared_buffer page which is released when scan
 			* is ended.
 			*/
			col->name = pstrdup(NameStr(att->attname));

			col->indirection = NIL;
			col->val = NULL;
			col->location = 1;
			col->name_location = 1;
			temp_col_list = list_make1(col);
			insert_col_list = list_concat(insert_col_list, temp_col_list);
		}
	}
	stmt->cols = insert_col_list;
	systable_endscan(scan);
	table_close(pg_attribute, AccessShareLock);

}

static void
pre_transform_insert(ParseState *pstate, InsertStmt *stmt, Query *query)
{
	if (prev_pre_transform_insert_hook)
		(*prev_pre_transform_insert_hook) (pstate, stmt, query);

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;


	query->limitCount = transformLimitClause(pstate, stmt->limitCount,
											EXPR_KIND_LIMIT, "LIMIT",
											LIMIT_OPTION_COUNT);
	query->limitOption = LIMIT_OPTION_COUNT;

	if (stmt->withClause)
		modify_insert_stmt(stmt, RelationGetRelid(pstate->p_target_relation));
}

/*
 * Stores view object's TSQL definition to bbf_view_def catalog
 * Note: It won't store view info if view is created in TSQL dialect from PG
 * endpoint as dbid will be NULL in that case.
 */
static void
pltsql_store_view_definition(const char *queryString, ObjectAddress address)
{
	/* Store TSQL definition */
	Relation	bbf_view_def_rel;
	TupleDesc	bbf_view_def_rel_dsc;
	Datum		new_record[BBF_VIEW_DEF_NUM_COLS];
	bool		new_record_nulls[BBF_VIEW_DEF_NUM_COLS];
	HeapTuple	tuple,
				reltup;
	Form_pg_class form_reltup;
	int16		dbid;
	uint64		flag_values = 0,
				flag_validity = 0;
	char	   *physical_schemaname;
	const char *logical_schemaname;
	char	   *original_query = get_original_query_string();
	bool        is_strong_view;

	is_strong_view = false;
	if (pltsql_weak_view_binding)
		is_strong_view = get_is_schemabinding_view();
	else
		is_strong_view = true;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/*
	 * Skip the scratch view of sp_describe_first_result_set: it lives in the
	 * session's temporary namespace and is dropped before the call returns.
	 */
	if (sp_describe_first_result_set_inprogress &&
		isAnyTempNamespace(get_rel_namespace(address.objectId)))
		return;

	/* Skip if it is for sysdatabases while creating logical database */
	if (strcmp(CREATE_LOGICAL_DATABASE, queryString) == 0)
		return;

	/* Fetch the object details from Relation */
	reltup = SearchSysCache1(RELOID, ObjectIdGetDatum(address.objectId));
	form_reltup = (Form_pg_class) GETSTRUCT(reltup);

	physical_schemaname = get_namespace_name(form_reltup->relnamespace);
	if (physical_schemaname == NULL)
	{
		elog(ERROR,
			 "Could not find physical schemaname for %u",
			 form_reltup->relnamespace);
	}

	/*
	 * Do not store definition/data in case of sys, information_schema_tsql
	 * and other shared schemas.
	 */
	if (is_shared_schema(physical_schemaname))
	{
		pfree(physical_schemaname);
		ReleaseSysCache(reltup);
		return;
	}

	dbid = get_dbid_from_physical_schema_name(physical_schemaname, true);
	logical_schemaname = get_logical_schema_name(physical_schemaname, true);
	if (!DbidIsValid(dbid) || logical_schemaname == NULL)
	{
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Could not find dbid or logical schema for this physical schema '%s'." \
						"CREATE VIEW from non-babelfish schema/db is not allowed in TSQL dialect.", physical_schemaname)));
	}

	bbf_view_def_rel = table_open(get_bbf_view_def_oid(), RowExclusiveLock);
	bbf_view_def_rel_dsc = RelationGetDescr(bbf_view_def_rel);

	MemSet(new_record_nulls, false, sizeof(new_record_nulls));

	/*
	 * To use particular flag bit to store certain flag, Set corresponding bit
	 * in flag_validity which tracks currently supported flag bits and then
	 * set/unset flag_values bit according to flag settings. Used
	 * !Transform_null_equals instead of pltsql_ansi_nulls because NULL is
	 * being inserted in catalog if it is used. Currently, Only two flags are
	 * supported.
	 */
	flag_validity |= BBF_VIEW_DEF_FLAG_IS_ANSI_NULLS_ON;
	if (!Transform_null_equals)
		flag_values |= BBF_VIEW_DEF_FLAG_IS_ANSI_NULLS_ON;
	flag_validity |= BBF_VIEW_DEF_FLAG_USES_QUOTED_IDENTIFIER;
	if (pltsql_quoted_identifier)
		flag_values |= BBF_VIEW_DEF_FLAG_USES_QUOTED_IDENTIFIER;

	/*
	 * Setting this flag bit to 0 to distinguish between the objects created
	 * in 2.x or 3.x for future references. Let's not use this bit in 3.x, as
	 * we are setting this to 1 in 2.x and will be reserved for MVU.
	 */
	flag_validity |= BBF_VIEW_DEF_FLAG_CREATED_IN_OR_AFTER_2_4;
	flag_values |= BBF_VIEW_DEF_FLAG_CREATED_IN_OR_AFTER_2_4;

	/* Set the strong/weak view flag */
	if (!is_strong_view)
	{
		flag_validity |= BBF_VIEW_DEF_FLAG_IS_WEAK_VIEW;
		flag_values |= BBF_VIEW_DEF_FLAG_IS_WEAK_VIEW;
	}
	
	new_record[0] = Int16GetDatum(dbid);
	new_record[1] = CStringGetTextDatum(logical_schemaname);
	new_record[2] = CStringGetTextDatum(NameStr(form_reltup->relname));
	if (original_query)
		new_record[3] = CStringGetTextDatum(original_query);
	else
		new_record_nulls[3] = true;
	new_record[4] = UInt64GetDatum(flag_validity);
	new_record[5] = UInt64GetDatum(flag_values);
	new_record[6] = TimestampGetDatum(GetSQLLocalTimestamp(3));
	new_record[7] = TimestampGetDatum(GetSQLLocalTimestamp(3));

	tuple = heap_form_tuple(bbf_view_def_rel_dsc,
							new_record, new_record_nulls);

	CatalogTupleInsert(bbf_view_def_rel, tuple);

	pfree(physical_schemaname);
	pfree((char *) logical_schemaname);
	ReleaseSysCache(reltup);
	heap_freetuple(tuple);
	table_close(bbf_view_def_rel, RowExclusiveLock);
}

/*
 * Drops view object's TSQL definition from bbf_view_def catalog
 */
static void
pltsql_drop_view_definition(Oid objectId)
{
	Relation	bbf_view_def_rel;
	HeapTuple	reltuple,
				scantup;
	Form_pg_class form;
	int16		dbid;
	char	   *physical_schemaname,
			   *objectname;
	char	   *logical_schemaname;

	/* return if it is not a view */
	reltuple = SearchSysCache1(RELOID, ObjectIdGetDatum(objectId));
	if (!HeapTupleIsValid(reltuple))
		return;					/* concurrently dropped */
	form = (Form_pg_class) GETSTRUCT(reltuple);
	if (form->relkind != RELKIND_VIEW)
	{
		ReleaseSysCache(reltuple);
		return;
	}

	physical_schemaname = get_namespace_name(form->relnamespace);
	if (physical_schemaname == NULL)
	{
		elog(ERROR,
			 "Could not find physical schemaname for %u",
			 form->relnamespace);
	}
	dbid = get_dbid_from_physical_schema_name(physical_schemaname, true);
	logical_schemaname = (char *) get_logical_schema_name(physical_schemaname, true);
	objectname = NameStr(form->relname);

	/*
	 * If any of these entries are NULL then there must not be any entry in
	 * catalog
	 */
	if (!DbidIsValid(dbid) || logical_schemaname == NULL || objectname == NULL)
	{
		pfree(physical_schemaname);
		if (logical_schemaname)
			pfree(logical_schemaname);
		ReleaseSysCache(reltuple);
		return;
	}

	/* Fetch the relation */
	bbf_view_def_rel = table_open(get_bbf_view_def_oid(), RowExclusiveLock);
	scantup = search_bbf_view_def(bbf_view_def_rel, objectId);

	if (HeapTupleIsValid(scantup))
	{
		CatalogTupleDelete(bbf_view_def_rel,
						   &scantup->t_self);
		heap_freetuple(scantup);
	}

	pfree(physical_schemaname);
	pfree(logical_schemaname);
	ReleaseSysCache(reltuple);
	table_close(bbf_view_def_rel, RowExclusiveLock);
}

static void
preserve_view_constraints_from_base_table(ColumnDef *col, Oid tableOid, AttrNumber colId)
{
	/*
	 * In TSQL Dialect Preserve the constraints only for the internal view
	 * created by sp_describe_first_result_set procedure.
	 */
	if (sp_describe_first_result_set_inprogress && sql_dialect == SQL_DIALECT_TSQL)
	{
		HeapTuple	tp;
		Form_pg_attribute att_tup;

		tp = SearchSysCache2(ATTNUM,
							 ObjectIdGetDatum(tableOid),
							 Int16GetDatum(colId));

		if (HeapTupleIsValid(tp))
		{
			att_tup = (Form_pg_attribute) GETSTRUCT(tp);
			col->is_not_null = att_tup->attnotnull;
			col->identity = att_tup->attidentity;
			col->generated = att_tup->attgenerated;
			ReleaseSysCache(tp);
		}
	}
}

/*
 * detect_numeric_overflow() -
 * 	Calculate exact number of digits of any numeric data and report if numeric overflow occurs
 */
bool
pltsql_detect_numeric_overflow(int weight, int dscale, int first_block, int numeric_base)
{
	int			partially_filled_numeric_block = 0;
	int			total_digit_count = 0;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return false;

	if (weight < 0)
	{
		/* weight < 0 means the integral part of the number is 0 */
		total_digit_count = dscale;
		return (total_digit_count > TDS_NUMERIC_MAX_PRECISION);
	}
	total_digit_count = weight * numeric_base;

	/*
	 * calculating exact #digits in the first partially filled numeric block,
	 * if any) Ex. - in 12345.12345 var is of type struct NumericVar;
	 * first_block = var->digits[0]= 1, var->digits[1] = 2345, var->digits[2]
	 * = 1234, var->digits[3] = 5000; numeric_base = 4, var->ndigits =
	 * #numeric blocks i.e., 4, var->weight = 1, var->dscale = 5
	 */
	partially_filled_numeric_block = first_block;

	/*
	 * check if the first numeric block is partially filled If yes, add those
	 * digit count Else if fully filled, Ignore as those digits might be already
	 * added to total_digit_count
	 */
	if (partially_filled_numeric_block < pow(10, numeric_base - 1))
	{
		if (partially_filled_numeric_block > 0)
		{
			int log_10 = (int) log10(partially_filled_numeric_block); // keep compiler happy
			total_digit_count += log_10 + 1;
		}
	}

	/*
	 * Add dscale or display scale, the nominal precision expressed as number
	 * of digits after the decimal point.
	 */
	total_digit_count += dscale;

	return (total_digit_count > TDS_NUMERIC_MAX_PRECISION);
}

/*
 * Check if ANTLR parse cache is enabled for a routine.
 * Returns true if cross-session caching should be used, false otherwise.
 */
bool
is_antlr_parse_cache_enabled_for_routine(HeapTuple proctup, HeapTuple bbftup)
{
	Form_pg_proc procStruct;
	Datum		cache_flag;
	bool		isnull;

	/* Only for TDS connections with T-SQL dialect */
	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN())
		return false;

	/* Not during dump/restore operations */
	if (babelfish_dump_restore)
		return false;

	/* Triggers and event triggers are not cached currently */
	procStruct = (Form_pg_proc) GETSTRUCT(proctup);
	if (procStruct->prorettype == TRIGGEROID || procStruct->prorettype == EVENT_TRIGGEROID)
		return false;

	/*
	 * ITVFs (Inline Table-Valued Functions) are not cached due to datum layout mismatch.
	 * ITVFs have their pg_proc entry rewritten after validation to inject TABLE columns,
	 * causing CREATE-time and EXEC-time datum layouts to differ.
	 */
	if (procStruct->prokind == PROKIND_FUNCTION &&
		procStruct->proretset &&
		get_typtype(procStruct->prorettype) != TYPTYPE_COMPOSITE)
		return false;

	/*
	 * If bbftup is NULL, this is a new function (CREATE, not ALTER).
	 * Return the session GUC value since there's no per-function override yet.
	 */
	if (!HeapTupleIsValid(bbftup))
		return pltsql_enable_antlr_parse_cache;

	cache_flag = SysCacheGetAttr(PROCNAMENSPSIGNATURE, bbftup,
								 Anum_bbf_function_ext_antlr_parse_cache_enabled,
								 &isnull);

	if (!isnull)
		return DatumGetBool(cache_flag);	/* per-function column overrides session GUC */
	return pltsql_enable_antlr_parse_cache;	/* default to session GUC */
}

/*
 * Stores argument positions of default values of a PL/tsql function to bbf_function_ext catalog
 * Updates the existing catalog entry if it already exists.
 */
void
pltsql_store_func_default_positions(ObjectAddress address, List *parameters, const char *queryString, int origname_location, bool with_recompile)
{
	Relation	bbf_function_ext_rel;
	TupleDesc	bbf_function_ext_rel_dsc;
	Datum		new_record[BBF_FUNCTION_EXT_NUM_COLS];
	bool		new_record_nulls[BBF_FUNCTION_EXT_NUM_COLS];
	bool		new_record_replaces[BBF_FUNCTION_EXT_NUM_COLS];
	HeapTuple	tuple,
				proctup,
				oldtup;
	Form_pg_proc form_proctup;
	NameData   *schema_name_NameData;
	char	   *physical_schemaname;
	char	   *func_signature;
	char	   *original_name = NULL;
	List	   *default_positions = NIL;
	ListCell   *x;
	int			idx;
	uint64		flag_values = 0,
				flag_validity = 0;
	char	   *original_query = get_original_query_string();
	/* Look up compiled function for ANTLR parse tree serialization */
	PLtsql_func_hashkey hashkey;
	PLtsql_function *function = NULL;
	bool		do_cache;

	/* Disallow during restore */
	if (babelfish_dump_restore)
		return;
	/* Fetch the object details from function */
	proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(address.objectId));
	if (!HeapTupleIsValid(proctup))
		return;

	form_proctup = (Form_pg_proc) GETSTRUCT(proctup);

	if (!is_pltsql_language_oid(form_proctup->prolang))
	{
		ReleaseSysCache(proctup);
		return;
	}

	physical_schemaname = get_namespace_name(form_proctup->pronamespace);
	if (physical_schemaname == NULL)
	{
		elog(ERROR,
			 "Could not find physical schemaname for %u",
			 form_proctup->pronamespace);
	}

	/*
	 * Do not store data in case of sys, information_schema_tsql and other
	 * shared schemas.
	 */
	if (is_shared_schema(physical_schemaname))
	{
		pfree(physical_schemaname);
		ReleaseSysCache(proctup);
		return;
	}

	func_signature = (char *) get_pltsql_function_signature_internal(NameStr(form_proctup->proname),
																	 form_proctup->pronargs,
																	 form_proctup->proargtypes.values);

	idx = 0;
	foreach(x, parameters)
	{
		FunctionParameter *fp = (FunctionParameter *) lfirst(x);

		if (fp->defexpr)
		{
			default_positions = lappend(default_positions, (Node *) makeInteger(idx));
		}
		idx++;
	}

	if (!OidIsValid(get_bbf_function_ext_idx_oid()))
	{
		pfree(func_signature);
		pfree(physical_schemaname);
		ReleaseSysCache(proctup);
		return;
	}

	bbf_function_ext_rel = table_open(get_bbf_function_ext_oid(), RowExclusiveLock);
	bbf_function_ext_rel_dsc = RelationGetDescr(bbf_function_ext_rel);

	MemSet(new_record_nulls, false, sizeof(new_record_nulls));
	MemSet(new_record_replaces, true, sizeof(new_record_replaces)); // if the entry already exists, we need to update it.

	if (origname_location != -1 && queryString)
	{
		/*
		 * To get original function name, utilize location of original name
		 * and query string.
		 */
		char	   *func_name_start;

		func_name_start = (char *) queryString + origname_location;

		original_name = extract_multipart_identifier_name(func_name_start);
		if (original_name == NULL)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("can't extract original function name.")));
	}

	/*
	 * To store a certain flag, set the corresponding bit in flag_validity which
	 * tracks currently supported flag bits and then set/unset flag_values bit
	 * according to flag settings. Used !Transform_null_equals instead of
	 * pltsql_ansi_nulls because NULL is being inserted in catalog if it is
	 * used. Currently, Only three flags are supported.
	 */
	flag_validity |= FLAG_IS_ANSI_NULLS_ON;
	if (!Transform_null_equals)
		flag_values |= FLAG_IS_ANSI_NULLS_ON;
	flag_validity |= FLAG_USES_QUOTED_IDENTIFIER;
	if (pltsql_quoted_identifier)
		flag_values |= FLAG_USES_QUOTED_IDENTIFIER;

	flag_validity |= FLAG_CREATED_WITH_RECOMPILE;	
	if (with_recompile)	
		flag_values |= FLAG_CREATED_WITH_RECOMPILE;		

	schema_name_NameData = (NameData *) palloc0(NAMEDATALEN);
	snprintf(schema_name_NameData->data, NAMEDATALEN, "%s", physical_schemaname);

	new_record[Anum_bbf_function_ext_nspname - 1] = NameGetDatum(schema_name_NameData);
	new_record[Anum_bbf_function_ext_funcname - 1] = NameGetDatum(&form_proctup->proname);
	if (original_name)
		new_record[Anum_bbf_function_ext_orig_name - 1] = CStringGetTextDatum(original_name);
	else
		new_record_nulls[Anum_bbf_function_ext_orig_name - 1] = true;	/* TODO: Fill users'
																		 * original input name */
	new_record[Anum_bbf_function_ext_funcsignature - 1] = CStringGetTextDatum(func_signature);
	if (default_positions != NIL)
		new_record[Anum_bbf_function_ext_default_positions - 1] = CStringGetTextDatum(nodeToString(default_positions));
	else
		new_record_nulls[Anum_bbf_function_ext_default_positions - 1] = true;
	new_record[Anum_bbf_function_ext_flag_validity - 1] = UInt64GetDatum(flag_validity);
	new_record[Anum_bbf_function_ext_flag_values - 1] = UInt64GetDatum(flag_values);
	new_record[Anum_bbf_function_ext_create_date - 1] = TimestampGetDatum(GetSQLLocalTimestamp(3));
	new_record_replaces[Anum_bbf_function_ext_create_date - 1] = false; // never overwrite create date
	new_record[Anum_bbf_function_ext_modify_date - 1] = TimestampGetDatum(GetSQLLocalTimestamp(3));

	/*
	 * Save the original query in the catalog.
	 */
	if (original_query)
		new_record[Anum_bbf_function_ext_definition - 1] = CStringGetTextDatum(original_query);
	else
		new_record_nulls[Anum_bbf_function_ext_definition - 1] = true;
	new_record_replaces[Anum_bbf_function_ext_default_positions - 1] = true;

	/*
	 * Explicitly set antlr_parse_cache_enabled to NULL for new INSERTs (follow session GUC).
	 * For UPDATEs (ALTER), new_record_replaces is set to false below
	 * so the existing value is preserved by heap_modify_tuple.
	 */
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_enabled - 1] = true;
	new_record_replaces[Anum_bbf_function_ext_antlr_parse_cache_enabled - 1] = false; /* preserve on ALTER */

	/* Fetch catalog entry once - we'll reuse it for cache check and UPDATE/INSERT */
	oldtup = get_bbf_function_tuple_from_proctuple(proctup);

	/*
	 * Store serialized ANTLR parse result for cross-session caching.
	 * Look up the compiled function and serialize its parse tree and datums.
	 */
	do_cache = is_antlr_parse_cache_enabled_for_routine(proctup, oldtup);
	
	if (!do_cache)
	{
		/* 
		 * Parse result caching skipped for function. Either not a TDS connection,
		 * dump/restore mode, neither session GUC nor per-function flag enabled, or is a trigger.
		 */
		pltsql_fill_antlr_parse_cache_columns(NULL,
											  new_record, new_record_nulls, new_record_replaces);
	}
	else
	{
		/*
		 * Build hashkey to look up the function in pltsql_HashTable.
		 * Use inputCollation=0 to match CREATE PROC context (input collation
		 * of text-type arguments is not evaluated during CREATE).
		 */
		MemSet(&hashkey, 0, sizeof(PLtsql_func_hashkey));
		hashkey.funcOid = address.objectId;
		hashkey.isTrigger = false;
		hashkey.isEventTrigger = false;
		hashkey.trigOid = 0;
		hashkey.inputCollation = 0;

		if (form_proctup->pronargs > 0)
		{
			/* Copy argument types from proc tuple */
			memcpy(hashkey.argtypes, form_proctup->proargtypes.values,
				   form_proctup->pronargs * sizeof(Oid));
		}

		/*
		 * Look up the compiled function in the hash table. Without a body
		 * check (check_function_bodies off) the entry can still hold the
		 * previous definition; do not store its parse tree.
		 */
		function = pltsql_HashTableLookup(&hashkey);
		if (function && !pltsql_function_matches_proctup(function, proctup))
			function = NULL;

		pltsql_fill_antlr_parse_cache_columns(function,
											  new_record, new_record_nulls, new_record_replaces);
	}

	/* Use the catalog entry we fetched earlier (UPDATE vs INSERT) */
	if (HeapTupleIsValid(oldtup))
	{
		tuple = heap_modify_tuple(oldtup, bbf_function_ext_rel_dsc,
								  new_record, new_record_nulls,
								  new_record_replaces);
		CatalogTupleUpdate(bbf_function_ext_rel, &tuple->t_self, tuple);
		heap_freetuple(oldtup);
	}
	else
	{
		tuple = heap_form_tuple(bbf_function_ext_rel_dsc,
								new_record, new_record_nulls);

		CatalogTupleInsert(bbf_function_ext_rel, tuple);
	}

	/* Store long parameter names in babelfish_identifier_mapping */
	if (queryString && physical_schemaname)
	{
		foreach(x, parameters)
		{
			FunctionParameter *fp = (FunctionParameter *) lfirst(x);

			/*
			 * Only parameters whose physical name may have been truncated
			 * need a mapping entry. Gate on the truncated-name length before
			 * doing the (more expensive) source-text extraction. A multibyte
			 * name can truncate to fewer than NAMEDATALEN-1 bytes on a
			 * character boundary, so use BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD to
			 * match the lookup threshold in
			 * sys.bbf_get_original_identifier_name (octet_length >= 60);
			 * insert_bbf_ident_mapping makes the final store/skip decision
			 * based on the original name's length.
			 */
			if (fp->name && fp->location >= 0 &&
				(size_t) fp->location < strlen(queryString) &&
				strlen(fp->name) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
			{
				const char *param_start = queryString + fp->location;
				char *orig_param = extract_identifier(param_start, NULL);

				if (orig_param)
				{
					insert_bbf_ident_mapping(fp->name, orig_param,
											 physical_schemaname,
											 BBF_IDENT_PARAMETER,
											 NameStr(form_proctup->proname));
					pfree(orig_param);
				}
			}
		}
	}

	pfree(func_signature);
	pfree(physical_schemaname);
	pfree(schema_name_NameData);
	ReleaseSysCache(proctup);
	heap_freetuple(tuple);
	table_close(bbf_function_ext_rel, RowExclusiveLock);
}

/*
 * Serialize object (PLtsql_stmt_block/PLtsql_datum) to string with error handling.
 * Returns serialized string of ANTLR parse result, throws ERROR on failure of `pltsql_nodeToString` call.
 */
static char *
serialize_with_error_handling(const void *obj, const char *description)
{
	MemoryContext oldcontext = CurrentMemoryContext;
	char	   *result = NULL;

	PG_TRY();
	{
		result = pltsql_nodeToString(obj);
	}
	PG_CATCH();
	{
		ErrorData  *edata;

		MemoryContextSwitchTo(oldcontext);
		edata = CopyErrorData();
		FlushErrorState();
		pltsql_antlr_parse_cache_stat_errors++;
		elog(WARNING, "pltsql_enable_antlr_parse_cache[FAIL]: %s serialization failed: %s",
			 description, edata->message);

		ereport(ERROR,
				(errcode(edata->sqlerrcode),
				 errmsg("failed to cache ANTLR parse tree, %s", edata->message)));
	}
	PG_END_TRY();

	return result;
}

/*
 * Deserialize string to object (PLtsql node) with error handling.
 * Returns deserialized object, throws ERROR on failure of `pltsql_stringToNode` call.
 */
static void *
deserialize_with_error_handling(const char *str,
								 const char *description,
								 const char *guc_name,
								 const char *error_action,
								 MemoryContext oldcontext)
{
	void	   *result = NULL;

	PG_TRY();
	{
		result = pltsql_stringToNode(str);
	}
	PG_CATCH();
	{
		ErrorData  *edata;

		MemoryContextSwitchTo(oldcontext);
		edata = CopyErrorData();
		FlushErrorState();
		pltsql_antlr_parse_cache_stat_errors++;
		elog(WARNING, "%s[FAIL]: %s deserialization failed: %s",
			 guc_name, description, edata->message);

		ereport(ERROR,
				(errcode(edata->sqlerrcode),
				 errmsg("failed to %s cached ANTLR parse tree, %s", error_action, edata->message)));
	}
	PG_END_TRY();

	return result;
}

/*
 * The parse-affecting session settings, as stored in the routine cache row:
 * the bytes of pltsql_antlr_parse_settings_image(), the same layout the batch
 * cache stores.
 */
static bytea *
routine_antlr_parse_settings(void)
{
	StringInfoData buf;
	bytea	   *result;

	initStringInfo(&buf);
	(void) pltsql_antlr_parse_settings_image(&buf);
	result = (bytea *) palloc(VARHDRSZ + buf.len);
	SET_VARSIZE(result, VARHDRSZ + buf.len);
	memcpy(VARDATA(result), buf.data, buf.len);
	pfree(buf.data);
	return result;
}

/*
 * Serialize function ANTLR parse tree and datums into babelfish_function_ext catalog record arrays.
 * Populates antlr parse cache columns in caller's Datum/nulls/replaces arrays.
 */
void
pltsql_fill_antlr_parse_cache_columns(PLtsql_function *function,
						  Datum *new_record, bool *new_record_nulls,
						  bool *new_record_replaces)
{
	int			i;
	char	   *tree_str = NULL;
	char	   *datums_str = NULL;
	List	   *datum_list = NIL;
	MemoryContext oldcontext = CurrentMemoryContext;

	/* Initialize cache columns as NULL by default */
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_tree - 1] = true;
	new_record_replaces[Anum_bbf_function_ext_antlr_parse_cache_tree - 1] = true;
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_datums - 1] = true;
	new_record_replaces[Anum_bbf_function_ext_antlr_parse_cache_datums - 1] = true;
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_bbf_version - 1] = true;
	new_record_replaces[Anum_bbf_function_ext_antlr_parse_cache_bbf_version - 1] = true;
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_settings - 1] = true;
	new_record_replaces[Anum_bbf_function_ext_antlr_parse_cache_settings - 1] = true;

	/* If function is NULL or has no action, leave columns as NULL */
	if (function == NULL || function->action == NULL)
		return;

	/* Serialize parse tree */
	tree_str = serialize_with_error_handling(function->action,
											  psprintf("parse tree for %s", function->fn_signature));

	/* Serialize datums */
	for (i = 0; i < function->ndatums; i++)
	{
		if (function->datums[i] != NULL)
			datum_list = lappend(datum_list, function->datums[i]);
	}

	/* Serialize parse tree datums */
	if (datum_list != NIL)
	{
		datums_str = serialize_with_error_handling(datum_list,
													psprintf("datums for %s", function->fn_signature));

		list_free(datum_list);
	}

	/* Both serializations succeeded — fill the columns */

	/* CREATE-time round-trip validation: deserialize and compare with original */
	if (pltsql_validate_antlr_parse_cache && function != NULL && function->action != NULL)
	{
		PLtsql_stmt_block *roundtrip = NULL;

		roundtrip = (PLtsql_stmt_block *) deserialize_with_error_handling(tree_str,
																		  "validation parse tree",
																		  "pltsql_validate_antlr_parse_cache",
																		  "validate",
																		  oldcontext);

		if (roundtrip != NULL)
		{
			bool match = pltsql_compare_parse_trees(function->action, roundtrip);
			elog(match ? DEBUG1 : WARNING, "pltsql_validate_antlr_parse_cache[%s]: %s ANTLR parse tree validation at CREATE/ALTER",
				 match ? "PASS" : "FAIL", function->fn_signature);
		}
		else
		{
			elog(WARNING, "pltsql_validate_antlr_parse_cache[FAIL]: %s ANTLR parse tree validation encountered deserialization error at CREATE/ALTER",
				 function->fn_signature);
		}
	}

	/* Update cache columns with serialized values */
	new_record[Anum_bbf_function_ext_antlr_parse_cache_tree - 1] = CStringGetTextDatum(tree_str);
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_tree - 1] = false;
	pfree(tree_str);

	if (datums_str != NULL)
	{
		new_record[Anum_bbf_function_ext_antlr_parse_cache_datums - 1] = CStringGetTextDatum(datums_str);
		new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_datums - 1] = false;
		pfree(datums_str);
	}

	new_record[Anum_bbf_function_ext_antlr_parse_cache_bbf_version - 1] = CStringGetTextDatum(BABELFISH_VERSION_STR);
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_bbf_version - 1] = false;

	/*
	 * Settings the tree was parsed under; the tree was built in this
	 * statement, so the current values are the parse-time values. One row per
	 * routine: a session with other settings misses and re-parses, but leaves
	 * this row as it is (see pltsql_restore_antlr_parse_cache_result).
	 */
	new_record[Anum_bbf_function_ext_antlr_parse_cache_settings - 1] =
		PointerGetDatum(routine_antlr_parse_settings());
	new_record_nulls[Anum_bbf_function_ext_antlr_parse_cache_settings - 1] = false;

	pltsql_antlr_parse_cache_stat_writes++;
}

/*
 * Re-populate bbf_function_ext antlr parse cache columns at routine execution time after fresh ANTLR parse.
 * Called from do_compile when session cache (`PLtsqlHashTable`) miss triggers new parsing.
 */
void
pltsql_update_func_antlr_parse_cache(HeapTuple proctup, PLtsql_function *function)
{
	Relation	rel;
	TupleDesc	dsc;
	HeapTuple	oldtup;
	HeapTuple	newtup;
	Datum		new_record[BBF_FUNCTION_EXT_NUM_COLS];
	bool		new_record_nulls[BBF_FUNCTION_EXT_NUM_COLS];
	bool		new_record_replaces[BBF_FUNCTION_EXT_NUM_COLS];
	bool		snapshot_pushed = false;
	HeapTupleData locktup;
	Buffer		lockbuf = InvalidBuffer;
	TM_FailureData tmfd;
	TM_Result	lockres;

	/*
	 * Skip cache write in read-only transactions (e.g., SELECT dbo.func()).
	 * The function still executes correctly; cache gets populated on next
	 * read-write exec.
	 */
	if (XactReadOnly)
		return;

	if (!OidIsValid(get_bbf_function_ext_idx_oid()))
		return;

	oldtup = get_bbf_function_tuple_from_proctuple(proctup);
	if (!HeapTupleIsValid(oldtup))
		return;

	/* Check if caching is enabled for this routine, reusing oldtup */
	if (!is_antlr_parse_cache_enabled_for_routine(proctup, oldtup))
		return;

	/*
	 * CatalogTupleUpdate requires an active snapshot. During after-trigger
	 * execution the snapshot may already have been popped, so push one if
	 * needed. This mirrors the pattern at pltsql_store_func_default_positions.
	 */
	if (!ActiveSnapshotSet())
	{
		PushActiveSnapshot(GetTransactionSnapshot());
		snapshot_pushed = true;
	}

	rel = table_open(get_bbf_function_ext_oid(), RowExclusiveLock);
	dsc = RelationGetDescr(rel);

	/*
	 * Before the upgrade script adds the settings column, a tree written
	 * here would have no signature and could never be served: skip it.
	 */
	if (dsc->natts < Anum_bbf_function_ext_antlr_parse_cache_settings)
		goto done;

	/*
	 * The write is optional. If another transaction is writing this row, or
	 * wrote it after it was read, skip the write: CatalogTupleUpdate would
	 * wait for that transaction and then fail this EXEC with "tuple
	 * concurrently updated".
	 */
	locktup.t_self = oldtup->t_self;
	lockres = heap_lock_tuple(rel, &locktup, GetCurrentCommandId(true),
							  LockTupleNoKeyExclusive, LockWaitSkip, false,
							  &lockbuf, &tmfd);
	if (BufferIsValid(lockbuf))
		ReleaseBuffer(lockbuf);
	if (lockres != TM_Ok)
		goto done;

	MemSet(new_record, 0, sizeof(new_record));
	MemSet(new_record_nulls, false, sizeof(new_record_nulls));
	MemSet(new_record_replaces, false, sizeof(new_record_replaces));

	pltsql_fill_antlr_parse_cache_columns(function,
							  new_record, new_record_nulls, new_record_replaces);

	newtup = heap_modify_tuple(oldtup, dsc,
							   new_record, new_record_nulls, new_record_replaces);
	CatalogTupleUpdate(rel, &newtup->t_self, newtup);
	heap_freetuple(newtup);

done:
	heap_freetuple(oldtup);
	table_close(rel, RowExclusiveLock);

	if (snapshot_pushed)
		PopActiveSnapshot();
}

/*
 * True if the type (and collation) a cached datum was built with still exist
 * under the same name. A user type that was dropped, or dropped and created
 * again, has a new OID; the stored OID would fail or name another type.
 */
static bool
cached_datum_type_is_current(PLtsql_type *dtype)
{
	NameData	typname;

	/* Table variable with an inline column list: no type OID */
	if (dtype == NULL || !OidIsValid(dtype->typoid))
		return true;

	if (!lookup_type_or_collation(TYPEOID, dtype->typoid, NULL, &typname) ||
		(dtype->typname != NULL && strcmp(NameStr(typname), dtype->typname) != 0))
		return false;

	if (OidIsValid(dtype->collation) &&
		!lookup_type_or_collation(COLLOID, dtype->collation, NULL, NULL))
		return false;

	return true;
}

/* True if every type OID in the restored datums is still valid */
static bool
cached_datum_types_are_current(List *datum_list)
{
	ListCell   *lc;

	foreach(lc, datum_list)
	{
		PLtsql_datum *d = (PLtsql_datum *) lfirst(lc);

		switch (d->dtype)
		{
			case PLTSQL_DTYPE_VAR:
				if (!cached_datum_type_is_current(((PLtsql_var *) d)->datatype))
					return false;
				break;
			case PLTSQL_DTYPE_TBL:
				if (!cached_datum_type_is_current(((PLtsql_tbl *) d)->datatype) ||
					(OidIsValid(((PLtsql_tbl *) d)->tbltypeid) &&
					 !lookup_type_or_collation(TYPEOID, ((PLtsql_tbl *) d)->tbltypeid,
													  NULL, NULL)))
					return false;
				break;
			case PLTSQL_DTYPE_REC:
				if (!cached_datum_type_is_current(((PLtsql_rec *) d)->datatype) ||
					(OidIsValid(((PLtsql_rec *) d)->rectypeid) &&
					 !lookup_type_or_collation(TYPEOID, ((PLtsql_rec *) d)->rectypeid,
													  NULL, NULL)))
					return false;
				break;
			default:
				break;
		}
	}
	return true;
}

/*
 * Descriptor of babelfish_function_ext once this backend has seen the
 * settings column, kept for the backend. Columns are only added, never
 * dropped or moved, so the copy stays valid for reading the column. Only the
 * "column present" case is kept: a backend that started before the upgrade
 * script added the column opens the table again on each restore until it
 * sees the column.
 */
static TupleDesc bbf_function_ext_sig_desc = NULL;

static TupleDesc
get_bbf_function_ext_sig_desc(void)
{
	Relation	rel;
	MemoryContext oldcxt;

	if (bbf_function_ext_sig_desc != NULL)
		return bbf_function_ext_sig_desc;

	rel = table_open(get_bbf_function_ext_oid(), AccessShareLock);
	if (RelationGetDescr(rel)->natts >= Anum_bbf_function_ext_antlr_parse_cache_settings)
	{
		oldcxt = MemoryContextSwitchTo(TopMemoryContext);
		bbf_function_ext_sig_desc = CreateTupleDescCopy(RelationGetDescr(rel));
		MemoryContextSwitchTo(oldcxt);
	}
	table_close(rel, AccessShareLock);

	return bbf_function_ext_sig_desc;
}

/*
 * Restore cached ANTLR parse tree and datums from babelfish_function_ext.
 * Returns routine's cached result on success, NULL on cache miss or validation failure.
 * Sets *out_keep_row when the row holds a tree for this version that was parsed
 * under other session settings: the caller re-parses but must not overwrite it.
 */
PLtsql_cached_parse_result *
pltsql_restore_antlr_parse_cache_result(HeapTuple proctup,
								 bool *out_cache_enabled,
								 bool *out_keep_row)
{
	HeapTuple	bbffunctuple = NULL;
	TupleDesc	sigdesc;
	Datum		attr;
	bool		isnull;
	char	   *str;
	PLtsql_cached_parse_result *result = NULL;
	PLtsql_stmt_block *block = NULL;
	MemoryContext oldcontext = CurrentMemoryContext;
	MemoryContext restore_cxt = NULL;
	List	   *datum_list = NIL;
	bytea	   *cur_settings;
	bytea	   *stored_settings;
	bool		settings_match;

	/* Initialize output parameters */
	*out_cache_enabled = false;
	*out_keep_row = false;

	/* Only for TDS connections with T-SQL dialect */
	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN())
		return NULL;

	/* Disallow during restore */
	if (babelfish_dump_restore)
		return NULL;

	/* Fetch the babelfish_function_ext tuple. */
	bbffunctuple = get_bbf_function_tuple_from_proctuple(proctup);
	if (!HeapTupleIsValid(bbffunctuple))
		return NULL;

	/* Check if caching is enabled, reusing the tuple we just fetched */
	*out_cache_enabled = is_antlr_parse_cache_enabled_for_routine(proctup, bbffunctuple);
	if (!(*out_cache_enabled))
		goto cleanup;

	/*
	 * Check 1: bbf_version must match current BABELFISH_VERSION_STR.
	 * A NULL or mismatched version means the cache was produced by a different
	 * Babelfish release (e.g., pre-MVU) and the serialization format may differ.
	 */
	attr = SysCacheGetAttr(PROCNAMENSPSIGNATURE, bbffunctuple,
							Anum_bbf_function_ext_antlr_parse_cache_bbf_version, &isnull);
	if (isnull)
		goto cleanup;
	str = TextDatumGetCString(attr);
	if (strcmp(str, BABELFISH_VERSION_STR) != 0)
	{
		pfree(str);
		goto cleanup;
	}
	pfree(str);

	/*
	 * The settings column comes with the 6.4.0 to 6.5.0 upgrade script.
	 * A catalog without it is a miss. Read it with the relation's descriptor:
	 * the syscache keeps the descriptor it had when this backend first used
	 * it, so it lacks the column if that was before the script ran.
	 */
	sigdesc = get_bbf_function_ext_sig_desc();
	if (sigdesc == NULL)
		goto cleanup;
	attr = heap_getattr(bbffunctuple, Anum_bbf_function_ext_antlr_parse_cache_settings,
						sigdesc, &isnull);

	/*
	 * Check 2: the stored settings must equal the current parse-affecting
	 * session settings (escape hatches, QUOTED_IDENTIFIER, ...). A tree parsed under
	 * other settings can skip an error or mean something else. NULL (row
	 * cached before this column existed) is a miss; the caller re-parses and
	 * writes the cached columns. A mismatch is a miss too, but the stored tree
	 * stays valid for callers with its settings, so the caller keeps the row:
	 * rewriting it would make the one row per routine a lock point shared by
	 * callers whose settings differ.
	 */
	if (isnull)
		goto cleanup;
	cur_settings = routine_antlr_parse_settings();
	stored_settings = DatumGetByteaPP(attr);
	settings_match = VARSIZE_ANY_EXHDR(stored_settings) == VARSIZE_ANY_EXHDR(cur_settings) &&
		memcmp(VARDATA_ANY(stored_settings), VARDATA_ANY(cur_settings),
			   VARSIZE_ANY_EXHDR(cur_settings)) == 0;
	pfree(cur_settings);
	if (!settings_match)
	{
		*out_keep_row = !heap_attisnull(bbffunctuple,
										Anum_bbf_function_ext_antlr_parse_cache_tree,
										NULL);
		goto cleanup;
	}

	/*
	 * Restore the datums first and check their types, so a miss never
	 * restores the tree. They go into a small child of the caller's context,
	 * deleted on a miss; on a hit it lives as long as the caller's context.
	 */
	attr = SysCacheGetAttr(PROCNAMENSPSIGNATURE, bbffunctuple,
							Anum_bbf_function_ext_antlr_parse_cache_datums, &isnull);
	if (!isnull)
	{
		char	   *datums_text;

		restore_cxt = AllocSetContextCreate(oldcontext, "PLtsql cached parse datums",
											ALLOCSET_SMALL_SIZES);
		MemoryContextSwitchTo(restore_cxt);
		datums_text = TextDatumGetCString(attr);
		datum_list = (List *) deserialize_with_error_handling(datums_text,
															   "datums",
															   "pltsql_enable_antlr_parse_cache",
															   "restore",
															   oldcontext);
		pfree(datums_text);
		MemoryContextSwitchTo(oldcontext);

		/*
		 * Check 3: a declared type that was dropped (or dropped and created
		 * again) since the tree was cached is a miss; the caller re-parses.
		 */
		if (datum_list != NIL && !cached_datum_types_are_current(datum_list))
			goto cleanup;
	}

	/* Deserialize parse tree text from antlr_parse_cache_tree column */
	attr = SysCacheGetAttr(PROCNAMENSPSIGNATURE, bbffunctuple,
							Anum_bbf_function_ext_antlr_parse_cache_tree, &isnull);
	if (isnull)
	{
		/* No cached parse tree found */
		goto cleanup;
	}

	str = TextDatumGetCString(attr);

	block = (PLtsql_stmt_block *) deserialize_with_error_handling(str,
																   "parse tree",
																   "pltsql_enable_antlr_parse_cache",
																   "restore",
																   oldcontext);
	pfree(str);
	if (block == NULL)
		goto cleanup;

	result = (PLtsql_cached_parse_result *) palloc(sizeof(PLtsql_cached_parse_result));
	result->parse_tree = block;
	result->ndatums = 0;
	result->datums = NULL;

	if (datum_list != NIL)
	{
		int			ndatums = list_length(datum_list);
		ListCell   *lc;
		int			i = 0;

		result->ndatums = ndatums;
		result->datums = (PLtsql_datum **) palloc(sizeof(PLtsql_datum *) * ndatums);
		foreach(lc, datum_list)
		{
			result->datums[i++] = (PLtsql_datum *) lfirst(lc);
		}
	}

	heap_freetuple(bbffunctuple);
	return result;

cleanup:
	if (restore_cxt != NULL)
		MemoryContextDelete(restore_cxt);
	if (HeapTupleIsValid(bbffunctuple))
		heap_freetuple(bbffunctuple);
	return NULL;
}

/* One row of sys.antlr_parse_cache_settings() */
static void
put_antlr_parse_cache_setting(ReturnSetInfo *rsinfo, const char *name,
							  char *session_value, char *cached_value,
							  bool is_routine)
{
	Datum		values[4];
	bool		nulls[4] = {false, false, false, false};

	values[0] = CStringGetTextDatum(name);
	values[1] = CStringGetTextDatum(session_value);
	if (cached_value != NULL)
	{
		values[2] = CStringGetTextDatum(cached_value);
		values[3] = BoolGetDatum(strcmp(session_value, cached_value) == 0);
	}
	else
	{
		nulls[2] = true;
		/* A routine without a cached tree misses whatever the settings are */
		nulls[3] = !is_routine;
		values[3] = BoolGetDatum(false);
	}
	tuplestore_putvalues(rsinfo->setResult, rsinfo->setDesc, values, nulls);
}

/*
 * antlr_parse_cache_settings
 *
 * SQL-callable: SELECT * FROM sys.antlr_parse_cache_settings([routine_oid])
 *
 * Shows why a parse cache lookup misses: one row per parse-affecting setting
 * with its value in this session. For a routine, also its value when the
 * cached tree was parsed, and whether the two match; the routine cache misses
 * unless every row matches. Without a routine, the rows are the settings the
 * next batch is keyed on. The last row is the hash of all of them.
 */
PG_FUNCTION_INFO_V1(antlr_parse_cache_settings);
Datum
antlr_parse_cache_settings(PG_FUNCTION_ARGS)
{
	ReturnSetInfo *rsinfo = (ReturnSetInfo *) fcinfo->resultinfo;
	StringInfoData session;
	const char *session_image;
	int			session_len;
	const char *cached_image = NULL;
	int			cached_len = 0;
	char	   *cached_version = NULL;
	bool		is_routine = !PG_ARGISNULL(0);
	uint64		session_sig;
	int			i;

	InitMaterializedSRF(fcinfo, MAT_SRF_USE_EXPECTED_DESC | MAT_SRF_BLESS);

	initStringInfo(&session);
	if (is_routine)
	{
		Oid			routine_id = PG_GETARG_OID(0);
		HeapTuple	proctup;
		HeapTuple	bbffunctuple;
		TupleDesc	desc;
		Datum		attr;
		bool		isnull;

		proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(routine_id));
		if (!HeapTupleIsValid(proctup))
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("function with OID %u does not exist", routine_id)));

		/*
		 * The stored settings are in babelfish_function_ext, which everyone
		 * can read. Ask for EXECUTE, so the rows are about a routine the
		 * caller can run.
		 */
		if (object_aclcheck(ProcedureRelationId, routine_id, GetUserId(),
							ACL_EXECUTE) != ACLCHECK_OK)
			aclcheck_error(ACLCHECK_NO_PRIV, OBJECT_FUNCTION,
						   NameStr(((Form_pg_proc) GETSTRUCT(proctup))->proname));

		bbffunctuple = get_bbf_function_tuple_from_proctuple(proctup);
		ReleaseSysCache(proctup);
		if (!HeapTupleIsValid(bbffunctuple))
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("function with OID %u is not a TSQL function", routine_id)));

		attr = SysCacheGetAttr(PROCNAMENSPSIGNATURE, bbffunctuple,
							   Anum_bbf_function_ext_antlr_parse_cache_bbf_version, &isnull);
		if (!isnull)
			cached_version = TextDatumGetCString(attr);

		desc = get_bbf_function_ext_sig_desc();
		if (desc != NULL)
		{
			attr = heap_getattr(bbffunctuple, Anum_bbf_function_ext_antlr_parse_cache_settings,
								desc, &isnull);
			if (!isnull)
			{
				bytea	   *stored = DatumGetByteaPCopy(attr);

				cached_image = VARDATA(stored);
				cached_len = VARSIZE(stored) - VARHDRSZ;
			}
		}
		heap_freetuple(bbffunctuple);

		session_sig = pltsql_antlr_parse_settings_image(&session);
		put_antlr_parse_cache_setting(rsinfo, "babelfish_version",
									  pstrdup(BABELFISH_VERSION_STR),
									  cached_version, true);
		session_image = session.data;
		session_len = session.len;
	}
	else
	{
		session_sig = antlr_batch_parse_cache_settings(&session);
		put_antlr_parse_cache_setting(rsinfo, "check_function_bodies",
									  pstrdup(session.data[0] ? "on" : "off"),
									  NULL, false);
		session_image = session.data + 1;
		session_len = session.len - 1;
	}

	for (i = 0; i < pltsql_antlr_parse_settings_count(); i++)
	{
		char	   *session_value;
		char	   *cached_value;
		const char *name;

		name = pltsql_antlr_parse_setting(session_image, session_len, i, &session_value);
		(void) pltsql_antlr_parse_setting(cached_image, cached_len, i, &cached_value);
		put_antlr_parse_cache_setting(rsinfo, name, session_value, cached_value, is_routine);
	}

	put_antlr_parse_cache_setting(rsinfo, "signature",
								  psprintf("%016llx", (unsigned long long) session_sig),
								  cached_image == NULL ? NULL :
								  psprintf("%016llx", (unsigned long long)
										   DatumGetUInt64(hash_any_extended((const unsigned char *) cached_image,
																			cached_len, 0))),
								  is_routine);

	return (Datum) 0;
}

/*
 * Update 'function_args' in 'sys.babelfish_schema_permissions' 
 */
void
alter_bbf_schema_permissions_catalog(ObjectWithArgs *owa, List *parameters, int objtypeInt)
{
	Relation	bbf_schema_rel;
	TupleDesc	bbf_schema_dsc;
	ScanKeyData key[4];
	HeapTuple	tuple_bbf_schema;
	HeapTuple	new_tuple;
	SysScanDesc scan;
	Datum		new_record_bbf_schema[BBF_SCHEMA_PERMS_NUM_OF_COLS] = {0};
	bool		new_record_nulls_bbf_schema[BBF_SCHEMA_PERMS_NUM_OF_COLS] = {false};
	bool		new_record_repl_bbf_schema[BBF_SCHEMA_PERMS_NUM_OF_COLS] = {false};
	char		*logical_schema_name = NULL;
	char		*physical_schema_name = NULL;
	char		*object_name = NULL;
	const char	*object_type = NULL;
	const char *func_args = NULL;
	int16		dbid = get_cur_db_id();

	/* open the catalog table */
	bbf_schema_rel = table_open(get_bbf_schema_perms_oid(), RowExclusiveLock);
	/* get the description of the table */
	bbf_schema_dsc = RelationGetDescr(bbf_schema_rel);

	// Only procedures and functions supported for now
	if (objtypeInt == OBJECT_PROCEDURE)
		object_type = OBJ_PROCEDURE;
	else if (objtypeInt == OBJECT_FUNCTION)
		object_type = OBJ_FUNCTION;
	DeconstructQualifiedName(owa->objname, &physical_schema_name, &object_name);
	if(physical_schema_name != NULL) {
		logical_schema_name = (char *) get_logical_schema_name(physical_schema_name, false);
		
		/* search for the row for update => build the key */
		ScanKeyInit(&key[0],
					Anum_bbf_schema_perms_dbid,
					BTEqualStrategyNumber, F_INT2EQ,
					Int16GetDatum(dbid));
		ScanKeyEntryInitialize(&key[1], 0,
					Anum_bbf_schema_perms_schema_name,
					BTEqualStrategyNumber, InvalidOid,
					tsql_get_database_or_server_collation_oid_internal(false),
					F_TEXTEQ, CStringGetTextDatum(logical_schema_name));
		ScanKeyEntryInitialize(&key[2], 0,
					Anum_bbf_schema_perms_object_name,
					BTEqualStrategyNumber, InvalidOid,
					tsql_get_database_or_server_collation_oid_internal(false),
					F_TEXTEQ, CStringGetTextDatum(object_name));
		ScanKeyEntryInitialize(&key[3], 0,
					Anum_bbf_schema_perms_object_type,
					BTEqualStrategyNumber,
					InvalidOid,
					tsql_get_database_or_server_collation_oid_internal(false),
					F_TEXTEQ,
					CStringGetTextDatum(object_type));

		/* scan */
		scan = systable_beginscan(bbf_schema_rel,
				get_bbf_schema_perms_oid(),
				false, NULL, 4, key);

		/* get the scan result -> original tuple */
		tuple_bbf_schema = systable_getnext(scan);

		/* Build updated parameter list */ 
		func_args = gen_func_arg_list_from_params(parameters);

		/*
		* If a permission on the same object is granted to multiple grantees,
		* there can be multiple rows in the catalog corresponding to each grantee name.
		* All such rows need to be updated with the new parameters.
		*
		* It is OK to not throw an error if an entry is not found in 'babelfish_schema_permissions'.
		* Explaination: An entry is added to 'babelfish_schema_permissions' only if an object has an explicit GRANT on it.
		* It is not necessary that each RENAME on an object has a GRANT of that object too.
		* Hence, there can be missing entries.
		*/
		while (HeapTupleIsValid(tuple_bbf_schema))
		{
			/* create new tuple to substitute */
			new_record_bbf_schema[Anum_bbf_schema_perms_function_args - 1] = CStringGetTextDatum(func_args);
			new_record_repl_bbf_schema[Anum_bbf_schema_perms_function_args - 1] = true;

			new_tuple = heap_modify_tuple(tuple_bbf_schema,
										bbf_schema_dsc,
										new_record_bbf_schema,
										new_record_nulls_bbf_schema,
										new_record_repl_bbf_schema);

			CatalogTupleUpdate(bbf_schema_rel, &new_tuple->t_self, new_tuple);

			heap_freetuple(new_tuple);
			tuple_bbf_schema = systable_getnext(scan);
		}
		if (physical_schema_name != NULL)
			pfree(physical_schema_name);
		if (logical_schema_name != NULL)
			pfree(logical_schema_name);
		if (object_name != NULL)
			pfree(object_name);

		systable_endscan(scan);
	}
	table_close(bbf_schema_rel, RowExclusiveLock);
}

/*
 * Drops argument positions of default values of a PL/tsql function from bbf_function_ext catalog
 */
static void
pltsql_drop_func_default_positions(Oid objectId)
{
	HeapTuple	proctuple,
				bbffunctuple;

	/* return if it is not a PL/tsql function */
	proctuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(objectId));
	if (!HeapTupleIsValid(proctuple))
		return;					/* concurrently dropped */

	bbffunctuple = get_bbf_function_tuple_from_proctuple(proctuple);

	if (HeapTupleIsValid(bbffunctuple))
	{
		Relation	bbf_function_ext_rel;

		/* Fetch the relation */
		bbf_function_ext_rel = table_open(get_bbf_function_ext_oid(), RowExclusiveLock);

		CatalogTupleDelete(bbf_function_ext_rel,
						   &bbffunctuple->t_self);
		table_close(bbf_function_ext_rel, RowExclusiveLock);
		heap_freetuple(bbffunctuple);
	}

	ReleaseSysCache(proctuple);
}

static bool
match_pltsql_func_call(HeapTuple proctup, int nargs, List *argnames,
					   bool include_out_arguments, int **argnumbers,
					   List **defaults, bool expand_defaults, bool expand_variadic,
					   bool *use_defaults, bool *any_special,
					   bool *variadic, Oid *va_elem_type)
{
	Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(proctup);
	int			pronargs = procform->pronargs;

	if (argnames != NIL)
	{
		/*
		 * Call uses named or mixed notation
		 *
		 * Named or mixed notation can match a variadic function only if
		 * expand_variadic is off; otherwise there is no way to match the
		 * presumed-nameless parameters expanded from the variadic array.
		 */
		if (OidIsValid(procform->provariadic) && expand_variadic)
			return false;
		*va_elem_type = InvalidOid;
		*variadic = false;

		/*
		 * Account for OUT args when matching to them, so that pronargs stays
		 * consistent with the full argument list PlTsqlMatchNamedCall() scans.
		 * Mirrors core FuncnameGetCandidates().
		 */
		if (include_out_arguments)
		{
			Datum		proallargtypes;
			bool		isNull;

			proallargtypes = SysCacheGetAttr(PROCOID, proctup,
											 Anum_pg_proc_proallargtypes,
											 &isNull);
			if (!isNull)
			{
				ArrayType  *arr = DatumGetArrayTypeP(proallargtypes);

				pronargs = ARR_DIMS(arr)[0];
				if (ARR_NDIM(arr) != 1 ||
					pronargs < 0 ||
					ARR_HASNULL(arr) ||
					ARR_ELEMTYPE(arr) != OIDOID)
					elog(ERROR, "proallargtypes is not a 1-D Oid array or it contains nulls");
				Assert(pronargs >= procform->pronargs);
			}
		}

		/*
		 * Check argument count.
		 */
		Assert(nargs >= 0);		/* -1 not supported with argnames */

		if (pronargs > nargs && expand_defaults)
		{
			/* Ignore if not enough default expressions */
			if (nargs + procform->pronargdefaults < pronargs)
				return false;
			*use_defaults = true;
		}
		else
			*use_defaults = false;

		/* Ignore if it doesn't match requested argument count */
		if (pronargs != nargs && !(*use_defaults))
			return false;

		/* Check for argument name match, generate positional mapping */
		if (!PlTsqlMatchNamedCall(proctup, nargs, argnames,
								  include_out_arguments, pronargs,
								  argnumbers, defaults))
			return false;

		/* Named argument matching is always "special" */
		*any_special = true;
	}
	else
	{
		/*
		 * Call uses positional notation
		 *
		 * Check if function is variadic, and get variadic element type if so.
		 * If expand_variadic is false, we should just ignore variadic-ness.
		 */
		if (pronargs <= nargs && expand_variadic)
		{
			*va_elem_type = procform->provariadic;
			*variadic = OidIsValid(*va_elem_type);
			*any_special |= *variadic;
		}
		else
		{
			*va_elem_type = InvalidOid;
			*variadic = false;
		}

		/*
		 * Check if function can match by using parameter defaults.
		 */
		if (pronargs > nargs && expand_defaults)
		{
			/* Ignore if not enough default expressions */
			if (nargs + procform->pronargdefaults < pronargs)
				return false;
			*use_defaults = true;
			*any_special = true;
		}
		else
			*use_defaults = false;

		/* Ignore if it doesn't match requested argument count */
		if (nargs >= 0 && pronargs != nargs && !(*variadic) && !(*use_defaults))
			return false;

		/*
		 * If call uses all positional arguments, then validate if all the
		 * remaining arguments have defaults.
		 */
		if (*use_defaults)
		{
			HeapTuple	bbffunctuple = get_bbf_function_tuple_from_proctuple(proctup);

			if (HeapTupleIsValid(bbffunctuple))
			{
				Datum		arg_default_positions;
				bool		isnull;

				/* Fetch default positions */
				arg_default_positions = SysCacheGetAttr(PROCNAMENSPSIGNATURE,
														bbffunctuple,
														Anum_bbf_function_ext_default_positions,
														&isnull);

				if (!isnull)
				{
					char	   *str;
					List	   *default_positions = NIL;
					ListCell   *def_idx = NULL;
					int			idx = nargs;

					str = TextDatumGetCString(arg_default_positions);
					default_positions = castNode(List, stringToNode(str));
					pfree(str);

					foreach(def_idx, default_positions)
					{
						int			position = intVal((Node *) lfirst(def_idx));

						if (position == idx)
							idx++;
					}

					/* we could not find defaults for some arguments. */
					if (idx < pronargs)
					{
						heap_freetuple(bbffunctuple);
						return false;
					}
				}

				heap_freetuple(bbffunctuple);
			}
		}
	}

	return true;
}

/*
 * PlTsqlMatchNamedCall
 *		Given a pg_proc heap tuple of a PL/tsql function and a call's list of
 *		argument names, check whether the function could match the call.
 *
 * The call could match if all supplied argument names are accepted by
 * the function, in positions after the last positional argument, and there
 * are defaults for all unsupplied arguments.
 *
 * Most of the implementation of this function has been taken from backend's
 * MatchNamedCall function (see catalog/namespace.c) but it has been modified
 * to use babelfish_function_ext catalog to get the default positions, if
 * available.
 *
 * On match, return true and fill *argnumbers with a palloc'd array showing
 * the mapping from call argument positions to actual function argument
 * numbers. Defaulted arguments are included in this map, at positions
 * after the last supplied argument.
 * Additionally if default positions are available in babelfish_function_ext
 * catalog then fill *defaults with list of default expression nodes for
 * unsupplied arguments.
 */
static bool
PlTsqlMatchNamedCall(HeapTuple proctup, int nargs, List *argnames,
					 bool include_out_arguments, int pronargs,
					 int **argnumbers, List **defaults)
{
	Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(proctup);
	int			numposargs = nargs - list_length(argnames);
	int			pronallargs;
	Oid		   *p_argtypes;
	char	  **p_argnames;
	char	   *p_argmodes;
	bool		arggiven[FUNC_MAX_ARGS];
	bool		isnull;
	int			ap;				/* call args position */
	int			pp;				/* proargs position */
	ListCell   *lc;

	Assert(argnames != NIL);
	Assert(numposargs >= 0);
	Assert(nargs <= pronargs);

	/* Ignore this function if its proargnames is null */
	(void) SysCacheGetAttr(PROCOID, proctup, Anum_pg_proc_proargnames,
						   &isnull);
	if (isnull)
		return false;

	/* OK, let's extract the argument names and types */
	pronallargs = get_func_arg_info(proctup,
									&p_argtypes, &p_argnames, &p_argmodes);
	Assert(p_argnames != NULL);

	Assert(include_out_arguments ? (pronargs == pronallargs) : (pronargs <= pronallargs));

	/* initialize state for matching */
	*argnumbers = (int *) palloc(pronargs * sizeof(int));
	memset(arggiven, false, pronargs * sizeof(bool));

	/* there are numposargs positional args before the named args */
	for (ap = 0; ap < numposargs; ap++)
	{
		(*argnumbers)[ap] = ap;
		arggiven[ap] = true;
	}

	/* now examine the named args */
	foreach(lc, argnames)
	{
		char	   *argname = (char *) lfirst(lc);
		bool		found;
		int			i;

		pp = 0;
		found = false;
		for (i = 0; i < pronallargs; i++)
		{
			/* consider only input params, except with include_out_arguments */
			if (!include_out_arguments &&
				p_argmodes &&
				(p_argmodes[i] != FUNC_PARAM_IN &&
				 p_argmodes[i] != FUNC_PARAM_INOUT &&
				 p_argmodes[i] != FUNC_PARAM_VARIADIC))
				continue;
			if (p_argnames[i] && strcmp(p_argnames[i], argname) == 0)
			{
				/* fail if argname matches a positional argument */
				if (arggiven[pp])
					return false;
				arggiven[pp] = true;
				(*argnumbers)[ap] = pp;
				found = true;
				break;
			}
			/* increase pp only for considered parameters */
			pp++;
		}
		/* if name isn't in proargnames, fail */
		if (!found)
			return false;
		ap++;
	}

	Assert(ap == nargs);		/* processed all actual parameters */

	/* Check for default arguments */
	*defaults = NIL;
	if (nargs < pronargs)
	{
		int			first_arg_with_default = pronargs - procform->pronargdefaults;
		HeapTuple	bbffunctuple = get_bbf_function_tuple_from_proctuple(proctup);
		List	   *argdefaults = NIL,
				   *default_positions = NIL;
		bool		default_positions_available = false;
		ListCell   *def_item = NULL,
				   *def_idx = NULL;
		bool		match_found = true;

		if (HeapTupleIsValid(bbffunctuple))
		{
			Datum		proargdefaults;
			Datum		arg_default_positions;

			/* Fetch argument defaults */
			proargdefaults = SysCacheGetAttr(PROCOID, proctup,
											 Anum_pg_proc_proargdefaults,
											 &isnull);

			if (!isnull)
			{
				char	   *str;

				str = TextDatumGetCString(proargdefaults);
				argdefaults = castNode(List, stringToNode(str));
				def_item = list_head(argdefaults);
				pfree(str);
			}

			/* Fetch default positions */
			arg_default_positions = SysCacheGetAttr(PROCNAMENSPSIGNATURE,
													bbffunctuple,
													Anum_bbf_function_ext_default_positions,
													&isnull);

			if (!isnull)
			{
				char	   *str;

				str = TextDatumGetCString(arg_default_positions);
				default_positions = castNode(List, stringToNode(str));
				def_idx = list_head(default_positions);
				default_positions_available = true;
				pfree(str);
			}
			else
				heap_freetuple(bbffunctuple);
		}

		for (pp = numposargs; pp < pronargs; pp++)
		{
			if (arggiven[pp])
				continue;

			/*
			 * If the positions of default arguments are available then we
			 * need special handling. Look into default_positions list to find
			 * out the default expression for pp'th argument.
			 */
			if (default_positions_available)
			{
				bool		has_default = false;

				/*
				 * Iterate over argdefaults list to find out the default
				 * expression for current argument.
				 */
				while (def_item != NULL && def_idx != NULL)
				{
					int			position = intVal((Node *) lfirst(def_idx));

					if (position == pp)
					{
						has_default = true;
						*defaults = lappend(*defaults, lfirst(def_item));
						def_item = lnext(argdefaults, def_item);
						def_idx = lnext(default_positions, def_idx);
						break;
					}
					else if (position > pp)
						break;
					def_item = lnext(argdefaults, def_item);
					def_idx = lnext(default_positions, def_idx);
				}

				if (!has_default)
				{
					match_found = false;
					break;
				}
				(*argnumbers)[ap++] = pp;
				continue;
			}
			/* fail if arg not given and no default available */
			else if (pp < first_arg_with_default)
			{
				match_found = false;
				break;
			}
			(*argnumbers)[ap++] = pp;
		}

		if (default_positions_available)
			heap_freetuple(bbffunctuple);

		if (!match_found)
			return false;
	}

	Assert(ap == pronargs);		/* processed all function parameters */

	return true;
}

/*
 * Every entry in babelfish_function_ext.default_positions must pair with one
 * entry in pg_proc.proargdefaults; callers index or walk both lists in
 * lockstep.  If the two catalogs disagree, report it instead of dereferencing
 * a missing list element.
 *
 * Checks, all cheap walks over lists the caller has already parsed:
 *   - count: one position per default expression
 *   - range: each position is a valid argument index (0 .. pronargs - 1)
 *   - order: positions are strictly increasing, as the writer records them,
 *     because the lookups stop scanning once they pass the wanted argument
 *
 * Call this only for the routine already chosen, never per candidate during
 * function lookup, where a bad row must just fail to match.
 */
void
check_bbf_default_positions_consistent(HeapTuple proctup,
									   const List *default_positions,
									   const List *argdefaults)
{
	Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(proctup);
	bool		consistent = true;

	if (list_length(default_positions) != list_length(argdefaults))
		consistent = false;
	else
	{
		ListCell   *lc;
		int			prev = -1;

		foreach(lc, default_positions)
		{
			int			position = intVal((Node *) lfirst(lc));

			if (position <= prev || position >= procform->pronargs)
			{
				consistent = false;
				break;
			}
			prev = position;
		}
	}

	if (!consistent)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("default argument metadata for routine \"%s\" is inconsistent",
						NameStr(procform->proname)),
				 errhint("Rename Babelfish functions and procedures from the T-SQL endpoint, not the PostgreSQL endpoint. Recreate this routine from the T-SQL endpoint to repair it.")));
}

static int getDefaultPosition(const List *default_positions, const ListCell *def_idx, int argPosition)
{
	int currPosition;
	if (default_positions == NIL || def_idx == NULL)
		return -1;
	currPosition = intVal((Node *) lfirst(def_idx));
	while (currPosition != argPosition)
	{
		def_idx = lnext(default_positions, def_idx);
		if (def_idx == NULL)
		{
			return -1;
		}
		currPosition = intVal((Node *) lfirst(def_idx));
	}
	return list_cell_number(default_positions, def_idx);
}

/**
 * @brief fetch the func input arg names
 * 
 * @param func_tuple or proc_tuple
 * @return char** list of input arg names
 */
char** fetch_func_input_arg_names(HeapTuple func_tuple)
{
	Datum proargnames;
	Datum		proargmodes;
	char**		arg_names;
	bool 		isnull;

	proargnames = SysCacheGetAttr(PROCNAMEARGSNSP, func_tuple,
					Anum_pg_proc_proargnames,
					&isnull);

	proargmodes = SysCacheGetAttr(PROCNAMEARGSNSP, func_tuple,
					Anum_pg_proc_proargmodes,
					&isnull);

	if (isnull)
		proargmodes = PointerGetDatum(NULL);	/* just to be sure */

	get_func_input_arg_names(proargnames,
									proargmodes,
									&arg_names);
	return arg_names;
}

/**
 * @brief farg position default should get the corresponding default position value
 * 
 * @param func_tuple 
 * @param defaults can be NIL
 * @param fargs 
 * @return List* 
 */
static List*
replace_pltsql_function_defaults(HeapTuple func_tuple, List *defaults, List *fargs)

{
	HeapTuple	bbffunctuple;
	Form_pg_proc proc_form;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return fargs;

	bbffunctuple = get_bbf_function_tuple_from_proctuple(func_tuple);
	proc_form = (Form_pg_proc) GETSTRUCT(func_tuple);

	if (HeapTupleIsValid(bbffunctuple))
	{
		Datum		arg_default_positions;
		bool		isnull;
		char	   *str;
		List	   *default_positions = NIL, *ret = NIL;
		ListCell   *def_idx;
		ListCell   *lc;
		char	  **arg_names;

		int		   position,i,j;

		/* Fetch default positions */
		arg_default_positions = SysCacheGetAttr(PROCNAMENSPSIGNATURE,
												bbffunctuple,
												Anum_bbf_function_ext_default_positions,
												&isnull);

		if (!isnull)
		{
			str =TextDatumGetCString(arg_default_positions);
			default_positions = castNode(List, stringToNode(str));
			pfree(str);

			/*
			 * The index of a matching entry in default_positions is used to
			 * pick its expression from defaults with list_nth(), so a shorter
			 * defaults list would make list_nth() read past its end.
			 */
			check_bbf_default_positions_consistent(func_tuple, default_positions, defaults);

			def_idx = list_head(default_positions);
		}
		else
		{
			default_positions = NIL;
			def_idx = NULL;
		}
		i = 0;

		foreach(lc, fargs)
		{
			bool has_default = false;
			if (nodeTag((Node*)lfirst(lc)) == T_RelabelType &&
				nodeTag(((RelabelType*)lfirst(lc))->arg) == T_SetToDefault)
			{
				position = getDefaultPosition(default_positions, def_idx, i);
				if (position >= 0)
				{
					ret = lappend(ret, list_nth(defaults, position));
					has_default = true;
				}
				else if (proc_form->prokind == PROKIND_FUNCTION)
				{
					ret = lappend(ret, makeNullConst(proc_form->proargtypes.values[i], -1, InvalidOid));
					has_default = true;
				}
			}
			else if (nodeTag((Node*)lfirst(lc)) == T_FuncExpr && 
			((FuncExpr*)lfirst(lc))->funcformat == COERCE_IMPLICIT_CAST &&
					nodeTag(linitial(((FuncExpr*)lfirst(lc))->args)) == T_SetToDefault)
			{
				// We'll keep the implicit cast function when it needs implicit cast
				FuncExpr *funcExpr = (FuncExpr*)lfirst(lc);
				List *newArgs = NIL;
				position = getDefaultPosition(default_positions, def_idx, i);
				if (position >= 0)
				{
					newArgs = lappend(newArgs, list_nth(defaults, position));
					for (j = 1; j < list_length(funcExpr->args); ++j)
						newArgs = lappend(newArgs, list_nth(funcExpr->args, j));
					funcExpr->args = newArgs;
					ret = lappend(ret, funcExpr);
					has_default = true;
				}
				else if (proc_form->prokind == PROKIND_FUNCTION)
				{
					newArgs = lappend(newArgs, makeNullConst(proc_form->proargtypes.values[i], -1, InvalidOid));
					for (j = 1; j < list_length(funcExpr->args); ++j)
						newArgs = lappend(newArgs, list_nth(funcExpr->args, j));
					funcExpr->args = newArgs;
					ret = lappend(ret, funcExpr);
					has_default = true;
				}
			}
			else 
			{
				ret = lappend(ret, lfirst(lc));	
				has_default = true;
			}
			if (!has_default)
			{

				arg_names = fetch_func_input_arg_names(func_tuple);
				
				if (proc_form->prokind == PROKIND_PROCEDURE)
					ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_FUNCTION),
						errmsg("Procedure or function \'%s\' expects parameter \'%s\', which was not supplied.",
							NameStr(proc_form->proname), arg_names[i])));
			}
			++i;
		}
		heap_freetuple(bbffunctuple);

		return ret;
	}
	else
	{
		elog(ERROR, "Can't use default in this function or procedure");
	}
	
	return fargs;	
}

/*
 * insert_pltsql_function_defaults
 *		Given a pg_proc heap tuple of a PL/tsql function and list of defaults,
 *		fill missing arguments in *argarray with default expressions.
 *
 * If given PL/tsql function has default positions available from babelfish_function_ext
 * catalog then use them to fill *argarray, otherwise fallback to PG's way to
 * fill only last few arguments with defaults.
 */
static void
insert_pltsql_function_defaults(HeapTuple func_tuple, List *defaults, Node **argarray)
{
	HeapTuple	bbffunctuple;

	bbffunctuple = get_bbf_function_tuple_from_proctuple(func_tuple);

	if (HeapTupleIsValid(bbffunctuple))
	{
		Datum		arg_default_positions;
		bool		isnull;

		/* Fetch default positions */
		arg_default_positions = SysCacheGetAttr(PROCNAMENSPSIGNATURE,
												bbffunctuple,
												Anum_bbf_function_ext_default_positions,
												&isnull);

		if (!isnull)
		{
			char	   *str;
			List	   *default_positions = NIL;
			ListCell   *def_idx = NULL,
					   *def_item = NULL;

			str = TextDatumGetCString(arg_default_positions);
			default_positions = castNode(List, stringToNode(str));
			pfree(str);

			/*
			 * forboth() stops at the end of the shorter list, and position
			 * indexes argarray directly, so a mismatched or out-of-range
			 * entry would leave an argument NULL or write out of bounds.
			 */
			check_bbf_default_positions_consistent(func_tuple, default_positions, defaults);

			forboth(def_idx, default_positions, def_item, defaults)
			{
				int			position = intVal((Node *) lfirst(def_idx));

				if (argarray[position] == NULL)
					argarray[position] = (Node *) lfirst(def_item);
			}
		}

		heap_freetuple(bbffunctuple);
	}
	else
	{
		Form_pg_proc funcform = (Form_pg_proc) GETSTRUCT(func_tuple);
		int			i;
		ListCell   *lc = NULL;

		i = funcform->pronargs - funcform->pronargdefaults;
		foreach(lc, defaults)
		{
			if (argarray[i] == NULL)
				argarray[i] = (Node *) lfirst(lc);
			i++;
		}
	}
}

/*
 * Same as backend's print_function_arguments (see ruleutils.c)
 * but only for PL/tsql functions. If given function has default
 * positions available from babelfish_function_ext catalog then use
 * them to print default arguments.
 */
static int
print_pltsql_function_arguments(StringInfo buf, HeapTuple proctup,
								bool print_table_args, bool print_defaults)
{
	Form_pg_proc proc = (Form_pg_proc) GETSTRUCT(proctup);
	HeapTuple	bbffunctuple;
	int			numargs;
	Oid		   *argtypes;
	char	  **argnames;
	char	   *argmodes;
	int			insertorderbyat = -1;
	int			argsprinted;
	int			inputargno;
	bool		isnull;
	bool		default_positions_available = false;
	int			nlackdefaults;
	List	   *argdefaults = NIL;
	List	   *defaultpositions = NIL;
	ListCell   *nextargdefault = NULL;
	ListCell   *nextdefaultposition = NULL;
	int			i;

	numargs = get_func_arg_info(proctup,
								&argtypes, &argnames, &argmodes);

	nlackdefaults = numargs;
	if (print_defaults && proc->pronargdefaults > 0)
	{
		Datum		proargdefaults;

		proargdefaults = SysCacheGetAttr(PROCOID, proctup,
										 Anum_pg_proc_proargdefaults,
										 &isnull);
		if (!isnull)
		{
			char	   *str;

			str = TextDatumGetCString(proargdefaults);
			argdefaults = castNode(List, stringToNode(str));
			pfree(str);
			nextargdefault = list_head(argdefaults);
			/* nlackdefaults counts only *input* arguments lacking defaults */
			nlackdefaults = proc->pronargs - list_length(argdefaults);
		}
	}

	bbffunctuple = get_bbf_function_tuple_from_proctuple(proctup);

	if (HeapTupleIsValid(bbffunctuple))
	{
		Datum		arg_default_positions;
		char	   *str;

		/* Fetch default positions */
		arg_default_positions = SysCacheGetAttr(PROCNAMENSPSIGNATURE,
												bbffunctuple,
												Anum_bbf_function_ext_default_positions,
												&isnull);

		if (!isnull)
		{
			str = TextDatumGetCString(arg_default_positions);
			defaultpositions = castNode(List, stringToNode(str));
			nextdefaultposition = list_head(defaultpositions);
			default_positions_available = true;
			pfree(str);
		}
		else
			heap_freetuple(bbffunctuple);
	}

	/*
	 * The loop below advances defaultpositions and argdefaults together, one
	 * entry per printed default, so a shorter argdefaults list would leave
	 * nextargdefault NULL while positions remain.
	 */
	if (print_defaults && default_positions_available)
		check_bbf_default_positions_consistent(proctup, defaultpositions, argdefaults);

	/* Check for special treatment of ordered-set aggregates */
	if (proc->prokind == PROKIND_AGGREGATE)
	{
		HeapTuple	aggtup;
		Form_pg_aggregate agg;

		aggtup = SearchSysCache1(AGGFNOID, proc->oid);
		if (!HeapTupleIsValid(aggtup))
			elog(ERROR, "cache lookup failed for aggregate %u",
				 proc->oid);
		agg = (Form_pg_aggregate) GETSTRUCT(aggtup);
		if (AGGKIND_IS_ORDERED_SET(agg->aggkind))
			insertorderbyat = agg->aggnumdirectargs;
		ReleaseSysCache(aggtup);
	}

	argsprinted = 0;
	inputargno = 0;
	for (i = 0; i < numargs; i++)
	{
		Oid			argtype = argtypes[i];
		char	   *argname = argnames ? argnames[i] : NULL;
		char		argmode = argmodes ? argmodes[i] : PROARGMODE_IN;
		const char *modename;
		bool		isinput;

		switch (argmode)
		{
			case PROARGMODE_IN:

				/*
				 * For procedures, explicitly mark all argument modes, so as
				 * to avoid ambiguity with the SQL syntax for DROP PROCEDURE.
				 */
				if (proc->prokind == PROKIND_PROCEDURE)
					modename = "IN ";
				else
					modename = "";
				isinput = true;
				break;
			case PROARGMODE_INOUT:
				modename = "INOUT ";
				isinput = true;
				break;
			case PROARGMODE_OUT:
				modename = "OUT ";
				isinput = false;
				break;
			case PROARGMODE_VARIADIC:
				modename = "VARIADIC ";
				isinput = true;
				break;
			case PROARGMODE_TABLE:
				modename = "";
				isinput = false;
				break;
			default:
				elog(ERROR, "invalid parameter mode '%c'", argmode);
				modename = NULL;	/* keep compiler quiet */
				isinput = false;
				break;
		}
		if (isinput)
			inputargno++;		/* this is a 1-based counter */

		if (print_table_args != (argmode == PROARGMODE_TABLE))
			continue;

		if (argsprinted == insertorderbyat)
		{
			if (argsprinted)
				appendStringInfoChar(buf, ' ');
			appendStringInfoString(buf, "ORDER BY ");
		}
		else if (argsprinted)
			appendStringInfoString(buf, ", ");

		appendStringInfoString(buf, modename);
		/* a dump re-parses long TABLE names as identifiers: print them truncated like T-SQL does */
		if (argname && argmode == PROARGMODE_TABLE && strlen(argname) >= NAMEDATALEN)
			argname = text_to_cstring(DatumGetTextPP(DirectFunctionCall1(pltsql_truncate_identifier_func,
																		 CStringGetTextDatum(argname))));
		if (argname && argname[0])
			appendStringInfo(buf, "%s ", quote_identifier(argname));
		appendStringInfoString(buf, format_type_be(argtype));
		if (print_defaults && isinput && default_positions_available)
		{
			if (nextdefaultposition != NULL)
			{
				int			position = intVal((Node *) lfirst(nextdefaultposition));
				Node	   *defexpr;

				Assert(nextargdefault != NULL);
				defexpr = (Node *) lfirst(nextargdefault);

				if (position == (inputargno - 1))
				{
					appendStringInfo(buf, " DEFAULT %s",
									 deparse_expression(defexpr, NIL, false, false));
					nextdefaultposition = lnext(defaultpositions, nextdefaultposition);
					nextargdefault = lnext(argdefaults, nextargdefault);
				}
			}
		}
		else if (print_defaults && isinput && inputargno > nlackdefaults)
		{
			Node	   *expr;

			Assert(nextargdefault != NULL);
			expr = (Node *) lfirst(nextargdefault);
			nextargdefault = lnext(argdefaults, nextargdefault);

			appendStringInfo(buf, " DEFAULT %s",
							 deparse_expression(expr, NIL, false, false));
		}
		argsprinted++;

		/* nasty hack: print the last arg twice for variadic ordered-set agg */
		if (argsprinted == insertorderbyat && i == numargs - 1)
		{
			i--;
			/* aggs shouldn't have defaults anyway, but just to be sure ... */
			print_defaults = false;
		}
	}

	if (default_positions_available)
		heap_freetuple(bbffunctuple);

	return argsprinted;
}

/*
 * update_rte_perms_info_walker
 *		Recursively scan a query or expression tree and set the checkAsUser
 *		field to corresponding TSQL login in RTEPermissionInfos of view RTEs of Query.
 */
static bool
update_rte_perms_info_walker(Node *node, void *context)
{
	if (node == NULL)
		return false;

	if (IsA(node, Query))
	{
		ListCell   *l;
		Query	*qry = (Query *) node;

		foreach(l, qry->rtable)
		{
			RangeTblEntry *rte = (RangeTblEntry *) lfirst(l);

			if (rte->perminfoindex != 0 && get_rel_relkind(rte->relid) == RELKIND_VIEW)
			{
				Oid nspid = get_rel_namespace(rte->relid);

				if (OidIsValid(nspid))
				{
					char *physical_schemaname = NULL;
					RTEPermissionInfo *perminfo = NULL;

					physical_schemaname = get_namespace_name(nspid);
					perminfo = getRTEPermissionInfo(qry->rteperminfos, rte);

					if (physical_schemaname && !is_shared_schema(physical_schemaname))
					{
 						Oid relOwner = get_rel_owner(rte->relid);
  		  
  		 				if (pltsql_enable_ownership_chaining && is_valid_func_ownership_chain(perminfo, relOwner))
  		 					perminfo->checkAsUser = relOwner;
  		 				else if (OidIsValid(perminfo->checkAsUser))
						{
							Oid loginId = get_login_for_user(perminfo->checkAsUser, physical_schemaname);
							if (OidIsValid(loginId))
								perminfo->checkAsUser = loginId;
						}
						else
							perminfo->checkAsUser = GetSessionUserId();
					}
					if (physical_schemaname)
						pfree(physical_schemaname);
				}
			}
		}
		return query_tree_walker(qry, update_rte_perms_info_walker, NULL, 0);
	}
	return expression_tree_walker(node, update_rte_perms_info_walker, NULL);
}

static PlannedStmt *
pltsql_planner_hook(Query *parse, const char *query_string, int cursorOptions, ParamListInfo boundParams)
{
	PlannedStmt *plan;
	PLtsql_execstate *estate = NULL;
	bool		save_in_fk_query = in_fk_query;

	if (IS_TDS_CLIENT() && !InSecurityRestrictedOperation())
		update_rte_perms_info_walker((Node *) parse, NULL);

	/*
	 * Views, rules and policies created before the nodes() column check are
	 * only seen after rewrite
	 */
	if (sql_dialect == SQL_DIALECT_TSQL)
		check_xmlnodes_column_usage(parse, NULL);

	if (pltsql_explain_analyze)
	{
		estate = get_current_tsql_estate();
		Assert(estate != NULL);
		INSTR_TIME_SET_CURRENT(estate->planning_start);
	}
	/* Functions the planner evaluates are not part of the foreign key query */
	if (InNoForceRLSOperation())
		in_fk_query = true;
	PG_TRY();
	{
		if (prev_planner_hook)
			plan = prev_planner_hook(parse, query_string, cursorOptions, boundParams);
		else
			plan = standard_planner(parse, query_string, cursorOptions, boundParams);
	}
	PG_FINALLY();
	{
		in_fk_query = save_in_fk_query;
	}
	PG_END_TRY();
	if (pltsql_explain_analyze)
	{
		INSTR_TIME_SET_CURRENT(estate->planning_end);
		INSTR_TIME_SUBTRACT(estate->planning_end, estate->planning_start);
	}

	return plan;
}

static Node *
transform_like_in_add_constraint(Node *node)
{
	PG_TRY();
	{
		if (!babelfish_dump_restore && current_query_is_create_tbl_check_constraint
			&& has_ilike_node_and_ci_as_coll(node))
		{
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("nondeterministic collations are not supported for ILIKE")));
		}
	}
	PG_FINALLY();
	{
		current_query_is_create_tbl_check_constraint = false;
	}
	PG_END_TRY();

	return pltsql_predicate_transformer(node, true);
}

/*
 * pltsql_validate_var_datatype_scale()
 * - Checks whether variable length datatypes like numeric, decimal, time, datetime2, datetimeoffset
 * are declared with permissible datalength at the time of table or stored procedure creation
 */
void
pltsql_validate_var_datatype_scale(const TypeName *typeName, Type typ)
{
	Oid			datatype_oid = InvalidOid;
	int			count = 0;
	ListCell   *l;
	int			scale[2] = {-1, -1};
	char	   *dataTypeName,
			   *schemaName;

	DeconstructQualifiedName(typeName->names, &schemaName, &dataTypeName);

	foreach(l, typeName->typmods)
	{
		Node	   *tm = (Node *) lfirst(l);

		if (IsA(tm, A_Const))
		{
			A_Const    *ac = (A_Const *) tm;

			if (IsA(&ac->val, Integer))
			{
				scale[count] = intVal(&ac->val);
				count++;
			}
		}
	}

	datatype_oid = ((Form_pg_type) GETSTRUCT(typ))->oid;

	if ((datatype_oid == DATEOID ||
		 (*common_utility_plugin_ptr->is_tsql_timestamp_datatype) (datatype_oid) ||
		 (*common_utility_plugin_ptr->is_tsql_smalldatetime_datatype) (datatype_oid)) &&
		scale[0] == -1)
	{
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Cannot specify a column width on datatype \'%s\'",
						dataTypeName)));
	}
	else if ((datatype_oid == TIMEOID ||
			  (*common_utility_plugin_ptr->is_tsql_datetime2_datatype) (datatype_oid) ||
			  (*common_utility_plugin_ptr->is_tsql_datetimeoffset_datatype) (datatype_oid)) &&
			 (scale[0] < 0 || scale[0] > 7))
	{
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("Specified scale %d is invalid. \'%s\' datatype must have scale between 0 and 7",
						scale[0], dataTypeName)));
	}
	else if (datatype_oid == NUMERICOID ||
			 (*common_utility_plugin_ptr->is_tsql_decimal_datatype) (datatype_oid))
	{
		/*
		 * Since numeric/decimal datatype stores precision in scale[0] and
		 * scale in scale[1]
		 */
		if (scale[0] < 1 || scale[0] > TDS_NUMERIC_MAX_PRECISION)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("Specified column precision %d for \'%s\' datatype must be within the range 1 to maximum precision(38)",
							scale[0], dataTypeName)));

		if (scale[1] < 0 || scale[1] > scale[0])
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("The scale %d for \'%s\' datatype must be within the range 0 to precision %d",
							scale[1], dataTypeName, scale[0])));
	}
}

/*
 * To properly persist a new value of babelfishpg_tsql.temp_oid_buffer_start, we must set it
 * in pg_db_role_setting, as it would in an ALTER DATABASE ... SET ... command.
 *
 * This persistence can only be done as rdsadmin, because temp_oid_buffer_start is SUSET GUC.
 * And any error in this function means failure during babelfish initialization or upgrade.
 *
 * Returns true on success.
 */
static bool
set_and_persist_temp_oid_buffer_start(Oid new_oid)
{
	const char  *babelfish_db_name = NULL;
	char        *config_name = "babelfishpg_tsql.temp_oid_buffer_start";
	char        *altdbstmt;
	int         translated_oid = OID_TO_BUFFER_START(new_oid);
	List        *parsetree_list;
	Node        *stmt;
	PlannedStmt *wrapper;

	babelfish_db_name = GetConfigOption("babelfishpg_tsql.database_name", true, false);
	if (!babelfish_db_name)
		return false;

	altdbstmt = psprintf("ALTER DATABASE %s SET %s = %d", babelfish_db_name, config_name, translated_oid);
	parsetree_list = raw_parser(altdbstmt, RAW_PARSE_DEFAULT);
	if (list_length(parsetree_list) != 1)
	{
		elog(WARNING, "Implicit VariableSet stmt during temp OID buffer initialization is incorrect or corrupt");
		return false;
	}
	stmt = parsetree_nth_stmt(parsetree_list, 0);
	if (!verify_stmt_alterdatabaseset(stmt,babelfish_db_name,config_name))
	{
		elog(WARNING, "Implicit VariableSet stmt during temp OID buffer initialization is incorrect or corrupt");
		return false;
	}

	/* Run the built query */
	/* need to make a wrapper PlannedStmt */
	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = strlen(altdbstmt);

	ProcessUtility(wrapper,
				altdbstmt,
				false,
				PROCESS_UTILITY_SUBCOMMAND,
				NULL,
				NULL,
				None_Receiver,
				NULL);
	CommandCounterIncrement();

	temp_oid_buffer_start = translated_oid;

	return true;
}

static bool
verify_stmt_alterdatabaseset(Node* n, const char* dbname, const char* config)
{
	AlterDatabaseSetStmt*	stmt = (AlterDatabaseSetStmt*) n;
	VariableSetStmt* 		vsstmt = stmt->setstmt;
	if (!stmt->dbname || strcmp(stmt->dbname, dbname) != 0)
		return false;
	if (!vsstmt || vsstmt->kind != VAR_SET_VALUE 
		|| !vsstmt->name || strcmp(vsstmt->name, config) != 0)
		return false;
	return true;
}

static bool
pltsql_is_local_only_inval_msg(const SharedInvalidationMessage *msg)
{
	return SIMessageIsForTempTable(msg);
}

/*
 * Modify the Tuple Descriptor to match the expected
 * result set. Currently used only for T-SQL OPENQUERY.
 */
static void
modify_RangeTblFunction_tupdesc(char *funcname, Node *expr, TupleDesc *tupdesc)
{
	char	   *linked_server;
	char	   *query;

	FuncExpr   *funcexpr;
	List	   *arg_list;

	/*
	 * Only override tupdesc for T-SQL OPENQUERY
	 */
	if (!funcname || ((strlen(funcname) != 9 || strncasecmp(funcname, "openquery", 9) != 0) &&
		(strlen(funcname) != 18 || strncasecmp(funcname, "openquery_internal", 18) != 0)))
			return;

	funcexpr = (FuncExpr *) expr;
	arg_list = funcexpr->args;

	/*
	 * According to T-SQL OPENQUERY SQL definition, we will get linked server
	 * name and the query to execute as arguments.
	 */
	Assert(list_length(arg_list) == 2);

	linked_server = TextDatumGetCString(((Const *) linitial(arg_list))->constvalue);
	query = TextDatumGetCString(((Const *) lsecond(arg_list))->constvalue);

	GetOpenqueryTupdescFromMetadata(linked_server, query, tupdesc);

	if (linked_server)
		pfree(linked_server);

	if (query)
		pfree(query);
}

static int
pltsql_set_target_table_alternative(ParseState *pstate, Node *stmt, CmdType command)
{
	RangeVar   *target = NULL;
	RangeVar   *relation;
	bool		inh;
	AclMode		requiredPerms;

	switch (command)
	{
			/*
			 * For DELETE and UPDATE statement, we need to properly handle
			 * target table based on FROM clause and clean up the duplicate
			 * table references.
			 */
		case CMD_DELETE:
			{
				DeleteStmt *delete_stmt = (DeleteStmt *) stmt;

				relation = delete_stmt->relation;
				inh = delete_stmt->relation->inh;
				requiredPerms = ACL_DELETE;

				if (sql_dialect != SQL_DIALECT_TSQL)
					break;

				target = pltsql_get_target_table(relation, delete_stmt->usingClause);

				break;
			}
		case CMD_UPDATE:
			{
				UpdateStmt *update_stmt = (UpdateStmt *) stmt;

				relation = update_stmt->relation;
				inh = update_stmt->relation->inh;
				requiredPerms = ACL_UPDATE;

				if (sql_dialect != SQL_DIALECT_TSQL)
					break;

				target = pltsql_get_target_table(relation, update_stmt->fromClause);

				/*
				 * Special handling when target table contains a rowversion
				 * column
				 */
				if (target)
					handle_rowversion_target_in_update_stmt(target, update_stmt);
				else
					handle_rowversion_target_in_update_stmt(relation, update_stmt);

				break;
			}
		default:
			/*
			 * Only DELETE and UPDATE reach this hook: the engine calls it from
			 * transformDeleteStmt() and transformUpdateStmt(), whereas
			 * transformMergeStmt() resolves its target through setTargetTable()
			 * directly. A CMD_MERGE arm is therefore not needed today. Should
			 * MERGE ever be routed through this hook, the FROM-clause target
			 * disambiguation and the rowversion handling above need an arm of
			 * their own, since a MergeStmt carries neither a usingClause nor a
			 * fromClause of the shape handled here.
			 */
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("Unexpected command type")));
	}

	if (target)
	{
		int			res = setTargetTable(pstate, target, inh, false, requiredPerms);

		pstate->p_rtable = NIL;

		rewrite_update_outer_join(stmt, command, target);

		return res;
	}

	return setTargetTable(pstate, relation, inh, true, requiredPerms);
}

/*
 * Update values and nulls arrays with missing column values if any.
 * Mainly used for Babelfish catalog tables during restore.
 */
static void
fill_missing_values_in_copyfrom(Relation rel, Datum *values, bool *nulls)
{
	Oid			relid;

	if (!babelfish_dump_restore || IsBinaryUpgrade)
		return;

	relid = RelationGetRelid(rel);

	/*
	 * Insert new dbid column value in babelfish catalog if dump did not
	 * provide it.
	 */
	if (relid == sysdatabases_oid ||
		relid == namespace_ext_oid ||
		relid == bbf_view_def_oid ||
		relid == bbf_extended_properties_oid ||
		relid == bbf_schema_perms_oid ||
		relid == bbf_partition_scheme_oid ||
		relid == bbf_partition_depend_oid)
	{
		AttrNumber	attnum;

		attnum = (AttrNumber) attnameAttNum(rel, "dbid", false);
		Assert(attnum != InvalidAttrNumber);

		if (nulls[attnum - 1])
		{
			int16 dbid = getDbidForLogicalDbRestore(relid);
			values[attnum - 1] = Int16GetDatum(dbid);
			nulls[attnum - 1] = false;
		}
	}

	/*
	 * Populate owner column in babelfish_sysdatabases catalog table with
	 * SA of the current database.
	 */
	if (relid == sysdatabases_oid)
	{
		AttrNumber	attnum;

		attnum = (AttrNumber) attnameAttNum(rel, "owner", false);
		Assert(attnum != InvalidAttrNumber);

		if (nulls[attnum - 1])
		{
			const char *owner = GetUserNameFromId(get_sa_role_oid(), false);
			Name owner_namedata = (Name) palloc(NAMEDATALEN);

			namestrcpy(owner_namedata, owner);
			values[attnum - 1] = NameGetDatum(owner_namedata);
			nulls[attnum - 1] = false;
		}
	}

	/*
	 * Insert new scheme_id column value in babelfish_partition_scheme
	 * if dump did not provide it.
	 */
	if (relid == bbf_partition_scheme_oid)
	{
		AttrNumber	attnum;

		attnum = (AttrNumber) attnameAttNum(rel, "scheme_id", false);
		Assert(attnum != InvalidAttrNumber);

		if (nulls[attnum - 1])
		{
			int32 scheme_id = get_available_partition_scheme_id();
			values[attnum - 1] = Int32GetDatum(scheme_id);
			nulls[attnum - 1] = false;
		}
	}
}

static bool
bbf_check_rowcount_hook(int es_processed)
{
	if (pltsql_rowcount == es_processed && es_processed > 0)
		return true;
	else
		return false;
}

static void
sort_nulls_first(SortGroupClause * sortcl, bool reverse)
{
	if (sql_dialect == SQL_DIALECT_TSQL)
	{
		/* Tsql NULLS FIRST is default for ASC; other way for DESC */
		sortcl->nulls_first = !reverse;
	}
}

static ResTarget *
make_restarget_from_cstr_list(List * l)
{
	ResTarget 	*tempResTarget;
	ColumnRef	*tempColRef;

	tempResTarget = makeNode(ResTarget);
	tempColRef = makeNode(ColumnRef);
	tempColRef->location = -1;
	tempColRef->fields = l;
	tempResTarget->name = NULL;
	tempResTarget->name_location = -1;
	tempResTarget->indirection = NIL;
	tempResTarget->val = (Node *) tempColRef;
	tempResTarget->location = -1;
	return tempResTarget;
}

static void 
transform_pivot_clause(ParseState *pstate, SelectStmt *stmt)
{
	Query		*temp_src_query;
	List		*temp_src_targetlist;
	List		*new_src_sql_targetist;
	List		*new_pivot_aliaslist;
	List		*src_sql_groupbylist;
	List		*src_sql_sortbylist;
	List		*src_sql_fromClause_copy;
	char		*pivot_colstr;
	char		*value_colstr;
	String		*funcName;
	ColumnRef	*value_col;
	TargetEntry	*aggfunc_te;
	RangeFunction	*wrapperSelect_RangeFunction;
	SelectStmt 		*pivot_src_sql;
	FuncCall 		*pivot_func;
	WithClause		*with_clause;

	RawStmt			*src_sql_rawstmt;
	RawStmt			*cat_sql_rawstmt;
	Query			*src_sql_query;
	Query			*cat_sql_query;
	char			*src_sql_string;
	char			*cat_sql_string;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/* initialize all lists */
	temp_src_targetlist = NIL;
	new_src_sql_targetist = NIL;
	new_pivot_aliaslist = NIL;
	src_sql_groupbylist = NIL;
	src_sql_sortbylist = NIL;

	with_clause = copyObject(stmt->withClause);
	pivot_src_sql =  makeNode(SelectStmt);
	pivot_src_sql->fromClause = copyObject(stmt->srcSql->fromClause);
	pivot_src_sql->withClause = copyObject(with_clause);

	((SelectStmt *)stmt->srcSql)->withClause = copyObject(with_clause);
	stmt->withClause = NULL;
	
	src_sql_fromClause_copy = copyObject(stmt->srcSql->fromClause);
	
	/*
	 * During pre_transform_target_entry, we only rewrote object references in pivot wrapper sql 
	 * and skipped stmt->srcSql rewriting. Here we rewrite srcSql to correct the right reference 
	 * for object with schema name
	 */
	if (enable_schema_mapping())
		rewrite_object_refs((Node *)stmt->srcSql);

	/* We execute first parse_sub_analyze to get the correct pivot_src_sql targetlist */
	temp_src_query = parse_sub_analyze((Node *) stmt->srcSql, pstate, NULL,
										false,
										false);
	temp_src_targetlist = temp_src_query->targetList;

	/* Get pivot column str & value column str from parser result */
	pivot_colstr = ((String *) llast(((ColumnRef *)stmt->pivotCol)->fields))->sval;
	value_col = list_nth_node(ColumnRef, ((FuncCall *)((ResTarget *)stmt->aggFunc)->val)->args, 0);
	funcName = list_nth_node(String, ((FuncCall *)((ResTarget *)stmt->aggFunc)->val)->funcname, 0);
	value_colstr = list_nth_node(String, value_col->fields, ((List *)value_col->fields)->length - 1)->sval;

	/* Get the targetList of the src table */
	for (int i = 0; i < temp_src_targetlist->length; i++)
	{
		ResTarget 	*tempResTarget;
		ColumnDef	*tempColDef;
		TargetEntry	*tempEntry = list_nth_node(TargetEntry, temp_src_targetlist, i);

		char *colName = tempEntry->resname;

		if (strcasecmp(colName, pivot_colstr) == 0 || strcasecmp(colName, value_colstr) == 0)
			continue;
		/* prepare src_sql's targetList */
		tempResTarget = make_restarget_from_cstr_list(list_make1(makeString(colName)));

		new_src_sql_targetist = lappend(new_src_sql_targetist, tempResTarget);
		
		/* prepare pivot sql's alias_clause */
		tempColDef = makeColumnDef(colName,
								((Var *)tempEntry->expr)->vartype, 
								((Var *)tempEntry->expr)->vartypmod,
								((Var *)tempEntry->expr)->varcollid
								);
		
		new_pivot_aliaslist = lappend(new_pivot_aliaslist, tempColDef);
	}

   	/* pivot_src_sql: non-pivot column + pivot colunm+ agg(value_col)*/	
	new_src_sql_targetist = lappend(new_src_sql_targetist, make_restarget_from_cstr_list(stmt->pivotCol->fields));
	new_src_sql_targetist = lappend(new_src_sql_targetist, (ResTarget *)stmt->aggFunc);
	pivot_src_sql->targetList = copyObject(new_src_sql_targetist);

	/*
	 *  We need second round of parse_sub_analyze to get the output type of 
	 *  pivot aggregation function, and therefore we can create correct alias
	 *  column names and datatypes for wrapper/outer sql.
	 */
	((SelectStmt *)stmt->srcSql)->targetList = new_src_sql_targetist;
	
	/* complete src_sql's groupby */
	for (int i = 0; i < new_src_sql_targetist->length - 1; i++)
	{
		A_Const		*tempAConst = makeNode(A_Const);
		SortBy 		*tempSortby = makeNode(SortBy);
		tempAConst->val.ival.type = T_Integer;
		tempAConst->val.ival.ival = i+1;
		tempAConst->location = -1;

		tempSortby->node = (Node* )copyObject(tempAConst);
		tempSortby->sortby_dir = 0;
		tempSortby->sortby_nulls = 0;
		tempSortby->useOp = NIL;
		tempSortby->location = -1;

		src_sql_groupbylist = lappend(src_sql_groupbylist, tempAConst);
		src_sql_sortbylist = lappend(src_sql_sortbylist, tempSortby);
	}
	((SelectStmt *)stmt->srcSql)->groupClause = src_sql_groupbylist;
	((SelectStmt *)stmt->srcSql)->sortClause = src_sql_sortbylist;
	pivot_src_sql->groupClause = copyObject(src_sql_groupbylist);
	pivot_src_sql->sortClause = copyObject(src_sql_sortbylist);
	
	/* use the copy of the orgininal fromClause and withClause to prevent double analyzing fromClause */
	((SelectStmt *)stmt->srcSql)->fromClause = src_sql_fromClause_copy;
	((SelectStmt *)stmt->srcSql)->withClause = with_clause;

	/* we rewrite srcSql object refereces again because we used a new copy of fromClause */
	if (enable_schema_mapping())
		rewrite_object_refs((Node *)stmt->srcSql);

	/* transform src_sql and get the output datatype of that agg function */
	temp_src_query = parse_sub_analyze((Node *) stmt->srcSql, pstate, NULL,
									false,
									false);

	/* 
	 * complete pivot outer wrapper sql's alias_clause
	 * asClause: non-pivot columns + value columns) 
	 * we can get the output data type of the aggregation function for later pivot columns 
	 */
	temp_src_targetlist = temp_src_query->targetList;
	aggfunc_te = list_nth_node(TargetEntry, temp_src_targetlist, temp_src_targetlist->length - 1);

	/* Rewrite the fromClause in the outer select to have correct alias column name and datatype */
	wrapperSelect_RangeFunction = list_nth_node(RangeFunction, stmt->fromClause, 0);
	for(int i = 0; i < stmt->value_col_strlist->length; i++)
	{
		ColumnDef	*tempColDef;
		tempColDef = makeColumnDef(((String *) list_nth(stmt->value_col_strlist, i))->sval,
									((Aggref *)aggfunc_te->expr)->aggtype, 
									-1,
									((Aggref *)aggfunc_te->expr)->aggcollid
									);

		new_pivot_aliaslist = lappend(new_pivot_aliaslist, tempColDef);
	}

	wrapperSelect_RangeFunction->coldeflist = new_pivot_aliaslist;

	src_sql_rawstmt = makeNode(RawStmt);
	cat_sql_rawstmt = makeNode(RawStmt);

	src_sql_rawstmt->stmt = (Node *) pivot_src_sql;
	src_sql_rawstmt->stmt_location = 0;
	src_sql_rawstmt->stmt_len = 0;

	cat_sql_rawstmt->stmt = (Node *) stmt->catSql;
	cat_sql_rawstmt->stmt_location = 0;
	cat_sql_rawstmt->stmt_len = 0;

	/* get psql-text of src_sql and cat_sql */
	src_sql_query = parse_analyze_fixedparams((RawStmt *) copyObject(src_sql_rawstmt), 
												pstrdup(pstate->p_sourcetext), 
												NULL, 0, NULL);
	src_sql_string = pg_get_querydef(src_sql_query, true);

	cat_sql_query = parse_analyze_fixedparams((RawStmt *) copyObject(cat_sql_rawstmt), 
												pstrdup(pstate->p_sourcetext), 
												NULL, 0, NULL);
	cat_sql_string = pg_get_querydef(cat_sql_query, true);

	/* Store pivot information in FuncCall to live through parser analyzer */
	pivot_func = makeFuncCall(list_make2(makeString("sys"), makeString("bbf_pivot")), 
							  list_make3((Node *) makeStringConst(src_sql_string, -1),
										 (Node *) makeStringConst(cat_sql_string, -1),
										 (Node *) makeStringConst(pstrdup(funcName->sval), -1)
										 ),
							  COERCE_EXPLICIT_CALL, 
							  -1);
	wrapperSelect_RangeFunction->functions = list_make1(list_make2((Node *) pivot_func, NIL));
}

/*
 * Handle GROUP BY case for PERCENT clause transformation
 *
 * Creates a subquery to count distinct groups since PostgreSQL doesn't support
 * COUNT(DISTINCT col1, col2, ...) with multiple columns.
 *
 * Transforms the input statement to select only GROUP BY columns, then wraps it
 * in an outer COUNT(*) query to get the total number of distinct groups.
 *
 * Example: SELECT col1, col2 FROM table GROUP BY col1, col2 HAVING condition
 * Becomes: SELECT COUNT(*) FROM (SELECT col1, col2 FROM table GROUP BY col1, col2 HAVING condition) AS grouped_data
 */
static SelectStmt *
handle_group_by_percent_count(SelectStmt *groupbySelectStmt)
{
    /* For GROUP BY queries, we need to count the number of groups */
    SelectStmt        *outerCountStmt = makeNode(SelectStmt);
    RangeSubselect    *subselect      = makeNode(RangeSubselect);
    FuncCall          *countFunc;         /* COUNT function for total rows */
    ResTarget         *countTarget;       /* Target entry for COUNT result */
    ListCell          *lc;
    
    /* Keep only GROUP BY columns in target list */
    groupbySelectStmt->targetList = NIL;
    foreach(lc, groupbySelectStmt->groupClause)
    {
        ResTarget *rt = makeNode(ResTarget);
        rt->name = NULL;
        rt->indirection = NIL;
        rt->val = copyObject(lfirst(lc));
        rt->location = -1;
        groupbySelectStmt->targetList = lappend(groupbySelectStmt->targetList, rt);
    }
    
    /* Wrap in another COUNT(*) query */
    subselect->subquery = (Node *) groupbySelectStmt;
    subselect->alias = makeAlias("grouped_data", NIL);
    
    outerCountStmt->fromClause = list_make1(subselect);
    
    /* Create COUNT(*) for outer query */
    countFunc = makeNode(FuncCall);
    countFunc->funcname = list_make1(makeString("count"));
    countFunc->args = NIL;
    countFunc->agg_star = true;
    countFunc->agg_distinct = false;
    countFunc->location = -1;
    
    countTarget = makeNode(ResTarget);
    countTarget->name = NULL;
    countTarget->indirection = NIL;
    countTarget->val = (Node *) countFunc;
    countTarget->location = -1;
    
    outerCountStmt->targetList = list_make1(countTarget);
    
    return outerCountStmt;
}

/*
 * Common hook to transform TSQL unpivot and TOP N Percent
 */
static void
transform_tsql_select_statement(ParseState *pstate, SelectStmt *stmt)
{
	transform_percent_clause(pstate, stmt);
	transform_unpivot_clause(pstate, stmt);
}

/*
 * Transform T-SQL PERCENT clause in SELECT statements
 *
 * Converts "SELECT TOP N PERCENT ..." to "SELECT TOP CEIL((COUNT(*) * N) / 100) ..."
 * by replacing the limitCount with a calculated expression based on total row count.
 *
 * For GROUP BY queries, uses subquery approach to count distinct groups: 
 * SELECT COUNT(*) FROM (SELECT group_cols FROM table GROUP BY group_cols) AS grouped_data
 * Function : handle_group_by_percent_count(SelectStmt *groupbySelectStmt) 
 *
 * For regular queries, uses simple COUNT(*) from the table.
 */
static void 
transform_percent_clause(ParseState *pstate, SelectStmt *stmt)
{
    /* To create inner select count(*) from t for percent */
    SelectStmt    *totalCountSelectStmt; 
    
    /* Variables for building percentage calculation expression */
    SubLink       *countSublink;     /* Subquery link for wrap select COUNT(*).. */
    A_Expr        *mulExpr;          /* to multiply N*(select count(*)..) */
    A_Expr        *divExpr;          /* Division expression to divide by 100 */
    A_Const       *intConst;         /* Integer constant (100) */
    FuncCall      *ceilFunc;         /* CEIL function for rounding */
    
    /* Check whether TSQL and limit value present */
	if (sql_dialect != SQL_DIALECT_TSQL || stmt->limitCount == NULL)
        return;
    
    if (stmt->limitOption != LIMIT_OPTION_PERCENT)
        return;
    else
        stmt->limitOption = LIMIT_OPTION_COUNT;

    /* Add validation check for percentage value > 100 */
    if (IsA(stmt->limitCount, A_Const))
    {
        A_Const *const_val = (A_Const *) stmt->limitCount;
        if (const_val->val.ival.type == T_Integer)
        {
            int percent_val = const_val->val.ival.ival;
            if (percent_val > 100)
                ereport(ERROR,
                        (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
                        errmsg("Percent values must be between 0 and 100.")));
        }
        else if (const_val->val.fval.type == T_Float)
        {
            float8 percent_val = strtod(const_val->val.fval.fval, NULL);
            if (percent_val > 100.0)
                ereport(ERROR,
                        (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
                        errmsg("Percent values must be between 0 and 100.")));
        }
    }

    /* Make a deep copy of the statement for the COUNT query */
    totalCountSelectStmt = (SelectStmt *) copyObject(stmt);
    
    /* Clear limit, offset, and sorting from the copy */
    totalCountSelectStmt->limitCount = NULL;
    totalCountSelectStmt->limitOffset = NULL;
    totalCountSelectStmt->sortClause = NIL;
    
    /* 
    * Since group by with (count(*) in targetList) doesn't return single record 
    * Hence We will rewrite the totalCountSelectStmt query as - 
    * select count(*) from (select group_by_columns from t group by col1, col2, ...) as t
    * instead of (select count(*) from t)
    */
    if (stmt->groupClause != NIL)
    {
        totalCountSelectStmt = handle_group_by_percent_count(totalCountSelectStmt);
    }
    else
    {
        FuncCall      *countFunc;       /* COUNT function for total rows */
        ResTarget     *countTarget;     /* Target entry for COUNT result */

        /* Regular query without GROUP BY - use COUNT(*) */
        countFunc = makeNode(FuncCall);
        countFunc->funcname = list_make1(makeString("count"));
        countFunc->args = NIL;
        countFunc->agg_star = true;
        countFunc->agg_distinct = false;
        countFunc->location = -1;
        
        countTarget = makeNode(ResTarget);
        countTarget->name = NULL;
        countTarget->indirection = NIL;
        countTarget->val = (Node *) countFunc;
        countTarget->location = -1;
        
        totalCountSelectStmt->targetList = list_make1(countTarget);
    }
	
	/* Create subquery node to store transformed select count(*).. query */
	countSublink = makeNode(SubLink);
	countSublink->subLinkType = EXPR_SUBLINK;
	countSublink->subselect = (Node *) totalCountSelectStmt;
	countSublink->location = -1;
	
	/* Create multiplication: (COUNT(*) * limitCount) */
	mulExpr = makeNode(A_Expr);
	mulExpr->kind = AEXPR_OP;
	mulExpr->name = list_make1(makeString("*"));
	mulExpr->lexpr = (Node *) countSublink;
	mulExpr->rexpr = stmt->limitCount;
	mulExpr->location = -1;
	
	/* Create division: ((COUNT(*) * limitCount) / 100) */
	divExpr = makeNode(A_Expr);
	divExpr->kind = AEXPR_OP;
	divExpr->name = list_make1(makeString("/"));
	divExpr->lexpr = (Node *) mulExpr;
	
	/* Create A_Const for float 100.0 to ensure floating-point division */
	intConst = makeNode(A_Const);
	intConst->val.fval.type = T_Float;
	intConst->val.fval.fval = pstrdup("100.0");
	intConst->isnull = false;
	intConst->location = -1;
	
	divExpr->rexpr = (Node *) intConst;
	divExpr->location = -1;

	/* Create CEIL function call-  ceil (((COUNT(*) * limitCount) / 100))  */
    ceilFunc = makeNode(FuncCall);
    ceilFunc->funcname = list_make1(makeString("ceil"));
    ceilFunc->args = list_make1(divExpr);  // Add the division expression as argument
    ceilFunc->agg_star = false;
    ceilFunc->agg_distinct = false;
    ceilFunc->location = -1;

    /* Replace the original limitCount with CEIL function */
    stmt->limitCount = (Node *) ceilFunc;

}

/*
 * Transform tsql UNPIVOT clauses in SELECT statement's FROM clause
 *
 * pstate - current parser state
 * stmt - SelectStmt being transformed
 *
 * Note: 
 *   Called for every SELECT Stmt (because UNPIVOT can appear anywhere in the
 *   FROM clause) to find UNPIVOT nodes and perform required post processing.
 *   During parsing stage, each UNPIVOT clause was transformed to equivalent
 *   CROSS JOIN LATERAL node and wrapped as a List node with other metadata.
 *
 * Processing:
 *   1. DFS traversal of Join nodes in fromClause tree to find UNPIVOT List nodes
 *   2. Extract metadata and replace with transformed JoinExpr node
 *   3. Filter targetList for 'SELECT *' case to exclude UNPIVOT source columns
 *   4. Add IS NOT NULL checks for measure columns to WHERE clause
 * 
 * Supported Syntax for UNPIVOT:
 *     SELECT <TargetList> 
 *     FROM <table_ref> 
 *     UNPIVOT (
 *         <measure_col>            -- column to hold values
 *         FOR <dimension_col>      -- column to hold names
 *         IN (<col1>, ...)         -- souce columns to unpivot
 *     ) AS <unpivot_alias>
 *     [WHERE ...]
 *     [ORDER BY ...];
 */
static void 
transform_unpivot_clause(ParseState *pstate, SelectStmt *stmt)
{
    List *measure_cols;
    List *src_cols;
    bool has_unpivot;
    Node *where_clause;
    ListCell *lc;

    measure_cols = NIL;
    src_cols = NIL;
    has_unpivot = false;
    where_clause = stmt->whereClause;

    if (sql_dialect != SQL_DIALECT_TSQL)
        return;

    foreach(lc, stmt->fromClause)
        has_unpivot |= transform_unpivot_clause_recursive((Node **)&lc->ptr_value, 
                                                          &measure_cols, 
                                                          &src_cols);

    if (!has_unpivot)
        goto cleanup;

    /* Filter SELECT * to exclude UNPIVOT source columns */
    stmt->targetList = filter_star_targetlist_for_unpivot(pstate, stmt, &src_cols);

    if (measure_cols == NIL)
        return;

    /* Create IS NOT NULL where conditions for all collected columns */
    foreach(lc, measure_cols)
    {
        char *measure_col = strVal(lfirst(lc));
        ColumnRef *measure_ref;
        NullTest *null_test;

        /* Create IS NOT NULL condition */
        measure_ref = makeNode(ColumnRef);
        measure_ref->fields = list_make1(makeString(pstrdup(measure_col)));
        measure_ref->location = -1;

        null_test = makeNode(NullTest);
        null_test->arg = (Expr *)measure_ref;
        null_test->nulltesttype = IS_NOT_NULL;
        null_test->argisrow = false;
        null_test->location = -1;

        /* Add to WHERE clause */
        if (where_clause)
        {
            BoolExpr *bool_expr = makeNode(BoolExpr);
            bool_expr->boolop = AND_EXPR;
            bool_expr->args = list_make2(where_clause, null_test);
            bool_expr->location = -1;
            where_clause = (Node *)bool_expr;
        }
        else
        {
            where_clause = (Node *)null_test;
        }
    }
    stmt->whereClause = where_clause;

    cleanup:
    if (measure_cols)
        list_free_deep(measure_cols);
}

/*
 * Recursively find and process UNPIVOT list nodes in FROM clause tree.
 *
 * node_ptr - Current node being processed
 * measure_cols - List of measure columns for NULL handling
 * unpivot_src_cols - Source columns for SELECT * filtering
 *
 * Returns: true if UNPIVOT found and processed; else false
 * 
 * Note:
 *   1. Traverses down Join nodes in a DFS fashion to find and process
 *      UNPIVOT transformations.
 *   2. Extracts metadata from List and reassigns JoinExpr node to pointer.
 */
static bool 
transform_unpivot_clause_recursive(Node **node_ptr, List **measure_cols, List **unpivot_src_cols)
{
    JoinExpr *join;
    List *unpivot_info;
    char *measure_col;
    char *unpivot_alias;
    Node *transformed_node;
    List *cols;
    List *alias_cols_pair;
    bool found_unpivot;

    found_unpivot = false;

    if (node_ptr == NULL || *node_ptr == NULL)
        return false;

    if (IsA(*node_ptr, JoinExpr))
    {
        join = (JoinExpr *)*node_ptr;
        found_unpivot |= transform_unpivot_clause_recursive(&join->larg, measure_cols, unpivot_src_cols);
        found_unpivot |= transform_unpivot_clause_recursive(&join->rarg, measure_cols, unpivot_src_cols);
    }
    else if (IsA(*node_ptr, List))
    {
        unpivot_info = (List *)*node_ptr;
        if (unpivot_info != NULL &&
            list_length(unpivot_info) == 7 &&
            IsA(linitial(unpivot_info), String) &&
            strcmp(strVal(linitial(unpivot_info)), "UNPIVOT") == 0)
        {
            measure_col = strVal(list_nth(unpivot_info, UNPIVOT_MEASURE_COL_INDEX));
            unpivot_alias = strVal(list_nth(unpivot_info, UNPIVOT_ALIAS_INDEX));
            transformed_node = list_nth(unpivot_info, UNPIVOT_NODE_INDEX);

            /* Add this measure column to the list */
            *measure_cols = lappend(*measure_cols, makeString(measure_col));

            /* Get source columns */
            cols = (List *)list_nth(unpivot_info, 5);
            /* Create pair of (unpivot_alias, source_cols) */
            alias_cols_pair = list_make2(makeString(unpivot_alias), 
                                         copyObject(cols));
            if (*unpivot_src_cols == NIL)
                *unpivot_src_cols = list_make1(alias_cols_pair);
            else
                *unpivot_src_cols = lappend(*unpivot_src_cols, alias_cols_pair);

            /* Replace UNPIVOT info with transformed node */
            *node_ptr = transformed_node;
            found_unpivot = true;
            /* Recurse down unpivot join node to look for additional unpivots */
            transform_unpivot_clause_recursive(node_ptr, measure_cols, unpivot_src_cols);
        }
    }

    return found_unpivot;
}

/*
 * Process SELECT * for UNPIVOT queries by removing source columns.
 *
 * pstate - Parser state
 * stmt - Statement containing target list
 * source_cols - List of columns to exclude
 *
 * Returns: Filtered target list excluding unpivot source columns
 * Note: Only processes if target list contains * 
 */
static List *
filter_star_targetlist_for_unpivot(ParseState *pstate, SelectStmt *stmt, List **source_cols)
{
    Query *temp_query;
    List *result_targetlist;
    List *columns_to_filter;
    ListCell *lc;
    bool has_star;

    /* Return if no * in target list */
    if (stmt->targetList == NIL)
        return stmt->targetList;

    result_targetlist = NIL;
    columns_to_filter = NIL;
    has_star = false;

    /* Check for * patterns */
    foreach(lc, stmt->targetList)
    {
        Node *last;
        ColumnRef *cref;
        ResTarget *rt = (ResTarget *)lfirst(lc);

        if (!IsA(rt->val, ColumnRef))
            continue;

        cref = (ColumnRef *)rt->val;
        last = llast(cref->fields);

        /* 
         * Only process star expressions (table.* or *) for filtering out 
         * unpivot source columns from result targetlist.
         * Other targetlist items are left unmodified and processed normally
         */
        if (IsA(last, A_Star))
        {
            has_star = true;

            /* Build list of columns to filter based on star type */
            if (list_length(cref->fields) == 1)
            {
                /* For plain SELECT *, collect columns from all unpivots */
                ListCell *info_lc;
                foreach(info_lc, *source_cols)
                {
                    ListCell *col_lc;
                    List *info = (List *) lfirst(info_lc);
                    List *unpivot_col_list = (List *) lsecond(info);

                    /* Add each column to filter list */
                    foreach(col_lc, unpivot_col_list)
                        columns_to_filter = lappend(columns_to_filter, lfirst(col_lc));
                }
            }
            else if (list_length(cref->fields) == 2)
            {
                /* For alias.*, only filter if it's an unpivot alias */
                ListCell *info_lc;
                char *alias = strVal(linitial(cref->fields));
                bool found_match = false;

                /* Find matching unpivot alias */
                foreach(info_lc, *source_cols)
                {
                    List *info = (List *) lfirst(info_lc);

                    if (strcmp(alias, strVal(linitial(info))) == 0)
                    {
                        /* Found matching unpivot - collect its columns */
                        ListCell *col_lc;
                        List *unpivot_col_list = (List *) lsecond(info);

                        foreach(col_lc, unpivot_col_list)
                            columns_to_filter = lappend(columns_to_filter, lfirst(col_lc));

                        found_match = true;
                        break;
                    }
                }

                /* If not an unpivot alias, skip filtering */
                if (!found_match)
                    continue;
            }
        }
    }

    /* If no star or no columns to filter, return original target list */
    if (!has_star || columns_to_filter == NIL)
        return stmt->targetList;

    /* Analyze to expand * */
    temp_query = parse_sub_analyze((Node *)copyObject(stmt), 
                                   pstate, 
                                   NULL, 
                                   false, 
                                   false);

    /* Filter out source columns from TargetList */
    foreach(lc, temp_query->targetList)
    {
        TargetEntry *te;
        bool skip_column;
        ListCell *source_lc;
        String *source_col;

        te = (TargetEntry *)lfirst(lc);
        skip_column = false;

        /* Check if column should be excluded */
        foreach(source_lc, columns_to_filter)
        {
            source_col = (String *)lfirst(source_lc);
            if (strcmp(te->resname, strVal(source_col)) == 0) {
                skip_column = true;
                break;
            }
        }
        
        if (!skip_column)
        {
            /* Create new ResTarget for this column */
            ResTarget *rt = make_restarget_from_cstr_list(list_make1(makeString(te->resname)));
            result_targetlist = lappend(result_targetlist, rt);
        }
    }

    /* Free the temporary filter list */
    list_free(columns_to_filter);

    return result_targetlist;
}

static inline bool
is_integer_type(Oid type)
{
	return type == INT2OID || type == INT4OID || type == INT8OID;
}

static bool
lower_precision_than(Oid int_type1, Oid int_type2)
{
	Assert(is_integer_type(int_type1));
	Assert(is_integer_type(int_type2));

	switch (int_type1)
	{
		case INT2OID:
			return int_type2 == INT4OID || int_type2 == INT8OID;
		case INT4OID:
			return int_type2 == INT8OID;
		default:
			Assert(int_type1 == INT8OID);
			return false;
	}
}

static Node *
optimize_explicit_cast(ParseState *pstate, Node *node)
{
	if (sql_dialect != SQL_DIALECT_TSQL)
		return node;
	if (node == NULL)
		return NULL;

	if (IsA(node, FuncExpr) &&
		((FuncExpr *) node)->funcformat == COERCE_EXPLICIT_CAST)
	{
		Node *original_node = node;
		/*
		 * Record the integer result type with lowest precision during CAST
		 * process. If the original SQL casts a variable of integer type to a
		 * type with less precision, removing the CASE funcition will lead to
		 * different results. Initial value as highest precision integer type.
		 */
		Oid lowest_precision_type = INT8OID;
		/*
		 * Deal with nested CAST functions.
		 * For example: CAST((CAST col_int AS BIGINT) AS INT) => col_int
		 */
		do {
			FuncExpr *f = (FuncExpr *) node;

			if (!is_integer_type(f->funcresulttype))
				break;

			if (lower_precision_than(f->funcresulttype, lowest_precision_type))
				lowest_precision_type = f->funcresulttype;

			node = (Node *) linitial(f->args);

		} while (IsA(node, FuncExpr) &&
                 ((FuncExpr *) node)->funcformat == COERCE_EXPLICIT_CAST);

		/*
		 * Casting a integer variable to a type with higher precision is
		 * unnecessary. Optimizer will figure out the appropriate operator to
		 * calculate without loss of precision.
		 */
		if (IsA(node, Var) && is_integer_type(((Var *) node)->vartype) &&
			!lower_precision_than(lowest_precision_type,
								  ((Var *) node)->vartype))
			return node;
		else
			return original_node;
	}
	else if (IsA(node, BoolExpr))
	{
		BoolExpr *r = (BoolExpr *) node;
		ListCell *l;
		foreach (l, r->args)
		{
			Node *new_node = optimize_explicit_cast(pstate, (Node*)lfirst(l));
			if (lfirst(l) != new_node) lfirst(l) = new_node;
		}
	}
	else if (IsA(node, OpExpr))
	{
		OpExpr *opExpr = (OpExpr*) node;
		Node *first_old_arg, *fist_new_arg, *second_old_arg, *second_new_arg;
		Oid oprnamespace;
		char *opname;

		{
			Form_pg_operator optup;
			HeapTuple tp = SearchSysCache1(OPEROID,
										   ObjectIdGetDatum(opExpr->opno));

			if (!HeapTupleIsValid(tp))
				return node;

			optup = (Form_pg_operator) GETSTRUCT(tp);
			oprnamespace = optup->oprnamespace;
			opname = pstrdup(NameStr(optup->oprname));
			ReleaseSysCache(tp);
		}

		/*
		 * Only when the operators are built-in operators, we assume there must
		 * be appropriate operators for the arguments of new type after removing
		 * CAST functions. Don't do this optimization for user-defined operator.
		 */
		if (!IsCatalogNamespace(oprnamespace))
			return node;

		/*
		 * Only the following comparsion operators could make use of index after
		 * removing unnecessary CAST function, which are our targets.
		 */
		if (strlen(opname) == 1)
		{
			if (opname[0] != '=' && opname[0] != '<' && opname[0] != '>')
				return node;
		}
		else
		{
			if (strncmp(opname, ">=", 2) != 0 && strncmp(opname, "<=", 2) != 0)
				return node;
		}

		Assert(list_length(opExpr->args) == 2);
		first_old_arg = linitial(opExpr->args);
		fist_new_arg = optimize_explicit_cast(pstate, first_old_arg);

		second_old_arg = lsecond(opExpr->args);
		second_new_arg = optimize_explicit_cast(pstate, second_old_arg);

		/*
		 * Some of the old nodes have been optimized to new nodes. Make a new
		 * operator according to the new arguments.
		 */
		if (first_old_arg != fist_new_arg || second_old_arg != second_new_arg)
		{
			return (Node *)make_op(pstate, list_make1(makeString(opname)),
								   fist_new_arg, second_new_arg,
								   pstate->p_last_srf, -1);
		}
	}
	return node;
}

/*
 * Pltsql allows rolling back parent transaction/sub-transaction while executing
 * a procedure. The rollback will result into drop of all objects created in
 * parent transaction/sub-transaction including the procedure itself if it is
 * part of the active transaction. Also, PG will drop pg_stat entry for a
 * procedure as part of rollback if the procedure is created in the same
 * transaction. As a result, we can have a scenario where pg_stat entry for a
 * procedure becomes invalid by the time it ends due to rollback inside it.
 * This hook will validate if a pg_stat entry is valid before touching it.
 */
static void
is_function_pg_stat_valid(FunctionCallInfo fcinfo, PgStat_FunctionCallUsage *fcu, char prokind, bool finalize)
{
	/* stats not wanted */
	if (fcu->fs == NULL)
		return;

	/* check local hash entry if procedure or trigger */
	if ((prokind == PROKIND_PROCEDURE || CALLED_AS_TRIGGER(fcinfo))
	    && !lookup_pgstat_entry_in_cache(PGSTAT_KIND_FUNCTION,
										 MyDatabaseId,
										 fcinfo->flinfo->fn_oid))
	{
		return;
	}

	pgstat_end_function_usage(fcu, finalize);
}

static SortByNulls
unique_constraint_nulls_ordering(ConstrType constraint_type, SortByDir ordering)
{
	/*
	 * Ordering is only allowed when index has amcanorder = true (eg: btree)
	 * PRIMARY KEY and UNIQUE constraints currently only use btree indexes
	 * so we can be sure that setting nulls_order here is okay
	 */
	if (constraint_type == CONSTR_UNIQUE || constraint_type == CONSTR_PRIMARY)
	{
		switch (ordering)
		{
			case SORTBY_ASC:
			case SORTBY_DEFAULT:
				return SORTBY_NULLS_FIRST;
			case SORTBY_DESC:
				return SORTBY_NULLS_LAST;
			default:
				return SORTBY_NULLS_DEFAULT;
		}
	}

	return SORTBY_NULLS_DEFAULT;
}

/*
 * is_partitioned_table_reloptions_allowed
 * 	This function checks if the given reloptions are allowed or not for partitioned tables.
 * 	Returns true if allowed, false otherwise.
 * 
 * 	Only bbf_rel_create_date and bbf_original_rel_name reloptions
 * 	are allowed in TSQL dialect and while restoring babelfish database.
 */
static bool
is_partitioned_table_reloptions_allowed(Datum reloptions)
{
	if (sql_dialect == SQL_DIALECT_TSQL || babelfish_dump_restore)
	{
		List *options = untransformRelOptions(reloptions);
		ListCell *cell;

		foreach(cell, options)
		{
			DefElem  *defel = (DefElem *) lfirst(cell);

			if (pg_strcasecmp(defel->defname, ATTOPTION_BBF_TABLE_CREATE_DATE) != 0 &&
					pg_strcasecmp(defel->defname, ATTOPTION_BBF_ORIGINAL_TABLE_NAME) != 0)
				return false;

		}
	}
	return true;
}

static bool
is_babelfish_builtin_type(Oid typid)
{
	bool res = false;
	HeapTuple	tp;
	tp = SearchSysCache1(TYPEOID, ObjectIdGetDatum(typid));
	if (HeapTupleIsValid(tp))
	{
		Form_pg_type typtup = (Form_pg_type) GETSTRUCT(tp);
		res = (typtup->typnamespace == sys_schema_oid);
		ReleaseSysCache(tp);
	}
	return res;
}

/*
 * set_param_collation - sets the collation of the given parameter
 * 					   based on the sql dialect.
 *
 * 	@param param - parameter to set the collation for
 * 	@return - collation of the parameter
 */
static Oid
set_param_collation(Param *param)
{
	/*
	 * If sql_dialect is PG then we need to set DEFAULT_COLLATION_OID for any param
	 * to handle special cases such as checking foreign key when tupe is being inserted
	 * in the table through TDS endpoint.
	 */
	if (sql_dialect == SQL_DIALECT_PG && is_babelfish_builtin_type(param->paramtype))
	{
		return DEFAULT_COLLATION_OID;
	}
	else
	{
		return get_typcollation(param->paramtype);
	}
}

/*
 * default_collation_for_builtin_type - returns the default collation for the given
 * 									   builtin type.
 *
 * 	@param typ - given type (as type struct)
 * 	@return - default collation for the given builtin type based on dialect
 */
static Oid
default_collation_for_builtin_type(Type typ, bool handle_pg_type)
{
	Form_pg_type	typtup;
	Oid				oid = InvalidOid;

	typtup = (Form_pg_type) GETSTRUCT(typ);
	if (OidIsValid(typtup->typcollation) &&
		sql_dialect == SQL_DIALECT_TSQL &&
		(typtup->typnamespace == sys_schema_oid))
	{
		/*
		 * Always set CLUSTER_COLLATION_OID() for babelfish collatable types so that
		 * we can set collation according to database or server level later.
		 */
		oid = CLUSTER_COLLATION_OID();
	}
	else
	{
		oid = typtup->typcollation;
	}

	/*
	 * Special handling for PG datatypes such as TEXT because Babelfish does not define sys.TEXT.
	 * This is required as Babelfish currently does not handle collation of String Const node correctly.
	 * TODO: Fix the handling of the collation for String Const node.
	 * 
	 * When pltsql_psql_logical_babelfish_db_name is set, 
	 * return CLUSTER_COLLATION_OID() -- this API will handle whether to return babelfish server/database level
	 * collation or DEFAULT_COLLTAION_OID based on dialect for TEXT (e.g: string literals) as well
	 * Otherwise, during collation resolution in merge_collation_state, CLUSTER_COLLATION_OID() will return
	 * babelfish server/db level collation as pltsql_psql_logical_babelfish_db_name is set but current collation would
	 * be DEFAULT_COLLATION_OID which would throw collation conflict
	 */
	if ((handle_pg_type || pltsql_psql_logical_babelfish_db_name) && oid == DEFAULT_COLLATION_OID)
	{
		oid = CLUSTER_COLLATION_OID();
	}

	return oid;
}

/*
 * Postgres event triggers can call pg_event_trigger_ddl_commands
 * which in turn does a syscache lookup for the object that fired
 * the event trigger. If the event is create babelfish temp table
 * or table variable then the syscahe lookup will fail since ENR
 * sys table scan is only allowed when dialect is TSQL but when
 * executing pg_event_trigger_ddl_commands() dialect will be PSQL.
 * As a fix we will temporarily switch the dialect to TSQL when
 * doing a syscahe lookup inside pg_event_trigger_ddl_commands()
 */
static char*
pltsql_get_object_identity_event_trigger(ObjectAddress* address)
{
    char *identity = NULL;
    if (address->classId == RelationRelationId)
    {
        int save_nestlevel = 0;
        save_nestlevel = pltsql_new_guc_nest_level();
        PG_TRY();
        {
            set_config_option("babelfishpg_tsql.sql_dialect", "tsql",                                       
                GUC_CONTEXT_CONFIG,     \
                PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
            identity = getObjectIdentity(address,true);
        }
        PG_FINALLY();
        {
            pltsql_revert_guc(save_nestlevel);
        }
        PG_END_TRY();
    }
    else
    {
        identity = getObjectIdentity(address,true); 
    }
    return identity;
}

/*
 * Allows execution of GRANT/REVOKE statement if current_user is member of db_securityadmin
 * given that GRANT/REVOKE is being executed on current database's object. It is being
 * ensured that schema of given object(in GRANT/REVOKE statement) belongs to current database.  
 */
static void
handle_grantstmt_for_dbsecadmin(ObjectType objType, Oid objId, Oid ownerId,
								AclMode privileges, Oid *grantorId, AclMode *grantOptions)
{
	ObjectAddress	address;
	Oid				classid = InvalidOid;
	Oid				schema_oid = InvalidOid;

	/*
	 * Return if any of following condition is true
	 * 1. Not a TDS client
	 * 2. Not a TSQL dialect
	 * 3. Grantor is same as owner OR Grantor already has all the required privileges.
	 *    This means already the best grantor has been selected using select_best_grantor().
	 */
	if (!IS_TDS_CONN() ||
		sql_dialect != SQL_DIALECT_TSQL ||
		*grantorId == ownerId ||
		*grantOptions == ACL_GRANT_OPTION_FOR(privileges))
		return;

	switch(objType)
	{
		case OBJECT_TABLE:
		case OBJECT_COLUMN:
		case OBJECT_VIEW:
		case OBJECT_SEQUENCE:
			classid = RelationRelationId;
			break;
		case OBJECT_FUNCTION:
		case OBJECT_PROCEDURE:
			classid = ProcedureRelationId;
			break;
		case OBJECT_SCHEMA:
			classid = NamespaceRelationId;
			break;
		default:
			break;
	}

	if (!OidIsValid(classid))
		return;

	if (classid == NamespaceRelationId)
	{
		schema_oid = objId;
	}
	else
	{
		ObjectAddressSet(address, classid, objId);
		schema_oid = get_object_namespace(&address);
	}

	if (OidIsValid(schema_oid) && !isTempOrTempToastNamespace(schema_oid))
	{
		/*
		 * Don't allow if object's schema is not from current database OR
		 * it is a shared schema.
		 */
		if (!is_schema_from_db(schema_oid, get_cur_db_id()))
		{
			return;
		}
		else
		{
			/*
			 * Check if current user is member of db_securityadmin role.
			 * If so, then grant/revoke the requested privileges by overriding
			 * grantId with ownerId.
			 */
			if (is_member_of_role(GetUserId(),
								  get_db_securityadmin_oid(get_current_pltsql_db_name(), false)))
			{
				*grantorId = ownerId;
				*grantOptions = ACL_GRANT_OPTION_FOR(privileges);
				return;
			}
		}
	}
	return;
}


/*
 * Objects are always owned by current user in postgres but in babelfish
 * schema contained objects should be owned by the schema owner by default
 * Use this hook to pick schema owner as object owner during object creation
 */
static Oid
pltsql_get_object_owner(Oid namespaceId, Oid ownerId)
{
	HeapTuple          tuple;
	Form_pg_namespace  nsptup;
	const char         *logical_schema_name;

	Assert(OidIsValid(namespaceId));

	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN() || isTempOrTempToastNamespace(namespaceId))
		return ownerId;

	if (!OidIsValid(ownerId))
		ownerId = GetUserId();

	tuple = SearchSysCache1(NAMESPACEOID, ObjectIdGetDatum(namespaceId));

	if (!HeapTupleIsValid(tuple))
		ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_SCHEMA),
					 errmsg("schema with OID %u does not exist", namespaceId)));

	nsptup = (Form_pg_namespace) GETSTRUCT(tuple);

	logical_schema_name = get_logical_schema_name(NameStr(nsptup->nspname), true);

	if (logical_schema_name)
	{
		Oid		nsp_owner;
		char	*db_name = get_cur_db_name();
		char	*dbo_name = get_dbo_role_name(db_name);
		Oid		dbo_oid = get_role_oid(dbo_name, false);
		Oid		schema_db_id = get_dbid_from_physical_schema_name(NameStr(nsptup->nspname), false);

		/*
		 * babelfish issue special handing for dbo schema since it is
		 * owned by db_owner but the correct owner should have been dbo
		 */
		if (strcmp(logical_schema_name, "dbo") == 0)
			nsp_owner = dbo_oid;
		else
			nsp_owner = nsptup->nspowner;

		/*
		 * Object owner should not be same as schema owner
		 */
		if ((ownerId != nsp_owner) && (schema_db_id == get_cur_db_id()))
		{
			ownerId = nsp_owner;
		}

		pfree(db_name);
		pfree(dbo_name);
	}
	ReleaseSysCache(tuple);

	return ownerId;
}

/*
 * Check if the given namespace is inside the current active logical
 * database and if the current user is a member of db_ddladmin fixed
 * database role of the current active logical database
 */
static bool
is_bbf_db_ddladmin_operation(Oid namespaceId)
{
	char 	*nspname;
	Oid 	schema_db_id;
	Oid 	db_ddladmin;

	Assert(OidIsValid(namespaceId));

	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN() || isTempOrTempToastNamespace(namespaceId))
		return false;

	nspname = get_namespace_name(namespaceId);

	if (nspname == NULL)
		return false;

	schema_db_id = get_dbid_from_physical_schema_name(nspname, true);
	db_ddladmin = get_db_ddladmin_oid(get_current_pltsql_db_name(), false);

	pfree(nspname);

	if (OidIsValid(schema_db_id) && schema_db_id == get_cur_db_id() &&
		has_privs_of_role(GetUserId(), db_ddladmin))
		return true;

	return false;
}

static bool
allow_storing_init_privs(Oid objoid, Oid classoid, int objsubid)
{
	ObjectAddress			address;
	Oid						nspoid = InvalidOid;
	ObjectType				objtype;
	PltsqlInitPrivsOptions	init_privs_opt = ERROR_INIT_PRIVS;

	/*
	 * Check if it is create/upgrade script of babelfishpg_tsql extension
	 * Otherwise return true -- Allow storing.
	 */
	if (!(creating_extension &&
		OidIsValid(CurrentExtensionObject) &&
		CurrentExtensionObject == get_extension_oid("babelfishpg_tsql", true)))
		return true;

	/* 
	 * There are 3 category of handling
	 * 1. SAVE_INIT_PRIVS    : Check if it is objects created during CREATE extension and
	 *                         store initial privs for them. system, information_schema_tsql
	 *                         objects and pltsql language are the examples of it.
	 * 
	 * 2. DISCARD_INIT_PRIVS : If it is schema contained object within system created
	 *                         TSQL schema like master, msdb or tempdb OR user created schema,
	 *                         Do not store initial privileges for them.
	 * 
	 * 3. ERROR_INIT_PRIVS   : The default case when above 2 conditions doesn't match then error
	 *                         out. To avoid error please classify it between above 2 condtions. 
	 */
	ObjectAddressSet(address, classoid, objoid);
	objtype = get_object_type(classoid, objoid);
	if (objtype == OBJECT_SCHEMA)
	{
		nspoid = objoid;
	}
	else
	{
		nspoid = get_object_namespace(&address);
	}
	if (OidIsValid(nspoid)) /* Schema contained objects */
	{
		char *nspname = get_namespace_name(nspoid);
		if (nspname && is_shared_schema(nspname))
		{
			init_privs_opt = SAVE_INIT_PRIVS;
		}
		else if (nspname && get_logical_schema_name(nspname, true))
		{
			init_privs_opt = DISCARD_INIT_PRIVS;
		}
	}
	else /* Non-schema contained object */
	{
		switch (objtype)
		{
			case OBJECT_LANGUAGE:
				if (OidIsValid(objoid) &&
					objoid == get_language_oid("pltsql", true))
				{
					init_privs_opt = SAVE_INIT_PRIVS;
					break;
				}
				else
				{
					break;
				}
			case OBJECT_DATABASE:
				if (OidIsValid(objoid) &&
					objoid == MyDatabaseId)
				{
					init_privs_opt = DISCARD_INIT_PRIVS;
					break;
				}
				else
				{
					break;
				}
			default:
				break;
		}
	}

	switch (init_privs_opt)
	{
		case SAVE_INIT_PRIVS:
			return true;
			break;
		case DISCARD_INIT_PRIVS:
			return false;
			break;
		case ERROR_INIT_PRIVS:
			/*
			 * NOTE: Following error message mentions that upgrade script shouldn't
			 * be storing initial privileges BUT it is not the rigid ristriction.
			 * If it is required to add initial privileges for some objects like objects created
			 * during CREATE extension then please add an exception for them in above logic.
			 */
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("Initial privileges for given object %s can not be "
							"added during Babelfish upgrade.",
							getObjectDescription(&address, true))));
			return true;
	}
	return true;
}

/*
 * remove_db_name_in_schema - remove the db name and underscore at the beginning
 * 	of the given string. It is used to unmap schema name in error messages.
 *
 * 	@param object_name - char *
 *  @param object_type - char *, can be 'sch' or 'func'
 * 	@return - unmapped schema name char *
 */
static const char *
remove_db_name_in_schema(const char *object_name, const char *object_type)
{
	char		*cur_db_name;
	char		**splited_object_name;
	char		*schema_name = NULL;
	char		*mutable_name;
    size_t		db_name_len;
    size_t		prefix_len = 0;
	size_t		schema_name_len;

	mutable_name = pstrdup(object_name);
	splited_object_name = split_object_name(mutable_name);

	if (strcmp(object_type, "sch") == 0) {
		/* If input is 'sch_name' format, consider when there is only one part in splited_object_name */
		/* If there are two parts or more, then it’s a cross-db object name (db.sch_name) so we don’t need to deal with it */
		if (strlen(splited_object_name[2]) == 0 && strlen(splited_object_name[1]) == 0)
			schema_name = splited_object_name[3];
	} else if (strcmp(object_type, "func") == 0) {
		/* If input is 'func_name' format, consider when there is two parts in splited_object_name, like db1_sch.db1_func */
		if (strlen(splited_object_name[2]) > 0 && strlen(splited_object_name[1]) == 0)
			schema_name = splited_object_name[2];
	}

	if (schema_name)
	{
		cur_db_name = get_cur_db_name();
		db_name_len = strlen(cur_db_name);
		schema_name_len = strlen(schema_name);

		if (schema_name_len > db_name_len && strncmp(schema_name, cur_db_name, db_name_len) == 0 && schema_name[db_name_len] == '_') {
			/* Return the part after the prefix */
			prefix_len = db_name_len + 1;
		} 
		pfree(cur_db_name);
	} 
	
	pfree(mutable_name);
	for (int k = 0; k < 4; k++)
        pfree(splited_object_name[k]);
	pfree(splited_object_name);

	return (const char *)pstrdup(object_name + prefix_len);
}

/*
 * pltsql_exprTypmod -
 *  returns the type-specific modifier of the expression's result type,
 *  if it can be determined, else we return -1.
 */
static int32
pltsql_exprTypmod(Plan *plan, Node *expr)
{
	int32       result_typmod = -1;
	Oid         expr_type;

	if (expr == NULL || (sql_dialect != SQL_DIALECT_TSQL && !babelfish_dump_restore))
	{
		return -1;
	}

	expr_type = exprType(expr);

	if (!OidIsValid(expr_type))
		return -1;

	if (getBaseType(expr_type) == NUMERICOID)
	{
		bool        found_typmod;

		/*
		 * use get_numeric_typmod_from_exp function to get the typmod
 		 * from the expression node, when the expression type is numeric.
		 */ 
		result_typmod = resolve_numeric_typmod_from_exp(plan, expr, &found_typmod);
		if (!plan && !found_typmod)
			return -1;
	}
	else if ((*common_utility_plugin_ptr->is_tsql_smallmoney_datatype)(expr_type))
	{
		result_typmod = TSQL_SMALLMONEY_TYPMOD;
	}
	else if ((*common_utility_plugin_ptr->is_tsql_money_datatype)(expr_type))
	{
		result_typmod = TSQL_MONEY_TYPMOD;
	}
	return result_typmod;
}

/*
 * fetch_table_schema - Extract column metadata from a table for OPENXML processing
 *
 * This function retrieves column definitions from an existing table and transforms
 * them into RangeTableFuncCol nodes with appropriate XPath expressions. It handles
 * column name, type information, and creates expressions using tsql_openxml_get_colpattern function.
 * 
 * Parameters:
 *   relation - The table to extract schema information from
 *   flag - The OPENXML flag parameter that controls XML mapping behavior
 *
 * Returns:
 *   List of RangeTableFuncCol nodes representing the table's columns
 */
static List *
fetch_table_schema(RangeVar *relation, Node *flag)
{
	List *columns = NIL;
	
	if (relation != NULL)
	{
		Relation    rel;
		ScanKeyData skey[1];
		SysScanDesc scan;
		HeapTuple   tuple;
		Relation    attrel;
		
		/* Open the relation to get its schema */
		rel = relation_openrv(relation, AccessShareLock);
		
		if (rel == NULL)
		{
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_TABLE),
					 errmsg("table \"%s\" does not exist", 
							relation->relname)));
		}
		
		/* Open pg_attribute catalog */
		attrel = table_open(AttributeRelationId, AccessShareLock);
		
		/* Set up scan key for this relation */
		ScanKeyInit(&skey[0],
					Anum_pg_attribute_attrelid,
					BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(RelationGetRelid(rel)));
		
		scan = systable_beginscan(attrel, AttributeRelidNumIndexId, true,
								  NULL, 1, skey);
		
		/* Process each column */
		while (HeapTupleIsValid(tuple = systable_getnext(scan)))
		{
			Form_pg_attribute att = (Form_pg_attribute) GETSTRUCT(tuple);
			RangeTableFuncCol *fc;
			char *colname;
			ArrayType *attoptions;
			Datum datum;
			bool isnull;
			
			/* Skip dropped columns, system columns and identity columns */
			if (att->attisdropped || att->attnum <= 0 || att->attidentity)
				continue;
			
			/*
			 * Get the original column name from attoptions, falling back to
			 * attname when the option is absent. Keying the fallback off the
			 * option rather than off a NULL attoptions array matters: the
			 * engine stores a reserved attribute version on every column, so
			 * attoptions is never NULL and a column that has no
			 * bbf_original_name would otherwise leave colname NULL.
			 */
			colname = NULL;
			datum = heap_getattr(tuple, Anum_pg_attribute_attoptions,
								 RelationGetDescr(attrel), &isnull);

			if (!isnull)
			{
				attoptions = DatumGetArrayTypeP(datum);
				colname = get_value_by_name_from_array(attoptions, ATTOPTION_BBF_ORIGINAL_NAME);
			}

			if (colname == NULL)
				colname = pstrdup(NameStr(att->attname));

			/* Create a column definition */
			fc = makeNode(RangeTableFuncCol);
			fc->colname = pstrdup(colname);
			
			/* Create a TypeName node for the column type */
			fc->typeName = makeTypeNameFromOid(att->atttypid, att->atttypmod);
			
			/* Set the column expression to the generated XPath */
			fc->colexpr = (Node *) makeFuncCall(list_make2(makeString("sys"), makeString("tsql_openxml_get_colpattern")), list_make2(makeStringConst(colname, -1), flag), COERCE_EXPLICIT_CALL, -1);
			fc->coldefexpr = NULL;
			fc->location = -1;
			
			columns = lappend(columns, fc);
		}
		
		systable_endscan(scan);
		table_close(attrel, AccessShareLock);
		relation_close(rel, AccessShareLock);
	}

	return columns;
}

/*
 * pre_transform_openxml_columns - Transform OPENXML syntax to XMLTABLE-compatible format
 *
 * This hook function converts TSQL OPENXML syntax into PostgreSQL XMLTABLE format
 * by transforming the RangeTableFunc structure. It extracts the document handle
 * and flag from the namespaces list, creates a document expression using
 * tsql_openxml_get_xmldoc, and generates appropriate XPath column expressions
 * using tsql_openxml_get_colpattern for TSQL compatibility.
 */
static void
pre_transform_openxml_columns(ParseState *pstate, RangeTableFunc *rtf)
{
	Node       *tsql_docid_node;
	Node       *tsql_flag;
	RangeVar   *table_ref;
	ResTarget  *res = makeNode(ResTarget);

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	tsql_docid_node = rtf->docexpr;
	tsql_flag = linitial(rtf->namespaces);

	rtf->namespaces = NIL;
	rtf->docexpr = NULL;

	/* Storing doc_id in the rtf->namespaces field */
	res->name = pstrdup("openxml_doc_id");
	res->name_location = -1;
	res->indirection = NIL;
	res->val = tsql_docid_node;
	res->location = -1;
	rtf->namespaces = list_make1(res);

	/* 
	 * Set the document expression to retrieve the XML document using the document handle.
	 * This creates a function call to tsql_openxml_get_xmldoc which retrieves the  previously
	 * prepared XML document based on the document ID from sp_xml_preparedocument.
	 */
	rtf->docexpr = (Node *) makeFuncCall(list_make2(makeString("sys"), makeString("tsql_openxml_get_xmldoc")), list_make1(tsql_docid_node), COERCE_EXPLICIT_CALL, -1);

	if (rtf->columns != NIL)
	{
		Node  *first_col = linitial(rtf->columns);
		
		/* Check if we have exactly one column and it's a table reference */
		if (list_length(rtf->columns) == 1 && IsA(first_col, RangeVar))
		{
			table_ref = (RangeVar *) first_col;
			/* Fetch the table schema and generate column definitions with appropriate XPath expressions */
			rtf->columns = fetch_table_schema(table_ref, tsql_flag);
		}
		else
		{
			ListCell *lc;
			
			foreach(lc, rtf->columns)
			{
				RangeTableFuncCol *fc = (RangeTableFuncCol *) lfirst(lc);

				/* If no column expression is provided, generate one based on the flag */
				if(fc->colexpr == NULL && tsql_flag != NULL)
				{
					/* 
					 * To get original column name, utilize location of ColumnDef and query string. 
					 * For colexpr, we need orignal name of columns (no downcase or uppercase) 
					 */
					const char *column_name_start = pstate->p_sourcetext + fc->location;
					char	   *original_name = extract_identifier(column_name_start, NULL);

					if (original_name == NULL)
						original_name = fc->colname;
					/*
					 * Create an XPath expression for the column using tsql_openxml_get_colpattern.
					 * This builds a function call to generate the appropriate XPath pattern
					 * based on the column name and the OPENXML flag parameter
					 */
					fc->colexpr = (Node *) makeFuncCall(list_make2(makeString("sys"), makeString("tsql_openxml_get_colpattern")), list_make2(makeStringConst(original_name, -1), tsql_flag), COERCE_EXPLICIT_CALL, -1);
				}
			}
		}
	}
}

#ifdef USE_LIBXML
static void
openxml_set_namespaces(xmlXPathContext *xpathctx, PgXmlErrorContext *xmlerrcxt, char *doc_id_str)
{
	int	               doc_id;
	xmltype	              *ns_data;
	char	             **ns_names;
	char	             **ns_uris;
	int                    ns_count;

	/*
	 * We will reach here in only two cases, Either when using function XMLTable or OPENXML. 
	 * And since XMLTable syntax is not supported by ANTLR, single dialect check is enough
	 * to identify that this is for OPENXML.
	 */
	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	doc_id = pg_strtoint32(doc_id_str);
	get_xml_data_and_namespace_data(doc_id, NULL, &ns_data);
	if (ns_data == NULL)
		return;

	extract_namespaces_from_xml(ns_data, &ns_names, &ns_uris, &ns_count);

	/* register namespaces, if any */
	if (ns_count > 0)
	{
		for (int i = 0; i < ns_count; i++)
		{
			char	*ns_name;
			char	*ns_uri;

			if (ns_names[i] == NULL || ns_uris[i] == NULL)
				ereport(ERROR,
						(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
						 errmsg("neither namespace name nor URI may be null")));

			ns_name = ns_names[i];
			ns_uri = ns_uris[i];

			if (xmlXPathRegisterNs(xpathctx,
								   pg_xmlCharStrndup_wrapper(ns_name, strlen(ns_name)),
								   pg_xmlCharStrndup_wrapper(ns_uri, strlen(ns_uri))) != 0)
				xml_ereport(xmlerrcxt, ERROR, ERRCODE_DATA_EXCEPTION,
							"could not set XML namespace");
		}
	}
}
#endif

/*
 * pltsql_ExecUpdateResultTypeTL
 *
 * Update typmod of all the entries of a previously initialized tuple descriptor, 
 * using pltsql_exprTypmod when attribute type is NUMERIC, DECIMAL and any UDT on NUMERIC, DECIMAL.
 */
void
pltsql_ExecUpdateResultTypeTL(PlanState *planstate, TupleDesc desc)
{
	ListCell   *l;
	int         cur_resno = 1;
	List       *targetList;

	/*
	 * sanity checks
	 */
	if (sql_dialect != SQL_DIALECT_TSQL ||
		!PointerIsValid(desc) ||
		!PointerIsValid(planstate) ||
		!PointerIsValid(planstate->plan) ||
		!PointerIsValid(planstate->plan->targetlist))
		return;

	targetList = planstate->plan->targetlist;

	foreach(l, targetList)
	{
		TargetEntry *tle = lfirst(l);
		Form_pg_attribute attr = TupleDescAttr(desc, cur_resno - 1);

		if (attr->atttypid == NUMERICOID || getBaseType(attr->atttypid) == NUMERICOID)
		{
			attr->atttypmod = pltsql_exprTypmod(planstate->plan, (Node *) tle->expr);
		}

		cur_resno++;
	}
}

/* Check if current connection is a tds connection */
static bool
is_bbf_tds_connection(void)
{
	return IS_TDS_CONN();
}
static bool
pltsql_validateCachedPlanSearchPath(SPIPlanPtr plan)
{
	ListCell   *lc;

	foreach(lc, plan->plancache_list)
	{
		CachedPlanSource *plansource = (CachedPlanSource *) lfirst(lc);

		if (!SearchPathMatchesCurrentEnvironment(plansource->search_path))
			return false;
	}
	return true;
	
}

/*
 * get_domain_typmodin()
 *
 * Returns the oid of typmodin function for a given domain which is essentially
 * same as the oid of it's basetype's typmodin function. This is only used during
 * restore to handle domains like smallmoney/money and UDTs created on them.
 */
static Oid
get_domain_typmodin(Type typ)
{
	Oid 		typbasetype;
	Oid 		basetypeid;
	Oid 		typeoid;
	Oid			typmodin;
	HeapTuple	tup;

	typmodin = ((Form_pg_type) GETSTRUCT(typ))->typmodin;
	typeoid = ((Form_pg_type) GETSTRUCT(typ))->oid;
	typbasetype = ((Form_pg_type) GETSTRUCT(typ))->typbasetype;

	if (babelfish_dump_restore && !OidIsValid(typmodin) && OidIsValid(typbasetype))
	{
		basetypeid = getBaseType(typeoid);
		tup = SearchSysCache1(TYPEOID, ObjectIdGetDatum(basetypeid));
		if (!HeapTupleIsValid(tup)) /* should not happen */
			elog(ERROR, "cache lookup failed for type %u", basetypeid);
		typmodin = ((Form_pg_type) GETSTRUCT((Type)tup))->typmodin;
		ReleaseSysCache(tup);
	}
	return typmodin;
}

/*
 * Get the OID of a view from its rule
 *
 * This function looks up a rule in pg_rewrite and returns the OID of the
 * view that the rule belongs to (from the ev_class field).
 *
 * Parameters:
 * - ruleOid: OID of the rule
 * - pg_rewrite_rel: Open relation handle for pg_rewrite
 *
 * Returns:
 * - The OID of the view if found
 * - InvalidOid if the rule wasn't found or doesn't belong to a view
 */
static Oid
get_view_oid_from_rule(Oid ruleOid)
{
	ScanKeyData 	key[1];
	SysScanDesc 	scan;
	HeapTuple 		tuple;
	Relation 		pg_rewrite_rel;
	Form_pg_rewrite rule_form;
	Oid 			viewOid = InvalidOid;

	pg_rewrite_rel = table_open(RewriteRelationId, AccessShareLock);

	ScanKeyInit(&key[0],
				Anum_pg_rewrite_oid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(ruleOid));
				
	scan = systable_beginscan(pg_rewrite_rel, RewriteOidIndexId, true,
							NULL, 1, key);
							
	tuple = systable_getnext(scan);
	
	if (!HeapTupleIsValid(tuple))
	{
		elog(ERROR, "cache lookup failed for rule with OID %u", ruleOid);
	}
	rule_form = (Form_pg_rewrite) GETSTRUCT(tuple);
	viewOid = rule_form->ev_class;
	
	systable_endscan(scan);
	table_close(pg_rewrite_rel, AccessShareLock);
	return viewOid;
}

/*
 * Update a view's flags in its babelfish_view_def tuple
 *
 * Parameters:
 * - tuple: The view definition tuple
 * - rel: The relation descriptor for babelfish_view_def
 * - flags_to_set: Flags to set (OR with existing flags)
 * - flags_to_clear: Flags to clear (AND NOT with existing flags)
 * - update_validity: If true, update flag_validity as well
 *
 * Returns:
 * - The updated tuple (caller must free)
 * - NULL if the update failed
 */
static bool
update_bbf_view_flags(Oid viewOid, uint64 flags_to_set, uint64 flags_to_clear, bool update_validity)
{
	HeapTuple 	tuple, newtup;
	Relation 	brel;
	Datum 		values_datum, 
				validity_datum;
	uint64 		flag_values, 
				flag_validity;
	bool 		isnull;
	bool 		updated = false;

	Datum 		values[BBF_VIEW_DEF_NUM_COLS];
	bool 		nulls[BBF_VIEW_DEF_NUM_COLS];
	bool 		replaces[BBF_VIEW_DEF_NUM_COLS];
	
	brel = table_open(get_bbf_view_def_oid(), RowExclusiveLock);
	tuple = search_bbf_view_def(brel, viewOid);
	
	if (!HeapTupleIsValid(tuple))
	{
		table_close(brel, RowExclusiveLock);
		return false;
	}
		
	values_datum = heap_getattr(tuple, Anum_bbf_view_def_flag_values,
							RelationGetDescr(brel), &isnull);
	if (isnull)
	{
		heap_freetuple(tuple);
		table_close(brel, RowExclusiveLock);
		return false;
	}
		
	flag_values = DatumGetUInt64(values_datum);
	flag_values = (flag_values | flags_to_set) & ~flags_to_clear;
	
	validity_datum = heap_getattr(tuple, Anum_bbf_view_def_flag_validity,
							RelationGetDescr(brel), &isnull);
	flag_validity = DatumGetUInt64(validity_datum);

	if (update_validity)
		flag_validity = (flag_validity | flags_to_set) & ~flags_to_clear;
	
	memset(values, 0, sizeof(values));
	memset(nulls, false, sizeof(nulls));
	memset(replaces, false, sizeof(replaces));
	
	replaces[Anum_bbf_view_def_flag_values - 1] = true;
	values[Anum_bbf_view_def_flag_values - 1] = UInt64GetDatum(flag_values);
	
	if (update_validity)
	{
		replaces[Anum_bbf_view_def_flag_validity - 1] = true;
		values[Anum_bbf_view_def_flag_validity - 1] = UInt64GetDatum(flag_validity);
	}
	
	newtup = heap_modify_tuple(tuple, RelationGetDescr(brel),
							values, nulls, replaces);
							
	if (newtup)
	{
		CatalogTupleUpdate(brel, &tuple->t_self, newtup);
		heap_freetuple(newtup);
		updated = true;
	}
	
	heap_freetuple(tuple);
	table_close(brel, RowExclusiveLock);
	Assert(newtup);
	
	return updated;
}

/*
 * Check if a view is marked as broken in babelfish_view_def
 */
static bool
bbf_view_is_broken(Oid viewOid)
{
	HeapTuple 	tuple;
	Relation 	brel;
	bool 		is_broken = false;

	brel = table_open(get_bbf_view_def_oid(), RowExclusiveLock);
	tuple = search_bbf_view_def(brel, viewOid);

	if (HeapTupleIsValid(tuple))
	{
		bool 	isnull;
		Datum 	values_datum, 
				validity_datum;
		
		values_datum = heap_getattr(tuple, Anum_bbf_view_def_flag_values,
								RelationGetDescr(brel), &isnull);
		validity_datum = heap_getattr(tuple, Anum_bbf_view_def_flag_validity,
								RelationGetDescr(brel), &isnull);
								
		if (!isnull)
		{
			uint64 flag_values = DatumGetUInt64(values_datum);
			uint64 flag_validity = DatumGetUInt64(validity_datum);
			
			is_broken = ((flag_values & BBF_VIEW_DEF_FLAG_IS_BROKEN) != 0) &&
					((flag_validity & BBF_VIEW_DEF_FLAG_IS_BROKEN) != 0);
		}
		
		heap_freetuple(tuple);
	}
	table_close(brel, AccessShareLock);
	return is_broken;
}

/*
 * Get the definition text of a view from babelfish_view_def
 */
static char *
bbf_view_get_definition(Oid viewOid)
{
	HeapTuple 	tuple;
	Relation 	brel;
	char 		*definition = NULL;

	brel = table_open(get_bbf_view_def_oid(), AccessShareLock);	
	tuple = search_bbf_view_def(brel, viewOid);

	if (HeapTupleIsValid(tuple))
	{
		bool 	isnull;
		Datum 	def_datum;
		
		def_datum = heap_getattr(tuple, Anum_bbf_view_def_definition,
							RelationGetDescr(brel), &isnull);
							
		if (!isnull)
			definition = TextDatumGetCString(def_datum);
		
		heap_freetuple(tuple);
	}
	table_close(brel, AccessShareLock);
	return definition;
}

/*
 * Mark a view as broken or not broken in babelfish_view_def
 */
static bool
bbf_view_set_broken(Oid viewOid, bool mark_broken)
{
	Relation 	brel;
	HeapTuple 	tuple;
	Datum 		values_datum, 
				validity_datum;
	uint64 		flag_values, 
				flag_validity;
	bool 		isnull;
	bool 		is_weak_view;
	bool 		is_broken;
	bool 		updated = false;
	
	brel = table_open(get_bbf_view_def_oid(), AccessShareLock);
	tuple = search_bbf_view_def(brel, viewOid);
	
	if (!HeapTupleIsValid(tuple))
	{
		table_close(brel, AccessShareLock);
		return false;
	}
	values_datum = heap_getattr(tuple, Anum_bbf_view_def_flag_values,
							RelationGetDescr(brel), &isnull);
	if (isnull)
	{
		heap_freetuple(tuple);
		table_close(brel, AccessShareLock);
		return false;
	}
	
	validity_datum = heap_getattr(tuple, Anum_bbf_view_def_flag_validity,
							RelationGetDescr(brel), &isnull);
	
	flag_values = DatumGetUInt64(values_datum);
	flag_validity = DatumGetUInt64(validity_datum);
	
	/* Check if view is weak-bound */
	is_weak_view = (flag_values & BBF_VIEW_DEF_FLAG_IS_WEAK_VIEW) != 0 &&
				(flag_validity & BBF_VIEW_DEF_FLAG_IS_WEAK_VIEW) != 0;
	
	/* Cannot mark a strong-bound view as broken */
	if (mark_broken && !is_weak_view)
	{
		ereport(ERROR,
			(errcode(ERRCODE_DEPENDENT_OBJECTS_STILL_EXIST),
				errmsg("cannot mark schema-bound view as broken"),
				errdetail("View %s uses strong binding", get_rel_name(viewOid))));
	}
	
	/* Check if current broken status already matches requested status */
	is_broken = (flag_values & BBF_VIEW_DEF_FLAG_IS_BROKEN) != 0 &&
					(flag_validity & BBF_VIEW_DEF_FLAG_IS_BROKEN) != 0;
					
	if (is_broken == mark_broken)
	{
		heap_freetuple(tuple);
		table_close(brel, AccessShareLock);
		return false;
	}
	
	/* Update the flags */
	if (mark_broken)
		updated = update_bbf_view_flags(viewOid, BBF_VIEW_DEF_FLAG_IS_BROKEN, 0, true);
	else
		updated = update_bbf_view_flags(viewOid, 0, BBF_VIEW_DEF_FLAG_IS_BROKEN, true);
	
	heap_freetuple(tuple);
	table_close(brel, AccessShareLock);
	return updated;
}

/*
 * Checks if a view is a dummy view created during object drop processing
 *
 * A dummy view has a specific structure:
 * - SELECT command type
 * - Empty FROM clause (no tables referenced)
 * - No WHERE clause
 * - Target list contains only constants
 *
 * Parameters:
 * - viewOid: OID of the view to check
 *
 * Returns:
 * - true if the view is a dummy view, false otherwise
 */
static bool
is_dummy_view(Oid viewOid)
{
	Relation 	viewRel;
	Query 		*viewQuery = NULL;
	bool 		is_dummy = false;
	ListCell 	*lc;

	viewRel = relation_open(viewOid, AccessShareLock);
	viewQuery = get_view_query(viewRel);

	if (viewQuery->commandType == CMD_SELECT &&
			viewQuery->jointree &&
			list_length(viewQuery->jointree->fromlist) == 0)
	{
		is_dummy = true;	
		foreach(lc, viewQuery->targetList)
		{
			TargetEntry *te = (TargetEntry *) lfirst(lc);
			if (te->resjunk || !IsA(te->expr, Const) || !((Const *) (te->expr))->constisnull)
			{
				is_dummy = false;
				break;
			}
		}
	}
	relation_close(viewRel, AccessShareLock);
	return is_dummy;
}

/*
 * Repair a broken view and all views it depend on
 *
 * This function repairs a view that has become broken due to underlying objects
 * being dropped and recreated. It works by:
 * 1. Retrieving the original view definition from babelfish_view_def
 * 2. Parsing and analyzing this definition to create a new query tree
 * 3. Recursively repairing any views that this view depends on
 * 4. Updating the view's rule in pg_rewrite with the new query tree
 *
 * Parameters:
 * - viewOid: OID of the view to repair
 * - visitedViews: List of view OIDs already visited (to prevent infinite recursion)
 *
 * Returns:
 * - true if the view was successfully repaired, false otherwise
 */
static bool
repair_broken_view_recursive(Oid viewOid, List *visitedViews)
{
	int16 			logical_dbid;
	List 			*parsetree_list;
	RawStmt 		*rawstmt;
	ViewStmt 		*viewStmt;
	Query 			*query = NULL;
	Query 			*currentQuery = NULL;
	bool 			repaired = false;
	bool 			snapshot_registered = false;
	char 			*schema_name = NULL; 
	char 			*viewdef = NULL;
	char 			*orig_db_name;
	List 			*referenced_views = NIL;
	ListCell 		*lc, 
					*lc1;
	RangeVar 		*rangevar;
	ObjectAddress 	address;
	Relation 		viewRel;
	ANTLR_result 	result;
	PLtsql_stmt_execsql *stmt_sql = NULL;

	/* Check if we've already visited this view to avoid infinite recursion */
	if (list_member_oid(visitedViews, viewOid))
		return true;

	visitedViews = lappend_oid(visitedViews, viewOid);
    
	/* Check if the view is a dummy view and do repair */
	if (is_dummy_view(viewOid) && bbf_view_is_broken(viewOid))
	{	
		if (!ActiveSnapshotSet())
		{
			PushActiveSnapshot(GetTransactionSnapshot());
			snapshot_registered = true;
		}
		viewdef = bbf_view_get_definition(viewOid);
		
		/* This should never happen */
		if (viewdef == NULL)
		{
			ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
					errmsg("view with OID %u does not have a definition in babelfish_view_def", viewOid)));
		}

		/* We require view definition to be parsed by antlr parser first because it
		 * may happen that this definition may contain "WITH SCHEMABINDING" clause which is not 
		 * supported in bison parser. The antlr parser processes this clause correctly (by ignoring it), 
		 * allowing us to avoid syntax errors when parsing T-SQL view definitions 
		 */
		result = antlr_parser_cpp(viewdef);

		if(!(result.success && pltsql_parse_result && pltsql_parse_result->body))
		{
			ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
					errmsg("could not parse view definition for view OID %u", viewOid)));
		}

		/* Extract the SQL statement from the ANTLR parser result */
		foreach(lc1, pltsql_parse_result->body)
		{
			PLtsql_stmt *s = (PLtsql_stmt *) lfirst(lc1);
			if (s->cmd_type == PLTSQL_STMT_EXECSQL)
			{
				stmt_sql = (PLtsql_stmt_execsql *) s;
				break;
			}
		}
		if (stmt_sql && stmt_sql->sqlstmt)
		{
			/* Use the rewritten SQL statement from ANTLR to parse */
			parsetree_list = raw_parser(stmt_sql->sqlstmt->query, RAW_PARSE_DEFAULT);
		}
		else
		{
			ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
					errmsg("could not find SQL statement in view definition for view OID %u", viewOid)));
		}

		rawstmt = (RawStmt *) linitial(parsetree_list);
		viewStmt = (ViewStmt *) rawstmt->stmt;
		if (viewStmt->query == NULL)
		{
			ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
					errmsg("view definition for view OID %u does not contain a select query", viewOid)));
		}

		orig_db_name = get_cur_db_name();
		PG_TRY();
		{
			Oid 	schema_id;
			schema_id = get_rel_namespace(viewOid);
			schema_name = get_namespace_name(schema_id);
			logical_dbid = get_dbid_from_physical_schema_name(schema_name, true);
			set_cur_user_db_and_path(get_db_name(logical_dbid), true, false);
			
			/* Transform the query into a Query structure */
			rawstmt = makeNode(RawStmt);
			rawstmt->stmt = viewStmt->query;
			rawstmt->stmt_location = -1;
			rawstmt->stmt_len = 0;
			
			query = parse_analyze_fixedparams(rawstmt, stmt_sql->sqlstmt->query, NULL, 0, NULL);
		}
		PG_FINALLY();
		{
			set_cur_user_db_and_path(orig_db_name, true, false);
			pfree(orig_db_name);
		}
		PG_END_TRY();
		
		if (query!= NULL && query->commandType == CMD_SELECT)
		{
			rangevar = copyObject(viewStmt->view);
			rangevar->schemaname = schema_name;
			address = bbf_define_virtual_relation(rangevar, query->targetList, true, viewStmt->options, query);

			if (OidIsValid(address.objectId))
			{
				/* Unset broken flag as the view is now repaired in babelfish_view_def */
				repaired = bbf_view_set_broken(viewOid, false);
			}	
		}
		else
			repaired = false; 
		pfree(viewdef);
		if (snapshot_registered)
			PopActiveSnapshot();
	}
	viewRel = relation_open(viewOid, AccessShareLock);

	currentQuery = get_view_query(viewRel);
	if (currentQuery)
	{
		find_all_view_references((Node *) currentQuery, &referenced_views);

		foreach(lc, referenced_views)
		{
			Oid referenced_view_oid = lfirst_oid(lc);
			/* This will detect circular dependencies and repair broken views */
			if (repair_broken_view_recursive(referenced_view_oid, visitedViews))
				repaired = true;
		}
	}
	relation_close(viewRel, AccessShareLock);

	if (repaired)
		CommandCounterIncrement();
	return repaired;
}

/*
 * View repair hook implementation
 *
 * This function is called during query rewrite when a view is accessed.
 * It checks if any views in the query needs repair (have dummy query trees) and repairs them
 * using the original definition stored in babelfish_view_def.
 *
 * The hook works by:
 * 1. Finding all views referenced in the query, including those in subqueries and sublinks
 * 2. Attempting to repair each view by calling repair_broken_view_recursive
 * 3. Returning true if any views were repaired, false otherwise
 *
 * Parameters:
 * - parsetree: The query tree being processed
 *
 * Returns:
 * - true if any views were repaired, false otherwise
 */
static bool
repair_broken_views(Query *parsetree)
{
	ListCell 	*lc;
	List 		*visitedViews = NIL;
	List 		*view_oids = NIL;
	bool 		repaired = false;
	
	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN())
		return false;

	/* Find all views referenced in the query, including those in subqueries and sublinks */
	find_all_view_references((Node *)parsetree, &view_oids);

	foreach(lc, view_oids)
	{
		if (repair_broken_view_recursive(lfirst_oid(lc), visitedViews))
			repaired = true;
	}
	return repaired;
}

/*
 * create_dummy_view_query
 *
 * Create a dummy Query node that returns NULL values for all columns
 * in the specified relation. This is used to create placeholder views
 * when an underlying table, view or function is dropped.
 *
 * Parameters:
 *   viewOid - OID of the view for which to create a dummy query
 *
 * Returns:
 *   A Query node with NULL constants for each column of the original view
 */
static Query *
create_dummy_view_query_for_broken_view(Oid viewOid)
{
	Relation 	viewRel;
	TupleDesc 	tupdesc;
	Query 		*dummyQuery;
	List 		*targetList = NIL;
	int 		i;
	FuncExpr	*funcExpr;
	OpExpr 		*opExpr;
	Oid 		funcoid;
	Oid 		opoid;
	Const 		*constExpr;
	List 		*opname;
	List 		*funcname;
	
	viewRel = relation_open(viewOid, AccessShareLock);
	tupdesc = RelationGetDescr(viewRel);

	/* Create a dummy Query node that returns NULL values for all columns */
	dummyQuery = makeNode(Query);
	dummyQuery->commandType = CMD_SELECT;
	dummyQuery->querySource = QSRC_ORIGINAL;
	dummyQuery->canSetTag = true;
	/* empty jointree */
	dummyQuery->jointree = makeNode(FromExpr);
	
	/* Build target list with NULL constants for each column */
	for (i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		TargetEntry *te;
		Const *nullconst;

		/* Create a NULL constant of the appropriate type */
		nullconst = makeNullConst(
			att->atttypid,
			att->atttypmod,
			att->attcollation);

		/* Create a target entry with the original column name */
		te = makeTargetEntry((Expr *) nullconst,
							i + 1,
							pstrdup(NameStr(att->attname)),
							false);
							
		targetList = lappend(targetList, te);
	}
	dummyQuery->targetList = targetList;

	/* This WHERE clause serves as an additional safety mechanism to ensure
	 * broken views fail explicitly even if user somehow bypass the primary
	 * view repair mechanism. While the view repair process should typically
	 * fail earlier, this acts as extra check against accessing broken views. 
	 */

	funcname = list_make2(makeString("sys"), makeString("babelfish_broken_view_function"));
	funcoid = LookupFuncName(funcname, 0, NULL, false);
	if (OidIsValid(funcoid))
	{
		/* Create a function expression */
		funcExpr =	makeFuncExpr(funcoid,
								 INT4OID,
								 NIL,
								 InvalidOid,
								 InvalidOid,
								 COERCE_EXPLICIT_CALL);
		
		/* Create a constant for "1" */
		constExpr = makeConst(INT4OID,
							  -1,
							  InvalidOid,
							  sizeof(int32),
							  Int32GetDatum(1),
							  false,
							  true);
							
		opname = list_make1(makeString("="));
		opoid = LookupOperName(NULL, opname, INT4OID, INT4OID, false, -1);
		list_free_deep(opname);
		opname = NIL;
		
		/* Create operator expression for func() = 1 */
		if (OidIsValid(opoid))
		{
			opExpr = makeNode(OpExpr);
			opExpr->opno = opoid;
			opExpr->opfuncid = get_opcode(opoid);
			opExpr->opresulttype = BOOLOID;
			opExpr->opretset = false;
			opExpr->opcollid = InvalidOid;
			opExpr->inputcollid = InvalidOid;
			opExpr->args = list_make2(funcExpr, constExpr);
			
			/* Adding WHERE clause to the dummy query */
			dummyQuery->jointree->quals = (Node *) opExpr;
		}
	}
	relation_close(viewRel, AccessShareLock);
	
	return dummyQuery;
}

/*
 * Handle view dependencies during object drop or alter operations.
 * This function manages the behavior of dependent views when their referenced objects
 * (tables, views, functions) are being dropped or altered.
 *
 * The function implements different behaviors based on the operation type:
 *
 * For DROP operations:
 * - Identifies all views that directly depend on the dropped object
 * - For weak views: marks them as broken and creates dummy view definitions
 * - For strong views: the drop will be prevented through postgresql
 *
 * For ALTER VIEW operations (DROP + CREATE):
 * - converts all dependent views to weak binding and marks them broken when 
 * babelfishpg_tsql.weak_view_binding is enabled
 *
 * View Binding Modes:
 * - Strong binding (WITH SCHEMABINDING): Views have strict dependencies, prevent drops
 * - Weak binding: Views can become "broken" when references are dropped, allowing
 *   the operation to proceed while maintaining view metadata for potential repair
 *
 * Broken Views:
 * When a view is marked as broken, a dummy query is created that returns NULL values
 * for all columns, maintaining the view's structure while indicating the dependency
 * failure. These views can potentially be repaired later if the dependencies are restored.
 *
 * Parameters:
 * - droppedObject: ObjectAddress of the object being dropped/altered
 * - depRel: Open relation handle for pg_depend
 * - stmt: ViewStmt for ALTER VIEW operations, NULL for DROP operations
 *
 * Returns:
 * - true: Operation can proceed (dependencies handled appropriately)
 * - false: Should not occur with current logic (kept for compatibility)
 *
 * Note: This function only operates in T-SQL dialect with TDS connections.
 * For other dialects, it returns false immediately without processing.
 */

bool
handle_bbf_view_binding_on_object_drop(const ObjectAddress *droppedObject, bool is_alter_view)
{
	ScanKeyData 	key[3];
	SysScanDesc 	scan;
	HeapTuple 		tup;
	Relation 		depRel;
	List 			*processed_views = NIL;
	Oid 			viewOid = InvalidOid;
	bool 			is_weak_view = false;
	bool 			processed = true;
	bool 			updated;
	int				nkeys = 2;
	
	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN())
		return false;
	
	depRel = table_open(DependRelationId, AccessShareLock);
	
	ScanKeyInit(&key[0],
				Anum_pg_depend_refclassid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(droppedObject->classId));
	ScanKeyInit(&key[1],
				Anum_pg_depend_refobjid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(droppedObject->objectId));
	if (droppedObject->objectSubId)
	{
		ScanKeyInit(&key[2],
					Anum_pg_depend_refobjsubid,
					BTEqualStrategyNumber, F_INT4EQ,
					Int32GetDatum(droppedObject->objectSubId));
		nkeys = 3;
	}
	scan = systable_beginscan(depRel, DependReferenceIndexId, true,
								NULL, nkeys, key);
	
	/* Loop over all the direct dependents */
	while ((tup = systable_getnext(scan)) != NULL)
	{
		Form_pg_depend depform = (Form_pg_depend) GETSTRUCT(tup);
		
		/* Only handle entries for pg_rewrite rules with NORMAL dependency */
		if (depform->classid != RewriteRelationId || depform->deptype != DEPENDENCY_NORMAL)
			continue;
		
		viewOid = get_view_oid_from_rule(depform->objid);
		
		if (OidIsValid(viewOid) && !list_member_oid(processed_views, viewOid))
		{
			processed_views = lappend_oid(processed_views, viewOid);
			
			/* DROP operation: if dependent is weak view, mark broken */
			is_weak_view = false;
			if (check_is_tsql_view(viewOid, &is_weak_view) && is_weak_view)
			{
				/* Mark view as broken */
				updated = bbf_view_set_broken(viewOid, true);
				
				/* If the view was successfully marked as broken, create a dummy query */
				if (updated)
				{
					Query *dummyQuery = create_dummy_view_query_for_broken_view(viewOid);
					StoreViewQuery(viewOid, dummyQuery, true);
				}
				CommandCounterIncrement();
			}
			else if (is_alter_view && pltsql_weak_view_binding)
			{
				/* ALTER operation: mark weak & broken */
				update_bbf_view_flags(viewOid, BBF_VIEW_DEF_FLAG_IS_WEAK_VIEW, 0, true);
				CommandCounterIncrement();
				
				updated = bbf_view_set_broken(viewOid, true);
				
				/* If the view was successfully marked as broken, create a dummy query */
				if (updated)
				{
					Query *dummyQuery = create_dummy_view_query_for_broken_view(viewOid);
					StoreViewQuery(viewOid, dummyQuery, true);
				}
			}
			else
			{
				processed = false;
				break;
			}
		}
	}
	systable_endscan(scan);
	table_close(depRel, AccessShareLock);
	list_free(processed_views);
	CommandCounterIncrement();	
	return processed;
}

/*
 * Check if a schema-bound view references any non-schema-bound views
 *
 * This function is called during view creation to enforce the SQL Server rule
 * that schema-bound views cannot reference non-schema-bound views. It finds
 * all views referenced in the query (including those in subqueries and sublinks)
 * and checks if any of them are weak (non-schema-bound) views.
 *
 * The function works by:
 * 1. Finding all views referenced in the query
 * 2. Checking each view to see if it's a weak view
 * 3. Throwing an error if any weak views are found
 *
 * Parameters:
 * - viewParse: The query tree for the view being created
 *
 * Returns:
 * - true if no weak view dependencies are found
 * - false if weak view dependencies are found (after throwing an error)
 */
bool
check_view_binding_dependencies(Query *viewParse)
{
	List 		*referenced_views = NIL;
	ListCell 	*lc;
	bool	 	is_strong_view = get_is_schemabinding_view();

	if(sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN())
		return true;

	if (pltsql_weak_view_binding && !is_strong_view)
		return true;

	/* Find all view referenced in the query, including those in subqueries*/
	find_all_view_references((Node *) viewParse, &referenced_views);
	
	foreach(lc, referenced_views)
	{
		Oid 	viewOid = lfirst_oid(lc);
		bool 	is_weak_view = false;
		
		/* check if view is weakly schema bound */
		if (check_is_tsql_view(viewOid, &is_weak_view) && is_weak_view)
		{
			/* Found a weak view dependency - this is not allowed for schema-bound views */				
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					errmsg("cannot create schema-bound view that references a non-schema-bound view"),
					errdetail("Schema-bound views cannot reference non-schema-bound views.")));
			return false;
		}
	}
	list_free(referenced_views);
	return true;
}

/*
 * Find all view references in a query, including those in subqueries and sublinks
 */
typedef struct
{
	List	**view_oids;
} find_view_dependencies_context;

static bool
find_view_references_walker(Node *node, find_view_dependencies_context *context)
{
	if (node == NULL)
		return false;
	
	if (IsA(node, RangeTblEntry))
	{
		RangeTblEntry *rte = (RangeTblEntry *) node;
		
		/* Check for views in regular relations */
		if (rte->rtekind == RTE_RELATION && get_rel_relkind(rte->relid) == RELKIND_VIEW)
		{
			if (!list_member_oid(*(context->view_oids), rte->relid))
				*(context->view_oids) = lappend_oid(*(context->view_oids), rte->relid);
		}

		if (rte->rtekind == RTE_SUBQUERY && rte->subquery)
		{
			if (find_view_references_walker((Node *)rte->subquery, context))
				return true;
		}
		/* We've handled the RangeTblEntry, so don't pass it to expression_tree_walker */
		return false;
	}
	
	if (IsA(node, Query))
	{
		return query_tree_walker((Query *) node, 
								find_view_references_walker,
								(void *) context,
								QTW_EXAMINE_RTES_BEFORE);
	}
	return expression_tree_walker(node, find_view_references_walker,
								  (void *) context);
}

/*
 * Find all view references in a query tree
 *
 * This function identifies all views that are referenced in the given query,
 * including those in subqueries and sublinks (like EXISTS clauses).
 *
 * Parameters:
 * - node: The query tree or expression to search for view references
 * - view_oids: Pointer to a list where view OIDs will be collected
 */
void
find_all_view_references(Node *node, List **view_oids)
{
	find_view_dependencies_context context;
	context.view_oids = view_oids;

	query_or_expression_tree_walker(node,
									find_view_references_walker,
									(void *) &context,
									QTW_EXAMINE_RTES_BEFORE);
}

/*
 * For find_object_in_enr_hook
 *
 * Returns the ENR in which the given object (denoted by its catalog oid and object id)
 * exists. If a queryEnv is given, only check ENRs within that queryEnv.
 * Based on the catalog we are searching the object in, the search criteria changes.
 */
static EphemeralNamedRelation
find_object_in_enr(Oid catalog_oid, Oid object_id, QueryEnvironment *qe)
{
	QueryEnvironment 		*queryEnv = (qe ? qe : currentQueryEnv);
	ListCell         		*curlc;
	EphemeralNamedRelation	enr;

	while (queryEnv)
	{
		switch (catalog_oid) {
			case RelationRelationId:
				{
					if ((enr = get_ENR_withoid(queryEnv, object_id, ENR_TSQL_TEMP, false)))
						return enr;
					break;
				}
			case TypeRelationId:
				{
					foreach(curlc, queryEnv->namedRelList) {
						EphemeralNamedRelation tmp_enr;
						ListCell *type_lc;

						tmp_enr = (EphemeralNamedRelation) lfirst(curlc);
						if (tmp_enr->md.enrtype != ENR_TSQL_TEMP)
							continue;

						foreach(type_lc, tmp_enr->md.cattups[ENR_CATTUP_TYPE])
						{
							Form_pg_type tup = ((Form_pg_type)GETSTRUCT((HeapTuple)lfirst(type_lc)));
							if (tup->oid == object_id)
								return tmp_enr;
						}
						foreach(type_lc, tmp_enr->md.cattups[ENR_CATTUP_ARRAYTYPE])
						{
							Form_pg_type tup = ((Form_pg_type)GETSTRUCT((HeapTuple)lfirst(type_lc)));
							if (tup->oid == object_id)
								return tmp_enr;
						}
					}
					break;
				}
			case ConstraintRelationId:
				{
					foreach(curlc, queryEnv->namedRelList) {
						EphemeralNamedRelation tmp_enr;
						ListCell *cons_lc;

						tmp_enr = (EphemeralNamedRelation) lfirst(curlc);
						if (tmp_enr->md.enrtype != ENR_TSQL_TEMP)
							continue;

						foreach(cons_lc, tmp_enr->md.cattups[ENR_CATTUP_CONSTRAINT])
						{
							Form_pg_constraint tup = ((Form_pg_constraint)GETSTRUCT((HeapTuple)lfirst(cons_lc)));
							if (tup->oid == object_id)
								return tmp_enr;
						}
					}
					break;
				}
			case AttrDefaultRelationId:
				{
					foreach(curlc, queryEnv->namedRelList) {
						EphemeralNamedRelation tmp_enr;
						ListCell *attrdef_lc;

						tmp_enr = (EphemeralNamedRelation) lfirst(curlc);
						if (tmp_enr->md.enrtype != ENR_TSQL_TEMP)
							continue;

						foreach(attrdef_lc, tmp_enr->md.cattups[ENR_CATTUP_ATTR_DEF_REL])
						{
							Form_pg_attrdef tup = ((Form_pg_attrdef)GETSTRUCT((HeapTuple)lfirst(attrdef_lc)));
							if (tup->oid == object_id)
								return tmp_enr;
						}
					}
					break;
				}
			case SequenceRelationId:
				{
					foreach(curlc, queryEnv->namedRelList) {
						EphemeralNamedRelation tmp_enr;
						ListCell *seq_lc;

						tmp_enr = (EphemeralNamedRelation) lfirst(curlc);
						if (tmp_enr->md.enrtype != ENR_TSQL_TEMP)
							continue;

						foreach(seq_lc, tmp_enr->md.cattups[ENR_CATTUP_SEQUENCE])
						{
							Form_pg_sequence tup = ((Form_pg_sequence)GETSTRUCT((HeapTuple)lfirst(seq_lc)));
							if (tup->seqrelid == object_id)
								return tmp_enr;
						}
					}
					break;
				}

			default:
				break;
		}
		/*
		 * skip iterating through parent queryEnvs if a queryEnv is passed explicitly 
		 */
		if (qe)
			break;
		queryEnv = queryEnv->parentEnv;
	}
	return NULL;
}

/*
 * Checks if the given objid from the given catalog is a system object or not.
 *
 * Pinned objects i.e. objects Postgres requires and babelfish extension declared objects i.e.
 * objects created by the babelfish extension are regarded as system objects.
 */
static bool
is_sys_object(Oid catalogid, Oid objid)
{
	/*
	 * If the object is owned by an extension, only babelfish extension created
	 * objects will be regarded as system objects.
	 */
	Oid 	owningext = getExtensionOfObject(catalogid, objid);
	char	*bbf_prefix_ext_name = "babelfishpg";
	if (owningext != InvalidOid)
	{
		char *ext_name = get_extension_name(owningext);
		if (ext_name != NULL && strncmp(ext_name, bbf_prefix_ext_name, strlen(bbf_prefix_ext_name)) == 0)
			return true;
		else
			return false;
	}

	/*
	 * If this is not an object owned by an extension and it cannot be a postgres
	 * pinned object because we skip creating dependency on pinned object way ahead
	 * of this. Hence, this is simply not a system object.
	 */
	Assert(!IsPinnedObject(catalogid, objid));
	return false;
}

/*
 * Checks if the depender object is an ENR and the referenced object is a system object which
 * helps to determine if we want to record a dependency between the objects in the pg_depend catalog. 
 * Since system objects cannot be altered, it is safe to skip creating this dependency.
 */		
static bool
is_enr_to_sys_object_dependency(const ObjectAddress *depender, const ObjectAddress *referenced)
{
	return find_object_in_enr(depender->classId, depender->objectId, NULL) && 
			is_sys_object(referenced->classId, referenced->objectId);
}

static Node*
tsql_set_typmod_aggref(ParseState *pstate, Node *AggExp)
{
	Aggref		*aggref = (Aggref *) AggExp;
	char		*aggFuncName = get_func_name(aggref->aggfnoid);

	/* Handle MIN/MAX for char/nchar types to preserve typmod */
	if (aggref->args && aggFuncName && strlen(aggFuncName) == 3 &&
		(strncmp(aggFuncName, "min", 3) == 0 || strncmp(aggFuncName, "max", 3) == 0) &&
		((*common_utility_plugin_ptr->is_tsql_bpchar_datatype)(aggref->aggtype) ||
		 (*common_utility_plugin_ptr->is_tsql_nchar_datatype)(aggref->aggtype)))
	{
		TargetEntry	*te = (TargetEntry *) linitial(aggref->args);
		Oid			expr_type = exprType((Node *) te->expr);

		/* Only process if input type matches aggregate type */
		if ((*common_utility_plugin_ptr->is_tsql_bpchar_datatype)(expr_type) ||
			(*common_utility_plugin_ptr->is_tsql_nchar_datatype)(expr_type))
		{
			int32	rettypmod = exprTypmod((Node *) te->expr);

			if (rettypmod != -1)
			{
				AggExp = coerce_to_target_type(pstate, AggExp,
											 exprType(AggExp),
											 aggref->aggtype,
											 rettypmod,
											 COERCION_IMPLICIT,
											 COERCE_IMPLICIT_CAST,
											 -1);
			}
		}
	}
	if (aggFuncName)
		pfree(aggFuncName);
	return AggExp;
}

static Node*
tsql_set_typmod_op_expr(ParseState *pstate, Node *OpExp, Node *lexpr, Node* rexpr)
{
		OpExpr				*op = (OpExpr *) OpExp;
		char				*opname = get_opname(op->opno);
		Oid					lopr,
							ropr;

		if (opname == NULL)
			return OpExp;

		/* Calculate Oid of left and right operand */
		lopr = exprType(lexpr);
		ropr = exprType(rexpr);
		if (strncmp(opname, "+", 1) == 0 &&
			(*common_utility_plugin_ptr->is_tsql_binary_datatype) (getBaseType(lopr)) &&
			(*common_utility_plugin_ptr->is_tsql_binary_datatype) (getBaseType(ropr)))
		{
			int32	typmod1 = exprTypmod(lexpr),
					typmod2 = exprTypmod(rexpr),
					rettypmod = typmod1 + typmod2 - VARHDRSZ;

			if (typmod1 == -1 || typmod2 == -1)
			{
				pfree(opname);
				return OpExp;
			}

			/* 
			 * T-SQL limits the resultant binary value to MAX_BINARY_SIZE when concatenating
			 * binary types with finite typmod
			 */
			if (rettypmod > MAX_BINARY_SIZE + VARHDRSZ)
					rettypmod = MAX_BINARY_SIZE + VARHDRSZ;

			OpExp = coerce_to_target_type(pstate, OpExp,
										 exprType(OpExp),
										 op->opresulttype,
										 rettypmod,
										 COERCION_EXPLICIT,
										 COERCE_EXPLICIT_CAST,
										 -1);
		}

		pfree(opname);
		return OpExp;
}

static Node*
pltsql_post_transform_expr_recurse(ParseState *pstate, Node *expr)
{

	if (sql_dialect != SQL_DIALECT_TSQL)
		return expr;

	Assert(expr);

	switch (nodeTag(expr))
	{
		case T_OpExpr:
		{
			OpExpr		*op = (OpExpr *) expr;

			if (list_length(op->args) == 2)
			{
				Node		*lexpr,
							*rexpr;
				lexpr = linitial(op->args);
				rexpr = lsecond(op->args);

				/* 
				 * Unwrap RelabelType nodes created by domain types. Domain types generate
				 * RelabelType with typmod = -1, so we need to look through to the underlying
				 * expression to get the actual typmod value.
				 */
				while (lexpr && IsA(lexpr, RelabelType) && exprTypmod(lexpr) == -1)
					lexpr = (Node *) ((RelabelType *) lexpr)->arg;

				while (rexpr && IsA(rexpr, RelabelType) && exprTypmod(rexpr) == -1)
					rexpr = (Node *) ((RelabelType *) rexpr)->arg;

				expr = tsql_set_typmod_op_expr(pstate, expr, lexpr, rexpr);
			}
			break;
		}
		case T_Aggref:
			{
				expr = tsql_set_typmod_aggref(pstate, expr);
				break;
			}

		default:
			break;
	}

	return expr;
}

static IndexClause *
match_oid_cast_to_indexcol(PlannerInfo *root, RestrictInfo *rinfo,
						   int indexcol, IndexOptInfo *index,
						   Node *cast_arg, Node *val_arg, Oid opfamily)
{
	if (IsA(cast_arg, RelabelType))
	{
		RelabelType *relabel = (RelabelType *) cast_arg;
		Node	   *inner_arg = (Node *) relabel->arg;
		Oid			orig_type = exprType(inner_arg);

		if (orig_type == OIDOID && relabel->resulttype == INT4OID &&
			match_index_to_operand(inner_arg, indexcol, index))
		{
			Oid			idx_op;

			if (contain_volatile_functions(val_arg))
				return NULL;

			idx_op = get_opfamily_member(opfamily, orig_type, orig_type,
										BTEqualStrategyNumber);
			if (OidIsValid(idx_op))
			{
				RelabelType *new_val;
				OpExpr	   *new_clause;
				RestrictInfo *new_rinfo;
				IndexClause *iclause;
				OpExpr	   *clause = (OpExpr *) rinfo->clause;

				new_val = makeRelabelType((Expr *) copyObject(val_arg),
										  orig_type, -1, InvalidOid,
										  COERCE_IMPLICIT_CAST);

				new_clause = makeNode(OpExpr);
				new_clause->opno = idx_op;
				new_clause->opfuncid = get_opcode(idx_op);
				new_clause->opresulttype = BOOLOID;
				new_clause->opretset = false;
				new_clause->opcollid = InvalidOid;
				new_clause->inputcollid = clause->inputcollid;
				new_clause->args = list_make2(copyObject(inner_arg), new_val);
				new_clause->location = clause->location;

				new_rinfo = make_simple_restrictinfo(root,
													(Expr *) new_clause);
				new_rinfo->security_level = rinfo->security_level;

				iclause = makeNode(IndexClause);
				iclause->rinfo = rinfo;
				iclause->indexquals = list_make1(new_rinfo);
				iclause->lossy = false;
				iclause->indexcol = indexcol;
				iclause->indexcols = NIL;
				return iclause;
			}
		}
	}
	return NULL;
}

/*
 * bbf_match_opclause_to_indexcol
 *
 * Enables index usage for Babelfish equality patterns where an OID column
 * is cast to integer, preventing index matching. Handles both operand orders:
 *   (oid)::integer = value  =>  oid = value::oid
 *   value = (oid)::integer  =>  oid = value::oid
 */
static IndexClause *
bbf_match_opclause_to_indexcol(PlannerInfo *root,
							   RestrictInfo *rinfo,
							   int indexcol,
							   IndexOptInfo *index)
{
	if (sql_dialect == SQL_DIALECT_TSQL && IsA(rinfo->clause, OpExpr))
	{
		OpExpr	   *clause = (OpExpr *) rinfo->clause;

		if (list_length(clause->args) == 2 &&
			clause->opno == Int4EqualOperator &&
			index->opcintype[indexcol] == OIDOID)
		{
			Node	   *leftop = (Node *) linitial(clause->args);
			Node	   *rightop = (Node *) lsecond(clause->args);
			Oid			opfamily = index->opfamily[indexcol];
			IndexClause *iclause;

			/* Try left operand as the cast: (oid)::int4 = value */
			if (!bms_is_member(index->rel->relid, rinfo->right_relids))
			{
				iclause = match_oid_cast_to_indexcol(root, rinfo, indexcol,
													index, leftop, rightop,
													opfamily);
				if (iclause)
					return iclause;
			}

			/* Try right operand as the cast: value = (oid)::int4 */
			if (!bms_is_member(index->rel->relid, rinfo->left_relids))
			{
				iclause = match_oid_cast_to_indexcol(root, rinfo, indexcol,
													index, rightop, leftop,
													opfamily);
				if (iclause)
					return iclause;
			}
		}
	}

	if (prev_match_opclause_to_indexcol_hook)
		return prev_match_opclause_to_indexcol_hook(root, rinfo, indexcol, index);
	return NULL;
}

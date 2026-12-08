/*-------------------------------------------------------------------------
 *
 * pl_handler.c		- Handler for the PL/tsql
 *			  procedural language
 *
 * Portions Copyright (c) 1996-2018, PostgreSQL Global Development Group
 * Portions Copyright (c) 1994, Regents of the University of California
 *
 *
 * IDENTIFICATION
 *	  src/pl/pltsql/src/pl_handler.c
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "access/attnum.h"
#include "access/relation.h"
#include "access/htup_details.h"
#include "access/parallel.h"
#include "access/table.h"
#include "catalog/heap.h"
#include "catalog/indexing.h"
#include "catalog/namespace.h"
#include "catalog/pg_authid.h"
#include "catalog/pg_collation.h"
#include "catalog/pg_constraint.h"
#include "catalog/pg_depend.h"
#include "catalog/pg_inherits.h"
#include "catalog/pg_language.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "catalog/pg_default_acl.h"
#include "catalog/pg_shdepend.h"
#include "commands/createas.h"
#include "catalog/pg_namespace.h"
#include "commands/dbcommands.h"
#include "commands/defrem.h"
#include "commands/extension.h"
#include "commands/schemacmds.h"
#include "commands/sequence.h"
#include "commands/tablecmds.h"
#include "commands/trigger.h"
#include "commands/user.h"
#include "commands/view.h"
#include "common/md5.h"
#include "common/string.h"
#include "funcapi.h"
#include "mb/pg_wchar.h"
#include "nodes/makefuncs.h"
#include "nodes/nodeFuncs.h"
#include "nodes/pg_list.h"
#include "optimizer/optimizer.h"
#include "parser/analyze.h"
#include "parser/parser.h"
#include "parser/parsetree.h"
#include "parser/parse_clause.h"
#include "parser/parse_expr.h"
#include "parser/parse_func.h"
#include "parser/parse_relation.h"
#include "parser/parse_target.h"
#include "parser/parse_type.h"
#include "parser/parse_utilcmd.h"
#include "parser/scansup.h"
#include "executor/executor.h"
#include "pgstat.h"				/* for pgstat related activities */
#include "rewrite/rewriteHandler.h"
#include "tcop/pquery.h"
#include "tcop/tcopprot.h"
#include "tcop/utility.h"
#include "utils/acl.h"
#include "utils/builtins.h"
#include "utils/guc_tables.h"
#include "utils/inval.h"
#include "utils/lsyscache.h"
#include "utils/plancache.h"
#include "utils/ps_status.h"
#include "utils/queryenvironment.h"
#include "utils/catcache.h"
#include "utils/regproc.h"
#include "utils/rel.h"
#include "utils/relcache.h"
#include "utils/snapmgr.h"
#include "utils/syscache.h"
#include "utils/varlena.h"
#include "utils/guc.h"
#include "utils/hsearch.h"
#include "utils/xml.h"

#include "common/hashfn.h"

#include "analyzer.h"
#include "catalog.h"
#include "codegen.h"
#include "collation.h"
#include "dbcmds.h"
#include "err_handler.h"
#include "extendedproperty.h"
#include "guc.h"
#include "hooks.h"
#include "iterative_exec.h"
#include "rolecmds.h"
#include "multidb.h"
#include "schemacmds.h"
#include "session.h"
#include "pltsql.h"
#include "antlr_batch_parse_cache.h"
#include "pltsql_partition.h"
#include "pltsql_permissions.h"
#include "pl_explain.h"
#include "table_variable_mvcc.h"

#include "access/xact.h"

#define FORJSON_INITIAL_HASH_SIZE 64

extern int  escape_hatch_set_transaction_isolation_level;
extern bool pltsql_recursive_triggers;
extern bool restore_tsql_tabletype;
extern bool babelfish_dump_restore;
extern bool pltsql_nocount;

extern List *babelfishpg_tsql_raw_parser(const char *str, RawParseMode mode);
extern bool install_backend_gram_hooks();

static bool check_identity_insert(char **newal, void **extra, GucSource source);
static void assign_identity_insert(const char *newval, void *extra);
static void assign_textsize(int newval, void *extra);
extern Datum init_collid_trans_tab(PG_FUNCTION_ARGS);
extern Datum init_like_ilike_table(PG_FUNCTION_ARGS);
extern Datum init_tsql_coerce_hash_tab(PG_FUNCTION_ARGS);
extern Datum init_tsql_datatype_precedence_hash_tab(PG_FUNCTION_ARGS);
extern Datum init_tsql_cursor_hash_tab(PG_FUNCTION_ARGS);
extern PLtsql_execstate *get_current_tsql_estate(void);
extern PLtsql_execstate *get_outermost_tsql_estate(int *nestlevel);
extern void pre_check_trigger_schema(List *object, bool missing_ok);
static void get_language_procs(const char *langname, Oid *compiler, Oid *validator);
static void get_func_language_oids(Oid *lang_handler, Oid *lang_validator);
extern bool pltsql_suppress_string_truncation_error();
static Oid	bbf_table_var_lookup(const char *relname, Oid relnamespace);
extern void assign_object_access_hook_drop_relation(void);
extern void uninstall_object_access_hook_drop_relation(void);
static Oid	pltsql_seq_type_map(Oid typid);
bool		canCommitTransaction(void);
extern void assign_tablecmds_hook(void);
static void bbf_ProcessUtility(PlannedStmt *pstmt,
							   const char *queryString,
							   bool readOnlyTree,
							   ProcessUtilityContext context,
							   ParamListInfo params,
							   QueryEnvironment *queryEnv,
							   DestReceiver *dest,
							   QueryCompletion *qc);
static void reject_rowversion_default(Constraint *c,
									  const char *rowversion_column_name);
static void call_prev_ProcessUtility(PlannedStmt *pstmt,
						 const char *queryString,
						 bool readOnlyTree,
						 ProcessUtilityContext context,
						 ParamListInfo params,
						 QueryEnvironment *queryEnv,
						 DestReceiver *dest,
						 QueryCompletion *qc);
static void set_pgtype_byval(List *name, bool byval);
static void pltsql_proc_get_oid_proname_proacl(AlterFunctionStmt *stmt, ParseState *pstate, Oid *oid, Acl **acl, bool *isSameFunc, bool is_proc);
static Acl *get_old_view_acl(Oid oldViewOid);
static void pg_class_update_acl(Oid newViewOid, Acl *oldViewAcl);
static List *get_old_view_column_acls(Oid oldViewOid);
static void restore_view_column_acls(Oid newViewOid, List *column_acls);
static bool pltsql_truncate_identifier(char *ident, int len, bool warn);
static Name pltsql_cstr_to_name(char *s, int len);
extern void pltsql_add_guc_plan(CachedPlanSource *plansource);
extern bool pltsql_check_guc_plan(CachedPlanSource *plansource);
bool		pltsql_function_as_checker(const char *lang, List *as, char **prosrc_str_p, char **probin_str_p);
extern void pltsql_function_probin_writer(CreateFunctionStmt *stmt, Oid languageOid, char **probin_str_p);
extern void pltsql_function_probin_reader(ParseState *pstate, List *fargs, Oid *actual_arg_types, Oid *declared_arg_types, Oid funcid);
static void check_invalid_column_constraints(RangeVar *relation, ColumnDef *column);
static void check_invalid_constraints(RangeVar *relation, Constraint *constraint);
static bool checkAndSetTsqlSystemFunc(FuncCall *fc);
static bool is_identity_constraint(ColumnDef *column);
extern PLtsql_function *find_cached_batch(int handle);
extern void apply_post_compile_actions(PLtsql_function *func, InlineCodeBlockArgs *args);
Datum		sp_prepare(PG_FUNCTION_ARGS);
Datum		sp_unprepare(PG_FUNCTION_ARGS);
static List *transformSelectIntoStmt(CreateTableAsStmt *stmt);
static char *get_oid_type_string(int type_oid);
static int64 get_identity_into_args(Node *node);
extern char *construct_unique_index_name(char *index_name, char *relation_name);
extern int	CurrentLineNumber;
static non_tsql_proc_entry_hook_type prev_non_tsql_proc_entry_hook = NULL;
static void pltsql_non_tsql_proc_entry(int proc_count, int sys_func_count);
static void set_procid(Oid oid);
static bool is_rowversion_column(ParseState *pstate, ColumnDef *column);
static void validate_rowversion_column_constraints(ColumnDef *column);
static void validate_rowversion_table_constraint(Constraint *c, char *rowversion_column_name);
static Constraint *get_rowversion_default_constraint(TypeName *typname);
static void revoke_type_permission_from_public(PlannedStmt *pstmt, const char *queryString, bool readOnlyTree,
											   ProcessUtilityContext context, ParamListInfo params, QueryEnvironment *queryEnv, DestReceiver *dest, QueryCompletion *qc, List *type_name);
static void set_current_query_is_create_tbl_check_constraint(Node *expr);
static void validateUserAndRole(char *name);
static void validate_sys_schema_permissions(List *funcname);

static void bbf_ExecDropStmt(DropStmt *stmt);

static int isolation_to_int(char *isolation_level);
static void bbf_set_tran_isolation(char *new_isolation_level_str);
static void gen_command_grant_revoke_priv_to_role(StringInfo query, const char *rolename,
							bool is_grant, Oid login_oid);

static Node *pltsql_simplify_const_expression(PlannerInfo *root, Node *expr, int kind);

typedef struct ColumnAclInfo
{
    char       *attname;   /* Column name */
    Acl        *acl;       /* ACL for the column */
} ColumnAclInfo;
typedef struct CtenameIdx
{
	char ctename[NAMEDATALEN];
	int idx_in_ctelist;
} CtenameIdx;
typedef struct RTEAliasEntry
{
	char alias_name[NAMEDATALEN];
	int json_nest_level;
} RTEAliasEntry;

/* FOR JSON/XML AUTO shared support */
typedef enum ForAutoMode
{
	FOR_AUTO_JSON,
	FOR_AUTO_XML
} ForAutoMode;

typedef struct ForAutoContext
{
	List *cteList;
	HTAB *ctenameIdxHash;
} ForAutoContext;

static bool isForAuto(List *target, ForAutoMode mode);
static bool handleForAuto(Query *query, ForAutoContext *ctx);
void checkForAuto(Query *query);
static bool forAutoWalker(Node *node, ForAutoContext *ctx);
static TargetEntry* buildJsonEntry(int nestLevel, char* tableAlias, TargetEntry* te);
static char *string_to_fixed_hash(const char *input);
static void processAutoColumns(Query *wrapperQuery, Query *origQuery, Alias *wrapperRteAlias, ForAutoContext *ctx, ForAutoMode mode);
extern bool pltsql_ansi_defaults;
extern bool pltsql_quoted_identifier;
extern bool pltsql_concat_null_yields_null;
extern bool pltsql_ansi_nulls;
extern bool pltsql_ansi_null_dflt_on;
extern bool pltsql_ansi_padding;
extern bool pltsql_ansi_warnings;
extern bool pltsql_arithabort;
extern int	pltsql_datefirst;
extern char *pltsql_language;
extern int	pltsql_lock_timeout;
extern void pltsql_post_expand_star(ParseState *pstate, ColumnRef *cref, List *l);

PG_FUNCTION_INFO_V1(pltsql_inline_handler);

static Oid	lang_handler_oid = InvalidOid;	/* Oid of language handler
											 * function */
static Oid	lang_validator_oid = InvalidOid;	/* Oid of language validator
												 * function */

PG_MODULE_MAGIC;

/* Module callbacks */
void		_PG_init(void);
void		_PG_fini(void);

/* Custom GUC variable */
static const struct config_enum_entry variable_conflict_options[] = {
	{"error", PLTSQL_RESOLVE_ERROR, false},
	{"use_variable", PLTSQL_RESOLVE_VARIABLE, false},
	{"use_column", PLTSQL_RESOLVE_COLUMN, false},
	{NULL, 0, false}
};

static const struct config_enum_entry schema_mapping_options[] = {
	{"db_schema", PLTSQL_DB_SCHEMA, false},
	{"db", PLTSQL_DB, false},
	{"schema", PLTSQL_SCHEMA, false},
	{NULL, 0, false}
};

Oid			procid_var = InvalidOid;

int			pltsql_variable_conflict = PLTSQL_RESOLVE_ERROR;

int			pltsql_schema_mapping;

int			pltsql_extra_errors;
bool		pltsql_debug_parser = false;
char	   *identity_insert_string;
bool		output_into_insert_transformation = false;
int			pltsql_trigger_depth = 0;

PLExecStateCallStack *exec_state_call_stack = NULL;
int			text_size;
Portal		pltsql_snapshot_portal = NULL;
int			pltsql_non_tsql_proc_entry_count = 0;
int			pltsql_sys_func_entry_count = 0;
static 		slist_head guc_stack_list;
static int	PltsqlGUCNestLevel = 0;
static guc_push_old_value_hook_type prev_guc_push_old_value_hook = NULL;
static validate_set_config_function_hook_type prev_validate_set_config_function_hook = NULL;
static void pltsql_guc_push_old_value(struct config_generic *gconf, GucAction action);
bool		current_query_is_create_tbl_check_constraint = false;
static bool pltsql_current_query_is_view_definition = false;

/* Configurations */
bool		pltsql_trace_tree = false;
bool		pltsql_trace_exec_codes = false;
bool		pltsql_trace_exec_counts = false;
bool		pltsql_trace_exec_time = false;

tsql_identity_insert_fields tsql_identity_insert = {false, InvalidOid, InvalidOid};

/* Hook for plugins */
PLtsql_plugin **pltsql_plugin_ptr = NULL;
PLtsql_instr_plugin **pltsql_instr_plugin_ptr = NULL;
PLtsql_protocol_plugin **pltsql_protocol_plugin_ptr = NULL;

/* Save hook values in case of unload */
static pre_parse_analyze_hook_type prev_pre_parse_analyze_hook = NULL;
static post_parse_analyze_hook_type prev_post_parse_analyze_hook = NULL;
static pltsql_sequence_validate_increment_hook_type prev_pltsql_sequence_validate_increment_hook = NULL;
static pltsql_identity_datatype_hook_type prev_pltsql_identity_datatype_hook = NULL;
static pltsql_sequence_datatype_hook_type prev_pltsql_sequence_datatype_hook = NULL;
static relname_lookup_hook_type prev_relname_lookup_hook = NULL;
static ProcessUtility_hook_type prev_ProcessUtility = NULL;
static get_func_language_oids_hook_type prev_get_func_language_oids_hook = NULL;
static tsql_has_linked_srv_permissions_hook_type prev_tsql_has_linked_srv_permissions_hook = NULL;
plansource_complete_hook_type prev_plansource_complete_hook = NULL;
plansource_revalidate_hook_type prev_plansource_revalidate_hook = NULL;
planner_node_transformer_hook_type prev_planner_node_transformer_hook = NULL;
pltsql_nextval_hook_type prev_pltsql_nextval_hook = NULL;
pltsql_resetcache_hook_type prev_pltsql_resetcache_hook = NULL;
pltsql_setval_hook_type prev_pltsql_setval_hook = NULL;

static void
set_procid(Oid oid)
{
	procid_var = oid;
}

static bool
check_identity_insert(char** newval, void **extra, GucSource source)
{
	/*
	 * Workers synchronize the parameter at the beginning of each parallel
	 * operation. Avoid performing parameter assignment uring parallel operation.
	 */
	if (IsParallelWorker() && !InitializingParallelWorker)
	{
        /*
         * A change other than during startup, for example due to a SET clause
         * attached to a function definition, should be rejected, as there is
         * nothing we can do inside the worker to make it take effect.
         */
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_TRANSACTION_STATE),
				 errmsg("cannot change identity_insert during a parallel operation")));
	}

	return true;
}

static void
throw_error_for_identity_insert(char *database, char *schema, char* object)
{
	ereport(ERROR,
			(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
			 errmsg("Cannot find the object \"%s%s%s%s%s\" because it does not exist or you do not have permissions.",
				database ? database : "",
				database ? "." : "",
				schema ? schema : "",
				schema ? "." : "",
				object)));
}

static void
assign_identity_insert(const char *newval, void *extra)
{
	if (IsParallelWorker())
		return;

	if (strcmp(newval, "") != 0)
	{
		List	   *elemlist;
		Oid			rel_oid;
		Oid			schema_oid;
		char	   *option_flag;
		char	   *rel_name;
		char	   *schema_name = NULL;
		char	   *input_string = pstrdup(newval);
		char	   *id_insert_rel_name = NULL;
		char	   *id_insert_schema_name = NULL;
		char	   *cur_db_name;
		char	   *catalog_name = NULL;
		char	   *logical_schema_name = NULL;
		char	   *curr_user_if_cross_db = NULL;
		Oid			curr_user_id = InvalidOid;

		cur_db_name = get_cur_db_name();

		/* Check if IDENTITY_INSERT is valid and get names. If not, reset it. */
		if (tsql_identity_insert.valid)
		{
			id_insert_rel_name = get_rel_name(tsql_identity_insert.rel_oid);

			if (!id_insert_rel_name)
				tsql_identity_insert.valid = false;
			else
				id_insert_schema_name = get_namespace_name(tsql_identity_insert.schema_oid);
		}

		/* Parse user input string into list of identifiers */
		if (!SplitGUCList(input_string, '.', &elemlist))
		{
			/* syntax error in list */
			GUC_check_errdetail("List syntax is invalid.");
			pfree(input_string);
			list_free(elemlist);
			return;
		}

		option_flag = (char *) linitial(elemlist);
		rel_name = (char *) lsecond(elemlist);

		/* Use catalog name if provided */
		if (list_length(elemlist) == 4)
		{
			catalog_name = (char *) lfourth(elemlist);

			if(!DbidIsValid(get_db_id(catalog_name)))
			{
				/* Get schema name for error message */
				logical_schema_name = (char *) lthird(elemlist);
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);
			}

			cur_db_name = catalog_name;
			curr_user_if_cross_db = get_user_for_database(cur_db_name);

			/*
			 * User in cross-db case can be NULL if login has no user
			 * that it can use to connect to that database. We should
			 * throw permission denied error in that case
			 */
			if (!curr_user_if_cross_db)
			{
				/* Get schema name for error message */
				logical_schema_name = (char *) lthird(elemlist);
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);
			}
		}

		/* Check the user provided schema value */
		if (list_length(elemlist) >= 3)
		{
			logical_schema_name = (char *) lthird(elemlist);

			if (cur_db_name)
				schema_name = get_physical_schema_name(cur_db_name,
													   logical_schema_name);

			/* If no schema name is provided, we should use default schema */
			if (!schema_name)
			{
				char *user_name = NULL;

				/* If catalog name is not NULL, it is cross-db */
				if (catalog_name)
					user_name = curr_user_if_cross_db;
				else
					user_name = GetUserNameFromId(GetUserId(), false);

				schema_name = get_physical_schema_name(cur_db_name,
								get_authid_user_ext_schema_name(cur_db_name, user_name));
			}

			schema_oid = LookupExplicitNamespace(schema_name, true);
			if (!OidIsValid(schema_oid))
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);

			rel_oid = get_relname_relid(rel_name, schema_oid);
			if (!OidIsValid(rel_oid))
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);
		}

		/* If schema is not provided, find it from the search path. */
		if (!schema_name)
		{
			/*
			 * If the relation exists, retrieve the relation Oid from the
			 * first schema that contains it.
			 */
			rel_oid = RelnameGetRelid(rel_name);
			if (!OidIsValid(rel_oid))
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);

			schema_oid = get_rel_namespace(rel_oid);
			schema_name = get_namespace_name(schema_oid);
		}

		/* If catalog name is not NULL, it is cross-db */
		if (catalog_name)
			curr_user_id = get_role_oid(curr_user_if_cross_db, false);
		else
			curr_user_id = GetUserId();

		/* Check if the physical schema is actually associated with current logical database */
		/* Ignore for temporary tables */
		if (schema_name && !isTempNamespace(get_namespace_oid(schema_name, false)))
		{
			Datum		datum;
			int16		db_id;
			bool		isnull;
			HeapTuple	tuple = SearchSysCache1(SYSNAMESPACENAME, CStringGetDatum(schema_name));

			if (!HeapTupleIsValid(tuple))
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);

			datum = SysCacheGetAttr(SYSNAMESPACENAME, tuple, Anum_namespace_ext_dbid, &isnull);
			db_id = DatumGetInt16(datum);

			if (!DbidIsValid(db_id) || db_id != get_db_id(cur_db_name))
				throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);

			ReleaseSysCache(tuple);
		}

		/*
		 * For SET IDENTITY_INSERT, ALTER permission on relation is needed. In
		 * Babelfish, current user has ALTER permission on relation if either:
		 *
		 * 1. User is owner of object
		 * 2. User is member of db_ddladmin or db_owner database role
		 */
		if (!(object_ownercheck(RelationRelationId, rel_oid, curr_user_id) ||
			has_privs_of_role(curr_user_id, get_db_ddladmin_oid(cur_db_name, false)) ||
			has_privs_of_role(curr_user_id, get_db_owner_oid(cur_db_name, false))))
			throw_error_for_identity_insert(catalog_name, logical_schema_name, rel_name);

		/* Process assignment logic */
		if (strcmp(option_flag, "on") == 0)
		{
			if (!tsql_identity_insert.valid)
			{
				/* Check if relation has identity property */
				Relation	rel;
				TupleDesc	tupdesc;
				int			attnum;
				bool		has_ident = false;

				rel = RelationIdGetRelation(rel_oid);
				tupdesc = RelationGetDescr(rel);

				for (attnum = 0; attnum < tupdesc->natts; attnum++)
				{
					Form_pg_attribute attr = TupleDescAttr(tupdesc, attnum);

					if (attr->attidentity)
					{
						has_ident = true;
						break;
					}
				}

				RelationClose(rel);

				if (!has_ident)
					ereport(ERROR,
							(errcode(ERRCODE_UNDEFINED_COLUMN),
							 errmsg("Table '%s.%s' does not have the identity property. Cannot perform SET operation.",
									schema_name, rel_name)));

				/* Set IDENTITY_INSERT to the user value */
				tsql_identity_insert.rel_oid = rel_oid;
				tsql_identity_insert.schema_oid = schema_oid;
				tsql_identity_insert.valid = true;
			}
			else if (rel_oid != tsql_identity_insert.rel_oid)
			{
				/* IDENTITY_INSERT is already on and tables do not match */
				ereport(ERROR,
						(errcode(ERRCODE_RESTRICT_VIOLATION),
						 errmsg("IDENTITY_INSERT is already ON for table \'%s.%s.%s\'",
								get_database_name(MyDatabaseId),
								id_insert_schema_name,
								id_insert_rel_name)));
			}
			/* IDENTITY_INSERT is already set to the table. Keep the value */
		}
		else if (strcmp(option_flag, "off") == 0)
		{
			if (rel_oid == tsql_identity_insert.rel_oid)
			{
				/*
				 * IDENTITY_INSERT is currently set and tables match. Set to
				 * off
				 */
				tsql_identity_insert.valid = false;
			}

			/*
			 * User sets to off and already off or different table. Keep the
			 * value
			 */
		}
		else
		{
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("unknown option value")));
		}

		/* Clean up */
		pfree(input_string);
		list_free(elemlist);
	}
}

static void
assign_textsize(int newval, void *extra)
{
	if (pltsql_protocol_plugin_ptr && *pltsql_protocol_plugin_ptr && (*pltsql_protocol_plugin_ptr)->set_guc_stat_var)
		(*pltsql_protocol_plugin_ptr)->set_guc_stat_var("babelfishpg_tsql.textsize", false, NULL, newval);
}

static void
pltsql_pre_parse_analyze(ParseState *pstate, RawStmt *parseTree)
{
	if (prev_pre_parse_analyze_hook)
		prev_pre_parse_analyze_hook(pstate, parseTree);

	switch (parseTree->stmt->type)
	{
		case T_InsertStmt:
			{
				InsertStmt *stmt = (InsertStmt *) parseTree->stmt;
				SelectStmt *selectStmt = (SelectStmt *) stmt->selectStmt;
				Oid			relid;
				ListCell   *lc;

				if (!babelfish_dump_restore || IsBinaryUpgrade)
					break;

				relid = RangeVarGetRelid(stmt->relation, NoLock, false);

				/*
				 * Insert new dbid, owner, function_id and scheme_id column values
				 * in babelfish catalog if dump did not provide it.
				 */
				if (relid == sysdatabases_oid ||
					relid == namespace_ext_oid ||
					relid == bbf_view_def_oid ||
					relid == bbf_extended_properties_oid ||
					relid == bbf_schema_perms_oid ||
					relid == bbf_partition_function_oid ||
					relid == bbf_partition_scheme_oid ||
					relid == bbf_partition_depend_oid)
				{
					ResTarget	*col = NULL;
					A_Const 	*dbidValue = NULL;
					A_Const 	*ownerValue = NULL;
					bool    	dbid_found = false;
					bool    	owner_found = false;
					bool    	function_id_found = false;
					bool    	scheme_id_found = false;


					/* Skip if dbid, owner, function_id and scheme_id column already exists */
					foreach(lc, stmt->cols)
					{
						ResTarget  *col1 = (ResTarget *) lfirst(lc);

						if (pg_strcasecmp(col1->name, "dbid") == 0)
							dbid_found = true;
						if (relid == sysdatabases_oid &&
							pg_strcasecmp(col1->name, "owner") == 0)
							owner_found = true;
						if (relid == bbf_partition_function_oid &&
							pg_strcasecmp(col1->name, "function_id") == 0)
							function_id_found = true;
						if (relid == bbf_partition_scheme_oid &&
							pg_strcasecmp(col1->name, "scheme_id") == 0)
							scheme_id_found = true;
					}
					if (dbid_found && (owner_found || relid != sysdatabases_oid)
							&& (function_id_found || relid != bbf_partition_function_oid)
							&& (scheme_id_found || relid != bbf_partition_scheme_oid))
						break;

					/*
					 * Populate dbid column in Babelfish catalog tables with
					 * new one.
					 */
					if (!dbid_found)
					{
						/* const value node to store into values clause */
						dbidValue = makeNode(A_Const);
						dbidValue->val.ival.type = T_Integer;
						dbidValue->val.ival.ival = getDbidForLogicalDbRestore(relid);
						dbidValue->location = -1;

						/* dbid column to store into InsertStmt's target list */
						col = makeNode(ResTarget);
						col->name = "dbid";
						col->name_location = -1;
						col->indirection = NIL;
						col->val = NULL;
						col->location = -1;
						stmt->cols = lappend(stmt->cols, col);
					}

					/*
					 * Populate owner column in babelfish_sysdatabases catalog table with
					 * SA of the current database.
					 */
					if (!owner_found && relid == sysdatabases_oid)
					{
						/* const value node to store into values clause */
						ownerValue = makeNode(A_Const);
						ownerValue->val.sval.type = T_String;
						ownerValue->val.sval.sval = GetUserNameFromId(get_sa_role_oid(), false);
						ownerValue->location = -1;

						/* owner column to store into InsertStmt's target list */
						col = makeNode(ResTarget);
						col->name = "owner";
						col->name_location = -1;
						col->indirection = NIL;
						col->val = NULL;
						col->location = -1;
						stmt->cols = lappend(stmt->cols, col);
					}

					/*
					 * Populate function_id column in babelfish_partition_function catalog with
					 * new one.
					 */
					if (!function_id_found && relid == bbf_partition_function_oid)
					{
						/* function_id column to store into InsertStmt's target list */
						col = makeNode(ResTarget);
						col->name = "function_id";
						col->name_location = -1;
						col->indirection = NIL;
						col->val = NULL;
						col->location = -1;
						stmt->cols = lappend(stmt->cols, col);
					}

					/*
					 * Populate scheme_id column in babelfish_partition_scheme catalog with
					 * new one.
					 */
					if (!scheme_id_found && relid == bbf_partition_scheme_oid)
					{
						/* scheme_id column to store into InsertStmt's target list */
						col = makeNode(ResTarget);
						col->name = "scheme_id";
						col->name_location = -1;
						col->indirection = NIL;
						col->val = NULL;
						col->location = -1;
						stmt->cols = lappend(stmt->cols, col);
					}

					foreach(lc, selectStmt->valuesLists)
					{
						List	   *sublist = (List *) lfirst(lc);

						if (!dbid_found)
							sublist = lappend(sublist, dbidValue);
						if (!owner_found && relid == sysdatabases_oid)
							sublist = lappend(sublist, ownerValue);
						/*
						 * For babelfish_partition_function and babelfish_partition_scheme catalog,
						 * new ID needs to be added for each value in values clause.
						 */
						if (!function_id_found && relid == bbf_partition_function_oid)
						{
							/* const value node to store into value clause */
							A_Const *functionidValue = makeNode(A_Const);
							functionidValue->val.ival.type = T_Integer;
							functionidValue->location = -1;
							functionidValue->val.ival.ival = get_available_partition_function_id();
							sublist = lappend(sublist, functionidValue);
						}
						if (!scheme_id_found && relid == bbf_partition_scheme_oid)
						{
							/* const value node to store into value clause */
							A_Const *schemeidValue = makeNode(A_Const);
							schemeidValue->val.ival.type = T_Integer;
							schemeidValue->location = -1;
							schemeidValue->val.ival.ival = get_available_partition_scheme_id();
							sublist = lappend(sublist, schemeidValue);
						}
					}
				}
				break;
			}
		default:
			break;
	}

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	if (parseTree->stmt->type == T_CreateFunctionStmt)
	{
		ListCell   *option;
		CreateTrigStmt *trigStmt;
		CreateFunctionStmt *funcStmt = (CreateFunctionStmt *) parseTree->stmt;
		char	   *trig_schema;

		foreach(option, ((CreateFunctionStmt *) parseTree->stmt)->options)
		{
			DefElem    *defel = (DefElem *) lfirst(option);

			if (strcmp(defel->defname, "trigStmt") == 0)
			{
				trigStmt = (CreateTrigStmt *) defel->arg;
				if (trigStmt->args != NIL)
				{
					trig_schema = ((String *) list_nth(((CreateTrigStmt *) trigStmt)->args, 0))->sval;
					if ((trigStmt->relation->schemaname != NULL && strcasecmp(trig_schema, trigStmt->relation->schemaname) != 0)
						|| trigStmt->relation->schemaname == NULL)
					{
						ereport(ERROR,
								(errcode(ERRCODE_INTERNAL_ERROR),
								 errmsg("Cannot create trigger '%s.%s' because its schema is different from the schema of the target table or view.",
										trig_schema, trigStmt->trigname)));
					}
					trigStmt->args = NIL;
				}
				else
				{
					Assert(list_length(funcStmt->funcname) == 1);

					/*
					 * Add schemaname to trigger's function name.
					 */
					if (trigStmt->relation->schemaname != NULL)
					{
						funcStmt->funcname = lcons(makeString(trigStmt->relation->schemaname), funcStmt->funcname);
					}
				}
			}
		}
	}

	if (parseTree->stmt->type == T_DropStmt)
	{
		DropStmt   *dropStmt;

		dropStmt = (DropStmt *) parseTree->stmt;
		if (dropStmt->removeType == OBJECT_TRIGGER)
		{
			ListCell   *cell1;

			/* in case we have multi triggers in one stmt */
			foreach(cell1, dropStmt->objects)
			{
				Node	   *object = lfirst(cell1);

				pre_check_trigger_schema(castNode(List, object), dropStmt->missing_ok);
			}
		}
	}

	if (parseTree->stmt->type == T_AlterTableStmt)
	{
		AlterTableStmt *atstmt = (AlterTableStmt *) parseTree->stmt;
		ListCell *lc;
		char *trig_schema;
		char *rel_schema;

		foreach(lc, atstmt->cmds)
		{
			AlterTableCmd *cmd = (AlterTableCmd *)lfirst(lc);
			if (cmd->subtype == AT_EnableTrig || cmd->subtype == AT_DisableTrig)
			{
				if (atstmt->objtype == OBJECT_TRIGGER)
				{
					trig_schema = cmd->schemaname;
				}
				else
				{
					trig_schema = NULL;
				}

				if (atstmt->relation->schemaname != NULL)
				{
					rel_schema = atstmt->relation->schemaname;
				}
				else
				{
					rel_schema = get_authid_user_ext_schema_name(get_cur_db_name(), GetUserNameFromId(GetUserId(), false));
				}

				if (trig_schema != NULL && strcmp(trig_schema, rel_schema) != 0)
				{
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							errmsg("Trigger %s.%s on table %s.%s does not exists or table %s.%s does not exists",
									trig_schema, cmd->name, rel_schema, atstmt->relation->relname, rel_schema, atstmt->relation->relname)));
				}

				if(atstmt->relation->schemaname == NULL && rel_schema)
				{
					pfree((char *) rel_schema);
				}
			}
		}
	}

	if (enable_schema_mapping())
		rewrite_object_refs(parseTree->stmt);

	switch (parseTree->stmt->type)
	{
		case T_CreateStmt:
			{
				CreateStmt *create_stmt = (CreateStmt *) parseTree->stmt;
				ListCell   *elements;

				/*
				 * We should not allow "create if not exists" in TSQL
				 * semantics. The only reason for allowing temp tables for now
				 * is that they are used internally to declare table type.
				 * Please see exec_stmt_decl_table().
				 */
				if (create_stmt->if_not_exists &&
					create_stmt->relation->relpersistence != RELPERSISTENCE_TEMP)
				{
					ereport(ERROR,
							(errcode(ERRCODE_SYNTAX_ERROR),
							 errmsg("Incorrect syntax near '%s'", create_stmt->relation->relname)));

				}

				/* SYSNAME datatype is default not null */
				foreach(elements, create_stmt->tableElts)
				{
					Node	   *element = lfirst(elements);
					ColumnDef  *coldef;

					if (nodeTag(element) != T_ColumnDef)
						continue;

					coldef = castNode(ColumnDef, element);

					if (!is_sysname_column(coldef))
						continue;

					/*
					 * If the SYSNAME column is not explicitly defined as
					 * NULL, take it as not NULL
					 */
					if (!have_null_constr(coldef->constraints))
					{
						Constraint *c = makeNode(Constraint);

						c->contype = CONSTR_NOTNULL;
						c->location = -1;
						c->is_enforced = true;
						c->skip_validation = false;
						c->initially_valid = true;
						coldef->constraints = lappend(coldef->constraints, c);
					}
				}
				break;
			}
		case T_AlterTableStmt:
			{
				AlterTableStmt *atstmt = (AlterTableStmt *) parseTree->stmt;
				ListCell   *lc;

				foreach(lc, atstmt->cmds)
				{
					AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);

					switch (cmd->subtype)
					{
						case AT_AddColumn:
							{
								/* SYSNAME datatype is default not null */
								ColumnDef  *coldef = castNode(ColumnDef, cmd->def);

								if (!is_sysname_column(coldef))
									continue;

								/*
								 * If the SYSNAME column is not explicitly
								 * defined as NULL, take it as not NULL
								 */
								if (!have_null_constr(coldef->constraints))
								{
									Constraint *c = makeNode(Constraint);

									c->contype = CONSTR_NOTNULL;
									c->location = -1;
									c->is_enforced = true;
									c->skip_validation = false;
									c->initially_valid = true;
									coldef->constraints = lappend(coldef->constraints, c);
								}
								break;
							}
						case AT_AlterColumnType:
						{
							ColumnDef *def = castNode(ColumnDef, cmd->def);
							
							/* SYSNAME datatype is default not null */
							if (is_sysname_column(def) && !have_null_constr(def->constraints))
							{
								Constraint *c = makeNode(Constraint);
								c->contype = CONSTR_NOTNULL;
								c->location = -1;
								c->is_enforced = true;
								c->skip_validation = false;
								c->initially_valid = true;
								def->constraints = lappend(def->constraints, c);
							}
							
							/*
							 * Explicit NULL or NOT NULL (marked in def->storage_name): when type, typmod
							 * and collation are unchanged, only change nullability; otherwise run the
							 * type change and append the nullability change after it.
							 */
							if (def && def->storage_name && strcmp(def->storage_name, TSQL_EXPLICIT_NULLABILITY_MARKER) == 0)
							{
								Relation rel = relation_openrv(atstmt->relation, AccessShareLock);
								TupleDesc tupdesc = RelationGetDescr(rel);
								AttrNumber attnum = get_attnum(RelationGetRelid(rel), cmd->name);

								if (attnum != InvalidAttrNumber)
								{
									Form_pg_attribute attr = TupleDescAttr(tupdesc, attnum - 1);
									Oid new_typeid;
									int32 new_typmod;
									typenameTypeIdAndMod(NULL, def->typeName, &new_typeid, &new_typmod);

									if (attr->atttypid == new_typeid && attr->atttypmod == new_typmod &&
										GetColumnDefCollation(NULL, def, new_typeid) == attr->attcollation)
									{
										cmd->subtype = def->is_not_null ? AT_SetNotNull : AT_DropNotNull;
									}
									else
									{
										AlterTableCmd *nullCmd = makeNode(AlterTableCmd);
										nullCmd->subtype = def->is_not_null ? AT_SetNotNull : AT_DropNotNull;
										nullCmd->name = pstrdup(cmd->name);
										atstmt->cmds = lappend(atstmt->cmds, nullCmd);
									}
								}
								relation_close(rel, AccessShareLock);
							}
							break;
						}
						default:
							break;
					}
				}
				break;
			}
		case T_GrantStmt:
			{
				/* detect object type */
				GrantStmt  *grant = (GrantStmt *) parseTree->stmt;
				ListCell   *cell;
				List	   *plan_name = NIL;
				ObjectWithArgs *func = NULL;

				Assert(list_length(grant->objects) == 1);
				foreach(cell, grant->objects)
				{
					RangeVar   *rv = (RangeVar *) lfirst(cell);
					char	   *schema = rv->schemaname;	/* this is physical name */
					char	   *obj = rv->relname;
					Oid			func_oid;

					/* table, sequence, view, materialized view */
					/* don't distinguish table sequence here */
					if (RangeVarGetRelid(rv, NoLock, true) != InvalidOid)
						break;	/* do nothing */


					if (schema)
						plan_name = list_make2(makeString(schema), makeString(obj));
					else
						plan_name = list_make1(makeString(obj));

					func = makeNode(ObjectWithArgs);
					func->objname = plan_name;
					func->args_unspecified = true;

					/* function, procedure */
					func_oid = LookupFuncWithArgs(OBJECT_ROUTINE, func, true);
					if (func_oid != InvalidOid)
					{
						char		kind = get_func_prokind(func_oid);

						if (kind == PROKIND_PROCEDURE)
							grant->objtype = OBJECT_PROCEDURE;
						else
							grant->objtype = OBJECT_FUNCTION;

						break;
					}

					/* type */
					if (LookupTypeNameOid(NULL, makeTypeNameFromNameList(plan_name), true) != InvalidOid)
					{
						grant->objtype = OBJECT_TYPE;
						break;
					}
				}

				/* Adjust datatype structre if needed */
				if (grant->objtype == OBJECT_PROCEDURE || grant->objtype == OBJECT_FUNCTION)
					grant->objects = list_make1(func);
				else if (grant->objtype == OBJECT_TYPE)
					grant->objects = list_make1(plan_name);

				break;
			}
		default:
			break;
	}
}

/*
 * The column returned by XML nodes() carries Babelfish's internal context-node
 * tag, so like T-SQL it may only be used as the XML argument of exist(),
 * nodes(), query() or value(), or in IS [NOT] NULL.  Any other reference
 * would expose the tag to the client or persist it in user data.
 */
typedef struct XmlNodesColumnContext
{
	List	   *query_stack;	/* innermost Query first */
	List	   *from_calls;		/* nodes() calls of the FROM lists */
	const char *sourcetext;		/* text the locations point into, or NULL */
} XmlNodesColumnContext;

static bool check_xmlnodes_column_walker(Node *node, XmlNodesColumnContext *ctx);

/*
 * CONVERT, TRY_CAST and TRY_CONVERT become calls of sys helpers with these
 * name prefixes (babelfish_conv_helper_to_varchar, babelfish_try_cast_to_any,
 * babelfish_try_conv_to_date, ...), see TsqlFunctionConvert and
 * TsqlFunctionTryCast in the backend parser.
 */
#define XMLNODES_CONV_HELPER_PREFIX		"babelfish_conv_"
#define XMLNODES_TRY_CAST_HELPER_PREFIX	"babelfish_try_cast_"
#define XMLNODES_TRY_CONV_HELPER_PREFIX	"babelfish_try_conv_"

/* If funcid is a function in sys, copy its name to *name and return true */
static bool
get_sys_function_name(Oid funcid, NameData *name)
{
	HeapTuple	tuple;
	Form_pg_proc proc;
	bool		result;

	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(tuple))
		elog(ERROR, "cache lookup failed for function %u", funcid);
	proc = (Form_pg_proc) GETSTRUCT(tuple);
	result = proc->pronamespace == sys_schema_oid;
	if (result)
		*name = proc->proname;
	ReleaseSysCache(tuple);
	return result;
}

/* Is funcid the sys function with the given name? */
static bool
is_sys_function(Oid funcid, const char *funcname)
{
	NameData	name;

	return get_sys_function_name(funcid, &name) &&
		strcmp(NameStr(name), funcname) == 0;
}

/*
 * OIDs of the sys.bbf_xmlnodes() overloads, looked up once per session.  Any
 * pg_proc change (such as ALTER EXTENSION UPDATE) bumps the generation, and a
 * lookup that saw a bump while it ran, or failed, is not kept.
 */
static List *xmlnodes_funcids = NIL;
static bool xmlnodes_funcids_valid = false;
static uint64 xmlnodes_funcids_generation = 0;

static void
invalidate_xmlnodes_funcids(Datum arg, int cacheid, uint32 hashvalue)
{
	xmlnodes_funcids_valid = false;
	xmlnodes_funcids_generation++;
}

static bool
is_xmlnodes_funcid(Oid funcid)
{
	static bool callback_registered = false;

	if (!xmlnodes_funcids_valid)
	{
		uint64		generation;
		Oid			sys_oid;
		CatCList   *catlist;
		List	   *funcids = NIL;
		MemoryContext oldcontext;

		if (!callback_registered)
		{
			CacheRegisterSyscacheCallback(PROCOID, invalidate_xmlnodes_funcids,
										  (Datum) 0);
			callback_registered = true;
		}

		generation = xmlnodes_funcids_generation;
		sys_oid = get_namespace_oid("sys", false);
		catlist = SearchSysCacheList1(PROCNAMEARGSNSP,
									  CStringGetDatum("bbf_xmlnodes"));
		oldcontext = MemoryContextSwitchTo(TopMemoryContext);
		for (int i = 0; i < catlist->n_members; i++)
		{
			Form_pg_proc proc = (Form_pg_proc) GETSTRUCT(&catlist->members[i]->tuple);

			if (proc->pronamespace == sys_oid)
				funcids = lappend_oid(funcids, proc->oid);
		}
		MemoryContextSwitchTo(oldcontext);
		ReleaseSysCacheList(catlist);

		list_free(xmlnodes_funcids);
		xmlnodes_funcids = funcids;
		xmlnodes_funcids_valid = (generation == xmlnodes_funcids_generation);
	}
	return list_member_oid(xmlnodes_funcids, funcid);
}

/*
 * Is funcexpr a call of sys.bbf_xmlnodes()?  Every overload returns SETOF
 * xml, so other functions are rejected without a lookup.
 */
static bool
is_xmlnodes_call(Node *funcexpr)
{
	return funcexpr != NULL && IsA(funcexpr, FuncExpr) &&
		((FuncExpr *) funcexpr)->funcresulttype == XMLOID &&
		is_xmlnodes_funcid(((FuncExpr *) funcexpr)->funcid);
}

/*
 * If var refers to the result column of sys.bbf_xmlnodes(), return the
 * column's alias name, else NULL.  A whole-row reference to a nodes() alias is
 * built by the parser as a Var of its single column, so it is caught here too.
 *
 * Only Vars of the function's own range table entry are followed.  A Var of a
 * join or grouping entry would need a USING join, an aliased join or a
 * GROUP BY on the column; T-SQL has no USING or join alias, and xml has no
 * equality operator, so GROUP BY of the column fails in parse analysis.  The
 * grouped expressions themselves are walked like any other expression.  An
 * object defined in the PostgreSQL dialect can use an aliased join; such
 * objects are not checked when they are created either.
 */
static const char *
get_xmlnodes_column_name(Var *var, XmlNodesColumnContext *ctx)
{
	Query	   *query;
	RangeTblEntry *rte;
	ListCell   *lc;
	int			attno;

	if (var->varlevelsup >= list_length(ctx->query_stack) || var->varattno <= 0)
		return NULL;

	query = (Query *) list_nth(ctx->query_stack, var->varlevelsup);
	if (var->varno <= 0 || var->varno > list_length(query->rtable))
		return NULL;
	rte = rt_fetch(var->varno, query->rtable);
	if (rte->rtekind != RTE_FUNCTION)
		return NULL;

	/* Find which function of a ROWS FROM list produces this column */
	attno = var->varattno;
	foreach(lc, rte->functions)
	{
		RangeTblFunction *rtfunc = (RangeTblFunction *) lfirst(lc);

		if (attno <= rtfunc->funccolcount)
		{
			if (!is_xmlnodes_call(rtfunc->funcexpr))
				return NULL;
			/* the parser names every column of a function entry */
			if (var->varattno > list_length(rte->eref->colnames))
				elog(ERROR, "no alias for column %d of nodes()", var->varattno);
			return strVal(list_nth(rte->eref->colnames, var->varattno - 1));
		}
		attno -= rtfunc->funccolcount;
	}
	return NULL;
}

/* Position of the XML argument of a sys XML method function, or -1 */
static int
xml_method_xml_argno(Oid funcid)
{
	if (is_sys_function(funcid, "bbf_xmlvalue"))
		return 2;
	if (is_sys_function(funcid, "bbf_xmlquery") ||
		is_sys_function(funcid, "bbf_xmlexist") ||
		is_sys_function(funcid, "bbf_xmlnodes"))
		return 1;
	return -1;
}

/*
 * Arguments of a node that may be a conversion: the single argument of a
 * coercion node, or the argument list of a FuncExpr.  False for other nodes.
 */
static bool
get_conversion_args(Node *node, Node **arg, List **args)
{
	*arg = NULL;
	*args = NIL;
	switch (nodeTag(node))
	{
		case T_CoerceViaIO:
			*arg = (Node *) ((CoerceViaIO *) node)->arg;
			return true;
		case T_RelabelType:
			*arg = (Node *) ((RelabelType *) node)->arg;
			return true;
		case T_CoerceToDomain:
			*arg = (Node *) ((CoerceToDomain *) node)->arg;
			return true;
		case T_FuncExpr:
			*args = ((FuncExpr *) node)->args;
			return true;
		default:
			return false;
	}
}

/*
 * Is node a type conversion?  T-SQL CAST, CONVERT, TRY_CAST and TRY_CONVERT
 * become coercion nodes or calls to the sys conversion helpers.  Sets
 * *is_explicit when node is the conversion the user wrote.
 */
static bool
is_conversion_node(Node *node, bool *is_explicit)
{
	CoercionForm format;

	switch (nodeTag(node))
	{
		case T_CoerceViaIO:
			format = ((CoerceViaIO *) node)->coerceformat;
			break;
		case T_RelabelType:
			format = ((RelabelType *) node)->relabelformat;
			break;
		case T_CoerceToDomain:
			format = ((CoerceToDomain *) node)->coercionformat;
			break;
		case T_FuncExpr:
			format = ((FuncExpr *) node)->funcformat;
			if (format == COERCE_EXPLICIT_CALL)
			{
				NameData	name;

				*is_explicit = get_sys_function_name(((FuncExpr *) node)->funcid, &name) &&
					(strncmp(NameStr(name), XMLNODES_CONV_HELPER_PREFIX,
							 strlen(XMLNODES_CONV_HELPER_PREFIX)) == 0 ||
					 strncmp(NameStr(name), XMLNODES_TRY_CAST_HELPER_PREFIX,
							 strlen(XMLNODES_TRY_CAST_HELPER_PREFIX)) == 0 ||
					 strncmp(NameStr(name), XMLNODES_TRY_CONV_HELPER_PREFIX,
							 strlen(XMLNODES_TRY_CONV_HELPER_PREFIX)) == 0);
				return *is_explicit;
			}
			if (format != COERCE_EXPLICIT_CAST && format != COERCE_IMPLICIT_CAST)
				return false;
			break;
		default:
			return false;
	}
	*is_explicit = (format == COERCE_EXPLICIT_CAST);
	return true;
}

/*
 * If a chain of conversions starting at node leads to the nodes() column,
 * return the column's name, else NULL.
 */
static const char *
conversion_xmlnodes_column(Node *node, XmlNodesColumnContext *ctx)
{
	Node	   *single;
	List	   *args;
	int			nargs;

	check_stack_depth();

	if (!get_conversion_args(node, &single, &args))
		return NULL;
	nargs = single ? 1 : list_length(args);

	for (int i = 0; i < nargs; i++)
	{
		Node	   *arg = single ? single : (Node *) list_nth(args, i);
		const char *colname;
		bool		is_explicit;

		if (arg == NULL)
			continue;
		if (IsA(arg, Var))
			colname = get_xmlnodes_column_name((Var *) arg, ctx);
		else if ((colname = conversion_xmlnodes_column(arg, ctx)) != NULL &&
				 !is_conversion_node(arg, &is_explicit))
			colname = NULL;
		if (colname)
			return colname;
	}
	return NULL;
}

/* Location of a conversion node, or -1 */
static int
conversion_location(Node *node)
{
	switch (nodeTag(node))
	{
		case T_CoerceViaIO:
			return ((CoerceViaIO *) node)->location;
		case T_RelabelType:
			return ((RelabelType *) node)->location;
		case T_CoerceToDomain:
			return ((CoerceToDomain *) node)->location;
		case T_FuncExpr:
			return ((FuncExpr *) node)->location;
		default:
			return -1;
	}
}

/*
 * Is there an explicit conversion of the column below node?  Two nodes are
 * internal steps of the conversion above them, not conversions of their own:
 * a conversion helper under the cast that CONVERT, TRY_CAST or TRY_CONVERT
 * puts on top of it (same location), and the cast to text that TRY_CAST and
 * TRY_CONVERT put in front of babelfish_try_cast_to_any.  Stored views keep
 * no locations, so there a helper under a cast counts as part of the cast.
 */
static bool
has_inner_explicit_conversion(Node *node, XmlNodesColumnContext *ctx)
{
	Node	   *single;
	List	   *args;
	int			nargs;
	bool		node_is_helper;

	check_stack_depth();

	if (!get_conversion_args(node, &single, &args))
		return false;
	nargs = single ? 1 : list_length(args);
	node_is_helper = IsA(node, FuncExpr) &&
		((FuncExpr *) node)->funcformat == COERCE_EXPLICIT_CALL;

	for (int i = 0; i < nargs; i++)
	{
		Node	   *arg = single ? single : (Node *) list_nth(args, i);
		bool		is_explicit;
		bool		arg_is_helper;
		bool		internal;

		if (arg == NULL || IsA(arg, Var))
			continue;
		if (conversion_xmlnodes_column(arg, ctx) == NULL ||
			!is_conversion_node(arg, &is_explicit))
			continue;
		arg_is_helper = IsA(arg, FuncExpr) &&
			((FuncExpr *) arg)->funcformat == COERCE_EXPLICIT_CALL;

		if (node_is_helper)
			internal = i == 0 && !arg_is_helper && exprType(arg) == TEXTOID &&
				(conversion_location(arg) == conversion_location(node) ||
				 conversion_location(arg) < 0 || conversion_location(node) < 0) &&
				is_sys_function(((FuncExpr *) node)->funcid, "babelfish_try_cast_to_any");
		else
			internal = arg_is_helper &&
				conversion_location(arg) == conversion_location(node);

		if (is_explicit && !internal &&
			(!IsA(arg, FuncExpr) || arg_is_helper ||
			 ((FuncExpr *) arg)->funcformat == COERCE_EXPLICIT_CAST))
			return true;
		if (has_inner_explicit_conversion(arg, ctx))
			return true;
	}
	return false;
}

static bool
is_explicit_conversion_of_xmlnodes_column(Node *node, XmlNodesColumnContext *ctx)
{
	bool		is_explicit;

	if (!IsA(node, CoerceViaIO) && !IsA(node, RelabelType) &&
		!IsA(node, CoerceToDomain) && !IsA(node, FuncExpr))
		return false;

	/* Check the cheap structural condition before any catalog lookup */
	if (conversion_xmlnodes_column(node, ctx) == NULL ||
		!is_conversion_node(node, &is_explicit) || !is_explicit)
		return false;

	/* Report the innermost explicit conversion, the one applied to the column */
	return !has_inner_explicit_conversion(node, ctx);
}

/*
 * SELECT @v = expr becomes sys.pltsql_assign_var(dno, cast((expr) as <type of
 * @v>)), and @v op= expr becomes sys.pltsql_assign_var(dno, @v op cast((expr)
 * as <type of @v>)), with a one-character op.  If val holds that added cast
 * and it is applied to the column directly, return the column's name: the
 * user wrote no conversion.  The added cast is told apart from one the user
 * wrote by its position in that text, after the dno constant and the
 * operator.  The text is generated by the ANTLR rewrite, so the layout is
 * fixed: the dno digits, then ", ", then for op= the target variable, a
 * one-character operator and one space.  If that layout ever changes the
 * positions do not match, and the assignment reports the conversion error
 * instead of the direct-use error; the statement is still rejected.
 */
static const char *
assigned_xmlnodes_column(FuncExpr *assign, Node *val, XmlNodesColumnContext *ctx)
{
	Const	   *dno = (Const *) linitial(assign->args);
	int			start;

	if (!IsA(dno, Const) || dno->constisnull || dno->consttype != INT4OID ||
		dno->location < 0)
		return NULL;
	start = dno->location + snprintf(NULL, 0, "%d", DatumGetInt32(dno->constvalue)) + 2;

	val = strip_implicit_coercions(val);
	if (conversion_location(val) != start && IsA(val, OpExpr) &&
		list_length(((OpExpr *) val)->args) == 2 &&
		IsA(strip_implicit_coercions(linitial(((OpExpr *) val)->args)), Param) &&
		exprLocation(strip_implicit_coercions(linitial(((OpExpr *) val)->args))) == start &&
		((OpExpr *) val)->location >= 0)
	{
		start = ((OpExpr *) val)->location + 2;
		val = strip_implicit_coercions(lsecond(((OpExpr *) val)->args));
	}

	if (conversion_location(val) == start &&
		is_explicit_conversion_of_xmlnodes_column(val, ctx))
		return conversion_xmlnodes_column(val, ctx);
	return NULL;
}

/*
 * Was var expanded from a bare * select item?  T-SQL accepts
 * EXISTS (SELECT * FROM ... nodes() ...), but rejects alias.* of the nodes()
 * alias and a column named in the select list.  The parser gives the Vars of
 * * the location of the *, and those of alias.* the location of the alias.
 */
static bool
is_bare_star(Var *var, XmlNodesColumnContext *ctx)
{
	return ctx->sourcetext != NULL && var->location >= 0 &&
		strnlen(ctx->sourcetext, var->location + 1) > var->location &&
		ctx->sourcetext[var->location] == '*';
}

/*
 * Check the subquery of EXISTS without the select items that come from a bare
 * *, since EXISTS does not use them.  Without the query text (in the planner
 * hook, where stored views keep no locations) every plain column of the
 * select list is left out: the post-parse check has seen the statement with
 * its text, and EXISTS returns no column.
 */
static bool
check_exists_subquery(Query *subquery, XmlNodesColumnContext *ctx)
{
	Query		copy = *subquery;
	ListCell   *lc;

	copy.targetList = NIL;
	foreach(lc, subquery->targetList)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);

		if (tle->ressortgroupref == 0 && IsA(tle->expr, Var) &&
			(ctx->sourcetext == NULL || is_bare_star((Var *) tle->expr, ctx)))
			continue;
		copy.targetList = lappend(copy.targetList, tle);
	}
	return check_xmlnodes_column_walker((Node *) &copy, ctx);
}

/*
 * The message texts below follow T-SQL.  Each is kept as one string, as
 * elsewhere, so that it can be found by searching.
 */
static void
report_xmlnodes_column_direct_use(const char *colname)
{
	ereport(ERROR,
			(errcode(ERRCODE_INVALID_COLUMN_REFERENCE),
			 errmsg("The column '%s' that was returned from the nodes() method cannot be used directly. It can only be used with one of the four XML data type methods, exist(), nodes(), query(), and value(), or in IS NULL and IS NOT NULL checks.", colname)));
}

static bool
check_xmlnodes_column_walker(Node *node, XmlNodesColumnContext *ctx)
{
	if (node == NULL)
		return false;

	check_stack_depth();

	if (IsA(node, Query))
	{
		bool		result;

		ListCell   *lc;

		/* Calls of sys.bbf_xmlnodes() in FROM are the nodes() method */
		foreach(lc, ((Query *) node)->rtable)
		{
			RangeTblEntry *rte = (RangeTblEntry *) lfirst(lc);
			ListCell   *lc2;

			if (rte->rtekind != RTE_FUNCTION)
				continue;
			foreach(lc2, rte->functions)
				ctx->from_calls = lappend(ctx->from_calls,
										  ((RangeTblFunction *) lfirst(lc2))->funcexpr);
		}

		/*
		 * A join's alias list holds a Var for every column of both inputs,
		 * referenced or not, so walking it would reject every join with a
		 * nodes() source.  References to columns are Vars of the inputs.
		 */
		ctx->query_stack = lcons(node, ctx->query_stack);
		result = query_tree_walker((Query *) node, check_xmlnodes_column_walker,
								   ctx, QTW_IGNORE_JOINALIASES);
		ctx->query_stack = list_delete_first(ctx->query_stack);
		return result;
	}

	if (IsA(node, Var))
	{
		const char *colname = get_xmlnodes_column_name((Var *) node, ctx);

		if (colname)
			report_xmlnodes_column_direct_use(colname);
		return false;
	}

	if (IsA(node, NullTest) && IsA(((NullTest *) node)->arg, Var))
		return false;

	if (IsA(node, SubLink) && ((SubLink *) node)->subLinkType == EXISTS_SUBLINK &&
		IsA(((SubLink *) node)->subselect, Query))
		return check_exists_subquery((Query *) ((SubLink *) node)->subselect, ctx);

	/* An explicit conversion of the column raises its own error */
	if (is_explicit_conversion_of_xmlnodes_column(node, ctx))
	{
		Oid			typid = exprType(node);
		char	   *typname;

		/* Like T-SQL, print the type without length or precision */
		typname = tsql_format_type_extended(typid, -1, FORMAT_TYPE_TYPEMOD_GIVEN);
		if (exprTypmod(node) < 0 &&
			(strcmp(typname, "varchar") == 0 || strcmp(typname, "nvarchar") == 0 ||
			 strcmp(typname, "varbinary") == 0))
			typname = psprintf("%s(max)", typname);

		ereport(ERROR,
				(errcode(ERRCODE_CANNOT_COERCE),
				 errmsg("The column that was returned from the nodes() method cannot be converted to the data type %s. It can only be used with one of the four XML data type methods, exist(), nodes(), query(), and value(), or in IS NULL and IS NOT NULL checks.", typname)));
	}

	if (IsA(node, FuncExpr))
	{
		FuncExpr   *func = (FuncExpr *) node;
		ListCell   *lc;
		int			argno = 0;
		int			xml_argno = -2; /* not looked up yet */

		/*
		 * Outside FROM, a direct call of the function behind nodes() would
		 * return the tagged rows themselves.  T-SQL has no such function.
		 */
		if (is_xmlnodes_call(node) && !list_member_ptr(ctx->from_calls, node))
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("function %s can only be used through the xml nodes() method",
							format_procedure(func->funcid))));

		foreach(lc, func->args)
		{
			Node	   *arg = (Node *) lfirst(lc);
			const char *colname;

			if (IsA(arg, Var) && get_xmlnodes_column_name((Var *) arg, ctx))
			{
				if (xml_argno == -2)
					xml_argno = xml_method_xml_argno(func->funcid);
				if (argno == xml_argno)
				{
					argno++;
					continue;
				}
			}
			else if (argno == 1 && list_length(func->args) == 2 &&
					 func->funcformat == COERCE_EXPLICIT_CALL &&
					 (colname = assigned_xmlnodes_column(func, arg, ctx)) != NULL &&
					 is_sys_function(func->funcid, "pltsql_assign_var"))
				report_xmlnodes_column_direct_use(colname);
			if (check_xmlnodes_column_walker(arg, ctx))
				return true;
			argno++;
		}
		return false;
	}

	return expression_tree_walker(node, check_xmlnodes_column_walker, ctx);
}

/* Does the query, at any level, call sys.bbf_xmlnodes()? */
static bool
contains_xmlnodes_rte_walker(Node *node, void *context)
{
	if (node == NULL)
		return false;

	if (IsA(node, Query))
	{
		ListCell   *lc;

		foreach(lc, ((Query *) node)->rtable)
		{
			RangeTblEntry *rte = (RangeTblEntry *) lfirst(lc);
			ListCell   *lc2;

			if (rte->rtekind != RTE_FUNCTION)
				continue;
			foreach(lc2, rte->functions)
			{
				if (is_xmlnodes_call(((RangeTblFunction *) lfirst(lc2))->funcexpr))
					return true;
			}
		}
		return query_tree_walker((Query *) node, contains_xmlnodes_rte_walker, context, 0);
	}

	/* is_xmlnodes_call() tests the node type itself */
	if (is_xmlnodes_call(node))
		return true;

	return expression_tree_walker(node, contains_xmlnodes_rte_walker, context);
}

/*
 * Called after parse analysis, and again from the planner hook because views,
 * rules and policies are stored already analyzed, so objects created before
 * the check existed are only seen after rewrite.  Queries that do not call
 * nodes() pay only the search for it, which walks every expression: the
 * parser does not flag every place a set-returning function can appear.
 *
 * sourcetext is the statement text the parser's locations point into
 * (pstate->p_sourcetext after parse analysis).  The planner hook passes NULL:
 * it has no text, and stored views keep no locations.  Only the EXISTS rule
 * reads it.
 */
void
check_xmlnodes_column_usage(Query *query, const char *sourcetext)
{
	XmlNodesColumnContext ctx = {NIL, NIL, sourcetext};

	if (contains_xmlnodes_rte_walker((Node *) query, NULL))
		(void) check_xmlnodes_column_walker((Node *) query, &ctx);
}

static void
pltsql_post_parse_analyze(ParseState *pstate, Query *query, JumbleState *jstate)
{

	if (prev_post_parse_analyze_hook)
		prev_post_parse_analyze_hook(pstate, query, jstate);

	if (query->commandType == CMD_UTILITY && nodeTag((Node *) (query->utilityStmt)) == T_CreateStmt)
		set_current_query_is_create_tbl_check_constraint(query->utilityStmt);

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	(void) mark_outside_view((Query*) query);
	checkForAuto(query);
	check_xmlnodes_column_usage(query, pstate->p_sourcetext);

	if (query->commandType == CMD_INSERT)
	{
		ListCell   *lc;
		bool		has_ident = false;

		/* Loop through column attribute list */
		foreach(lc, query->targetList)
		{
			TargetEntry *tle = (TargetEntry *) lfirst(lc);
			TupleDesc	tupdesc = RelationGetDescr(pstate->p_target_relation);
			int			attr_num = tle->resno - 1;
			Form_pg_attribute attr;

			attr = TupleDescAttr(tupdesc, attr_num);

			/* Check if explicitly inserting into identity column. */
			if (attr->attidentity)
			{
				has_ident = true;
			}

			/* Disallow insert into a ROWVERSION column */
			if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (attr->atttypid))
			{
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("Cannot insert an explicit value into a timestamp column.")));
			}
		}

		/* Set to override value if IDENTITY_INSERT */
		if (tsql_identity_insert.valid)
		{
			Oid			schema_oid = RelationGetNamespace(pstate->p_target_relation);
			char	   *rel_name = RelationGetRelationName(pstate->p_target_relation);
			Oid			rel_oid = get_relname_relid(rel_name, schema_oid);

			if (rel_oid == tsql_identity_insert.rel_oid)
			{
				ColumnRef  *n;
				ResTarget  *rt;
				ReturningClause	*returningClause = NULL;

				if (!has_ident)
					ereport(ERROR,
							(errcode(ERRCODE_UNDEFINED_COLUMN),
							 errmsg("Explicit value must be specified for identity column in table '%s' when IDENTITY_INSERT is set to ON", rel_name)));

				query->override = OVERRIDING_SYSTEM_VALUE;

				n = makeNode(ColumnRef);
				n->fields = list_make1(makeNode(A_Star));
				n->location = query->stmt_location;

				rt = makeNode(ResTarget);
				rt->name = NULL;
				rt->indirection = NIL;
				rt->val = (Node *) n;
				rt->location = query->stmt_location;

				returningClause = makeNode(ReturningClause);
				returningClause->exprs = list_make1(rt);
				returningClause->options = NIL;

				pstate->p_namespace = NIL;
				addNSItemToQuery(pstate, pstate->p_target_nsitem, false, true, true);
				transformReturningClause(pstate, query,
															  returningClause,
															  EXPR_KIND_RETURNING);
			}
			else
			{
				/* Double check the validity to avoid redundant checks */
				if (!get_rel_name(tsql_identity_insert.rel_oid))
					tsql_identity_insert.valid = false;
			}
		}
	}
	else if (query->commandType == CMD_SELECT)
	{
		if (pltsql_current_query_is_view_definition)
		{
			/* This is a SELECT query, which is part of a view definition.
			 * Check if CREATE VIEW is allowed as per binding rules.
			 * This check will happen when calling parse_analyze_fixed_params() present in DefineView()
			 */
			check_view_binding_dependencies(query);
		}
	}
	else if (query->commandType == CMD_UTILITY)
	{
		Node	   *parsetree = query->utilityStmt;

		switch (nodeTag(parsetree))
		{
			case T_CreateFunctionStmt:
			{
				ListCell 		*option;
				CreateTrigStmt *trigStmt;
				Relation rel;
				foreach (option, ((CreateFunctionStmt *) parsetree)->options){
					DefElem *defel = (DefElem *) lfirst(option);
					if (strcmp(defel->defname, "trigStmt") == 0)
					{
						trigStmt = (CreateTrigStmt *) defel->arg;
						rel = table_openrv(trigStmt->relation, ShareRowExclusiveLock);
						if (rel->rd_islocaltemp){
							ereport(ERROR,
							(errcode(ERRCODE_WRONG_OBJECT_TYPE),
							errmsg("Cannot create trigger on a temporary object."),
							"Cannot create trigger on a temporary object."
							));
						}
						table_close(rel, NoLock);
					}
				}
			}
			break;
			case T_CreateStmt:
				{
					CreateStmt *stmt = (CreateStmt *) parsetree;
					ListCell   *elements;
					bool		seen_identity = false;
					bool		seen_rowversion = false;
					char	   *rowversion_column_name = NULL;

					foreach(elements, stmt->tableElts)
					{
						Node	   *element = lfirst(elements);

						switch (nodeTag(element))
						{
							case T_ColumnDef:
								check_invalid_column_constraints(stmt->relation,
																   (ColumnDef *) element);
								if (is_identity_constraint((ColumnDef *) element))
								{
									if (seen_identity)
										ereport(ERROR,
												(errcode(ERRCODE_INVALID_TABLE_DEFINITION),
												 errmsg("Only one identity column is allowed in a table")));
									seen_identity = true;
								}
								if (is_rowversion_column(pstate, (ColumnDef *) element))
								{
									ColumnDef  *def = (ColumnDef *) element;

									if (seen_rowversion)
										ereport(ERROR,
												(errcode(ERRCODE_INVALID_TABLE_DEFINITION),
												 errmsg("Only one timestamp column is allowed in a table.")));
									seen_rowversion = true;
									rowversion_column_name = def->colname;
									validate_rowversion_column_constraints(def);
									def->constraints = lappend(def->constraints, get_rowversion_default_constraint(def->typeName));
								}
								break;
							case T_Constraint:
								{
									Constraint *c = (Constraint *) element;

									if (rowversion_column_name)
										validate_rowversion_table_constraint(c, rowversion_column_name);
								}
								break;
							default:
								break;
						}
					}
				}
				break;

			case T_AlterTableStmt:
				{
					AlterTableStmt *atstmt = (AlterTableStmt *) parsetree;
					ListCell   *lcmd;
					bool		seen_identity = false;
					bool		seen_rowversion = false;
					Oid			relid;
					Relation	rel;
					TupleDesc	tupdesc;
					AttrNumber	attr_num;
					char	   *rowversion_column_name = NULL;

					/* Search through existing relation attributes */
					relid = RangeVarGetRelid(atstmt->relation, NoLock, false);
					rel = RelationIdGetRelation(relid);
					tupdesc = RelationGetDescr(rel);

					for (attr_num = 0; attr_num < tupdesc->natts; attr_num++)
					{
						Form_pg_attribute attr;

						attr = TupleDescAttr(tupdesc, attr_num);

						/* Skip dropped columns */
						if (attr->attisdropped)
							continue;

						/* Check for identity attribute */
						if (attr->attidentity)
							seen_identity = true;

						/* Check for rowversion attribute */
						if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (attr->atttypid))
						{
							seen_rowversion = true;
							rowversion_column_name = NameStr(attr->attname);
						}
					}

					RelationClose(rel);

					foreach(lcmd, atstmt->cmds)
					{
						AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lcmd);

						switch (cmd->subtype)
						{
							case AT_AddColumn:
								check_invalid_column_constraints(atstmt->relation,
																   castNode(ColumnDef, cmd->def));
								if (is_identity_constraint(castNode(ColumnDef, cmd->def)))
								{
									if (seen_identity)
										ereport(ERROR,
												(errcode(ERRCODE_INVALID_TABLE_DEFINITION),
												 errmsg("Only one identity column is allowed in a table")));
									seen_identity = true;
								}
								if (is_rowversion_column(pstate, castNode(ColumnDef, cmd->def)))
								{
									ColumnDef  *def = castNode(ColumnDef, cmd->def);

									if (seen_rowversion)
										ereport(ERROR,
												(errcode(ERRCODE_INVALID_TABLE_DEFINITION),
												 errmsg("Only one timestamp column is allowed in a table.")));
									seen_rowversion = true;
									rowversion_column_name = def->colname;
									validate_rowversion_column_constraints(def);
									def->constraints = lappend(def->constraints, get_rowversion_default_constraint(def->typeName));
								}
								break;
							case AT_AddConstraint:
								{
									Constraint *c = castNode(Constraint, cmd->def);
									const char *rv = rowversion_column_name;

									check_invalid_constraints(atstmt->relation, c);

									if (rowversion_column_name)
										validate_rowversion_table_constraint(c, rowversion_column_name);

									/*
									 * Reject a named DEFAULT on the
									 * rowversion column, as AT_ColumnDefault
									 * does.
									 */
									if (rv)
										reject_rowversion_default(c, rv);
								}
								break;
							case AT_AlterColumnType:
								{
									int			colnamelen = strlen(cmd->name);

									/*
									 * Check if rowversion column type is
									 * being changed.
									 */
									if (rowversion_column_name != NULL &&
										strlen(rowversion_column_name) == colnamelen)
									{
										bool		found = false;

										if (pltsql_case_insensitive_identifiers)
										{
											char	   *colname = downcase_identifier(cmd->name, colnamelen, false, false);
											char	   *dc_rv_name = downcase_identifier(rowversion_column_name, colnamelen, false, false);

											if (strncmp(dc_rv_name, colname, colnamelen) == 0)
												found = true;
										}
										else if (strncmp(rowversion_column_name, cmd->name, colnamelen) == 0)
										{
											found = true;
										}

										if (found)
											ereport(ERROR,
													(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
													 errmsg("Cannot alter column \"%s\" because it is timestamp.", cmd->name)));
									}

									/*
									 * Check if a column type is being changed
									 * to rowversion.
									 */
									if (is_rowversion_column(pstate, castNode(ColumnDef, cmd->def)))
										ereport(ERROR,
												(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
												 errmsg("Cannot alter column \"%s\" to be data type timestamp.", cmd->name)));
								}
								break;
							case AT_ColumnDefault:
								{
									int			colnamelen = strlen(cmd->name);

									if (nodeTag(cmd->def) == T_FuncCall)
									{
										if (atstmt->relation->relpersistence == RELPERSISTENCE_TEMP && 
											!checkAndSetTsqlSystemFunc(castNode(FuncCall, cmd->def)))
										{
											ereport(ERROR,
													(errcode(ERRCODE_INVALID_COLUMN_DEFINITION),
													errmsg("User-defined functions, partition functions, and column references are not allowed in expressions in this context.")));
										}
									}

									/*
									 * Disallow defaults on a rowversion
									 * column.
									 */
									if (rowversion_column_name != NULL &&
										strlen(rowversion_column_name) == colnamelen)
									{
										bool		found = false;

										if (pltsql_case_insensitive_identifiers)
										{
											char	   *colname = downcase_identifier(cmd->name, colnamelen, false, false);
											char	   *dc_rv_name = downcase_identifier(rowversion_column_name, colnamelen, false, false);

											if (strncmp(dc_rv_name, colname, colnamelen) == 0)
												found = true;
										}
										else if (strncmp(rowversion_column_name, cmd->name, colnamelen) == 0)
										{
											found = true;
										}

										if (found)
											ereport(ERROR,
													(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
													 errmsg("Defaults cannot be created on columns of data type timestamp.")));
									}
								}
								break;
							default:
								break;
						}
					}
				}
				break;
			case T_CreateTableAsStmt:
				{
					CreateTableAsStmt *stmt = (CreateTableAsStmt *) parsetree;
					Node	   *n = stmt->query;

					if (n && n->type == T_Query)
					{
						Query	   *q = (Query *) n;

						if (q->commandType == CMD_SELECT)
						{
							ListCell   *t;
							bool		seen_rowversion = false;

							/*
							 * Varify if SELECT INTO ... statement not
							 * inserting multiple rowversion columns.
							 */
							foreach(t, q->targetList)
							{
								TargetEntry *tle = (TargetEntry *) lfirst(t);
								Oid			typeid = InvalidOid;

								if (!tle->resjunk)
									typeid = exprType((Node *) tle->expr);

								if (OidIsValid(typeid) && (*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (typeid))
								{
									if (seen_rowversion)
										ereport(ERROR,
												(errcode(ERRCODE_INVALID_TABLE_DEFINITION),
												 errmsg("Only one timestamp column is allowed in a table.")));
									seen_rowversion = true;
								}
							}

						}
					}
				}
				break;
			default:
				break;
		}
	}
	else if (query->commandType == CMD_UPDATE)
	{
		ListCell   *lc;

		/* Disallow updating a ROWVERSION column */
		foreach(lc, query->targetList)
		{
			TargetEntry *tle = (TargetEntry *) lfirst(lc);
			TupleDesc	tupdesc = RelationGetDescr(pstate->p_target_relation);
			int			attr_num = tle->resno - 1;
			Form_pg_attribute attr;

			attr = TupleDescAttr(tupdesc, attr_num);

			if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (attr->atttypid) && !IsA(tle->expr, SetToDefault))
			{
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("Cannot update a timestamp column.")));
			}
		}
	}
}

/*
 * ============================================================================
 * FOR JSON/XML AUTO shared support functions
 *
 * Both FOR JSON AUTO and FOR XML AUTO share the same post_parse_analyze logic:
 * walking the query tree, matching columns to source tables, assigning nesting
 * levels, and encoding metadata. The difference is how metadata is stored:
 * - JSON AUTO: renames target entry resname to "JSONAUTOALIAS.level.table.col"
 * - XML AUTO: builds a metadata string "level.table.col,..." and injects it
 *   into the aggregate's 9th argument
 * ============================================================================
 */

/*
 * Cached OIDs for the FOR XML/JSON AUTO aggregate functions.
 * Populated lazily on first use via init_for_auto_agg_oids.
 */
static Oid for_xml_agg_oid = InvalidOid;
static Oid for_xml_text_agg_oid = InvalidOid;
static Oid for_json_agg_oid = InvalidOid;

/*
 * lookup_proc_oid_by_qualname - resolve a qualified function name to its
 * OID via to_regproc().  Errors if the name is missing or ambiguous.
 */
static Oid
lookup_proc_oid_by_qualname(const char *qualname)
{
	LOCAL_FCINFO(fcinfo, 1);
	Datum		result;

	InitFunctionCallInfoData(*fcinfo, NULL, 1, InvalidOid, NULL, NULL);
	fcinfo->args[0].value = CStringGetTextDatum(qualname);
	fcinfo->args[0].isnull = false;

	result = to_regproc(fcinfo);
	if (fcinfo->isnull || !OidIsValid(DatumGetObjectId(result)))
		elog(ERROR, "could not find function \"%s\"", qualname);
	return DatumGetObjectId(result);
}

static void
init_for_auto_agg_oids(void)
{
	if (!OidIsValid(get_namespace_oid("sys", true)))
		return;

	if (creating_extension)
		return;

	for_xml_agg_oid = lookup_proc_oid_by_qualname("sys.tsql_select_for_xml_agg");
	for_xml_text_agg_oid = lookup_proc_oid_by_qualname("sys.tsql_select_for_xml_text_agg");
	for_json_agg_oid = lookup_proc_oid_by_qualname("sys.tsql_select_for_json_agg");
}

/*
 * isForAuto - Check if a target list represents a FOR JSON/XML AUTO query
 *
 * For JSON: checks resname == "json" and mode value == 0
 * For XML: checks resname == "xml" and mode value == 1
 * Also handles nested FuncExpr (type coercion wrapper).
 */
static bool
isForAuto(List *target, ForAutoMode mode)
{
	const char *resname = (mode == FOR_AUTO_JSON) ? "json" : "xml";
	int mode_value = (mode == FOR_AUTO_JSON) ? 0 : 1;
	Oid agg_oid1;
	Oid agg_oid2;
	Aggref *agg = NULL;

	/* Prefetch aggregate OIDs on first call */
	if (!OidIsValid(for_xml_agg_oid) ||
		!OidIsValid(for_xml_text_agg_oid) ||
		!OidIsValid(for_json_agg_oid))
		init_for_auto_agg_oids();

	if (mode == FOR_AUTO_JSON)
	{
		agg_oid1 = for_json_agg_oid;
		agg_oid2 = InvalidOid;	/* JSON mode has no text-variant aggregate */

		/* If the JSON aggregate isn't resolved yet, fall back to false */
		if (!OidIsValid(agg_oid1))
			return false;
	}
	else
	{
		agg_oid1 = for_xml_agg_oid;
		agg_oid2 = for_xml_text_agg_oid;

		/* If neither XML aggregate is resolved yet, fall back to false */
		if (!OidIsValid(agg_oid1) && !OidIsValid(agg_oid2))
			return false;
	}

	/*
	 * The query structure we're looking for:
	 *
	 * TargetEntry (resname = "xml" or "json")
	 * -> FuncExpr (wrapper function: xml/json output)
	 * -> args[0]: Aggref (tsql_select_for_xml_agg or tsql_select_for_xml_text_agg)
	 * -> args[1]: TargetEntry
	 * -> expr: Const (INT4, value = mode: 0=JSON_AUTO, 1=XML_AUTO)
	 *
	 * The Aggref may also be nested inside another FuncExpr (type coercion).
	 */

	if (target != NULL && list_length(target) > 0)
	{
		ListCell *lc = list_head(target);
		if (lc != NULL && nodeTag(lfirst(lc)) == T_TargetEntry)
		{
			TargetEntry *te = lfirst_node(TargetEntry, lc);
			if (te && te->resname && strcmp(te->resname, resname) == 0 &&
				te->expr != NULL && nodeTag(te->expr) == T_FuncExpr)
			{
				List *args = ((FuncExpr *) te->expr)->args;
				if (args != NULL && list_length(args) > 0)
				{
					Node *firstArg = linitial(args);

					/* Extract Aggref: either direct or nested inside a FuncExpr (TYPE case) */
					if (nodeTag(firstArg) == T_Aggref)
						agg = (Aggref *) firstArg;
					else if (nodeTag(firstArg) == T_FuncExpr)
					{
						FuncExpr *innerFunc = (FuncExpr *) firstArg;
						List *innerArgs = innerFunc->args;
						if (innerArgs != NULL && list_length(innerArgs) > 0 &&
							nodeTag(linitial(innerArgs)) == T_Aggref)
							agg = (Aggref *) linitial(innerArgs);
					}

					/* Validate the Aggref is the expected FOR AUTO aggregate */
					if (agg != NULL)
					{
						List *aggargs = agg->args;
						if (agg->aggfnoid != agg_oid1 && agg->aggfnoid != agg_oid2)
							return false;
						if (aggargs != NULL && list_length(aggargs) > 1 &&
							nodeTag(lsecond(aggargs)) == T_TargetEntry)
						{
							TargetEntry *te2 = lsecond_node(TargetEntry, aggargs);
							if (te2->expr != NULL && nodeTag(te2->expr) == T_Const)
							{
								Const *c = (Const *) te2->expr;
								if (c->consttype == INT4OID && c->constvalue == mode_value)
									return true;
							}
						}
					}
				}
			}
		}
	}
	return false;
}

/*
 * handleForAuto - Process FOR JSON/XML AUTO queries
 *
 * @param wrapperQuery: The outer query containing FOR AUTO clause
 * @param ctx: Context for processing FOR AUTO clause
 *        ->cteList: cteList set in the tree walker
 *        ->ctenameIdxHash: Hash table containing CTE names and their indices.
 * @return: true if it's a FOR AUTO query, false if not
 *
 * Validates that the query has at least one valid source table and processes
 * the target columns for nesting. Follows T-SQL behavior by reporting
 * "at least one table" error when no valid sources are found.
 *
 * Valid source types: RTE_RELATION, RTE_SUBQUERY, RTE_CTE, RTE_NAMEDTUPLESTORE,
 *                    RTE_GROUP, user-defined RTE_FUNCTION
 */
static bool
handleForAuto(Query *wrapperQuery, ForAutoContext *ctx)
{
	Query			   *origQuery;
	List			   *wrapperTarget = wrapperQuery->targetList;
	List			   *wrapperRtable;
	List			   *origqRtable;
	ListCell		   *lc;
	Alias			   *wrapperRteAlias;
	RangeTblEntry	   *wrapperRte = NULL;
	bool				hasValidSrc = false;
	ForAutoMode			mode;

	/* Detect mode: try JSON AUTO first, then XML AUTO */
	if (isForAuto(wrapperTarget, FOR_AUTO_JSON))
		mode = FOR_AUTO_JSON;
	else if (isForAuto(wrapperTarget, FOR_AUTO_XML))
		mode = FOR_AUTO_XML;
	else
		return false;

	wrapperRtable = (List *) wrapperQuery->rtable;
	if (wrapperRtable != NULL && list_length(wrapperRtable) > 0)
		wrapperRte = linitial_node(RangeTblEntry, wrapperRtable);

	if (wrapperRtable == NULL || wrapperRte == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("FOR AUTO: wrapper query has no range table entries")));
	if (wrapperRte->rtekind != RTE_SUBQUERY)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("FOR AUTO: expected RTE_SUBQUERY in wrapper query")));

	wrapperRteAlias = (Alias *)wrapperRte->eref;
	origQuery = wrapperRte->subquery;
	if (origQuery == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("FOR AUTO: wrapper subquery is NULL")));

	/* Count valid sources in original query */
	origqRtable = (List *)origQuery->rtable;
	if (origqRtable != NULL && list_length(origqRtable) > 0)
	{
		foreach(lc, origqRtable)
		{
			RangeTblEntry *rte = (RangeTblEntry *) lfirst(lc);
			if (rte->rtekind == RTE_RELATION || rte->rtekind == RTE_SUBQUERY || rte->rtekind == RTE_CTE ||
				rte->rtekind == RTE_GROUP || rte->rtekind == RTE_NAMEDTUPLESTORE)
			{
				hasValidSrc = true;
				break;
			}
			else if (rte->rtekind == RTE_FUNCTION)
			{
				RangeTblFunction	   *rteFunc;
				FuncExpr			   *funcExpr;
				HeapTuple				procTuple;
				Form_pg_proc			procForm;
				bool					isSystemFunction = false;
				Oid						funcId;
				Oid						sysNamespaceOid;

				/* Get the first function from the RTE_FUNCTION */
				if (rte->functions && list_length(rte->functions) > 0)
				{
					rteFunc = (RangeTblFunction *) linitial(rte->functions);
					funcExpr = (FuncExpr *) rteFunc->funcexpr;
					funcId = funcExpr->funcid;

					/* Look up function info to check namespace */
					procTuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcId));
					if (HeapTupleIsValid(procTuple))
					{
						procForm = (Form_pg_proc) GETSTRUCT(procTuple);
						sysNamespaceOid = get_namespace_oid("sys", true);
						if (procForm->pronamespace == PG_CATALOG_NAMESPACE ||
							(OidIsValid(sysNamespaceOid) && procForm->pronamespace == sysNamespaceOid))
							isSystemFunction = true;
						ReleaseSysCache(procTuple);

						/*
						 * User-defined table-valued functions are valid sources
						 * for AUTO mode (function name becomes element name).
						 * System functions (pg_catalog/sys) are not valid sources.
						 */
						if (!isSystemFunction)
						{
							hasValidSrc = true;
							break;
						}
					}
				}
			}
		}
	}

	if (hasValidSrc)
		processAutoColumns(wrapperQuery, origQuery, wrapperRteAlias, ctx, mode);
	else
	{
		if (mode == FOR_AUTO_JSON)
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_TABLE),
					errmsg("FOR JSON AUTO requires at least one table for "
						"generating JSON objects. Use FOR JSON PATH or add a FROM"
						" clause with a table name.")));
		else
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_TABLE),
					errmsg("FOR XML AUTO requires at least one table for "
						"generating XML elements. Use FOR XML PATH or add a FROM"
						" clause with a table name.")));
	}

	return true;
}

static TargetEntry*
buildJsonEntry(int nestLevel, char* tableAlias, TargetEntry* te)
{
	char *colname = te->resorigname ? te->resorigname : te->resname;
	char nest[NAMEDATALEN]; /* check size appropriate */
	StringInfo new_resname = makeStringInfo();
	snprintf(nest, sizeof(nest), "%d", nestLevel);
	if(colname == NULL || !strcmp(colname, "\?column\?")) {
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					errmsg("column expressions and data sources without names or aliases cannot be formatted as JSON text using FOR JSON clause. Add alias to the unnamed column or table")));
	} 
	/*
	 * Adding JSONAUTOALIAS prevents us from modifying
	 * a column more than once.
	 */
	appendStringInfoString(new_resname, "JSONAUTOALIAS.");
	appendStringInfoString(new_resname, nest);
	appendStringInfoChar(new_resname, '.');
	appendStringInfoString(new_resname, tableAlias);
	appendStringInfoChar(new_resname, '.');
	appendStringInfoString(new_resname, colname);
	te->resname = new_resname->data;
	return te;
}

static char *
string_to_fixed_hash(const char *input)
{
	Datum hash_val = hash_any_extended((unsigned char *)input, strlen(input), 0);
	char *result = palloc(17); /* 16 hex chars + null terminator */
	snprintf(result, 17, "%016" PRIx64, DatumGetUInt64(hash_val));
	return result;
}

/*
 * get_bbf_original_colname - Look up the original (un-truncated) column name
 * from pg_attribute.attoptions (bbf_original_name).
 *
 * @param relid: OID of the relation
 * @param attnum: attribute number of the column
 * @param colname: current column name (used for alias detection via case-insensitive compare)
 * @return: original column name if found and no user alias, NULL otherwise
 */
static char *
get_bbf_original_colname(Oid relid, int16 attnum, const char *colname)
{
	HeapTuple	attTuple;
	char	   *origName = NULL;

	attTuple = SearchSysCache2(ATTNUM,
							   ObjectIdGetDatum(relid),
							   Int16GetDatum(attnum));
	if (HeapTupleIsValid(attTuple))
	{
		Form_pg_attribute att = (Form_pg_attribute) GETSTRUCT(attTuple);
		char *baseColName = NameStr(att->attname);

		/*
		 * Only look up original name if user did not provide a column alias
		 * (colname matches the physical base column name), and the physical
		 * name is long enough to have actually been truncated/MD5-hashed
		 * (mirrors the octet_length >= 60 gate in the catalog views).
		 */
		if (pg_strcasecmp(colname, baseColName) == 0 &&
			strlen(baseColName) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		{
			Datum		attOptDatum;
			bool		attOptIsNull;

			attOptDatum = SysCacheGetAttr(ATTNUM, attTuple,
										  Anum_pg_attribute_attoptions,
										  &attOptIsNull);
			if (!attOptIsNull)
			{
				ArrayType  *attoptions = DatumGetArrayTypeP(attOptDatum);
				origName = get_value_by_name_from_array(attoptions, ATTOPTION_BBF_ORIGINAL_NAME);
			}
		}
		ReleaseSysCache(attTuple);
	}
	return origName;
}

/*
 * pltsql_substitute_computed_column_names
 *
 * pltsql_substitute_simple_column_names_hook implementation: for a
 * relation RTE's already-resolved column display names (as built by
 * set_simple_column_names() in standalone expression deparsing, e.g.
 * sys.computed_columns.definition), substitute the original T-SQL column
 * name for any column whose physical name was truncated/MD5-hashed to fit
 * NAMEDATALEN. colnames is indexed by physical column position (0-based);
 * entries are replaced in place.
 */
void
pltsql_substitute_computed_column_names(RangeTblEntry *rte, char **colnames, int num_cols)
{
	int			i;

	if (!IS_TDS_CLIENT() || rte->rtekind != RTE_RELATION)
		return;

	for (i = 0; i < num_cols; i++)
	{
		if (colnames[i] != NULL && strlen(colnames[i]) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		{
			char *original_name = get_bbf_original_colname(rte->relid, i + 1, colnames[i]);

			if (original_name != NULL)
				colnames[i] = original_name;
		}
	}
}

/*
 * appendXmlAutoMetadataEntry - Build one entry in the XML AUTO metadata string.
 *
 * Resolves the original column name (looking up bbf_original_name from
 * pg_attribute if needed), escapes alias and column name for XML, and
 * appends "level.alias.colname" to the metadata StringInfo.
 */
static void
appendXmlAutoMetadataEntry(StringInfo metadataStr, TargetEntry *te, int level,
						   char *alias, RangeTblEntry *matchedSrc, Var *curVar)
{
	char *colname = te->resorigname ? te->resorigname : te->resname;
	char *escapedAlias;
	char *escapedColname;

	if (colname == NULL || !strcmp(colname, "\?column\?"))
	{
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("column expressions and data sources without names or aliases cannot be formatted as XML text using FOR XML clause. Add alias to the unnamed column or table")));
	}

	/*
	 * If the column comes from a base table and the user did NOT provide a
	 * column alias, look up the original (un-truncated) name from
	 * pg_attribute.attoptions (bbf_original_name).
	 */
	if (matchedSrc != NULL && matchedSrc->rtekind == RTE_RELATION &&
		curVar != NULL && curVar->varattno > 0)
	{
		char *origName = get_bbf_original_colname(matchedSrc->relid, curVar->varattno, colname);
		if (origName != NULL)
			colname = origName;
	}

	escapedAlias = map_sql_identifier_to_xml_name(alias, true, true);
	escapedColname = map_sql_identifier_to_xml_name(colname, true, true);

	if (metadataStr->len > 0)
		appendStringInfoChar(metadataStr, ',');
	appendStringInfo(metadataStr, "%d.%s.%s", level, escapedAlias, escapedColname);
}

/*
 * processAutoColumns - Unified column processing for FOR JSON/XML AUTO
 *
 * Walks the query tree to determine which table each column belongs to and
 * at what nesting level.
 *
 * Algorithm (shared):
 * 1. CTE name-to-index hash table (built in forAutoWalker)
 * 2. Build RTE alias-to-nesting-level hash table
 * 3. For each target entry, recursively unwrap CTE/subquery chains to find
 *    the ultimate source table, then assign a nesting level
 * 4. Encode the nesting metadata (mode-specific, see below)
 *
 * Unwrapping differences between modes:
 * - XML AUTO: For recursive CTEs, looks for a base table sibling in the
 *   current query's rtable as fallback alias for the element name.
 * - JSON AUTO: Handles nested FOR JSON AUTO subqueries (SubLink) by
 *   wrapping them in CoerceViaIO for JSON type coercion.
 * - Both modes skip RTE_FUNCTION sources and use the most recently
 *   assigned level for computed expressions (non-Var).
 *
 * Metadata representation:
 * - JSON AUTO: Rewrites target entry resnames in-place via buildJsonEntry(),
 *   embedding level and alias into the column name for the JSON sfunc.
 * - XML AUTO: Builds a comma-separated metadata string
 *   ("level.alias.colname,...") with XML-escaped names, and injects it
 *   into the aggregate's 9th argument for use at execution time.
 */
static void
processAutoColumns(Query *wrapperQuery, Query *origQuery, Alias *wrapperRteAlias, ForAutoContext *ctx, ForAutoMode mode)
{
	/* Nesting variables */
	char			   *curMaxUsedKey = "temp";	/* Current nesting key for non-source entries */
	int					curMaxUsedLevel = 1;	/* Current maximum nesting level */
	bool				nestingLevel1Used = false;	/* Whether level 1 has been assigned */
	char			   *recursiveCTEFallbackAlias = NULL;

	/* Target entries iteration index */
	int					targetIterIdx = 0;

	/* CTE hash is already initialized in forAutoWalker */
	HTAB			   *ctenameIdxHash = ctx->ctenameIdxHash;	/* CTE name-to-index mapping */
	List			   *cteList = ctx->cteList;
	CommonTableExpr	   *cteEntry;
	CtenameIdx		   *cteHashEntry;

	/* Alias-to-level mapping variables */
	HTAB			   *RTEAliasNestHash;	/* RTE alias-to-nesting-level mapping */
	RTEAliasEntry	   *rteHashEntry;
	HASHCTL				rteHashCtl;
	bool				found;

	/* target entry iteration variables */
	List			   *origTargetList = origQuery->targetList;
	StringInfoData		fullSrcPath;
	ListCell		   *lc;

	/* XML AUTO: metadata string builder */
	StringInfoData		metadataStr;
	if (mode == FOR_AUTO_XML)
		initStringInfo(&metadataStr);

	/* Initialize RTE alias-to-nesting-level hash table */
	memset(&rteHashCtl, 0, sizeof(rteHashCtl));
	rteHashCtl.keysize = NAMEDATALEN;
	rteHashCtl.entrysize = sizeof(RTEAliasEntry);
	rteHashCtl.hcxt = CurrentMemoryContext;
	RTEAliasNestHash = hash_create("RTEAliasNestHash",
								   FORJSON_INITIAL_HASH_SIZE,
								   &rteHashCtl,
								   HASH_ELEM | HASH_STRINGS);

	/*
	 * XML AUTO: Pre-scan for first base table or named tuplestore alias
	 * as fallback for recursive CTE columns joined with base tables or
	 * trigger transition tables.
	 */
	if (mode == FOR_AUTO_XML)
	{
		ListCell *preLc;
		foreach(preLc, origQuery->rtable)
		{
			RangeTblEntry *rte = (RangeTblEntry *) lfirst(preLc);
			if (rte->rtekind == RTE_RELATION || rte->rtekind == RTE_NAMEDTUPLESTORE)
			{
				recursiveCTEFallbackAlias = rte->eref->aliasname;
				break;
			}
		}
	}

	/* Process each target entry to determine nesting structure */
	initStringInfo(&fullSrcPath);
	foreach(lc, origTargetList)
	{
		TargetEntry		   *outermostTargetEntry;
		TargetEntry		   *curTargetEntry;
		RangeTblEntry	   *matchedSrc = NULL;
		char			   *matchedSrcAlias;
		char			   *hashedFullSrcPath;
		Query			   *curQuery;
		bool				matchedSrcCTEIsRecursive = false;
		bool				atOutermostLayer = true;

		Var				   *curVar = NULL;
		int					varNo;
		int					varLevelsUp;
		int					varAttNo;

		int					assignedLevel;
		char			   *assignedAlias;

		/* JSON AUTO: wrapper alias column name reference */
		String			   *colnameStr = NULL;

		resetStringInfo(&fullSrcPath);

		if (!lc || !lfirst(lc))
			continue;

		outermostTargetEntry = castNode(TargetEntry, lfirst(lc));

		if (outermostTargetEntry->resjunk)
			continue;

		if (outermostTargetEntry->expr == NULL)
			continue;

		/* JSON AUTO: track wrapper alias column names for update */
		if (mode == FOR_AUTO_JSON)
			colnameStr = castNode(String, lfirst(list_nth_cell(wrapperRteAlias->colnames, targetIterIdx)));

		/* Set up initial state for recursive unwrapping */
		curTargetEntry = outermostTargetEntry;
		curQuery = origQuery;
		atOutermostLayer = true;
		matchedSrcCTEIsRecursive = false;

		/* Recursively unwrap CTE/subquery chains to find ultimate source */
		while (nodeTag(curTargetEntry->expr) == T_Var)
		{
			curVar = castNode(Var, curTargetEntry->expr);
			varNo = curVar->varno;
			varAttNo = curVar->varattno;
			matchedSrc = rt_fetch(varNo, curQuery->rtable);

			/*
			 * Handle RTE_GROUP entries created by GROUP BY operations.
			 * PostgreSQL creates these with generic "*GROUP*" aliases, but we need
			 * to resolve them to the actual source table names for proper JSON nesting.
			 */
			if (matchedSrc->rtekind == RTE_GROUP)
			{
				ListCell   *expr_lc;
				int				expr_idx = 1;

				/*
				 * Find the groupexpr that corresponds to our current varAttNo.
				 * The varAttNo indexes into the GROUP BY expressions list.
				 */
				foreach(expr_lc, matchedSrc->groupexprs)
				{
					if (expr_idx == varAttNo)
					{
						Node	   *expr = (Node *) lfirst(expr_lc);

						if (IsA(expr, Var))
						{
							Var           *var = (Var *) expr;
							RangeTblEntry *sourceRte = list_nth(curQuery->rtable, var->varno - 1);

							/* Replace GROUP RTE with actual source RTE */
							matchedSrc = sourceRte;
							varAttNo = var->varattno;
						}
						break;
					}
					expr_idx++;
				}
			}

			/* Keep appending src's alias when unwrapping for unique identification */

			if (fullSrcPath.len != 0)
				appendStringInfo(&fullSrcPath, ".");
			appendStringInfo(&fullSrcPath, "%s", matchedSrc->eref->aliasname);

			if (matchedSrc->rtekind == RTE_CTE && (matchedSrc->alias != NULL || !atOutermostLayer))
			{
				if (ctenameIdxHash == NULL)
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("CTE hash not initialized for RTE_CTE source")));
				{
					char *hashedKey = string_to_fixed_hash(matchedSrc->ctename);
					cteHashEntry = (CtenameIdx *) hash_search(ctenameIdxHash,
															  hashedKey,
															  HASH_FIND,
															  &found);
					pfree(hashedKey);
				}
				if (!found)
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("CTE \"%s\" not found in hash during FOR AUTO processing",
									matchedSrc->ctename)));
				cteEntry = (CommonTableExpr *) list_nth(cteList, cteHashEntry->idx_in_ctelist);
				if (cteEntry->cterecursive)
				{
					matchedSrcCTEIsRecursive = true;

					/* XML AUTO: look for base table or named tuplestore sibling as fallback alias */
					if (mode == FOR_AUTO_XML)
					{
						ListCell *sibLc;
						foreach(sibLc, curQuery->rtable)
						{
							RangeTblEntry *sibRte = (RangeTblEntry *) lfirst(sibLc);
							if (sibRte->rtekind == RTE_RELATION || sibRte->rtekind == RTE_NAMEDTUPLESTORE)
							{
								recursiveCTEFallbackAlias = sibRte->eref->aliasname;
								break;
							}
						}
					}

					break;
				}
				curQuery = castNode(Query, cteEntry->ctequery);
				if (varAttNo < 1 || varAttNo > list_length(curQuery->targetList))
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("FOR AUTO: varAttNo %d out of range for CTE target list (length %d)",
									varAttNo, list_length(curQuery->targetList))));
				curTargetEntry = (TargetEntry *) list_nth(curQuery->targetList, varAttNo - 1);
			}
			else if (!atOutermostLayer && matchedSrc->rtekind == RTE_SUBQUERY)
			{
				curQuery = matchedSrc->subquery;
				if (varAttNo < 1 || varAttNo > list_length(curQuery->targetList))
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("FOR AUTO: varAttNo %d out of range for subquery target list (length %d)",
									varAttNo, list_length(curQuery->targetList))));
				curTargetEntry = (TargetEntry *) list_nth(curQuery->targetList, varAttNo - 1);
			}
			else
				break;

			if (atOutermostLayer)
				atOutermostLayer = false;
		}

		/* JSON AUTO: handle SubLink for nested FOR JSON AUTO subqueries */
		if (mode == FOR_AUTO_JSON && nodeTag(curTargetEntry->expr) == T_SubLink)
		{
			SubLink *sl = castNode(SubLink, curTargetEntry->expr);
			if (sl->subselect != NULL && nodeTag(sl->subselect) == T_Query)
			{
				if (isForAuto(((Query *)sl->subselect)->targetList, FOR_AUTO_JSON))
				{
					CoerceViaIO *iocoerce = makeNode(CoerceViaIO);
					iocoerce->arg = (Expr*) sl;
					iocoerce->resulttype = TypenameGetTypid("json");
					iocoerce->resultcollid = 0;
					iocoerce->coerceformat = COERCE_EXPLICIT_CAST;
					curTargetEntry->expr = (Expr*) iocoerce;
				}
			}
		}

		/* Determine nesting level and alias for this column */
		assignedLevel = curMaxUsedLevel;
		assignedAlias = curMaxUsedKey;

		if (nodeTag(curTargetEntry->expr) == T_Var)
		{
			varLevelsUp = curVar->varlevelsup;

			/*
			 * Don't use source alias for functions or outer source
			 * 1. if T_Var is referencing from outer sources
			 * 2. if source is a RTE_FUNCTION
			 * 3. if source is a RTE_CTE after the previous unwrapping loop
			 *    - either this CTE is at outermost layer w/o an alias assigned
			 *      => we want to use this CTE's ctename as nesting key
			 *    - or this CTE is a recursive CTE
			 *      => we don't want to use this CTE's ctename as nesting key
			 */
			if (varLevelsUp > 0 ||
				(mode == FOR_AUTO_JSON && matchedSrc->rtekind == RTE_FUNCTION) ||
				(matchedSrc->rtekind == RTE_CTE && matchedSrcCTEIsRecursive))
			{
				assignedLevel = curMaxUsedLevel;
				if (mode == FOR_AUTO_XML && matchedSrc->rtekind == RTE_CTE && matchedSrcCTEIsRecursive)
					assignedAlias = recursiveCTEFallbackAlias ? recursiveCTEFallbackAlias : matchedSrc->eref->aliasname;
				else
					assignedAlias = curMaxUsedKey;
			}
			else
			{
				hashedFullSrcPath = string_to_fixed_hash(fullSrcPath.data);
				matchedSrcAlias = matchedSrc->eref->aliasname;

				rteHashEntry = (RTEAliasEntry *)hash_search(RTEAliasNestHash,
															hashedFullSrcPath,
															HASH_FIND,
															&found);
				if (found)
				{
					assignedLevel = rteHashEntry->json_nest_level;
					assignedAlias = matchedSrcAlias;
				}
				else
				{
					if (curMaxUsedLevel == 1 && !nestingLevel1Used)
						nestingLevel1Used = true;
					else
						curMaxUsedLevel++;
					curMaxUsedKey = matchedSrcAlias;

					rteHashEntry = (RTEAliasEntry *)hash_search(RTEAliasNestHash,
																hashedFullSrcPath,
																HASH_ENTER,
																&found);
					if (found)
						ereport(ERROR,
								(errcode(ERRCODE_INTERNAL_ERROR),
								 errmsg("duplicate alias entry in FOR AUTO processing")));
					strlcpy(rteHashEntry->alias_name, hashedFullSrcPath, NAMEDATALEN);
					rteHashEntry->json_nest_level = curMaxUsedLevel;

					assignedLevel = curMaxUsedLevel;
					assignedAlias = matchedSrcAlias;
				}
				pfree(hashedFullSrcPath);
			}
		}

		/* Encode metadata (mode-specific) */
		if (mode == FOR_AUTO_JSON)
		{
			outermostTargetEntry = buildJsonEntry(assignedLevel, assignedAlias, outermostTargetEntry);
			colnameStr->sval = outermostTargetEntry->resname;
		}
		else
		{
			appendXmlAutoMetadataEntry(&metadataStr, outermostTargetEntry, assignedLevel,
									   assignedAlias, matchedSrc, curVar);
		}

		targetIterIdx++;
	}

	/* XML AUTO: inject metadata string into aggregate's 9th argument */
	if (mode == FOR_AUTO_XML)
	{
		List *wTarget = wrapperQuery->targetList;
		TargetEntry *wrapperTe = linitial_node(TargetEntry, wTarget);
		FuncExpr *wrapperFunc = (FuncExpr *) wrapperTe->expr;
		Node *firstArg = linitial(wrapperFunc->args);
		Aggref *agg;

		/* Handle both direct Aggref and Aggref wrapped in FuncExpr (TYPE case) */
		if (nodeTag(firstArg) == T_Aggref)
			agg = (Aggref *) firstArg;
		else if (nodeTag(firstArg) == T_FuncExpr)
		{
			FuncExpr *innerFunc = (FuncExpr *) firstArg;
			agg = linitial_node(Aggref, innerFunc->args);
		}
		else
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO: unexpected node type in aggregate wrapper")));

		if (list_length(agg->args) >= 8)
		{
			TargetEntry *metadataArgTe = (TargetEntry *) list_nth(agg->args, 7);
			Const *metadataConst;

			if (!IsA(metadataArgTe->expr, Const))
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("FOR XML AUTO: expected Const node for metadata argument")));

			metadataConst = (Const *) metadataArgTe->expr;
			if (metadataConst->consttype != TEXTOID)
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("FOR XML AUTO: metadata argument is not text type")));
			/* Free the placeholder Datum the parser put here before overwriting. */
			if (!metadataConst->constisnull)
				pfree(DatumGetPointer(metadataConst->constvalue));
			metadataConst->constvalue = CStringGetTextDatum(metadataStr.data);
			metadataConst->constisnull = false;
		}
		else
		{
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO: unexpected aggregate argument count %d, expected >= 8",
							list_length(agg->args))));
		}
	}

	/* Cleanup */
	hash_destroy(RTEAliasNestHash);
}

/*
 * checkForAuto - Entry point for FOR JSON/XML AUTO processing
 *
 * Called from post_parse_analyze hook. Creates context and walks the query
 * tree looking for both FOR JSON AUTO and FOR XML AUTO queries.
 */
void checkForAuto(Query *query)
{
	ForAutoContext *ctx;
	if (query == NULL) return;

	ctx = (ForAutoContext *) palloc(sizeof(ForAutoContext));
	ctx->cteList = NULL;
	ctx->ctenameIdxHash = NULL;

	forAutoWalker((Node *)query, ctx);

	hash_destroy(ctx->ctenameIdxHash);
	pfree(ctx);
}

static bool forAutoWalker(Node *node, ForAutoContext *ctx)
{
	if (node == NULL)
		return false;
	if (IsA(node, Query))
	{
		Query *q = (Query *)node;

		if (q->cteList != NULL)
		{
			HASHCTL		cteHashCtl;
			ListCell   *cteLc;
			int			cteIdx = 0;
			bool		found;

			ctx->cteList = q->cteList;

			/* Build CTE hash table here so it's ready for processAutoColumns */
			if (ctx->ctenameIdxHash != NULL)
				hash_destroy(ctx->ctenameIdxHash);

			memset(&cteHashCtl, 0, sizeof(cteHashCtl));
			cteHashCtl.keysize = NAMEDATALEN;
			cteHashCtl.entrysize = sizeof(CtenameIdx);
			cteHashCtl.hcxt = CurrentMemoryContext;
			ctx->ctenameIdxHash = hash_create("ctenameIdxHash",
											  FORJSON_INITIAL_HASH_SIZE,
											  &cteHashCtl,
											  HASH_ELEM | HASH_STRINGS);

			foreach(cteLc, q->cteList)
			{
				CommonTableExpr *cteEntry = (CommonTableExpr *) lfirst(cteLc);
				char *hashedCteName = string_to_fixed_hash(cteEntry->ctename);
				CtenameIdx *cteHashEntry = (CtenameIdx *) hash_search(ctx->ctenameIdxHash,
																	  hashedCteName,
																	  HASH_ENTER,
																	  &found);
				if (found)
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("duplicate CTE name \"%s\" in FOR AUTO processing",
									cteEntry->ctename)));
				strlcpy(cteHashEntry->ctename, hashedCteName, NAMEDATALEN);
				cteHashEntry->idx_in_ctelist = cteIdx;
				cteIdx++;
				pfree(hashedCteName);
			}
		}

		/* First walk inner queries recursively */
		query_tree_walker(q, forAutoWalker, (void *) ctx, 0);

		/* Then check if this layer has FOR JSON AUTO or FOR XML AUTO */
		return handleForAuto(q, ctx);
	}
	return expression_tree_walker(node, forAutoWalker, (void *) ctx);
}


static bool
is_identity_constraint(ColumnDef *column)
{
	ListCell   *clist;
	bool		is_identity = false;

	foreach(clist, column->constraints)
	{
		Constraint *constraint = lfirst_node(Constraint, clist);

		switch (constraint->contype)
		{
			case CONSTR_IDENTITY:
				is_identity = true;
				break;

			default:
				break;
		}
	}

	return is_identity;
}

static bool
is_rowversion_column(ParseState *pstate, ColumnDef *column)
{
	Type		ctype;
	Oid			typeOid;

	ctype = LookupTypeName(pstate, column->typeName, NULL, true);

	if (!ctype)
		return false;

	typeOid = ((Form_pg_type) GETSTRUCT(ctype))->oid;
	ReleaseSysCache(ctype);

	if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (typeOid))
		return true;

	return false;
}

/*
* 1. We will only allow NULL/NOT-NULL constraint on a rowversion column.
* 2. Unique/Primary/Foreign constraints are not allowed as multiple
*    rows can have same rowversion value in a single transaction.
*    Moreover sql server documentation also states rowversion
*    column a poor candidate for keys.
* 3. Default constraint is not allowed on a rowversion column.
*/
static void
validate_rowversion_column_constraints(ColumnDef *column)
{
	ListCell   *lc;

	foreach(lc, column->constraints)
	{
		Constraint *c = lfirst_node(Constraint, lc);

		switch (c->contype)
		{
			case CONSTR_UNIQUE:
				{
					ereport(ERROR,
							(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							 errmsg("Unique constraint is not supported on a timestamp column.")));
					break;
				}
			case CONSTR_PRIMARY:
				{
					ereport(ERROR,
							(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							 errmsg("Primary key constraint is not supported on a timestamp column.")));
					break;
				}
			case CONSTR_FOREIGN:
				{
					ereport(ERROR,
							(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							 errmsg("Foreign key constraint is not supported on a timestamp column.")));
					break;
				}
			case CONSTR_DEFAULT:
				{
					ereport(ERROR,
							(errcode(ERRCODE_INVALID_COLUMN_DEFINITION),
							 errmsg("Defaults cannot be created on columns of data type timestamp.")));
					break;
				}
			default:
				break;
		}
	}
}

static void
validate_rowversion_table_constraint(Constraint *c, char *rowversion_column_name)
{
	List	   *colnames = NIL;
	ListCell   *lc;
	char	   *conname = NULL;
	int			rv_colname_len = strlen(rowversion_column_name);
	char	   *dc_rv_name = downcase_identifier(rowversion_column_name, rv_colname_len, false, false);

	switch (c->contype)
	{
		case CONSTR_UNIQUE:
			{
				conname = "Unique";
				colnames = c->keys;
				break;
			}
		case CONSTR_PRIMARY:
			{
				conname = "Primary key";
				colnames = c->keys;
				break;
			}
		case CONSTR_FOREIGN:
			{
				conname = "Foreign key";
				colnames = c->fk_attrs;
				break;
			}
		default:
			break;
	}

	if (colnames == NIL)
		return;

	foreach(lc, colnames)
	{
		char *colname = NULL;
		bool found = false;

		/* T-SQL Parser might have directly prepared IndexElem instead of String*/
		if (nodeTag(lfirst(lc)) == T_IndexElem) {
			IndexElem *ie = (IndexElem *) lfirst(lc);
			colname = ie->name;
		} else {
			colname = strVal(lfirst(lc));
		}

		if (strlen(colname) == rv_colname_len)
		{
			if (pltsql_case_insensitive_identifiers)
			{
				char	   *dc_colname = downcase_identifier(colname, strlen(colname), false, false);

				if (strncmp(dc_rv_name, dc_colname, rv_colname_len) == 0)
					found = true;
			}
			else if (strncmp(rowversion_column_name, colname, rv_colname_len) == 0)
			{
				found = true;
			}

			if (found)
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("%s constraint is not supported on a timestamp column.", conname)));
		}
	}
}

/*
 * Helper function to create a default constraint node for rowversion
 * column with FuncCall to sys.get_current_full_xact_id(), which outputs
 * current full transaction ID.
 */
static Constraint *
get_rowversion_default_constraint(TypeName *typname)
{
	TypeCast   *castnode;
	FuncCall   *funccallnode;
	Constraint *constraint;

	funccallnode = makeFuncCall(list_make2(makeString("sys"), makeString("get_current_full_xact_id")), NIL, COERCE_EXPLICIT_CALL, -1);
	castnode = makeNode(TypeCast);
	castnode->typeName = typname;
	castnode->arg = (Node *) funccallnode;
	castnode->location = -1;
	constraint = makeNode(Constraint);
	constraint->contype = CONSTR_DEFAULT;
	constraint->location = -1;
	constraint->raw_expr = (Node *) castnode;
	constraint->cooked_expr = NULL;

	return constraint;
}

static void
revoke_type_permission_from_public(PlannedStmt *pstmt, const char *queryString, bool readOnlyTree,
								   ProcessUtilityContext context, ParamListInfo params, QueryEnvironment *queryEnv, DestReceiver *dest, QueryCompletion *qc, List *type_name)
{
	const char *template = "REVOKE ALL ON TYPE dummy FROM PUBLIC";
	List	   *res;
	GrantStmt  *revoke;
	PlannedStmt *wrapper;

	/* TSQL specific behavior */
	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/* Need CCI between commands */
	CommandCounterIncrement();

	/* prepare subcommand */
	res = raw_parser(template, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(res))));

	revoke = (GrantStmt *) parsetree_nth_stmt(res, 0);
	revoke->objects = list_make1(type_name);

	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = (Node *) revoke;
	wrapper->stmt_location = pstmt->stmt_location;
	wrapper->stmt_len = pstmt->stmt_len;

	ProcessUtility(wrapper,
				   queryString,
				   readOnlyTree,
				   PROCESS_UTILITY_SUBCOMMAND,
				   params,
				   queryEnv,
				   None_Receiver,
				   qc);

	/* Need CCI between commands */
	CommandCounterIncrement();
}

/*
 * Check for constraints that are invalid in TSQL. For example:
 * 1. Identity columns cannot be nullable
 * 2. User-defined functions (UDFs) are not allowed in TSQL temp table or table variable column defaults.
 */
static void
check_invalid_column_constraints(RangeVar *relation, ColumnDef *column)
{
	ListCell   *clist;
	bool		is_null = false;
	bool		is_identity = false;

	foreach(clist, column->constraints)
	{
		Constraint *constraint = lfirst_node(Constraint, clist);
		check_invalid_constraints(relation, constraint);

		switch (constraint->contype)
		{
			case CONSTR_NULL:
				is_null = true;
				break;

			case CONSTR_IDENTITY:
				is_identity = true;
				break;

			default:
				break;
		}
	}

	if (is_null && is_identity)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_COLUMN),
				 errmsg("Could not create IDENTITY attribute on nullable column '%s', table '%s'.",
						column->colname,
						relation->relname)));
}

/*
 * Similar to check_invalid_column_constraints, but for individual constraints, such as added by
 * ALTER TABLE ADD CONSTRAINT
 */
static void
check_invalid_constraints(RangeVar *relation, Constraint *constraint)
{
	switch (constraint->contype)
	{		
		case CONSTR_DEFAULT:
		{
			if (IsA(constraint->raw_expr, FuncCall))
			{
				FuncCall *fc = castNode(FuncCall, constraint->raw_expr);
				if (relation->relpersistence == RELPERSISTENCE_TEMP && !checkAndSetTsqlSystemFunc(fc))
				{
					ereport(ERROR,
							(errcode(ERRCODE_INVALID_COLUMN_DEFINITION),
							errmsg("User-defined functions, partition functions, and column references are not allowed in expressions in this context.")));
				}
			}
			break;
		}

		default:
			break;
	}
}

/*
 * Returns true iff the function is a system function. For Babelfish, this means searching in the "sys"
 * schema, but the "sys" schema is meant to be opaque to customers, so to match SQL Server behavior
 * we assume that it will never be schema-qualified in order to be true.
 * If we do find a matching system function, then we modify the func call to explicitly call the fully-qualified
 * system function, to prevent inadvertently using any user-defined overrides for the function name.
 */
static bool
checkAndSetTsqlSystemFunc(FuncCall *fc)
{
	List *name_to_search;
	ObjectWithArgs *owa = makeNode(ObjectWithArgs);
	char *sys = palloc0(4);
	strncpy(sys, "sys", 3);
	if (list_length(fc->funcname) == 1)
	{
		/* explicitly search in the "sys" schema */
		name_to_search = list_make2(makeString(sys), linitial(fc->funcname));
	}
	else
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_COLUMN),
				 errmsg("Column \"%s\" is not allowed in this context, and the user-defined function or aggregate \"%s\" could not be found.",
						strVal(linitial(fc->funcname)),
						NameListToString(fc->funcname))));
	}

	owa->objname = name_to_search;
	owa->args_unspecified = true;

	if (LookupFuncWithArgs(OBJECT_FUNCTION, owa, true))
	{
		list_free(fc->funcname);
		fc->funcname = name_to_search;
		return true;
	}

	return false;
}

static void
pltsql_sequence_validate_increment(int64 increment_by,
								   int64 max_value,
								   int64 min_value)
{
	unsigned long inc;
	unsigned long min_max_diff;

	inc = increment_by >= 0 ? (unsigned long) increment_by : (unsigned long) (-1L * increment_by);
	min_max_diff = (unsigned long) (max_value - min_value);

	if (inc > min_max_diff)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("The absolute value of the increment must be less than or equal to the "
						"difference between the minimum and maximum value of the sequence object.")));
}

static void
pltsql_identity_datatype_map(ParseState *pstate, ColumnDef *column)
{
	Type		ctype;
	Oid			typeOid;
	Oid			tsqlSeqTypOid;

	if (prev_pltsql_identity_datatype_hook)
		prev_pltsql_identity_datatype_hook(pstate, column);

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/* Map IDENTITY type for sequences */
	ctype = typenameType(pstate, column->typeName, NULL);
	typeOid = ((Form_pg_type) GETSTRUCT(ctype))->oid;
	tsqlSeqTypOid = pltsql_seq_type_map(typeOid);

	ReleaseSysCache(ctype);

	if (tsqlSeqTypOid != InvalidOid)
	{
		column->typeName->names = NIL;
		column->typeName->typeOid = tsqlSeqTypOid;
	}
	else if (typeOid == NUMERICOID || getBaseType(typeOid) == NUMERICOID)
	{
		int32		typmod_p;
		uint8_t		scale;
		uint8_t		precision;

		Type		typ = typenameType(pstate, column->typeName, &typmod_p);

		if (typeOid != NUMERICOID)
		{
			if (column->typeName->typemod != -1)
				typmod_p = column->typeName->typemod;

			if (typmod_p == -1)
				typmod_p = 1179652; /* decimal(18,0) */
		}

		scale = (typmod_p - VARHDRSZ) & 0xffff;
		precision = ((typmod_p - VARHDRSZ) >> 16) & 0xffff;

		ReleaseSysCache(typ);

		if (scale > 0)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("identity column must have scale 0")));

		if (precision > 18)
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("identity column must have precision 18 or less")));

		column->typeName->typmods = NIL;
		column->typeName->names = NIL;
		column->typeName->typeOid = INT8OID;
	}
}

static void
pltsql_sequence_datatype_map(ParseState *pstate,
							 Oid *newtypid,
							 bool for_identity,
							 DefElem *as_type,
							 DefElem **max_value,
							 DefElem **min_value)
{
	int32		typmod_p;
	Type		typ;
	char	   *typname;
	Oid			tsqlSeqTypOid;
	TypeName   *type_def;
	List	   *type_names;
	List	   *new_type_names = NULL;
	AclResult	aclresult;
	Oid			base_type;
	int			list_len;

	if (prev_pltsql_sequence_datatype_hook)
		prev_pltsql_sequence_datatype_hook(pstate,
										   newtypid,
										   for_identity,
										   as_type,
										   max_value,
										   min_value);

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	type_def = defGetTypeName(as_type);
	type_names = type_def->names;
	list_len = list_length(type_names);

	switch (list_len)
	{
		case 2:
			new_type_names = list_make2(type_names->elements[0].ptr_value, type_names->elements[1].ptr_value);
			strVal(linitial(new_type_names)) = get_physical_schema_name(get_cur_db_name(), strVal(linitial(type_names)));
			break;
		case 3:
			/* Changing three part name of data type to physcial schema name */
			new_type_names = list_make2(type_names->elements[1].ptr_value, type_names->elements[2].ptr_value);
			strVal(linitial(new_type_names)) = get_physical_schema_name(strVal(linitial(type_names)), strVal(lsecond(type_names)));
			break;
	}

	if (list_len > 1)
		type_def->names = new_type_names;

	*newtypid = typenameTypeId(pstate, type_def);
	typ = typenameType(pstate, type_def, &typmod_p);
	typname = typeTypeName(typ);
	type_def->names = type_names;

	if (list_len > 1)
		list_free(new_type_names);

	aclresult = object_aclcheck(TypeRelationId, *newtypid, GetUserId(), ACL_USAGE);
	if (aclresult != ACLCHECK_OK)
		aclcheck_error_type(aclresult, *newtypid);

	tsqlSeqTypOid = pltsql_seq_type_map(*newtypid);

	if (type_def->typemod != -1)
		typmod_p = type_def->typemod;

	ReleaseSysCache(typ);
	base_type = getBaseType(*newtypid);

	if (tsqlSeqTypOid != InvalidOid)
	{
		*newtypid = tsqlSeqTypOid;

		/* Verified sys type. Set tinyint constraint 0 to 255 */
		if (strcmp(typname, "tinyint") == 0)
		{
			int64		tinyint_max;
			int64		tinyint_min;

			/* NULL arg means no value so check max_value then the arg */
			if (*max_value == NULL)
				*max_value = makeDefElem("maxvalue", NULL, -1);

			if ((*max_value)->arg == NULL)
				(*max_value)->arg = (Node *) makeFloat(psprintf(INT64_FORMAT, (int64) 255));

			tinyint_max = defGetInt64(*max_value);

			if (tinyint_max < 0 || tinyint_max > 255)
			{
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("MAXVALUE (%lld) is out of range for sequence data type tinyint",
								(long long) tinyint_max)));
			}

			/* NULL arg means no value so check min_value then the arg */
			if (*min_value == NULL)
				*min_value = makeDefElem("minvalue", NULL, -1);

			if ((*min_value)->arg == NULL)
				(*min_value)->arg = (Node *) makeFloat(psprintf(INT64_FORMAT, (int64) 0));

			tinyint_min = defGetInt64(*min_value);

			if (tinyint_min < 0 || tinyint_min > 255)
			{
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("MINVALUE (%lld) is out of range for sequence data type tinyint",
								(long long) tinyint_min)));
			}
		}
	}
	else if ((*newtypid == NUMERICOID) || (base_type == NUMERICOID))
	{
		/*
		 * Identity column drops the typmod upon sequence creation so it gets
		 * its own check
		 */

		/*
		 * When sequence is created using user-defined data type,
		 * !for_identity == true and typmod_p == -1, which results in
		 * calculating incorrect scale and precision therefore we update
		 * typmod_p to that of numeric(18,0)
		 */
		if (typmod_p == -1)
			typmod_p = 1179652;

		if (!for_identity || typmod_p != -1)
		{
			uint8_t		scale = (typmod_p - VARHDRSZ) & 0xffff;
			uint8_t		precision = ((typmod_p - VARHDRSZ) >> 16) & 0xffff;

			if (scale > 0)
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("sequence type must have scale 0")));

			if (precision > 18)
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("sequence type must have precision 18 or less")));
		}

		base_type = INT8OID;
		ereport(WARNING,
				(errmsg("NUMERIC or DECIMAL type is cast to BIGINT")));
	}

	/*
	 * To add support for User-Defined Data types for sequences, data type of
	 * sequence is changed to its basetype
	 */
	*newtypid = base_type;
}

static Oid
bbf_table_var_lookup(const char *relname, Oid relnamespace)
{
	Oid			relid;
	ListCell   *lc;
	int			n;
	PLtsql_tbl *tbl;
	PLtsql_execstate *estate;

	/*
	 * During an INSERT EXEC flush the query runs through execute_batch/the
	 * inline handler, which pushes its own (empty) estate. insert_exec_flush_estate
	 * points us back at the estate that actually declared the target table
	 * variable, so an "@tv" flush target resolves to its backing table.
	 * Outside the flush it is NULL and we use the current (topmost) estate.
	 */
	estate = insert_exec_flush_estate ? insert_exec_flush_estate
									  : get_current_tsql_estate();

	if (prev_relname_lookup_hook)
		relid = (*prev_relname_lookup_hook) (relname, relnamespace);
	else
		relid = get_relname_relid(relname, relnamespace);

	/* estate not set up, or not a table variable */
	if (!estate || strncmp(relname, "@", 1) != 0)
		return relid;

	/*
	 * If we find a table variable whose name matches relname, return its
	 * underlying table's relid. Otherwise, just return relname's relid.
	 */
	foreach(lc, estate->func->table_varnos)
	{
		n = lfirst_int(lc);
		if (estate->datums[n]->dtype != PLTSQL_DTYPE_TBL)
			continue;

		tbl = (PLtsql_tbl *) estate->datums[n];
		if (strcmp(relname, tbl->refname) == 0 && tbl->tblname)
		{
			return get_relname_relid(tbl->tblname, relnamespace);
		}
	}

	return relid;
}

/*
 * It returns TRUE when we should not execute the utility statement,
 * e.g., CREATE FUNCTION, in EXPLAIN ONLY MODE.
 * If it returns FALSE, it means we can execute the utility statement.
 * For some cases, e.g., EXEC procedure, we need to execute the procedure
 * even in EXPLAIN ONLY MODE. In that case, EXPLAIN ONLY MODE should be considered
 * for individual statements inside the procedure.
 */
static inline bool
process_utility_stmt_explain_only_mode(const char *queryString, Node *parsetree)
{
	CallStmt   *callstmt;
	HeapTuple	proctuple;
	Oid			procid;
	Oid			langoid;
	char	   *langname;

	if (!pltsql_explain_only)
		return false;

	append_explain_info(NULL, queryString);

	if (nodeTag(parsetree) != T_CallStmt)
		return true;

	callstmt = (CallStmt *) parsetree;
	procid = callstmt->funcexpr->funcid;
	proctuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(procid));
	if (!HeapTupleIsValid(proctuple))
		return true;

	langoid = ((Form_pg_proc) GETSTRUCT(proctuple))->prolang;
	ReleaseSysCache(proctuple);

	langname = get_language_name(langoid, true);
	if (!langname)
		return true;

	/*
	 * If a procedure language is pltsql, it is safe to execute the procedure.
	 * EXPLAIN ONLY MODE will be considered for each statements inside the
	 * procedure.
	 */
	if (pg_strcasecmp("pltsql", langname) == 0)
		return false;

	return true;
}

/*
 * check whether role contains '\' or not and SQL_USER contains '\' or not
 * If yes, throw error.
 */
static void
validateUserAndRole(char *name)
{
	if (strchr(name, '\\') != NULL)
		ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						errmsg("'%s' is not a valid name because it contains invalid characters.", name)));
}


/*
 * Use this hook to handle utility statements that needs special treatment, and
 * use the standard ProcessUtility for other statements.
 * CreateFunctionStmt could have elements in the options list that are specific
 * to tsql, like trigStmt and tbltypStmt.
 */

/*
 * Reject a constraint name used twice in one ALTER TABLE when one of them is
 * a DEFAULT; the schema-wide checks only see existing objects.
 */
static void
check_statement_default_names(AlterTableStmt *atstmt, List *default_names)
{
	List	   *names = NIL;
	List	   *is_default = NIL;
	ListCell   *lc;
	int			i = 0;

	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);
		char	   *default_name = (char *) list_nth(default_names, i++);
		List	   *cons = NIL;
		ListCell   *clc;

		if (default_name)
		{
			names = lappend(names,
							downcase_truncate_identifier(default_name,
														 strlen(default_name),
														 false));
			is_default = lappend_int(is_default, 1);
			continue;
		}
		if (cmd->subtype == AT_AddConstraint && cmd->def &&
			IsA(cmd->def, Constraint))
			cons = list_make1(cmd->def);
		else if (cmd->subtype == AT_AddColumn && cmd->def &&
				 IsA(cmd->def, ColumnDef))
			cons = ((ColumnDef *) cmd->def)->constraints;
		foreach(clc, cons)
		{
			Constraint *c = (Constraint *) lfirst(clc);

			if (!IsA(c, Constraint) || c->conname == NULL)
				continue;
			names = lappend(names,
							downcase_truncate_identifier(c->conname,
														 strlen(c->conname),
														 false));
			is_default = lappend_int(is_default, c->contype == CONSTR_DEFAULT);
		}
	}

	for (int a = 0; a < list_length(names); a++)
		for (int b = a + 1; b < list_length(names); b++)
		{
			char	   *name_a = (char *) list_nth(names, a);
			char	   *name_b = (char *) list_nth(names, b);

			if ((list_nth_int(is_default, a) || list_nth_int(is_default, b)) &&
				strcmp(name_a, name_b) == 0)
				ereport(ERROR,
						(errcode(ERRCODE_DUPLICATE_OBJECT),
						 errmsg("There is already an object named '%s' in the database.",
								name_b)));
		}

	list_free_deep(names);
	list_free(is_default);
}

/*
 * Forget the stored DEFAULT names of the inheritance children (and
 * partitions) whose column colname DROP COLUMN on relid removes. This follows
 * ATExecDropColumn: a child loses the column when the last parent that gives
 * it goes and it has no local definition; each visit through a dropping
 * parent takes one off its inheritance count. counts holds those counts for
 * children already visited (child oid, remaining count) in two lists.
 */
static void
forget_dropped_child_default_names(Oid relid, const char *colname,
								   LOCKMODE lockmode, List **child_oids,
								   List **child_counts)
{
	List	   *children = find_inheritance_children(relid, lockmode);
	ListCell   *lc;

	foreach(lc, children)
	{
		Oid			child = lfirst_oid(lc);
		HeapTuple	atttup;
		Form_pg_attribute att;
		int			count = -1;
		bool		islocal;
		int			pos = 0;
		ListCell   *olc;

		atttup = SearchSysCacheAttName(child, colname);
		if (!HeapTupleIsValid(atttup))
			continue;
		att = (Form_pg_attribute) GETSTRUCT(atttup);
		islocal = att->attislocal;
		foreach(olc, *child_oids)
		{
			if (lfirst_oid(olc) == child)
			{
				count = list_nth_int(*child_counts, pos);
				break;
			}
			pos++;
		}
		if (count < 0)
		{
			count = att->attinhcount;
			*child_oids = lappend_oid(*child_oids, child);
			*child_counts = lappend_int(*child_counts, count);
			pos = list_length(*child_oids) - 1;
		}
		ReleaseSysCache(atttup);

		if (count == 1 && !islocal)
		{
			list_nth_cell(*child_counts, pos)->int_value = 0;
			delete_default_constraint_name(child, colname);
			forget_dropped_child_default_names(child, colname, lockmode,
											   child_oids, child_counts);
		}
		else if (count > 0)
			list_nth_cell(*child_counts, pos)->int_value = count - 1;
	}
	list_free(children);
}

/*
 * ALTER TABLE without ONLY also changes the defaults of relid's inheritance
 * children and partitions: SET/DROP DEFAULT reaches every one that has the
 * column, DROP COLUMN drops the column where it is only inherited, and ADD
 * COLUMN adds it where it is missing. Forget their stored names for those
 * columns, as is done for relid itself. Called from both endpoints, before
 * the ALTER runs, with relid locked; the children get the ALTER's lock.
 */
static void
forget_inherited_default_names(AlterTableStmt *atstmt, Oid relid)
{
	LOCKMODE	lockmode;
	List	   *inheritors = NIL;
	ListCell   *lc;

	if (babelfish_dump_restore || !OidIsValid(relid) ||
		atstmt->relation == NULL || !atstmt->relation->inh ||
		!has_subclass(relid))
		return;

	lockmode = AlterTableGetLockLevel(atstmt->cmds);
	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);
		const char *colname = NULL;
		ListCell   *ilc;

		if (cmd->subtype == AT_DropColumn && cmd->name)
		{
			List	   *child_oids = NIL;
			List	   *child_counts = NIL;

			/* DROP COLUMN IF EXISTS of a missing column does not recurse */
			if (get_attnum(relid, cmd->name) != InvalidAttrNumber)
				forget_dropped_child_default_names(relid, cmd->name, lockmode,
												   &child_oids, &child_counts);
			list_free(child_oids);
			list_free(child_counts);
			continue;
		}
		if (cmd->subtype == AT_ColumnDefault)
			colname = cmd->name;
		else if (cmd->subtype == AT_AddColumn && cmd->def &&
				 IsA(cmd->def, ColumnDef))
			colname = ((ColumnDef *) cmd->def)->colname;
		if (colname == NULL)
			continue;

		if (inheritors == NIL)
			inheritors = find_all_inheritors(relid, lockmode, NULL);
		foreach(ilc, inheritors)
		{
			Oid			child = lfirst_oid(ilc);
			bool		has_column;

			if (child == relid)
				continue;
			has_column = get_attnum(child, colname) != InvalidAttrNumber;

			/*
			 * SET/DROP DEFAULT replaces the child's default. ADD COLUMN
			 * merges with an existing column, which keeps its default and
			 * name; for a missing column only a stale row can be there.
			 */
			if (has_column == (cmd->subtype == AT_ColumnDefault))
				delete_default_constraint_name(child, colname);
		}
	}
	list_free(inheritors);
}

/*
 * Reject ADD CONSTRAINT <n> DEFAULT ... FOR <the rowversion column>, as
 * AT_ColumnDefault does for an unnamed default.
 */
static void
reject_rowversion_default(Constraint *c, const char *rowversion_column_name)
{
	const char *colname;
	bool		same;

	if (c->contype != CONSTR_DEFAULT || list_length(c->keys) != 1)
		return;
	colname = strVal(linitial(c->keys));
	same = pltsql_case_insensitive_identifiers ?
		pg_strcasecmp(colname, rowversion_column_name) == 0 :
		strcmp(colname, rowversion_column_name) == 0;
	if (same)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Defaults cannot be created on columns of data type timestamp.")));
}

/*
 * Can this ALTER TABLE add or re-create a column default? After
 * rewrite_default_constraint_cmds only ADD COLUMN and SET/DROP DEFAULT add
 * one (ADD CONSTRAINT ... DEFAULT ... FOR is SET DEFAULT by then); ALTER
 * COLUMN ... TYPE re-creates the column's default with a new OID. Looked at
 * before the ALTER runs.
 */
static bool
alter_table_may_add_default(AlterTableStmt *atstmt)
{
	ListCell   *lc;

	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);

		if (cmd->subtype == AT_AddColumn || cmd->subtype == AT_ColumnDefault ||
			cmd->subtype == AT_AlterColumnType)
			return true;
	}
	return false;
}

/*
 * rewrite_default_constraint_cmds
 *
 * PostgreSQL has no named column defaults. Turn ADD CONSTRAINT <n> DEFAULT
 * ... FOR <col> into SET DEFAULT and record <n>; turn DROP CONSTRAINT <n> of
 * a named DEFAULT into DROP DEFAULT; forget the name when the default or
 * column goes.
 */
static void
rewrite_default_constraint_cmds(AlterTableStmt *atstmt, const char *queryString)
{
	ListCell   *lc;
	Oid			relid;
	List	   *default_names = NIL;	/* parallel to atstmt->cmds */
	List	   *default_locs = NIL; /* their CONSTRAINT keyword offsets */
	bool		relevant = false;
	bool		rewrote_drop = false;
	int			i;
	int			loc;

	if (babelfish_dump_restore || atstmt->objtype != OBJECT_TABLE)
		return;

	/* Convert even if the table is not found, PostgreSQL cannot run it. */
	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);
		char	   *default_name = NULL;
		int			default_loc = -1;

		switch (cmd->subtype)
		{
			case AT_AddConstraint:
				{
					Constraint *c = (Constraint *) cmd->def;

					if (c == NULL || !IsA(c, Constraint))
						break;
					if (c->contype == CONSTR_DEFAULT)
					{
						/* the T-SQL grammar always gives one column */
						if (list_length(c->keys) != 1)
							elog(ERROR, "unexpected column count %d for DEFAULT constraint",
								 list_length(c->keys));
						cmd->subtype = AT_ColumnDefault;
						cmd->name = strVal(linitial(c->keys));
						cmd->def = c->raw_expr;
						default_name = c->conname;
						default_loc = c->location;
					}
					relevant = true;
					break;
				}
			case AT_AddColumn:
			case AT_ColumnDefault:
			case AT_DropColumn:
			case AT_DropConstraint:
				relevant = true;
				break;
			default:
				break;
		}
		default_names = lappend(default_names, default_name);
		default_locs = lappend_int(default_locs, default_loc);
	}

	if (!relevant)
		return;

	PreventCommandIfReadOnly(CreateCommandName((Node *) atstmt));

	/*
	 * Lock and check ownership as ALTER TABLE will, so that non-owners learn
	 * nothing from the name checks below.
	 */
	relid = AlterTableLookupRelation(atstmt,
									 AlterTableGetLockLevel(atstmt->cmds));
	if (!OidIsValid(relid))
		return;

	/* the children's replaced names must not count as duplicates */
	forget_inherited_default_names(atstmt, relid);
	check_statement_default_names(atstmt, default_names);

	i = 0;
	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);
		char	   *default_name = (char *) list_nth(default_names, i++);

		switch (cmd->subtype)
		{
			case AT_AddConstraint:
				{
					Constraint *c = (Constraint *) cmd->def;

					if (c && IsA(c, Constraint) && c->conname)
						check_constraint_name_not_default(relid, c->conname);
					break;
				}
			case AT_AddColumn:
				{
					ColumnDef  *coldef = (ColumnDef *) cmd->def;
					ListCell   *clc;
					const char *col;

					if (coldef == NULL || !IsA(coldef, ColumnDef) ||
						coldef->colname == NULL)
						break;
					col = coldef->colname;
					/* drop a row left by PG-endpoint DDL */
					delete_default_constraint_name(relid, col);
					foreach(clc, coldef->constraints)
					{
						Constraint *c = (Constraint *) lfirst(clc);

						if (!IsA(c, Constraint) || c->conname == NULL)
							continue;
						if (c->contype == CONSTR_DEFAULT)
						{
							store_default_constraint_name(relid,
														  col, c->conname);
							store_default_constraint_original_name(relid,
																   c->conname,
																   c->location,
																   queryString);
						}
						else
							check_constraint_name_not_default(relid,
															  c->conname);
					}
					break;
				}
			case AT_ColumnDefault:
				if (default_name)
				{
					store_default_constraint_name(relid, cmd->name,
												  default_name);
					loc = list_nth_int(default_locs, i - 1);
					store_default_constraint_original_name(relid, default_name,
														   loc, queryString);
				}
				else if (cmd->name)
					delete_default_constraint_name(relid, cmd->name);
				break;
			case AT_DropColumn:
				if (cmd->name)
					delete_default_constraint_name(relid, cmd->name);
				break;
			case AT_DropConstraint:
				{
					char	   *colname;

					if (cmd->name == NULL ||
						OidIsValid(get_relation_constraint_oid(relid, cmd->name,
															   true)))
						break;
					colname = lookup_default_constraint_column(relid,
															   cmd->name);
					if (colname == NULL)
						break;
					cmd->subtype = AT_ColumnDefault;
					cmd->name = colname;
					cmd->def = NULL;	/* NULL default = DROP DEFAULT */
					delete_default_constraint_name(relid, colname);
					rewrote_drop = true;
					break;
				}
			default:
				break;
		}
	}
	list_free(default_names);
	list_free(default_locs);

	/* DROP CONSTRAINT of a default became DROP DEFAULT above */
	if (rewrote_drop)
		forget_inherited_default_names(atstmt, relid);
}

/*
 * forget_pg_endpoint_default_names
 *
 * ALTER TABLE from the PostgreSQL endpoint can drop or replace a default
 * (SET/DROP DEFAULT, DROP COLUMN, ADD COLUMN) without going through
 * rewrite_default_constraint_cmds. Forget the stored T-SQL name of each
 * such column, so that it cannot attach to a default that was never given
 * that name. A failed ALTER rolls the deletion back.
 *
 * The table is locked (and its ownership checked) first, as on the T-SQL
 * path, so the catalog row is only touched under the ALTER's own lock.
 * Child tables reached by inheritance are handled by
 * forget_inherited_default_names.
 */
static void
forget_pg_endpoint_default_names(AlterTableStmt *atstmt)
{
	ListCell   *lc;
	Oid			relid = InvalidOid;
	bool		looked_up = false;
	LOCKMODE	lockmode;

	if (babelfish_dump_restore || atstmt->objtype != OBJECT_TABLE ||
		atstmt->relation == NULL)
		return;

	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);
		const char *colname = NULL;

		if (cmd->subtype == AT_ColumnDefault || cmd->subtype == AT_DropColumn)
			colname = cmd->name;
		else if (cmd->subtype == AT_AddColumn && cmd->def &&
				 IsA(cmd->def, ColumnDef))
			colname = ((ColumnDef *) cmd->def)->colname;
		if (colname == NULL)
			continue;

		if (!looked_up)
		{
			PreventCommandIfReadOnly(CreateCommandName((Node *) atstmt));
			lockmode = AlterTableGetLockLevel(atstmt->cmds);
			relid = AlterTableLookupRelation(atstmt, lockmode);
			looked_up = true;
		}
		if (!OidIsValid(relid))
			return;

		/*
		 * ADD COLUMN of a column that already exists either fails (and rolls
		 * back) or, with IF NOT EXISTS, is skipped: keep its name.
		 */
		if (cmd->subtype == AT_AddColumn &&
			get_attnum(relid, colname) != InvalidAttrNumber)
			continue;

		delete_default_constraint_name(relid, colname);
	}

	if (looked_up)
		forget_inherited_default_names(atstmt, relid);
}

/*
 * store_alter_table_constraint_original_names
 *
 * Handle long constraint names for ALTER TABLE ADD/DROP CONSTRAINT:
 *   - store the original (untruncated) name for each added constraint in
 *     sys.babelfish_identifier_mapping, and
 *   - remove stale mapping rows for dropped constraints.
 *
 * The table's real physical namespace is resolved once and reused for both
 * the ADD and DROP paths so the mapping is filed under (and later looked up /
 * cleaned up in) the constraint's actual schema rather than defaulting to dbo.
 *
 * UNIQUE/PRIMARY KEY constraints create a backing index whose original name
 * must be recorded after the index exists. For that case this function
 * dispatches the statement itself (via call_prev_ProcessUtility) and returns
 * true to tell the caller it must return (the ALTER is already executed and
 * cleanup done). Otherwise it returns false and the caller falls through to
 * the normal post-switch dispatch.
 */
static bool
store_alter_table_constraint_original_names(AlterTableStmt *atstmt,
											PlannedStmt *pstmt,
											const char *queryString,
											bool readOnlyTree,
											ProcessUtilityContext context,
											ParamListInfo params,
											QueryEnvironment *queryEnv,
											DestReceiver *dest,
											QueryCompletion *qc)
{
	ListCell   *lc;
	const char *nspname;
	const char *phys_relname;
	Oid			relOid = RangeVarGetRelid(atstmt->relation, NoLock, true);
	List	   *pk_uq_orig_names = NIL;	/* list of (conname, orig) for index reloptions */
	bool		dispatched = false;
	size_t		qlen;

	/*
	 * No-op during dump/restore. Restore replays FOREIGN KEY constraints as
	 * ALTER TABLE ADD CONSTRAINT while the mapping rows are restored directly
	 * via pg_extension_config_dump, so storing here would risk a duplicate-key
	 * conflict on a row the data restore already brings back. DROP CONSTRAINT
	 * is not replayed during restore, so skipping the cleanup branch is safe
	 * too. Return false so the caller lets normal statement processing proceed.
	 */
	if (babelfish_dump_restore)
		return false;

	/*
	 * Always resolve the PHYSICAL namespace and relation name from the table's
	 * OID. DROP TABLE cleanup keys the constraint mapping on the physical
	 * relation name, so the insert must use the same physical parent name;
	 * otherwise a table whose name is >= NAMEDATALEN bytes (MD5-truncated
	 * physical name) leaves a stale, still-readable mapping row after drop.
	 * get_namespace_name / get_rel_name return palloc'd strings that we free
	 * before returning.
	 */
	if (!OidIsValid(relOid))
		return false;

	nspname = get_namespace_name(get_rel_namespace(relOid));
	phys_relname = get_rel_name(relOid);

	if (!nspname || !phys_relname)
	{
		if (nspname)
			pfree((char *) nspname);
		if (phys_relname)
			pfree((char *) phys_relname);
		return false;
	}

	qlen = strlen(queryString);

	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);

		if (cmd->subtype == AT_AddConstraint && cmd->def)
		{
			Constraint *con = (Constraint *) cmd->def;
			const char *p;
			char	   *orig;

			/*
			 * A multibyte name can truncate to fewer than NAMEDATALEN-1 bytes
			 * on a character boundary, so use BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD
			 * (matching the lookup threshold in
			 * sys.bbf_get_original_identifier_name) rather than NAMEDATALEN-1.
			 * insert_bbf_ident_mapping makes the final store/skip decision
			 * based on the original name's length.
			 */
			if (!con->conname || strlen(con->conname) < BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD ||
				con->location < 0)
				continue;

			/*
			 * con->location is a byte offset into queryString that must point
			 * at the CONSTRAINT keyword. Validate the bounds and the keyword
			 * before dereferencing to avoid reading past the buffer (custom
			 * Constraint nodes may carry a location that does not point at
			 * "CONSTRAINT").
			 */
			if ((size_t) con->location + CONSTRAINT_KEYWORD_LEN >= qlen)
				continue;
			if (pg_strncasecmp(queryString + con->location, "CONSTRAINT",
							   CONSTRAINT_KEYWORD_LEN) != 0)
				continue;

			p = skip_collist_separators(queryString + con->location + CONSTRAINT_KEYWORD_LEN);
			orig = extract_identifier(p, NULL);

			if (orig && strlen(orig) >= NAMEDATALEN)
			{
				insert_bbf_ident_mapping(con->conname, orig,
					nspname, BBF_IDENT_CONSTRAINT,
					phys_relname);

				/*
				 * UNIQUE/PRIMARY KEY create an index; the original name must be
				 * stored in the index reloptions after the index exists.
				 * Collect the names and apply them after a single
				 * ProcessUtility dispatch below rather than returning from
				 * inside the loop (which would skip the DROP CONSTRAINT
				 * cleanup).
				 */
				if (con->contype == CONSTR_UNIQUE || con->contype == CONSTR_PRIMARY)
					pk_uq_orig_names = lappend(pk_uq_orig_names,
											   list_make2(makeString(pstrdup(con->conname)),
														  makeString(orig)));
				else
					pfree(orig);
			}
			else if (orig)
				pfree(orig);
		}
	}

	/*
	 * If the statement added any UNIQUE/PRIMARY KEY constraints, execute the
	 * ALTER now (so the backing indexes exist), then record each original
	 * index name.
	 */
	if (pk_uq_orig_names != NIL)
	{
		ListCell   *lc2;

		call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc);
		dispatched = true;

		foreach(lc2, pk_uq_orig_names)
		{
			List	   *pair = (List *) lfirst(lc2);
			String	   *conname_node = (String *) linitial(pair);
			String	   *orig_node = (String *) lsecond(pair);

			exec_add_original_index_name(strVal(conname_node),
										 (char *) nspname,
										 strVal(orig_node));

			/* free the payloads, the String nodes and the pair */
			pfree(strVal(conname_node));
			pfree(strVal(orig_node));
			pfree(conname_node);
			pfree(orig_node);
			list_free(pair);
		}
		list_free(pk_uq_orig_names);
	}

	/*
	 * Remove entries from babelfish_identifier_mapping on DROP CONSTRAINT,
	 * using the same resolved namespace.
	 */
	foreach(lc, atstmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);

		/*
		 * Use BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD rather than NAMEDATALEN-1: a
		 * multibyte name can truncate to fewer than 63 bytes, and its mapping
		 * row must still be cleaned up. delete_bbf_ident_mapping is a keyed
		 * no-op when no row matches.
		 */
		if (cmd->subtype == AT_DropConstraint && cmd->name &&
			strlen(cmd->name) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		{
			delete_bbf_ident_mapping(cmd->name, nspname,
									 BBF_IDENT_CONSTRAINT,
									 phys_relname);
		}
	}

	pfree((char *) nspname);
	pfree((char *) phys_relname);

	return dispatched;
}

/*
 * Run a T-SQL ALTER TABLE: store long constraint names (the helper runs the
 * statement itself for UNIQUE/PRIMARY KEY), and then store the generated
 * names of the defaults the ALTER added.
 */
static void
tsql_alter_table_with_default_names(AlterTableStmt *atstmt, PlannedStmt *pstmt,
									const char *queryString,
									bool readOnlyTree,
									ProcessUtilityContext context,
									ParamListInfo params,
									QueryEnvironment *queryEnv,
									DestReceiver *dest, QueryCompletion *qc)
{
	bool		adds_default = alter_table_may_add_default(atstmt);
	Oid			relid;

	if (!(queryString &&
		  store_alter_table_constraint_original_names(atstmt, pstmt,
													  queryString,
													  readOnlyTree, context,
													  params, queryEnv, dest,
													  qc)))
		call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
								 params, queryEnv, dest, qc);

	/* name the defaults the ALTER added; the table is locked */
	if (adds_default)
	{
		relid = RangeVarGetRelid(atstmt->relation, NoLock, true);
		store_generated_default_names(relid);
	}
}

static void
bbf_ProcessUtility(PlannedStmt *pstmt,
				   const char *queryString,
				   bool readOnlyTree,
				   ProcessUtilityContext context,
				   ParamListInfo params,
				   QueryEnvironment *queryEnv,
				   DestReceiver *dest,
				   QueryCompletion *qc)
{
	Node	   *parsetree;
	ParseState *pstate = make_parsestate(NULL);

	/*
	 * If the given node tree is read-only, make a copy to ensure that parse
	 * transformations don't damage the original tree.  This could be
	 * refactored to avoid making unnecessary copies in more cases, but it's
	 * not clear that it's worth a great deal of trouble over.  Statements
	 * that are complex enough to be expensive to copy are exactly the ones
	 * we'd need to copy, so that only marginal savings seem possible.
	 */
	if (readOnlyTree)
		pstmt = copyObject(pstmt);

	parsetree = pstmt->utilityStmt;
	pstate->p_sourcetext = queryString;

	if (process_utility_stmt_explain_only_mode(queryString, parsetree))
	{
		if (qc && parsetree) {
			/*
			* Some utility statements return a row count, even though the
			* tuples are not returned to the caller.
			*/
			Assert(qc->commandTag == CMDTAG_UNKNOWN);
			if (IsA(parsetree, CreateTableAsStmt))
				SetQueryCompletion(qc, CMDTAG_SELECT, 0);
			else if (IsA(parsetree, CopyStmt))
				SetQueryCompletion(qc, CMDTAG_COPY, 0);
		}

		return;                                 /* Don't execute anything */
	}

	/*
	 * Block ALTER VIEW and CREATE OR REPLACE VIEW statements from PG dialect
	 * executed on TSQL views which has entries in view_def catalog Note:
	 * Changes made by ALTER VIEW or CREATE [OR REPLACE] VIEW statements in
	 * TSQL dialect from PG client won't be reflected in babelfish_view_def
	 * catalog.
	 */
	if (sql_dialect == SQL_DIALECT_PG && !babelfish_dump_restore && !pltsql_enable_create_alter_view_from_pg)
	{
		switch (nodeTag(parsetree))
		{
			case T_ViewStmt:
				{
					ViewStmt   *vstmt = (ViewStmt *) parsetree;
					Oid			relid = RangeVarGetRelid(vstmt->view, NoLock, true);

					if (vstmt->replace && check_is_tsql_view(relid, NULL))
					{
						ereport(ERROR,
								(errcode(ERRCODE_INTERNAL_ERROR),
								 errmsg("REPLACE VIEW is blocked in PG dialect on TSQL view present in babelfish_view_def catalog. Please set babelfishpg_tsql.enable_create_alter_view_from_pg to true to enable.")));
					}
					break;
				}
			case T_AlterTableStmt:
				{
					AlterTableStmt *atstmt = (AlterTableStmt *) parsetree;

					if (atstmt->objtype == OBJECT_VIEW)
					{
						Oid			relid = RangeVarGetRelid(atstmt->relation, NoLock, true);

						if (check_is_tsql_view(relid, NULL))
						{
							ereport(ERROR,
									(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
									 errmsg("ALTER VIEW is blocked in PG dialect on TSQL view present in babelfish_view_def catalog. Please set babelfishpg_tsql.enable_create_alter_view_from_pg to true to enable.")));
						}
					}
					break;
				}
			case T_RenameStmt:
				{
					RenameStmt *rnstmt = (RenameStmt *) parsetree;

					if (rnstmt->renameType == OBJECT_VIEW ||
						(rnstmt->renameType == OBJECT_COLUMN &&
						 rnstmt->relationType == OBJECT_VIEW))
					{
						Oid			relid = RangeVarGetRelid(rnstmt->relation, NoLock, true);

						if (check_is_tsql_view(relid, NULL))
						{
							ereport(ERROR,
									(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
									 errmsg("ALTER VIEW is blocked in PG dialect on TSQL view present in babelfish_view_def catalog. Please set babelfishpg_tsql.enable_create_alter_view_from_pg to true to enable.")));
						}
					}
					break;
				}
			case T_AlterObjectSchemaStmt:
				{
					AlterObjectSchemaStmt *altschstmt = (AlterObjectSchemaStmt *) parsetree;

					if (altschstmt->objectType == OBJECT_VIEW)
					{
						Oid			relid = RangeVarGetRelid(altschstmt->relation, NoLock, true);

						if (check_is_tsql_view(relid, NULL))
						{
							ereport(ERROR,
									(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
									 errmsg("ALTER VIEW is blocked in PG dialect on TSQL view present in babelfish_view_def catalog. Please set babelfishpg_tsql.enable_create_alter_view_from_pg to true to enable.")));
						}
					}
					break;
				}
			default:
				break;
		}
	}

	/*
	 * Block modification of bbf_original_rel_name and bbf_original_name
	 * reloptions from PG dialect to prevent tampering with stored original
	 * identifiers.  This check is intentionally outside the GUC-gated block
	 * above so that it cannot be bypassed by setting
	 * enable_create_alter_view_from_pg = true.
	 */
	block_bbf_original_name_reloption(parsetree);

	switch (nodeTag(parsetree))
	{
		case T_AlterFunctionStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
				    /*
					* For ALTER PROC/FUNC, we will:
					* 1. Save important pg_proc metadata from the current proc/func (oid, proacl)
					* 2. drop the current proc/func
					* 3. create the new proc/func
					* 4. update the pg_proc entry for the new proc with metadata from the old proc/func
					* 5. update the babelfish_function_ext entry for the existing proc/func with new metadata based on the new proc/func
					*/
					AlterFunctionStmt *stmt = (AlterFunctionStmt *) parsetree;
					bool 				isCompleteQuery = (context != PROCESS_UTILITY_SUBCOMMAND);
					bool 				needCleanup;
					Oid					oldoid;
					Acl					*proacl;
					bool				isSameProc;
					ObjectAddress 		address, tbltyp, originalFunc;
					CreateFunctionStmt	*cfs;
					ListCell 			*option;
					int 				origname_location = -1;
					bool 				with_recompile = false;
					Node                *tbltypStmt = NULL;
					ListCell            *parameter;
					HeapTuple 			proctup;

					cfs = makeNode(CreateFunctionStmt);
					cfs->returnType = NULL;
					cfs->is_procedure = true;

					if (!IS_TDS_CLIENT())
					{
						ereport(ERROR,
								(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
								errmsg("TSQL ALTER PROCEDURE is not supported from PostgreSQL endpoint.")));
					}

					if (stmt->objtype != OBJECT_PROCEDURE)
						break;

					/* All event trigger calls are done only when isCompleteQuery is true */
					needCleanup = isCompleteQuery && EventTriggerBeginCompleteQuery();

					/* PG_TRY block is to ensure we call EventTriggerEndCompleteQuery */
					PG_TRY();
					{
						StartTransactionCommand();
						if (isCompleteQuery)
							EventTriggerDDLCommandStart(parsetree);

						foreach (option, stmt->actions)
						{
							DefElem *defel = (DefElem *) lfirst(option);
							if (strcmp(defel->defname, "location") == 0)
							{
							       /*
								* location is an implicit option in tsql dialect,
								* we use this mechanism to store location of function
								* name so that we can extract original input function
								* name from queryString.
								*/
								origname_location = intVal((Node *) defel->arg);
								stmt->actions = foreach_delete_current(stmt->actions, option);
								pfree(defel);
							}
							else if (strcmp(defel->defname, "recompile") == 0)
							{
							       /*
								* ALTER PROCEDURE ... WITH RECOMPILE
								* Record RECOMPILE in catalog
								*/
								with_recompile = true;
							}
							else if (strcmp(defel->defname, "return") == 0)
							{
								cfs->returnType = (TypeName *) defel->arg;
								cfs->is_procedure = false;
								stmt->actions = foreach_delete_current(stmt->actions, option);
								pfree(defel);
								stmt->objtype = OBJECT_FUNCTION;
							}
							else if (strcmp(defel->defname, "tbltypStmt") == 0)
							{
								 tbltypStmt = defel->arg;
							}
						}

						/* make a CreateFunctionStmt to pass into CreateFunction() */
						cfs->replace = true;
						cfs->funcname = stmt->func->objname;
						cfs->parameters = stmt->func->objfuncargs;
						cfs->options = stmt->actions;

						foreach(parameter, cfs->parameters)
						{
							FunctionParameter* fp = (FunctionParameter*) lfirst(parameter);
							if(fp->mode == FUNC_PARAM_TABLE)
							{
								fp->argType->setof = false;
							}
						}

						pltsql_proc_get_oid_proname_proacl(stmt, pstate, &oldoid, &proacl, &isSameProc, cfs->is_procedure);
						originalFunc.objectId = oldoid;
						originalFunc.classId = ProcedureRelationId;
						originalFunc.objectSubId = 0;
						proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(oldoid));
						if (!HeapTupleIsValid(proctup))
						{
							ereport(ERROR,
									(errcode(ERRCODE_UNDEFINED_OBJECT),
										errmsg("cache lookup failed for procedure %u", oldoid)));
						}
						if (get_bbf_function_tuple_from_proctuple(proctup) == NULL)
						{
							/* Detect PSQL functions and throw error */
							ereport(ERROR,
									(errcode(ERRCODE_INVALID_FUNCTION_DEFINITION),
										errmsg("No existing TSQL procedure found with the name for ALTER PROCEDURE")));
						}
						ReleaseSysCache(proctup);

						if(!cfs->is_procedure)
						{
							if (!(handle_bbf_view_binding_on_object_drop(&originalFunc, false)))
							{
								ereport(ERROR,
										(errcode(ERRCODE_DEPENDENT_OBJECTS_STILL_EXIST),
											errmsg("Cannot alter function %s because it is bound to a view.", NameListToString(cfs->funcname))));
							}
							/*
							 * Postgres does not allow us to create functions with different return types
							 * so we need to delete and recreate them 
							 */
							performDeletion(&originalFunc, DROP_RESTRICT, 0);
							isSameProc = false;
							CommandCounterIncrement();
						}
						else if (!isSameProc) /* i.e. different signature */
						{
							if (!(handle_bbf_view_binding_on_object_drop(&originalFunc, false)))
							{
								ereport(ERROR,
										(errcode(ERRCODE_DEPENDENT_OBJECTS_STILL_EXIST),
											errmsg("Cannot alter function %s because it is bound to a view.", NameListToString(cfs->funcname))));
							}
							performDeletion(&originalFunc, DROP_RESTRICT, 0);
							CommandCounterIncrement();
						}

						if(tbltypStmt)
						{
							PlannedStmt *wrapper;
							RangeVar* rv = ((CreateStmt*) tbltypStmt)->relation;

							if(rv->schemaname != NULL)
							{
								List* cfs_rettype_names = cfs->returnType->names;
								ListCell* x;
								int i = 1;
								int len = list_length(cfs->parameters);
								char *physical_schema_name = get_physical_schema_name(get_cur_db_name(), rv->schemaname);

								rv->schemaname = physical_schema_name;
								cfs_rettype_names = list_delete_first(cfs_rettype_names);
								cfs_rettype_names = lcons(makeString(physical_schema_name), cfs_rettype_names);


								foreach(x, cfs->parameters)
								{
									if(i == len)
									{
										FunctionParameter *fp = (FunctionParameter *) lfirst(x);
										TypeName *t = fp->argType;
										t->names =  list_delete_first(t->names);
										t->names = lcons(makeString(physical_schema_name), t->names);
									}
									i++;
								}
							}

							/*
							 * Process create stmt
							 */
							wrapper = makeNode(PlannedStmt);
							wrapper->commandType = CMD_UTILITY;
							wrapper->canSetTag = false;
							wrapper->utilityStmt = tbltypStmt;
							wrapper->stmt_location = pstmt->stmt_location;
							wrapper->stmt_len = pstmt->stmt_len;

							ProcessUtility(wrapper,
										queryString,
										false,
										PROCESS_UTILITY_SUBCOMMAND,
										params,
										NULL,
										None_Receiver,
										NULL);

							/* Need CCI between commands */
							CommandCounterIncrement();
						}

						/* if this is the same procedure, it will update the existing one */
						address = CreateFunction(pstate, cfs);
						if (tbltypStmt)
						{
							/*
							 * Update dependency on oldoid
							 */
							tbltyp.classId = TypeRelationId;
							tbltyp.objectId = typenameTypeId(pstate,
															cfs->returnType);
							tbltyp.objectSubId = 0;
							recordDependencyOn(&tbltyp, &address, DEPENDENCY_INTERNAL);
						}
						/* Update function/procedure related metadata in babelfish catalog */
						pltsql_store_func_default_positions(address, cfs->parameters, queryString, origname_location, with_recompile);
						/* Increase counter after bbf_func_ext modified in pltsql_store_func_default_positions*/
						CommandCounterIncrement();
						/* Clean up table entries for the create function statement if applicable*/
						if (address.objectId != oldoid)
						{
							/*
							 * if this is the same procedure, it'll update the existing one,
							 * in such case, should not delete dependent records
							 */
							deleteDependencyRecordsFor(DefaultAclRelationId, oldoid, false);
							deleteDependencyRecordsFor(ProcedureRelationId, oldoid, false);
							deleteSharedDependencyRecordsFor(ProcedureRelationId, oldoid, 0);
						}
						if (!isSameProc) 
						{
						    /*
							* When the signatures differ we need to manually update the 'function_args' column in 
							* the 'bbf_schema_permissions' catalog
							*/
							alter_bbf_schema_permissions_catalog(stmt->func, cfs->parameters, stmt->objtype);
						}
						CommitTransactionCommand();
					}
					PG_FINALLY();
					{
						if (needCleanup)
							EventTriggerEndCompleteQuery();
					}
					PG_END_TRY();
					return;
				}
				break;
			}

			/* 
			* This case handles the `ALTER VIEW` and `CREATE OR ALTER VIEW` statements in Babelfish.
			*/
			case T_ViewStmt:
			{
				ViewStmt *stmt = (ViewStmt *) parsetree;

				/*
				 * By default, TSQL view should be created with security_invoker
				 * property. It adds security_invoker option to the options list.
				 * Note that,  (stmt->createOrAlter && !stmt->replace) captures the 
				 * TSQL "CREATE OR ALTER view" stmt and
				 * (!stmt->createOrAlter && !stmt->replace) will capture the TSQL
				 * "CREATE view" stmt, combination of both condition simplifies
				 * into !(stmt->replace)
				 */
				if (sql_dialect == SQL_DIALECT_TSQL &&
					IS_TDS_CLIENT())
				{
					bool        security_invoker_found = false;

					/* Check if security_invoker option already exists */
					foreach_node(DefElem, defel, stmt->options)
					{
						if (strcmp(defel->defname, "security_invoker") == 0)
						{
							/* Modify existing option to true */
							defel->arg = (Node *) makeBoolean(true);
							security_invoker_found = true;
							break;
						}
					}

					/* If security_invoker option not found, add it */
					if (!security_invoker_found)
					{
						DefElem *new_option;
						new_option = makeDefElem("security_invoker",
												 (Node *) makeBoolean(true),
												 -1);
						stmt->options = lappend(stmt->options, new_option);
					}
				}

				/*
				 * We are using PostgreSQL's existing ViewStmt node which is shared between PostgreSQL's
				 * CREATE VIEW and T-SQL's ALTER VIEW/CREATE OR ALTER VIEW operations. To properly distinguish 
				 * between these operations and not let CREATE VIEW inside this case we use createOrAlter flag
				 *
				 * Since both CREATE VIEW and CREATE OR ALTER VIEW set replace = false initially,
				 * we use the 'createOrAlter' flag to distinguish between them and implement the
				 * correct behavior when a view already exists
				 */

				if (sql_dialect == SQL_DIALECT_TSQL && (stmt->createOrAlter))    
				{
					/*
					 * 1. Retrieve the OID of the old view using `RangeVarGetRelid()`.
					 * 2. If the old view does not exist, create the new view using `DefineView()` and increment the command counter.
 					 * 3. If the old view exists:
					 *    a. Save the ACL information of the current view.
					 *    b. Drop the current view using `performDeletion()`.
					 *    c. Create the new view using `DefineView()` and increment the command counter.
					 *    f. Store the new view definition in the `bbf_view_def` catalog using `store_view_definition_hook()`.
					 *    g. Update the ACL information for the new view using `pg_class_update_acl()`.
					 */
					ObjectAddress address, originalView;
					Oid oldViewOid;
					Acl *oldViewAcl = NULL;
					List *oldColumnAcls = NIL;
					bool isCompleteQuery = (context != PROCESS_UTILITY_SUBCOMMAND);
					bool needCleanup;
					int collist_loc;

					/*
					 * Remove the internal bbf_view_collist_loc carrier option
					 * from the statement BEFORE the view is created, so it is
					 * never persisted into pg_class.reloptions. The recorded
					 * location is threaded into original-name storage below.
					 */
					collist_loc = extract_and_strip_view_collist_loc(stmt);
			
					if (!IS_TDS_CLIENT())
					{
							ereport(ERROR,
									(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
										errmsg("TSQL ALTER VIEW is not supported from PostgreSQL endpoint.")));
					}

					needCleanup = isCompleteQuery && EventTriggerBeginCompleteQuery();
			
					PG_TRY();
					{
						StartTransactionCommand();
						pltsql_current_query_is_view_definition = true;
						
						/* Without this, DDL event triggers won't fire for ALTER VIEW operations
						 * Currently T-SQL DDL triggers are not supported, but this code block is required for PostgreSQL DDL event triggers. 
						 * This will be used later when T-SQL DDL trigger support is implemented.*/
						
						if (isCompleteQuery)
							EventTriggerDDLCommandStart(parsetree);

						/* Get the old view's OID and verify it exists */
						oldViewOid = RangeVarGetRelid(stmt->view, AccessExclusiveLock, true);
						
						/* If the view does not exist, check if the stmt is CREATE OR ALTER VIEW / ALTER VIEW */
						if (!OidIsValid(oldViewOid))
						{
							if(stmt->replace)	/* we have set replace to false for CREATE OR ALTER VIEW to avoid view does not exist error */
							{
								ereport(ERROR,
										(errcode(ERRCODE_UNDEFINED_TABLE),
											errmsg("view \"%s\" does not exist", 
												stmt->view->relname)));
							}
							/* View doesn't exist - create it */
							if (prev_ProcessUtility)
								prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
													queryEnv, dest, qc);
							else
								standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
														queryEnv, dest, qc);							
							CommandCounterIncrement();
						}
						/* View exists */
						else
						{
							/* Save ACL before dropping the view */
							oldViewAcl = get_old_view_acl(oldViewOid);

							/* Save column ACLs before dropping the view */
							oldColumnAcls = get_old_view_column_acls(oldViewOid);
							CacheInvalidateRelcacheByRelid(oldViewOid);
			
							/* Drop the old view */
							originalView.objectId = oldViewOid;
							originalView.classId = RelationRelationId;
							originalView.objectSubId = 0;

							if (!(handle_bbf_view_binding_on_object_drop(&originalView, true)))
							/* Strong view dependency found, abort the drop */
								ereport(ERROR,
										(errcode(ERRCODE_DEPENDENT_OBJECTS_STILL_EXIST),
											errmsg("cannot alter view because other objects depend on it"),
											errdetail("Object cannot be altered because it is referenced by a schema-bound view.")));

							performDeletion(&originalView, DROP_RESTRICT, 0);
							CommandCounterIncrement();
			
							/* Create new view */
							stmt->replace = true; 
							if (prev_ProcessUtility)
								prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
													queryEnv, dest, qc);
							else
								standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
														queryEnv, dest, qc);							
							CommandCounterIncrement();

							/* Get the new view's ObjectAddress */
							address.objectId = RangeVarGetRelid(stmt->view, NoLock, false);
							address.classId = RelationRelationId;
							address.objectSubId = 0;
							
							/* Store the view definition in babelfish_view_def */
							if(store_view_definition_hook)
								store_view_definition_hook(queryString, address);

							/* Update ACL info */
							pg_class_update_acl(address.objectId, oldViewAcl);
							restore_view_column_acls(address.objectId, oldColumnAcls);

							if(oldViewAcl != NULL)
								pfree(oldViewAcl);
						}

						/*
						 * Store original view/column names within the same
						 * transaction so the reloption/attoption writes commit
						 * atomically with the view creation.
						 *
						 * CommandCounterIncrement() makes the just-created view's
						 * catalog tuples visible to the subsequent AlterTableInternal
						 * calls; without it they fail with "tuple already updated by
						 * self".
						 */
						CommandCounterIncrement();
						store_view_original_name(stmt, queryString);
						store_view_column_original_names(stmt, queryString, collist_loc);
						CommitTransactionCommand();
					}
					PG_FINALLY();
					{
						pltsql_current_query_is_view_definition = false;
						if (needCleanup)
							EventTriggerEndCompleteQuery();
					}
					PG_END_TRY();
					return; 
				}
				else if(sql_dialect == SQL_DIALECT_TSQL)
				{
					int collist_loc;

					/*
					 * Remove the internal bbf_view_collist_loc carrier option
					 * before the view is created so it is never persisted into
					 * pg_class.reloptions; thread the recorded location into
					 * original-name storage below.
					 */
					collist_loc = extract_and_strip_view_collist_loc(stmt);

					PG_TRY();
					{
						pltsql_current_query_is_view_definition = true;
						call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, 
												context, params, queryEnv, dest, qc);

						/*
						 * Store original view/column names using RangeVar->location
						 * within the same execution so failures propagate correctly.
						 */
						store_view_original_name(stmt, queryString);
						store_view_column_original_names(stmt, queryString, collist_loc);
					}
					PG_FINALLY();
					{
						pltsql_current_query_is_view_definition = false;
					}
					PG_END_TRY();
					return;
				}

				break;
			}

		case T_AlterTableStmt:
			{
				AlterTableStmt *atstmt = (AlterTableStmt *) parsetree;
				ListCell *lc;

				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					foreach(lc, atstmt->cmds)
					{
						AlterTableCmd *cmd = (AlterTableCmd *)lfirst(lc);
						if (cmd->subtype == AT_EnableTrig || cmd->subtype == AT_DisableTrig)
						{
							if (atstmt->relation->schemaname != NULL)
							{
								/*
								* As syntax1 ( { ENABLE | DISABLE } TRIGGER <trigger> ON <table> )
								* is mapped to syntax2 ( ALTER TABLE <table> { ENABLE | DISABLE } TRIGGER <trigger> ),
								* objtype of atstmt for syntax1 is temporarily set to OBJECT_TRIGGER to identify whether the
								* query was originally of syntax1 or syntax2, here astmt->objtype is reset back to OBJECT_TABLE
								*/
								if (atstmt->objtype == OBJECT_TRIGGER)
								{
									int16 dbid = get_cur_db_id();
									int16 stmt_dbid = get_dbid_from_physical_schema_name(atstmt->relation->schemaname, true);

									if (dbid != stmt_dbid)	/* Check to identify cross-db referencing */
									{
										ereport(ERROR,
												(errcode(ERRCODE_INTERNAL_ERROR),
												errmsg("Cannot %s trigger on '%s.%s.%s' as the target is not in the current database."
													, cmd->subtype == AT_EnableTrig ? "enable" : "disable", get_db_name(stmt_dbid), get_logical_schema_name(atstmt->relation->schemaname, true), atstmt->relation->relname)));
									}
									atstmt->objtype = OBJECT_TABLE;
								}
							}
						}
					}
				}
				
				/*
				 * Babelfish partitioned tables have specific security requirements to maintain data integrity.
				 * Non-superusers should not be permitted to attach, detach, or modify partitions of these tables.
				 */
				if (!babelfish_dump_restore && atstmt->objtype == OBJECT_TABLE && !superuser())
				{
					bbf_alter_handle_partitioned_table(atstmt);
				}

				/*
				 * Block ALTER .. OWNER TO .. statements from PG dialect
				 * executed on TSQL objects except superuser.
				 */
				if (sql_dialect == SQL_DIALECT_PG && !babelfish_dump_restore && !pltsql_enable_alter_owner_from_pg && !superuser())
				{
					restrict_alter_table_stmt(atstmt);
				}

				if (sql_dialect == SQL_DIALECT_TSQL)
					rewrite_default_constraint_cmds(atstmt, queryString);
				else
					forget_pg_endpoint_default_names(atstmt);

				/*
				 * Store long constraint names from ALTER TABLE ADD CONSTRAINT
				 * and remove stale entries on DROP CONSTRAINT. For the
				 * UNIQUE/PRIMARY KEY case the helper dispatches the statement
				 * itself and returns true, so we must return here.
				 */
				if (sql_dialect == SQL_DIALECT_TSQL &&
					!babelfish_dump_restore &&
					atstmt->objtype == OBJECT_TABLE)
				{
					tsql_alter_table_with_default_names(atstmt, pstmt,
														queryString,
														readOnlyTree,
														context, params,
														queryEnv, dest, qc);
					return;
				}

				if (sql_dialect == SQL_DIALECT_TSQL && queryString &&
					store_alter_table_constraint_original_names(atstmt, pstmt, queryString,
																readOnlyTree, context, params,
																queryEnv, dest, qc))
					return;
				break;
			}
			case T_AlterOwnerStmt:
			{
				/*
				 * Block ALTER .. OWNER TO .. statements from PG dialect
				 * executed on TSQL objects except superuser.
				 */
				if (sql_dialect == SQL_DIALECT_PG && !babelfish_dump_restore && !pltsql_enable_alter_owner_from_pg && !superuser())
				{
					AlterOwnerStmt *stmt = (AlterOwnerStmt *) parsetree;
					restrict_alter_owner_stmt(stmt);
				}
				break;
			}
		case T_TruncateStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					TruncateStmt *stmt = (TruncateStmt *) parsetree;

					stmt->restart_seqs = true;	/* Always restart owned
												 * sequences */
				}
				break;
			}
		case T_CreateRoleStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL && strcmp(queryString, CREATE_LOGICAL_DATABASE) != 0 &&
				    strcmp(queryString, CREATE_FIXED_DB_ROLES) != 0)
				{
					CreateRoleStmt *stmt = (CreateRoleStmt *) parsetree;
					List	   *login_options = NIL;
					List	   *user_options = NIL;
					ListCell   *option;
					bool		islogin = false;
					bool		isuser = false;
					bool		isrole = false;
					bool		from_windows = false;
					Oid 		save_userid;
					Oid 		role_oid = InvalidOid;
					int 		save_sec_context;
					const char	*old_createrole_self_grant;

					/* Throw error if there is a possibility of name clash with an internal role */
					role_oid = get_role_oid(stmt->role, true);

					if (OidIsValid(role_oid) &&
						(is_admin_of_role(get_bbf_role_admin_oid(), role_oid)))
					{
						HeapTuple tuple_cache = SearchSysCache1(AUTHIDUSEREXTROLENAME, CStringGetDatum(stmt->role));

						/*
						 * If role:
						 *  - Is a valid PG role
						 *  - Does not exist in Babelfish catalogs
						 *  - bbf_role_admin is admin of this role
						 *
						 * We can safely assume it is a role created internally by us
						 */
						if (!HeapTupleIsValid(tuple_cache) && !is_login_name(stmt->role))
							ereport(ERROR,
								(errcode(ERRCODE_DUPLICATE_OBJECT),
								 errmsg("Cannot create database principal \"%s\" as there already exists "
										"a Babelfish internal role with the same name", stmt->role)));

						if (HeapTupleIsValid(tuple_cache))
							ReleaseSysCache(tuple_cache);
					}

					/* Check if creating login or role. Expect islogin first */
					if (stmt->options != NIL)
					{
						DefElem    *headel = (DefElem *) linitial(stmt->options);

						/*
						 * If islogin set the options list to after the head.
						 * Save the list of login specific options.
						 */
						if (strcmp(headel->defname, "islogin") == 0)
						{
							char	   *orig_loginname = NULL;

							islogin = true;
							stmt->options = list_delete_cell(stmt->options,
															 list_head(stmt->options));
							pfree(headel);

							/* Filter login options from default role options */
							foreach(option, stmt->options)
							{
								DefElem    *defel = (DefElem *) lfirst(option);

								if (strcmp(defel->defname, "default_database") == 0)
									login_options = lappend(login_options, defel);
								else if (strcmp(defel->defname, "name_location") == 0)
								{
									int			location = defel->location;

									orig_loginname = extract_identifier(queryString + location, NULL);
									login_options = lappend(login_options, defel);
								}
								else if (strcmp(defel->defname, "from_windows") == 0)
								{
									if (!pltsql_allow_windows_login)
										ereport(ERROR,
												(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
												 errmsg("Windows login is not supported in babelfish")));
									from_windows = true;
									login_options = lappend(login_options, defel);
								}
							}

							foreach(option, login_options)
							{
								stmt->options = list_delete_ptr(stmt->options,
																lfirst(option));
							}

							if (orig_loginname)
							{
								login_options = lappend(login_options,
														makeDefElem("original_login_name",
																	(Node *) makeString(orig_loginname),
																	-1));
							}

							if (from_windows && orig_loginname)
							{
								char* domain_name = NULL;

								/*
								 * The login name must contain '\' if it is
								 * windows login or else throw error.
								 */
								if ((strchr(orig_loginname, '\\')) == NULL)
									ereport(ERROR,
											(errcode(ERRCODE_INVALID_NAME),
											 errmsg("'%s' is not a valid Windows NT name. Give the complete name: <domain\\username>.",
													orig_loginname)));

								/*
								 * Check whether domain name is empty. If the
								 * first character is '\', that ensures domain
								 * is empty.
								 */
								if (orig_loginname[0] == '\\')
									ereport(ERROR,
											(errcode(ERRCODE_INVALID_NAME),
											 errmsg("The login name '%s' is invalid. The domain can not be empty.",
													orig_loginname)));

								/*
								 * Check whether login_name has valid length
								 * or not.
								 */
								if (!check_windows_logon_length(orig_loginname))
									ereport(ERROR,
											(errcode(ERRCODE_INVALID_NAME),
											 errmsg("The login name '%s' has invalid length. Login name length should be between %d and %d for windows login.",
													orig_loginname, (LOGON_NAME_MIN_LEN + 1), (LOGON_NAME_MAX_LEN - 1))));

								/*
								 * Check whether the login_name contains
								 * invalid characters or not.
								 */
								if (windows_login_contains_invalid_chars(orig_loginname))
									ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
													errmsg("'%s' is not a valid name because it contains invalid characters.", orig_loginname)));

								/* 
								 * Check whether the domain name is supported 
								 * or not
								 */
								domain_name = get_windows_domain_name(orig_loginname);
								if(windows_domain_is_not_supported(domain_name))
									ereport(ERROR,
											(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
												errmsg("'%s' domain is not yet supported in Babelfish.", domain_name)));

								/*
								 * Check whether the domain name contains invalid characters or not.
								 */
								if (windows_domain_contains_invalid_chars(orig_loginname))
									ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
													errmsg("'%s' is not valid because the domain name contains invalid characters.", orig_loginname)));

								pfree(stmt->role);
								stmt->role = convertToUPN(orig_loginname);

								/*
								 * Check for duplicate login
								 */
								if (get_role_oid(stmt->role, true) != InvalidOid)
									ereport(ERROR, (errcode(ERRCODE_DUPLICATE_OBJECT),
													errmsg("The Server principal '%s' already exists", stmt->role)));
							}

							/*
							 * Length of login name should be less than 128.
							 * Throw an error here if it is not. XXX: Below
							 * check is to work around BABEL-3868.
							 */
							if (strlen(stmt->role) >= NAMEDATALEN)
							{
								ereport(ERROR,
										(errcode(ERRCODE_INVALID_NAME),
										 errmsg("The login name '%s' is too long. Maximum length is %d.",
												stmt->role, (NAMEDATALEN - 1))));
							}

							/*
							 * If the login name contains '\' and it is not a
							 * windows login then throw error. For windows
							 * login, all cases are handled beforehand, so if
							 * the below condition is hit that means it is
							 * password based authentication and login name
							 * contains '\', which is not allowed
							 */
							if (!from_windows && strchr(stmt->role, '\\') != NULL)
								ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
												errmsg("'%s' is not a valid name because it contains invalid characters.", stmt->role)));

							from_windows = false;
						}
						else if (strcmp(headel->defname, "isuser") == 0)
						{
							int			location = -1;

							isuser = true;
							stmt->options = list_delete_cell(stmt->options,
															 list_head(stmt->options));
							pfree(headel);

							/* Filter user options from default role options */
							foreach(option, stmt->options)
							{
								DefElem    *defel = (DefElem *) lfirst(option);

								if (strcmp(defel->defname, "default_schema") == 0)
									user_options = lappend(user_options, defel);
								else if (strcmp(defel->defname, "name_location") == 0)
								{
									location = defel->location;
									user_options = lappend(user_options, defel);
								}
								else if (strcmp(defel->defname, "rolemembers") == 0)
								{
									RoleSpec   *login = (RoleSpec *) linitial((List *) defel->arg);

									if (strchr(login->rolename, '\\') != NULL)
									{
										/*
										 * If login->rolename contains '\'
										 * then treat it as windows login.
										 */
										char	   *upn_login = convertToUPN(login->rolename);

										if (upn_login != login->rolename)
										{
											pfree(login->rolename);
											login->rolename = upn_login;
										}
										from_windows = true;
										if (!pltsql_allow_windows_login)
											ereport(ERROR,
													(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
													 errmsg("Windows login is not supported in babelfish")));
									}
									/* If login is a member of sysadmin, creating user for that login should not be allowed. */
									if (has_privs_of_role(get_role_oid(login->rolename, false), get_sysadmin_oid()))
										ereport(ERROR, (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
														errmsg("Cannot create user for sysadmin role.")));
								}
							}

							foreach(option, user_options)
							{
								stmt->options = list_delete_ptr(stmt->options,
																lfirst(option));
							}

							if (location >= 0)
							{
								char	   *orig_user_name;

								orig_user_name = extract_identifier(queryString + location, NULL);
								user_options = lappend(user_options,
													   makeDefElem("original_user_name",
																   (Node *) makeString(orig_user_name),
																   -1));
							}
						}
						else if (strcmp(headel->defname, "isrole") == 0)
						{
							int			location = -1;
							bool		orig_username_exists = false;

							isrole = true;
							stmt->options = list_delete_cell(stmt->options,
															 list_head(stmt->options));
							pfree(headel);

							/*
							 * Filter TSQL role options from default role
							 * options
							 */
							foreach(option, stmt->options)
							{
								DefElem    *defel = (DefElem *) lfirst(option);

								if (strcmp(defel->defname, "name_location") == 0)
								{
									location = defel->location;
									user_options = lappend(user_options, defel);
								}

								/*
								 * This condition is to handle create role
								 * when using sp_addrole procedure because
								 * there we add original_user_name before hand
								 */
								if (strcmp(defel->defname, "original_user_name") == 0)
								{
									user_options = lappend(user_options, defel);
									orig_username_exists = true;
								}

							}


							foreach(option, user_options)
							{
								stmt->options = list_delete_ptr(stmt->options,
																lfirst(option));
							}

							if (location >= 0 && !orig_username_exists)
							{
								char	   *orig_user_name;

								orig_user_name = extract_identifier(queryString + location, NULL);
								user_options = lappend(user_options,
													   makeDefElem("original_user_name",
																   (Node *) makeString(orig_user_name),
																   -1));
							}
						}

					}

					if (islogin)
					{
						/*
						 * Check if the current login has privileges to create
						 * login.
						 */
						if (!has_privs_of_role(GetSessionUserId(), get_sysadmin_oid()) &&
								!has_privs_of_role(GetSessionUserId(), get_securityadmin_oid()))
							ereport(ERROR,
									(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
									 errmsg("Current login %s does not have permission to create new login",
											GetUserNameFromId(GetSessionUserId(), true))));

						if (get_role_oid(stmt->role, true) != InvalidOid)
							ereport(ERROR, (errcode(ERRCODE_DUPLICATE_OBJECT),
											errmsg("The Server principal '%s' already exists", stmt->role)));
					}
					else if (isuser || isrole)
					{
						char *current_db_name = get_cur_db_name();

						if (has_privs_of_role(GetUserId(), get_db_owner_oid(current_db_name, false)) ||
						    (isuser && has_privs_of_role(GetUserId(), get_db_accessadmin_oid(current_db_name, false))) ||
							(isrole && has_privs_of_role(GetUserId(), get_db_securityadmin_oid(current_db_name, false))))
						{
							/*
							 * members of db_owner can create roles and users
							 * members of db_accessadmin can only create users
							 * members of db_securityadmin can only create db roles
							 */
						}
						else
						{
							ereport(ERROR,
									(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
									 errmsg("User does not have permission to perform this action.")));
						}

						pfree(current_db_name);
					}

					/*
					 * check whether sql user name and role name contains
					 * '\' or not
					 *
					 * check can be skipped if query is creating internal role
					 * for ALTER ROLE db_owner ADD MEMBER ...
					 */
					if ((isrole || !from_windows) && strcmp(queryString, INTERNAL_ALTER_ROLE) != 0)
						validateUserAndRole(stmt->role);

					/* Save the previous user to be restored after creating the login. */
					GetUserIdAndSecContext(&save_userid, &save_sec_context);
					old_createrole_self_grant = pstrdup(GetConfigOption("createrole_self_grant", false, true));

					PG_TRY();
					{
						/*
						 * We have performed all the permissions checks.
						 * Set current user to bbf_role_admin for create permissions.
						 * Set createrole_self_grant to "inherit" so that bbf_role_admin
						 * inherits the new role.
						 */
						SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);
						SetConfigOption("createrole_self_grant", "inherit", PGC_USERSET, PGC_S_OVERRIDE);

						if (prev_ProcessUtility)
							prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
												params, queryEnv, dest,
												qc);
						else
							standard_ProcessUtility(pstmt, queryString, readOnlyTree, context,
													params, queryEnv, dest,
													qc);

						if (islogin)
						{
							stmt->options = list_concat(stmt->options,
														login_options);
							create_bbf_authid_login_ext(stmt);
						}
						else
						{
							/*
								* If the stmt is CREATE USER, it must have a
								* corresponding login and a schema name
								*/
							stmt->options = list_concat(stmt->options,
														user_options);

							/*
							 * If the role is created internally as part of ALTER ROLE
							 * db_owner ADD MEMBER ... statement, we should not add this to
							 * our babelfish catalog. These roles are meant to be internal
							 * and not be visible to customer from Babelfish endpoint.
							 */
							if (strcmp(queryString, INTERNAL_ALTER_ROLE) != 0)
								create_bbf_authid_user_ext(stmt, isuser, isuser, from_windows);
						}

					}
					PG_FINALLY();
					{
						SetConfigOption("createrole_self_grant", old_createrole_self_grant, PGC_USERSET, PGC_S_OVERRIDE);
						SetUserIdAndSecContext(save_userid, save_sec_context);
					}
					PG_END_TRY();

					return;
				}
				/*
				 * Set current user to bbf_role_admin while restoring babelfish roles/grants
				 * so that it becomes their admin/GRANTOR. We will do this only if the current
				 * user is superuser since only superuser is allowed to perform dump/restore.
				 * Note that no additional permission checks are needed as superusers can
				 * anyway perform this action.
				 */
				else if (!IsBinaryUpgrade && babelfish_dump_restore && superuser())
				{
					Oid 		save_userid;
					int 		save_sec_context;

					/* Save the previous user to be restored after creating the user. */
					GetUserIdAndSecContext(&save_userid, &save_sec_context);
					PG_TRY();
					{
						SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

						call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
												params, queryEnv, dest,
												qc);
					}
					PG_FINALLY();
					{
						SetUserIdAndSecContext(save_userid, save_sec_context);
					}
					PG_END_TRY();
					return;
				}
				break;
			}
		case T_AlterRoleStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					AlterRoleStmt *stmt = (AlterRoleStmt *) parsetree;
					List	   *login_options = NIL;
					List	   *user_options = NIL;
					ListCell   *option;
					bool		islogin = false;
					bool		isuser = false;
					bool		isrole = false;

					/* Check if creating login or role. Expect islogin first */
					if (stmt->options != NIL)
					{
						DefElem    *headel = (DefElem *) linitial(stmt->options);

						/*
						 * Set the options list to after the head. Save the
						 * list of babelfish specific options.
						 */
						if (strcmp(headel->defname, "islogin") == 0)
						{
							islogin = true;
							stmt->options = list_delete_cell(stmt->options,
															 list_head(stmt->options));
							pfree(headel);

							/* Filter login options from default role options */
							foreach(option, stmt->options)
							{
								DefElem    *defel = (DefElem *) lfirst(option);

								if (strcmp(defel->defname, "default_database") == 0)
									login_options = lappend(login_options, defel);
							}

							foreach(option, login_options)
							{
								stmt->options = list_delete_ptr(stmt->options,
																lfirst(option));
							}
						}
						else if (strcmp(headel->defname, "isuser") == 0)
						{
							isuser = true;
							stmt->options = list_delete_cell(stmt->options,
															 list_head(stmt->options));
							pfree(headel);

							/* Filter user options from default role options */
							foreach(option, stmt->options)
							{
								DefElem    *defel = (DefElem *) lfirst(option);

								if (strcmp(defel->defname, "default_schema") == 0)
									user_options = lappend(user_options, defel);
								else if (strcmp(defel->defname, "rename") == 0)
									user_options = lappend(user_options, defel);
								else if (strcmp(defel->defname, "rolemembers") == 0)
								{
									RoleSpec   *login = (RoleSpec *) linitial((List *) defel->arg);

									if (strchr(login->rolename, '\\') != NULL)
									{
										/*
										 * If login->rolename contains '\'
										 * then treat it as windows login.
										 */
										char	   *upn_login = convertToUPN(login->rolename);

										if (upn_login != login->rolename)
										{
											pfree(login->rolename);
											login->rolename = upn_login;
										}
										if (!pltsql_allow_windows_login)
											ereport(ERROR,
													(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
													 errmsg("Windows login is not supported in babelfish")));
									}
								}
							}

							foreach(option, user_options)
							{
								stmt->options = list_delete_ptr(stmt->options,
																lfirst(option));
							}
						}
						else if (strcmp(headel->defname, "isrole") == 0)
						{
							isrole = true;
							stmt->options = list_delete_cell(stmt->options,
															 list_head(stmt->options));
							pfree(headel);

							/* Filter user options from default role options */
							foreach(option, stmt->options)
							{
								DefElem    *defel = (DefElem *) lfirst(option);

								if (strcmp(defel->defname, "rename") == 0)
									user_options = lappend(user_options, defel);
							}

							foreach(option, user_options)
							{
								stmt->options = list_delete_ptr(stmt->options,
																lfirst(option));
							}
						}
					}

					if (islogin)
					{
						Oid 		datdba;
						bool		has_password = false;
						char	   *temp_login_name = NULL;
						Oid 		save_userid;
						int 		save_sec_context;
						Oid 		securityadm_oid;
						Oid 		role_oid;

						datdba = get_sysadmin_oid();
						securityadm_oid = get_securityadmin_oid();
						role_oid = get_role_oid(stmt->role->rolename, true);

						/*
						 * Check if the current login has privileges to alter
						 * password.
						 */
						foreach(option, stmt->options)
						{
							DefElem    *defel = (DefElem *) lfirst(option);

							if (strcmp(defel->defname, "password") == 0)
							{
								if (role_oid != GetSessionUserId() && (!is_member_of_role(GetSessionUserId(), datdba)
											&& (!is_member_of_role(GetSessionUserId(), securityadm_oid) || is_member_of_role(role_oid, datdba))))
									ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
											 errmsg("Cannot alter the login '%s', because it does not exist or you do not have permission.", stmt->role->rolename)));

								has_password = true;
							}
						}

						/*
						 * Leveraging the fact that convertToUPN API returns
						 * the login name in UPN format if login name contains
						 * '\' i,e,. windows login. For windows login '\' must
						 * be present and for password based login '\' is not
						 * acceptable. So, combining these, if the login is of
						 * windows then it will be converted to UPN format or
						 * else it will be as it was
						 */
						temp_login_name = convertToUPN(stmt->role->rolename);

						/*
						 * If the previous rolname is same as current, then it
						 * is password based login else, it is windows based
						 * login. If, user is trying to alter password for
						 * windows login, throw error
						 */
						if (temp_login_name != stmt->role->rolename)
						{
							if (has_password)
								ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
												errmsg("Cannot use parameter PASSWORD for a windows login")));

							pfree(stmt->role->rolename);
							stmt->role->rolename = temp_login_name;
						}

						role_oid = get_role_oid(stmt->role->rolename, true);

						/*
						 * Check if login is valid and the current login
						 * has privileges to alter login.
						 */
						if (role_oid == InvalidOid)
							ereport(ERROR, (errcode(ERRCODE_DUPLICATE_OBJECT),
											errmsg("Cannot drop the login '%s', because it does not exist or you do not have permission.", stmt->role->rolename)));

						if (!has_privs_of_role(GetSessionUserId(), datdba) && !has_password &&
							(!has_privs_of_role(GetSessionUserId(), securityadm_oid) || is_member_of_role(role_oid, datdba)))
							ereport(ERROR,(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
								errmsg("Cannot alter the login '%s', because it does not exist or you do not have permission.", stmt->role->rolename)));

						/*
						 * We have performed all the permissions checks.
						 * Set current user to bbf_role_admin for alter permissions.
						 */
						GetUserIdAndSecContext(&save_userid, &save_sec_context);
						SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

						PG_TRY();
						{
							if (prev_ProcessUtility)
								prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
													params, queryEnv, dest,
													qc);
							else
								standard_ProcessUtility(pstmt, queryString, readOnlyTree, context,
														params, queryEnv, dest,
														qc);

							stmt->options = list_concat(stmt->options,
														login_options);
							alter_bbf_authid_login_ext(stmt);
						}
						PG_FINALLY();
						{
							SetUserIdAndSecContext(save_userid, save_sec_context);
						}
						PG_END_TRY();

						return;
					}
					else if (isuser || isrole)
					{
						char		*db_name = get_cur_db_name();
						bool 		is_member_of_db_owner = false;
						bool 		is_member_of_db_accessadmin = false;
						bool 		is_member_of_db_securityadmin = false;
						int 		save_sec_context;
						Oid 		save_userid;
						Oid 		db_owner = get_db_owner_oid(db_name, false);
						Oid 		db_accessadmin = get_db_accessadmin_oid(db_name, false);
						Oid			db_securityadmin = get_db_securityadmin_oid(db_name, false);
						Oid 		user_oid = get_role_oid(stmt->role->rolename, false);
						if ((isuser && get_db_principal_kind(user_oid, db_name) != BBF_USER) ||
						    (isrole && get_db_principal_kind(user_oid, db_name) != BBF_ROLE))
							ereport(ERROR,
									(errcode(ERRCODE_CHECK_VIOLATION),
										errmsg("Cannot alter the %s '%s', because it does not exist or you do not have permission.", isuser ? "user" : "role", stmt->role->rolename)));

						is_member_of_db_owner = has_privs_of_role(GetUserId(), db_owner);
						/* check membership in db_accessadmin if alter user and not already a member of db_owner */
						if (!is_member_of_db_owner && isuser)
							is_member_of_db_accessadmin = has_privs_of_role(GetUserId(), db_accessadmin);

						if (!is_member_of_db_owner && isrole)
							is_member_of_db_securityadmin = has_privs_of_role(GetUserId(), db_securityadmin);

						/*
						 * Check if the current user has privileges.
						 */
						foreach(option, user_options)
						{
							DefElem    *defel = (DefElem *) lfirst(option);

							if (strcmp(defel->defname, "default_schema") == 0)
							{
								if (is_member_of_db_owner || (isuser && is_member_of_db_accessadmin) ||
									user_oid == GetUserId())
								{
									/*
									 * members of db_owner can alter default schema for any role or user
									 * members of db_accessadmin can alter default schema for any user
									 */
								}
								else
								{
									ereport(ERROR,
											(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
											 errmsg("Current user does not have privileges to change schema")));
								}
							}
							else if (strcmp(defel->defname, "rename") == 0)
							{
								if (is_member_of_db_owner || (isuser && is_member_of_db_accessadmin &&
									!has_privs_of_role(user_oid, db_owner)) ||
									(isrole && is_member_of_db_securityadmin && !has_privs_of_role(user_oid, db_owner)))
								{
									/*
									 * members of db_owner can rename any role or user
									 * members of db_accessadmin can rename users who are not members of db_owner
									 * member of db_securityadmin can rename users who are not members of db_owner
									 */
								}
								else
								{
									ereport(ERROR,
											(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
											 errmsg("Current user does not have privileges to change user name")));
								}
							}
						}

						foreach(option, stmt->options)
						{
							DefElem    *defel = (DefElem *) lfirst(option);

							if (strcmp(defel->defname, "rolemembers") == 0)
							{
								if (is_member_of_db_owner)
								{
									/*
									 * Only members of db_owner can alter login for a user
									 */
								}
								else
								{
									ereport(ERROR,
											(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
											 errmsg("Current user does not have privileges to change login")));
								}
							}
						}

						GetUserIdAndSecContext(&save_userid, &save_sec_context);
						/*
						 * We have performed all the permissions checks.
						 * Set current user to bbf_role_admin for alter permissions.
						 */
						PG_TRY();
						{
							SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

							if (prev_ProcessUtility)
								prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
													params, queryEnv, dest,
													qc);
							else
								standard_ProcessUtility(pstmt, queryString, readOnlyTree, context,
														params, queryEnv, dest,
														qc);

							stmt->options = list_concat(stmt->options,
														user_options);
							alter_bbf_authid_user_ext(stmt);
						}
						PG_FINALLY();
						{
							SetUserIdAndSecContext(save_userid, save_sec_context);
						}
						PG_END_TRY();

						set_cur_user_db_and_path(db_name, true, false);
						pfree(db_name);

						return;
					}
				}
				break;
			}
		case T_DropRoleStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL && strcmp(queryString, "(DROP DATABASE )") != 0)
				{
					DropRoleStmt *stmt = (DropRoleStmt *) parsetree;
					bool		drop_user = false;
					bool		drop_role = false;
					bool        drop_login = false;
					bool		all_logins = false;
					bool		all_users = false;
					bool		all_roles = false;
					char	   *role_name = NULL;
					bool		other = false;
					ListCell   *item;
					char	   *db_name;
					Oid 		save_userid;
					int 		save_sec_context;
					Oid     	securityadmin_oid;

					securityadmin_oid = get_securityadmin_oid();

					/* Check if roles are users that need role name mapping */
					if (stmt->roles != NIL)
					{
						RoleSpec   *headrol = linitial(stmt->roles);

						if (headrol->roletype == ROLESPEC_PUBLIC)
							headrol->rolename = PUBLIC_ROLE_NAME;

						if (strcmp(headrol->rolename, "is_user") == 0)
							drop_user = true;
						else if (strcmp(headrol->rolename, "is_role") == 0)
							drop_role = true;
						else
							drop_login = true;

						if (drop_user || drop_role)
						{
							stmt->roles = list_delete_cell(stmt->roles,
														   list_head(stmt->roles));
							pfree(headrol);
							headrol = NULL;
							db_name = get_cur_db_name();

							if (db_name != NULL && strcmp(db_name, "") != 0)
							{
								Oid		db_owner = get_db_owner_oid(db_name, false);
								Oid		db_accessadmin = get_db_accessadmin_oid(db_name, false);
								Oid		db_securityadmin = get_db_securityadmin_oid(db_name, false);

								foreach(item, stmt->roles)
								{
									RoleSpec	*rolspec = lfirst(item);
									char		*user_name;
									const char	*db_principal_type = drop_user ? "user" : "role";
									int			role_oid;

									if (rolspec->roletype == ROLESPEC_PUBLIC)
										rolspec->rolename = PUBLIC_ROLE_NAME;
									
									user_name = get_physical_user_name(db_name, rolspec->rolename, false, true);
									role_oid = get_role_oid(user_name, true);

									if (!OidIsValid(role_oid) ||                        /* Not found */
									    (drop_user && get_db_principal_kind(role_oid, db_name) != BBF_USER) ||      /* Found but not a user in current logical db */
									    (drop_role && get_db_principal_kind(role_oid, db_name) != BBF_ROLE))        /* Found but not a role in current logical db */
									{
										if (stmt->missing_ok)
										{
											stmt->roles = foreach_delete_current(stmt->roles, item);
											continue;
										}
										else
											ereport(ERROR,
												(errcode(ERRCODE_CHECK_VIOLATION),
												 errmsg("Cannot drop the %s '%s', because it does not exist or you do not have permission.", db_principal_type, rolspec->rolename)));
									}

									/* If user is dbo or role is db_owner, restrict dropping */
									if (IS_FIXED_DB_PRINCIPAL(rolspec->rolename))
										ereport(ERROR,
												(errcode(ERRCODE_CHECK_VIOLATION),
												 errmsg("Cannot drop the %s '%s'.", db_principal_type, rolspec->rolename)));

									if (has_privs_of_role(GetUserId(), db_owner) || (drop_user && has_privs_of_role(GetUserId(), db_accessadmin)) ||
										(drop_role && has_privs_of_role(GetUserId(), db_securityadmin)))
									{
										/* 
										 * db_owner can drop any user or role in database
										 * db_accessadmin can drop users in a database
										 * db_securityadmin can drop roles in a database
										 */
									}
									else
										ereport(ERROR,
												(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
												 errmsg("Cannot drop the %s '%s', because it does not exist or you do not have permission.", db_principal_type, rolspec->rolename)));
									
									/*
									 * If a role has members, do not drop it.
									 * Note that here we don't handle invalid
									 * roles.
									 */
									if (drop_role && !is_empty_role(role_oid))
										ereport(ERROR,
												(errcode(ERRCODE_CHECK_VIOLATION),
												 errmsg("The role has members. It must be empty before it can be dropped.")));

									/*
									 * If the statement is drop_user and the
									 * user is guest: 1. If the db is "master"
									 * or "tempdb", don't disable the guest
									 * user. 2. Else, disable the guest user
									 * if enabled. 3. Otherwise throw an
									 * error.
									 */
									if (drop_user && strcmp(rolspec->rolename, "guest") == 0)
									{
										if (guest_has_dbaccess(db_name))
										{
											if (strcmp(db_name, "master") == 0 || strcmp(db_name, "tempdb") == 0)
												ereport(ERROR,
														(errcode(ERRCODE_CHECK_VIOLATION),
														 errmsg("Cannot disable access to the guest user in master or tempdb.")));

											alter_user_can_connect(false, rolspec->rolename, db_name);
											
											return;
										}
										else
											ereport(ERROR,
													(errcode(ERRCODE_CHECK_VIOLATION),
													 errmsg("User 'guest' cannot be dropped, it can only be disabled. "
															"The user is already disabled in the current database.")));
									}

									pfree(rolspec->rolename);

									rolspec->rolename = user_name;
									bbf_shdep_drop_owned_dependent_acl((Oid) role_oid, DROP_CASCADE);
								}
							}
							else
								ereport(ERROR,
										(errcode(ERRCODE_UNDEFINED_DATABASE),
										 errmsg("Current database missing. "
												"Can only drop users in current database. ")));
						}
					}

					/*
					 * List must be all one type of babelfish role. Cannot
					 * mix.
					 */
					foreach(item, stmt->roles)
					{
						RoleSpec   *rolspec = lfirst(item);
						Form_pg_authid roleform;
						HeapTuple	tuple;

						role_name = rolspec->rolename;
						tuple = SearchSysCache1(AUTHNAME,
												PointerGetDatum(role_name));
						/* Let DropRole handle missing roles */
						if (HeapTupleIsValid(tuple))
							roleform = (Form_pg_authid) GETSTRUCT(tuple);
						else
						{
							/*
							 * Supplied login name might be in windows format
							 * i.e, domain\login form
							 */
							if (strchr(role_name, '\\') != NULL)
							{
								/*
								 * This means that provided login name is in
								 * windows format so let's update role_name
								 * with UPN format.
								 */
								role_name = convertToUPN(role_name);
								tuple = SearchSysCache1(AUTHNAME,
														PointerGetDatum(role_name));
								if (HeapTupleIsValid(tuple))
								{
									roleform = (Form_pg_authid) GETSTRUCT(tuple);
									pfree(rolspec->rolename);
									rolspec->rolename = role_name;
								}
								else
								{
									continue;
								}
							}
							else
							{
								continue;
							}
						}

						if (is_login(roleform->oid))
							all_logins = true;
						else if (get_db_principal_kind(roleform->oid, get_current_pltsql_db_name()) == BBF_USER)
							all_users = true;
						else if (get_db_principal_kind(roleform->oid, get_current_pltsql_db_name()) == BBF_ROLE)
							all_roles = true;
						else
							other = true;

						/*
						 * Check if the current login has privileges to drop
						 * login.
						 */
						if (drop_login && is_login(roleform->oid) && !has_privs_of_role(GetSessionUserId(), get_sysadmin_oid())
						                                           && !has_privs_of_role(GetSessionUserId(), securityadmin_oid)){
							ereport(ERROR,
									(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
									errmsg("Cannot drop the login '%s', because it does not exist or you do not have permission.", role_name)));
						}

						ReleaseSysCache(tuple);

						/* Only one should be true */
						if (all_logins + all_users + all_roles + other != 1)
							ereport(ERROR,
									(errcode(ERRCODE_INTERNAL_ERROR),
									 errmsg("cannot mix dropping babelfish role types")));
					}

					/* If not user or role, then login */
					if (drop_login)
					{
						int			role_oid = get_role_oid(role_name, true);

						if (!OidIsValid(role_oid) || role_oid == get_bbf_role_admin_oid()
										|| IS_BBF_FIXED_SERVER_ROLE(role_name))
							ereport(ERROR, (errcode(ERRCODE_DUPLICATE_OBJECT),
											errmsg("Cannot drop the login '%s', because it does not exist or you do not have permission.", role_name)));

						/*
						 * Prevent if it is active login (begin used by other
						 * sessions)
						 */
						if (is_active_login(role_oid))
							ereport(ERROR,
									(errcode(ERRCODE_OBJECT_IN_USE),
									 errmsg("Could not drop login '%s' as the user is currently logged in.", role_name)));
														
						if (is_database_owner(role_oid))
							ereport(ERROR,
									(errcode(ERRCODE_OBJECT_IN_USE),
									 errmsg("Login '%s' owns one or more database(s). Change the owner of the database(s) before dropping the login.", role_name)));
					}

					/*
					 * We have performed all the permissions checks.
					 * Set current user to bbf_role_admin for drop permissions.
					 */
					GetUserIdAndSecContext(&save_userid, &save_sec_context);
					SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

					PG_TRY();
					{
						if (prev_ProcessUtility)
							prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
												params, queryEnv, dest,
												qc);
						else
							standard_ProcessUtility(pstmt, queryString, readOnlyTree, context,
													params, queryEnv, dest,
													qc);
					}
					PG_FINALLY();
					{
						SetUserIdAndSecContext(save_userid, save_sec_context);
					}
					PG_END_TRY();

					return;
				}
				break;
			}
		case T_CreateSchemaStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					CreateSchemaStmt *create_schema = (CreateSchemaStmt *) parsetree;
					const char *orig_schema = NULL;
					const char *grant_query = "GRANT USAGE ON SCHEMA dummy TO public";
					List	   *res;
					GrantStmt  *stmt;
					PlannedStmt *wrapper;
					RoleSpec *rolspec = create_schema->authrole;
					Oid       owner_oid;
					bool      alter_owner = false;

					if (strcmp(queryString, CREATE_LOGICAL_DATABASE) == 0
						&& context == PROCESS_UTILITY_SUBCOMMAND)
					{
						char	*dbname = get_cur_db_name();
						char	*guest_schema = get_guest_schema_name(dbname);
						/* Check if the schema is 'guest'. */
						if (strcmp(guest_schema, create_schema->schemaname) == 0)
							orig_schema = "guest";
						else
							orig_schema = "dbo";
						pfree(guest_schema);
						pfree(dbname);
					}
					else if (strcmp(queryString, CREATE_GUEST_SCHEMAS_DURING_UPGRADE) == 0)
					{
						orig_schema = "guest";
					}
					else if (rolspec && strcmp(queryString, CREATE_FIXED_DB_ROLES) != 0)
					{
						const char *db_name = get_current_pltsql_db_name();
						Oid db_owner_oid = InvalidOid;

						owner_oid = get_rolespec_oid(rolspec, true);
						/*
						* db_accessadmin members can create schema with owner being any db principal
						* If it does not have the pg permission then handle it here. We will set owner
						* to current user and later alter schema owner using bbf_role_admin
						*/
						if (!member_can_set_role(GetUserId(), owner_oid) &&
							(has_privs_of_role(GetUserId(), get_db_accessadmin_oid(db_name, false)) ||
							has_privs_of_role(GetUserId(), get_db_securityadmin_oid(db_name, false))) &&
							get_db_principal_kind(owner_oid, db_name))
						{
							create_schema->authrole = NULL;
							alter_owner = true;
						}

						db_owner_oid = get_db_owner_oid(db_name, false);

						if (has_privs_of_role(owner_oid, db_owner_oid) &&
							owner_oid != get_dbo_oid(db_name, false) && owner_oid != db_owner_oid)
						{
							const char* new_owner = get_obj_role(get_rolespec_name(rolspec));
							create_schema->authrole = make_rolespec_node(new_owner);
							alter_owner = false;
						}
					}

					if (prev_ProcessUtility)
						prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
											queryEnv, dest, qc);
					else
						standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
												queryEnv, dest, qc);

					add_ns_ext_info(create_schema, queryString, orig_schema);

					res = raw_parser(grant_query, RAW_PARSE_DEFAULT);

					if (list_length(res) != 1)
						ereport(ERROR,
								(errcode(ERRCODE_SYNTAX_ERROR),
								 errmsg("Expected 1 statement, but got %d statements after parsing",
										list_length(res))));

					stmt = (GrantStmt *) parsetree_nth_stmt(res, 0);
					stmt->objects = list_truncate(stmt->objects, 0);
					stmt->objects = lappend(stmt->objects, makeString(pstrdup(create_schema->schemaname)));

					wrapper = makeNode(PlannedStmt);
					wrapper->commandType = CMD_UTILITY;
					wrapper->canSetTag = false;
					wrapper->utilityStmt = (Node *) stmt;
					wrapper->stmt_location = pstmt->stmt_location;
					wrapper->stmt_len = pstmt->stmt_len;

					ProcessUtility(wrapper,
								   queryString,
								   readOnlyTree,
								   PROCESS_UTILITY_SUBCOMMAND,
								   params,
								   NULL,
								   None_Receiver,
								   NULL);

					CommandCounterIncrement();

					if (alter_owner)
					{
						Oid save_userid;
						int save_sec_context;

						GetUserIdAndSecContext(&save_userid, &save_sec_context);
						PG_TRY();
						{
							SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);
							AlterSchemaOwner_oid(get_namespace_oid(create_schema->schemaname, false), owner_oid);
							CommandCounterIncrement();
						}
						PG_FINALLY();
						{
							SetUserIdAndSecContext(save_userid, save_sec_context);
						}
						PG_END_TRY();
					}
					/* Execute subcommands for database roles.*/
					if (strcmp(queryString, CREATE_GUEST_SCHEMAS_DURING_UPGRADE) != 0)
					{
						exec_database_roles_subcmds(create_schema->schemaname);
					}

					return;
				}
				else
					break;
			}
		case T_DropStmt:
			{
				DropStmt   *drop_stmt = (DropStmt *) parsetree;

				if (drop_stmt->removeType == OBJECT_TABLE)
					bbf_drop_handle_partitioned_table(drop_stmt);

				if (drop_stmt->removeType != OBJECT_SCHEMA)
				{
					bbf_ExecDropStmt(drop_stmt);
					break;
				}

				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					/*
					 * Prevent dropping guest schema unless it is part of drop
					 * database command.
					 */
					const char *schemaname = strVal(lfirst(list_head(drop_stmt->objects)));
					char	   *cur_db = get_cur_db_name();
					const char	*logicalschema = get_logical_schema_name(schemaname, true);
					bool	is_drop_db_statement = 0 == strcmp(queryString, "(DROP DATABASE )");

					if (!is_drop_db_statement)
					{
						char	   *guest_schema_name = get_guest_schema_name(cur_db);
						char	   *dbo_schema_name = get_dbo_schema_name(cur_db);

						if (strcmp(schemaname, guest_schema_name) == 0 ||
							strcmp(schemaname, dbo_schema_name) == 0)
						{
							ereport(ERROR,
									(errcode(ERRCODE_INTERNAL_ERROR),
									 errmsg("Cannot drop the schema \'%s\'", schemaname)));
						}
						pfree(guest_schema_name);
						pfree(dbo_schema_name);
					}

					bbf_ExecDropStmt(drop_stmt);

					if (!is_drop_db_statement)
					{
						/*
						 * Prevent cleaning up the catalog here if it is a part
						 * of drop database command.
						 */
						clean_up_bbf_schema_permissions(logicalschema, NULL, true);
					}

					if (prev_ProcessUtility)
						prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
											queryEnv, dest, qc);
					else
						standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
												queryEnv, dest, qc);

					/*
					 * is_bbf_db_ddladmin_operation() checks if the schema being dropped
					 * belongs to the current logical database. This check only works if we
					 * drop the babelfish catalog entry after executing the schema drop
					 */
					del_ns_ext_info(schemaname, drop_stmt->missing_ok);

					/*
					 * Clean up truncated identifier entries for this schema.
					 * This is keyed directly on the physical schema name, so it
					 * also cleans up correctly when the DROP SCHEMA is a
					 * subcommand of DROP DATABASE (unlike catalogs that need a
					 * dbid-scoped pass).
					 */
					clean_up_bbf_ident_mapping(schemaname);

					return;
				}
				else
				{
					if (prev_ProcessUtility)
						prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
											queryEnv, dest, qc);
					else
						standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
												queryEnv, dest, qc);
					check_extra_schema_restrictions(parsetree);
					return;
				}
			}
		case T_GrantRoleStmt:
			if (sql_dialect == SQL_DIALECT_TSQL && strcmp(queryString, CREATE_LOGICAL_DATABASE) != 0 &&
			    strcmp(queryString, CREATE_FIXED_DB_ROLES) != 0)
			{
				GrantRoleStmt *grant_role = (GrantRoleStmt *) parsetree;
				Oid 	save_userid;
				int 	save_sec_context;

				if (is_alter_server_stmt(grant_role))
				{
					StringInfoData query;
					RoleSpec   *spec;
					RoleSpec   *rolspec;
					Oid	   grantee_oid;

					check_alter_server_stmt(grant_role);
					spec = (RoleSpec *) linitial(grant_role->grantee_roles);
					rolspec = (RoleSpec *) linitial(grant_role->granted_roles);
					grantee_oid = get_role_oid(spec->rolename, false);
					initStringInfo(&query);
					
					gen_command_grant_revoke_priv_to_role(&query, rolspec->rolename, grant_role->is_grant, grantee_oid);
					
					/*
					 * Set to bbf_role_admin to grant the role
					 * We have already checked for permissions
					 */
					GetUserIdAndSecContext(&save_userid, &save_sec_context);
					SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);
					PG_TRY();
					{

						if (prev_ProcessUtility)
							prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
												queryEnv, dest, qc);
						else
							standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
													queryEnv, dest, qc);
						if (query.len)
							exec_alter_role_cmd(query.data, spec);

					}
					PG_FINALLY();
					{
						/* Clean up. Restore previous state. */
						SetUserIdAndSecContext(save_userid, save_sec_context);
						pfree(query.data);
					}
					PG_END_TRY();
					return;
				}
				else if (is_alter_role_stmt(grant_role))
				{
					check_alter_role_stmt(grant_role);

					/*
					 * We have performed all the permissions checks.
					 * Set current user to bbf_role_admin for grant permissions.
					 */
					GetUserIdAndSecContext(&save_userid, &save_sec_context);
					SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);
					PG_TRY();
					{
						if (is_grantee_role_db_owner(grant_role) && strcmp(queryString, INTERNAL_ALTER_ROLE) != 0)
							exec_alter_dbowner_subcmds(grant_role);
						else
							call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
														queryEnv, dest, qc);
					}
					PG_FINALLY();
					{
						/* Clean up. Restore previous state. */
						SetUserIdAndSecContext(save_userid, save_sec_context);
					}
					PG_END_TRY();
					return;
				}
			}
			/*
			 * Set current user to bbf_role_admin while restoring babelfish roles/grants
			 * so that it becomes their admin/GRANTOR. We will do this only if the current
			 * user is superuser since only superuser is allowed to perform dump/restore.
			 * Note that no additional permission checks are needed as superusers can
			 * anyway perform this action.
			 */
			else if (!IsBinaryUpgrade && babelfish_dump_restore && superuser())
			{
				Oid 			save_userid;
				int 			save_sec_context;
				ListCell		*item;
				bool			isadmin = false;
				GrantRoleStmt	*stmt = (GrantRoleStmt *) parsetree;

				foreach(item, stmt->opt)
				{
					DefElem    *opt = (DefElem *) lfirst(item);
					char	   *optval = defGetString(opt);

					if (strcmp(opt->defname, "admin") == 0)
					{
						parse_bool(optval, &isadmin);
						break;
					}
				}
				/* Grantor of admin grants is always BOOTSTRAP_SUPERUSER so no need to update them */
				if (isadmin)
					break;

				/* Save the previous user to be restored after executing the grant. */
				GetUserIdAndSecContext(&save_userid, &save_sec_context);
				PG_TRY();
				{
					SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

					call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
											params, queryEnv, dest,
											qc);
				}
				PG_FINALLY();
				{
					SetUserIdAndSecContext(save_userid, save_sec_context);
				}
				PG_END_TRY();
				return;
			}
			break;
		case T_AlterObjectSchemaStmt:
			{
				AlterObjectSchemaStmt *stmt =
					(AlterObjectSchemaStmt *) parsetree;
				Oid			default_relid = InvalidOid;
				Oid			nspoid;
				char	   *default_old_nspname = NULL;

				/*
				 * Block SET SCHEMA of TSQL tables, functions and procedures
				 * from the PG endpoint.
				 */
				if (sql_dialect == SQL_DIALECT_PG && !babelfish_dump_restore && !pltsql_enable_rename_from_pg && !superuser())
					restrict_alter_object_schema_stmt(stmt);

				/* DEFAULT names are keyed on the table's schema */
				if (!babelfish_dump_restore &&
					stmt->objectType == OBJECT_TABLE &&
					stmt->relation != NULL)
				{
					default_relid = RangeVarGetRelid(stmt->relation, NoLock,
													 true);
					if (OidIsValid(default_relid))
					{
						nspoid = get_rel_namespace(default_relid);
						default_old_nspname = get_namespace_name(nspoid);
					}
				}
				if (default_old_nspname == NULL)
					break;

				call_prev_ProcessUtility(pstmt, queryString, readOnlyTree,
										 context,
										 params, queryEnv, dest, qc);
				move_default_constraint_names(default_relid,
											  default_old_nspname);
				pfree(default_old_nspname);
				return;
			}
		case T_RenameStmt:
			{
				RenameStmt *stmt = (RenameStmt *) parsetree;
				Oid			default_relid = InvalidOid;
				char	   *default_old_relname = NULL;

				/*
				 * Block RENAME TSQL functions/procedures, and RENAME of the
				 * sys and information_schema_tsql schemas from the PG endpoint.
				 */
				if (sql_dialect == SQL_DIALECT_PG && !babelfish_dump_restore && !pltsql_enable_rename_from_pg && !superuser())
					restrict_rename_stmt(stmt);

				/* Named DEFAULTs are keyed on the table and column names. */
				if (!babelfish_dump_restore && stmt->relation != NULL &&
					(stmt->renameType == OBJECT_TABLE ||
					 (stmt->renameType == OBJECT_COLUMN &&
					  stmt->relationType == OBJECT_TABLE)))
				{
					default_relid = RangeVarGetRelid(stmt->relation, NoLock,
													 true);
					if (OidIsValid(default_relid))
						default_old_relname = get_rel_name(default_relid);
				}

				if (prev_ProcessUtility)
					prev_ProcessUtility(pstmt, queryString, readOnlyTree, context,
										params, queryEnv, dest, qc);
				else
					standard_ProcessUtility(pstmt, queryString, readOnlyTree, context,
											params, queryEnv, dest, qc);

				if (OidIsValid(default_relid))
					rename_default_constraint_names(stmt, default_relid,
													default_old_relname);
				
				if (stmt->renameType == OBJECT_TABLE)
					bbf_rename_handle_partitioned_table(stmt);
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					rename_update_bbf_catalog(stmt);
					/* Clean up. Restore previous state. */
					return;
				}
				check_extra_schema_restrictions(parsetree);

				return;
			}
		case T_CreateTableAsStmt:
			{
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					CreateTableAsStmt *stmt = (CreateTableAsStmt *) parsetree;
					Oid			relid;
					Relation	rel;
					TupleDesc	tupdesc;
					AttrNumber	attr_num;

					if (prev_ProcessUtility)
						prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
											queryEnv, dest, qc);
					else
						standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
												queryEnv, dest, qc);

					relid = RangeVarGetRelid(stmt->into->rel, NoLock, false);
					rel = RelationIdGetRelation(relid);
					tupdesc = RelationGetDescr(rel);

					/*
					 * If table contains a rowversion column add a default
					 * node to that column. It is needed as table created with
					 * SELECT-INTO will not get the column defaults from
					 * parent table.
					 */
					for (attr_num = 0; attr_num < tupdesc->natts; attr_num++)
					{
						Form_pg_attribute attr;

						attr = TupleDescAttr(tupdesc, attr_num);

						/* Skip dropped columns */
						if (attr->attisdropped)
							continue;

						if ((*common_utility_plugin_ptr->is_tsql_rowversion_or_timestamp_datatype) (attr->atttypid))
						{
							RawColumnDefault *rawEnt;
							Constraint *con;

							con = get_rowversion_default_constraint(makeTypeNameFromOid(attr->atttypid, attr->atttypmod));
							rawEnt = (RawColumnDefault *) palloc0(sizeof(RawColumnDefault));
							rawEnt->attnum = attr_num + 1;
							rawEnt->raw_default = (Node *) con->raw_expr;
							AddRelationNewConstraints(rel, list_make1(rawEnt), NIL,
													  false, true, true, NULL);
							break;
						}
					}

					RelationClose(rel);
					return;
				}
				break;
			}
		case T_CreateStmt:
			{
				CreateStmt *create_stmt = (CreateStmt *) parsetree;
				RangeVar   *rel = create_stmt->relation;
				bool		isTableVariable = (rel->relname[0] == '@');

				if (restore_tsql_tabletype)
					create_stmt->tsql_tabletype = true;

				if (prev_ProcessUtility)
					prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
										queryEnv, dest, qc);
				else
					standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
											queryEnv, dest, qc);

				/*
				 * Create partitions of babelfish partitioned table
				 * using the partition scheme and partitioning column.
				 */
				if (create_stmt->partspec && create_stmt->partspec->tsql_partition_scheme)
				{
					bbf_create_partition_tables(create_stmt);
				}

				if (create_stmt->tsql_tabletype || isTableVariable)
				{
					List	   *name;

					if (rel->schemaname)
						name = list_make2(makeString(rel->schemaname), makeString(rel->relname));
					else
						name = list_make1(makeString(rel->relname));

					set_pgtype_byval(name, true);

					if (create_stmt->tsql_tabletype)
						revoke_type_permission_from_public(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc, name);
				}

				/* Store long constraint names in babelfish_identifier_mapping */
				if (sql_dialect == SQL_DIALECT_TSQL && !babelfish_dump_restore && queryString)
					store_table_constraint_original_names(create_stmt, rel, queryString);

				return;
			}
		case T_IndexStmt:
			{
				IndexStmt	*stmt = (IndexStmt *) parsetree;

				if (sql_dialect == SQL_DIALECT_TSQL &&
					strcmp(queryString, CREATE_FULLTEXT_INDEX) != 0) /* Skip fulltext indexes since they don't even have an original name */
				{
					char    	*original_name = NULL;
					List    	*partition_schemes = stmt->excludeOpNames;

					/*
					 * Extract and remove the original (untruncated) index name
					 * location from the options before DefineIndex validates them.
					 */
					original_name = extract_index_original_name(stmt, queryString);
					if (!original_name)
						original_name = stmt->idxname;

					stmt->excludeOpNames = NIL;
					if (stmt->idxname && !stmt->isconstraint)
						stmt->idxname = construct_unique_index_name(stmt->idxname, stmt->relation->relname);
					/*
					 * Create the index first so that columns and table name
					 * checks get done before index alignment check.
					 */
					call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc);
					/*
					 * Create partitioned index if partition scheme is specified.
					 * Allow only aligned-index.
					 */
					if (partition_schemes != NIL)
					{	
						stmt->excludeOpNames = partition_schemes;

						/* Validate that index is aligned-index. */
						if (!bbf_validate_partitioned_index_alignment(stmt))
						{
							ereport(ERROR,
								(errcode(ERRCODE_UNDEFINED_OBJECT),
									errmsg("Un-aligned Index is not supported in Babelfish.")));
						}
					}
					if (original_name)
					{
						/* Store the original index name in reloptions */
						exec_add_original_index_name(stmt->idxname, stmt->relation->schemaname, original_name);

						/* Restore the original index name so that cached plan remains valid */
						if (!stmt->isconstraint)
							stmt->idxname = original_name;
					}
					return;
				}
				break;
			}
		case T_CreateSeqStmt:
			{
				CreateSeqStmt *seq_stmt = (CreateSeqStmt *) parsetree;

				call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc);

				/* Store original sequence name in babelfish_identifier_mapping catalog. */
				if (sql_dialect == SQL_DIALECT_TSQL)
					store_sequence_original_name(seq_stmt, queryString);
				return;
			}
		case T_CreateDomainStmt:
			{
				HeapTuple			typeTup;
				Form_pg_type		baseType;
				int32				basetypeMod;
				CreateDomainStmt	*create_domain = (CreateDomainStmt *) parsetree;
				char			   *original_name = NULL;
				int					origname_location = -1;

				/*
				 * Extract original_type_name from the constraint's options.
				 * The grammar stores it as a DefElem in the existing
				 * Constraint->options. Remove it before passing to the engine.
				 */
				if (sql_dialect == SQL_DIALECT_TSQL)
				{
					ListCell *lc;

					foreach(lc, create_domain->constraints)
					{
						Constraint *constr = (Constraint *) lfirst(lc);

						if (constr->options != NIL)
						{
							ListCell *opt;

							foreach(opt, constr->options)
							{
								DefElem *defel = (DefElem *) lfirst(opt);

								if (strcmp(defel->defname, ATTOPTION_BBF_ORIGINAL_NAME) == 0)
								{
									original_name = pstrdup(strVal(defel->arg));
									origname_location = defel->location;
									constr->options = foreach_delete_current(constr->options, opt);
									break;
								}
							}
							break;
						}
					}
				}

				if (sql_dialect == SQL_DIALECT_TSQL && !create_domain->collClause)
				{
					/* check if base type is collatable? */
					typeTup = typenameType(NULL, create_domain->typeName, &basetypeMod);
					baseType = (Form_pg_type) GETSTRUCT(typeTup);

					if (OidIsValid(baseType->typcollation))
					{
						CollateClause *n;
						/*
						* Always set collation corresponding to database default or server default
						* for new type being defined.
						*/
						char *coll = get_collation_name(tsql_get_database_or_server_collation_oid_internal(false));

						if (coll == NULL)
						{
							ereport(ERROR,
									(errcode(ERRCODE_INTERNAL_ERROR),
									errmsg("Default collation couldn't be determined for new data type.")));
						}

						n = makeNode(CollateClause);
						n->arg = NULL;
						n->collname = list_make1(makeString(coll));
						n->location = -1;
						create_domain->collClause = n;
					}
					ReleaseSysCache(typeTup);
				}

				if (prev_ProcessUtility)
					prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
										queryEnv, dest, qc);
				else
					standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
											queryEnv, dest, qc);

				/*
				 * Store original type name if it was provided and differs
				 * in case from the lowercased version.
				 *
				 * Skip during dump/restore: the babelfish_identifier_mapping
				 * catalog is dumped and restored directly (via
				 * pg_extension_config_dump), so re-inserting here on restore
				 * would only risk a duplicate-key conflict on a row that is
				 * already being restored.
				 */
				if (sql_dialect == SQL_DIALECT_TSQL && original_name &&
					!babelfish_dump_restore)
				{
					Oid typeOid = typenameTypeId(NULL, makeTypeNameFromNameList(create_domain->domainname));
					const char *nspname = NULL;
					char *physical_typname = NULL;

					if (OidIsValid(typeOid))
					{
						HeapTuple tup = SearchSysCache1(TYPEOID, ObjectIdGetDatum(typeOid));
						if (HeapTupleIsValid(tup))
						{
							Form_pg_type typform = (Form_pg_type) GETSTRUCT(tup);
							nspname = get_namespace_name(typform->typnamespace);
							/*
							 * Key the mapping on the PHYSICAL type name
							 * (pg_type.typname), not the schema-qualified
							 * NameListToString of the parse-tree name: for a
							 * schema-qualified CREATE TYPE the latter is
							 * "<schema>.<type>" (and gets truncated), which never
							 * matches the physical typname the sys.types lookup
							 * uses (typname without schema).
							 */
							physical_typname = pstrdup(NameStr(typform->typname));
							ReleaseSysCache(tup);
						}
					}

					if (nspname && physical_typname)
						insert_bbf_ident_mapping(physical_typname, original_name,
												 nspname, BBF_IDENT_TYPE, NULL);
					if (nspname)
						pfree((char *) nspname);
					if (physical_typname)
						pfree(physical_typname);
					pfree(original_name);
				}
				(void) origname_location;

				revoke_type_permission_from_public(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc, create_domain->domainname);
				return;
			}
		case T_CreateFunctionStmt:
			{
				CreateFunctionStmt *stmt = (CreateFunctionStmt *) parsetree;
        		validate_sys_schema_permissions(stmt->funcname);
				break;
			}
		case T_VariableSetStmt:
			{
				VariableSetStmt *variable_set = (VariableSetStmt *) parsetree;

				if (!variable_set->name)
					break;

				if(strcmp(variable_set->name, "SESSION CHARACTERISTICS") == 0)
				{
					ListCell   		*head;

					foreach(head, variable_set->args)
					{
						DefElem		*item = (DefElem *) lfirst(head);
						A_Const		*isolation_level = (A_Const *) item->arg;

						if(strcmp(item->defname, "transaction_isolation") == 0)
						{
							bbf_set_tran_isolation(strVal(&isolation_level->val));
							return;
						}
					}
				}

				if(IS_TDS_CLIENT() &&
				   (strcmp(variable_set->name, "session_authorization") == 0 ||
					strcmp(variable_set->name, "role") == 0))
				{
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("SET/RESET %s not is not supported from TDS endpoint.",
							        variable_set->name)));
				}
				break;
			}
		case T_GrantStmt:
			{
				GrantStmt	*grant = (GrantStmt *) parsetree;
				char		*dbname = get_cur_db_name();
				char		*db_datareader = get_db_datareader_name(dbname);
				char		*db_datawriter = get_db_datawriter_name(dbname);
				char		*db_accessadmin = get_db_accessadmin_role_name(dbname);

				/*
				 * NOTE: GRANT/REVOKE on OBJECT(schema-contained)/SCHEMA are allowed
				 * if current_user is member of db_securityadmin via engine hooks.
				 * Please refer handle_grantstmt_for_dbsecadmin() function for more details.
				 */

				/* Ignore when GRANT statement has no specific named object. */
				if (sql_dialect != SQL_DIALECT_TSQL || grant->targtype != ACL_TARGET_OBJECT || strcmp(INTERNAL_REVOKE_ALL_ON_ROUTINE, queryString) == 0)
					break;
				Assert(list_length(grant->objects) == 1);
				if (grant->objtype == OBJECT_SCHEMA)
						break;
				else if (grant->objtype == OBJECT_TABLE && strcmp(CREATE_LOGICAL_DATABASE, queryString) != 0 && strcmp(queryString, CREATE_FIXED_DB_ROLES) != 0)
				{
					/*
					 * Ignore GRANT statements that are executed implicitly as a part of
					 * CREATE database statements. Refer: create_bbf_db_internal().
					 * These GRANT statement are just executed at the end, without checking any
					 * schema permission or adding catalog entry.
					 */
					RangeVar   *rv = (RangeVar *) linitial(grant->objects);
					const char *current_user = GetUserNameFromId(GetUserId(), false);
					const char *logical_schema = NULL;
					char	   *obj = rv->relname;
					bool exec_pg_command = false;
					ListCell   *lc;
					ListCell	*lc1;
					List  		*all_privileges = NIL;    /* Initialize an empty list */

					if (rv->schemaname != NULL)
						logical_schema = get_logical_schema_name(rv->schemaname, false);
					else
						logical_schema = get_authid_user_ext_schema_name(dbname, current_user);

					/* If ALL PRIVILEGES is granted/revoked. */
					if (list_length(grant->privileges) == 0)
					{
						if (grant->is_grant)
						{
							foreach(lc, grant->grantees)
							{
								RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
								/* Special database roles should throw an error. */
								throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
								add_or_update_object_in_bbf_schema(logical_schema, obj, ALL_PERMISSIONS_ON_RELATION, rol_spec->rolename, OBJ_RELATION, true, NULL);
							}
							exec_pg_command = true;
						}
						else
						{
							Oid objoid = 	InvalidOid;
							Form_pg_class	pg_class_tuple;
							char 			**privileges;

							objoid = RangeVarGetRelid(rv, NoLock, true);
							if (OidIsValid(objoid))
							{
								HeapTuple		tuple;
								int 			number_of_privs;
								/* Get the namespace OID and rekind type of the table. */
								tuple = SearchSysCache1(RELOID, ObjectIdGetDatum(objoid));
								if (!HeapTupleIsValid(tuple))
									return;

								pg_class_tuple = (Form_pg_class) GETSTRUCT(tuple);

								if (pg_class_tuple->relkind == RELKIND_SEQUENCE)
								{
									privileges = (char **) palloc0(3 * sizeof(char *));
									privileges[0] = pstrdup("select");
									privileges[1] = pstrdup("update");
									privileges[2] = pstrdup("usage");
									number_of_privs = 3;
								}
								else
								{
									privileges = (char **) palloc0(8 * sizeof(char *));
									privileges[0] = pstrdup("insert");
									privileges[1] = pstrdup("select");
									privileges[2] = pstrdup("update");
									privileges[3] = pstrdup("delete");
									privileges[4] = pstrdup("references");
									privileges[5] = pstrdup("truncate");
									privileges[6] = pstrdup("maintain");
									privileges[7] = pstrdup("trigger");
									number_of_privs = 8;
								}

								for (int i = 0; i < number_of_privs; i++)
								{
									AccessPriv *ap = makeNode(AccessPriv);
									ap->priv_name = privileges[i];
									ap->cols = NIL;
									all_privileges = lappend(all_privileges, ap);
								}
								ReleaseSysCache(tuple);
								pfree(privileges);
							}

							foreach(lc, grant->grantees)
							{
								RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);

								/* Special database roles should throw an error. */
								throw_error_for_fixed_db_role(rol_spec->rolename, dbname);

								/*
								 * 1. If permission on schema exists, don't revoke any permission from the object.
								 * 2. If permission on object exists, update the privilege in the catalog and revoke permission.
								 */
								foreach(lc1, all_privileges)
								{
									AccessPriv *ap = (AccessPriv *) lfirst(lc1);
									AclMode privilege = string_to_privilege(ap->priv_name);
								
									if (!privilege_exists_in_bbf_schema_permissions(logical_schema, PERMISSIONS_FOR_ALL_OBJECTS_IN_SCHEMA, rol_spec->rolename, OBJ_SCHEMA, privilege))
										exec_pg_command = true;
									else
										all_privileges = foreach_delete_current(all_privileges, lc1);

								}
								update_privileges_of_object(logical_schema, obj, ALL_PERMISSIONS_ON_RELATION, rol_spec->rolename, OBJ_RELATION, false);
							}
							/* 
							 * If all_privileges length is 5 then pass grant->privilege as NIL i.e fallback to existing behaviour,
							 * as no common privilege between object and schema.
							 */
							if (list_length(all_privileges) == 0)
								return;
							else
								grant->privileges = all_privileges;
						}
					}
					else
					{
						foreach(lc1, grant->privileges)
						{
							AccessPriv *ap = (AccessPriv *) lfirst(lc1);
							AclMode privilege = string_to_privilege(ap->priv_name);
							if (grant->is_grant)
							{
								exec_pg_command = true;
								/* Don't add/update an entry, if the permission is granted on column list.*/
								if (ap->cols == NULL)
								{
									foreach(lc, grant->grantees)
									{
										RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
										/* Special database roles should throw an error. */
										throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
										add_or_update_object_in_bbf_schema(logical_schema, obj, privilege, rol_spec->rolename, OBJ_RELATION, true, NULL);
									}
								}
							}
							else
							{
								/* Don't update an entry, if the permission is granted on column list.*/
								if (ap->cols == NULL)
								{
									foreach(lc, grant->grantees)
									{
										RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
										/* Special database roles should throw an error. */
										throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
										/* If permission on schema exists, don't revoke any permission from the object. */
										if (!privilege_exists_in_bbf_schema_permissions(logical_schema, PERMISSIONS_FOR_ALL_OBJECTS_IN_SCHEMA, rol_spec->rolename, OBJ_SCHEMA, privilege))
										{
											/* 
											 * If the privilege is not common to schema and object then 
											 * execute_pg_command true and append the privilege to filtered list 
											 */
											exec_pg_command = true;
										}
										else
											grant->privileges = foreach_delete_current(grant->privileges, lc1);
										update_privileges_of_object(logical_schema, obj, privilege, rol_spec->rolename, OBJ_RELATION, false);
									}
								}
							}
						}
					}
					if (exec_pg_command)
						call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc);
					return;
				}
				else if ((grant->objtype == OBJECT_PROCEDURE) || (grant->objtype == OBJECT_FUNCTION))
				{
					ObjectWithArgs  *ob = (ObjectWithArgs *) linitial(grant->objects);
					const char *current_user = GetUserNameFromId(GetUserId(), false);
					ListCell   *lc;
					ListCell	*lc1;
					bool exec_pg_command = false;
					const char *logicalschema = NULL;
					char *funcname = NULL;
					const char *obj_type = NULL;
					Oid func_oid = LookupFuncWithArgs(OBJECT_ROUTINE, ob, true);
					const char *func_args = NULL;

					if (OidIsValid(func_oid))
						func_args = gen_func_arg_list(func_oid);
					if (grant->objtype == OBJECT_FUNCTION)
						obj_type = OBJ_FUNCTION;
					else
						obj_type = OBJ_PROCEDURE;
					if (list_length(ob->objname) == 1)
					{
						Node *func = (Node *) linitial(ob->objname);
						funcname = strVal(func);
						logicalschema = get_authid_user_ext_schema_name(dbname, current_user);
					}
					else
					{
						Node *schema = (Node *) linitial(ob->objname);
						char *schemaname = strVal(schema);
						Node *func = (Node *) lsecond(ob->objname);
						logicalschema = get_logical_schema_name(schemaname, true);
						funcname = strVal(func);
					}

					/* If ALL PRIVILEGES is granted/revoked. */
					if (list_length(grant->privileges) == 0)
					{
						if (grant->is_grant)
						{
							foreach(lc, grant->grantees)
							{
								RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
								/* Special database roles should throw an error. */
								throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
								add_or_update_object_in_bbf_schema(logicalschema, funcname, ALL_PERMISSIONS_ON_FUNCTION, rol_spec->rolename, obj_type, true, func_args);
							}
						}
						else
						{
							foreach(lc, grant->grantees)
							{
								RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
								/* Special database roles should throw an error. */
								throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
								/*
								 * 1. If permission on schema exists, don't revoke any permission from the object.
								 * 2. If permission on object exists, update the privilege in the catalog and revoke permission.
								 */
								update_privileges_of_object(logicalschema, funcname, ALL_PERMISSIONS_ON_FUNCTION, rol_spec->rolename, obj_type, false);
								if (privilege_exists_in_bbf_schema_permissions(logicalschema, PERMISSIONS_FOR_ALL_OBJECTS_IN_SCHEMA, rol_spec->rolename, OBJ_SCHEMA, INVALID_PERMISSION))
									return;
							}
						}
						exec_pg_command = true;
					}
					foreach(lc1, grant->privileges)
					{
						AccessPriv *ap = (AccessPriv *) lfirst(lc1);
						AclMode privilege = string_to_privilege(ap->priv_name);
						if (grant->is_grant)
						{
							exec_pg_command = true;
							if (strcmp(INTERNAL_GRANT_STATEMENT, queryString) != 0)
							{
								/*
								 * If it is an implicit GRANT issued by exec_internal_grant_on_function, then we should not add catalog
								 * entry. Catalog entry is supposed to be added only by explicit GRANTs.
								 */
								foreach(lc, grant->grantees)
								{
									RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
									/* Special database roles should throw an error. */
									throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
									add_or_update_object_in_bbf_schema(logicalschema, funcname, privilege, rol_spec->rolename, obj_type, true, func_args);
								}
							}
						}
						else
						{
							foreach(lc, grant->grantees)
							{
								RoleSpec	   *rol_spec = (RoleSpec *) lfirst(lc);
								/* Special database roles should throw an error. */
								throw_error_for_fixed_db_role(rol_spec->rolename, dbname);
								/* If permission on schema exists, don't revoke any permission from the object. */
								if (!privilege_exists_in_bbf_schema_permissions(logicalschema, PERMISSIONS_FOR_ALL_OBJECTS_IN_SCHEMA, rol_spec->rolename, OBJ_SCHEMA, privilege))
								{
									/* 
									 * If the privilege is not common to schema and object then 
									 * execute_pg_command true.
									 */
									exec_pg_command = true;
								}
								else
									grant->privileges =foreach_delete_current(grant->privileges, lc1);

								/* Update the privilege in the catalog. */
								update_privileges_of_object(logicalschema, funcname, privilege, rol_spec->rolename, obj_type, false);
							}
						}
					}
					if (exec_pg_command)
						call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc);
					return;
				}
				pfree(db_datareader);
				pfree(db_datawriter);
				pfree(db_accessadmin);
				pfree(dbname);
			}
		default:
			break;
	}

	call_prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params, queryEnv, dest, qc);

	/* Cleanup babelfish_server_options catalog when tds_fdw extension is dropped */
	if (sql_dialect == SQL_DIALECT_PG && nodeTag(parsetree) == T_DropStmt)
	{
		DropStmt   *drop_stmt = (DropStmt *) parsetree;
		if (drop_stmt != NULL && drop_stmt->removeType == OBJECT_EXTENSION)
		{
			char *ext_name = strVal(lfirst(list_head(drop_stmt->objects)));
			if ((strcmp(ext_name, "tds_fdw") == 0) && drop_stmt->behavior == DROP_CASCADE)
			{
				clean_up_bbf_server_def();
			}
		}
	}
}

static void
call_prev_ProcessUtility(PlannedStmt *pstmt,
						 const char *queryString,
						 bool readOnlyTree,
						 ProcessUtilityContext context,
						 ParamListInfo params,
						 QueryEnvironment *queryEnv,
						 DestReceiver *dest,
						 QueryCompletion *qc)
{
	if (prev_ProcessUtility)
		prev_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
							queryEnv, dest, qc);
	else
		standard_ProcessUtility(pstmt, queryString, readOnlyTree, context, params,
								queryEnv, dest, qc);
}

static void
validate_sys_schema_permissions(List *funcname)
{
	char *objname = NULL;
    Oid schemaOid;
    Oid sysSchemaOid;

    if (superuser_arg(GetSessionUserId()))
        return;
        
    schemaOid = QualifiedNameGetCreationNamespace(funcname, &objname);
    sysSchemaOid = get_namespace_oid("sys", true);
    
    if (OidIsValid(sysSchemaOid) && schemaOid == sysSchemaOid)
    {
        ereport(ERROR,
                (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
                errmsg("permission denied to create or modify objects in sys schema")));
    }
}

/*
 * Get the oid and acl of a TSQL proc by name. Raises an error if the proc doesn't exist, or if there are
 * multiple procs with the same name (and different parameters). Also sets isSameFunc based on whether
 * the found proc is the exact same proc as requested (i.e. the parameters match).
 */
static void 
pltsql_proc_get_oid_proname_proacl(AlterFunctionStmt *stmt, ParseState *pstate, Oid *oid, Acl **acl, bool *isSameFunc, bool is_proc)
{
	int					spi_rc;
	char				*funcname, *query;
	bool				isnull;
	Oid					schemaOid, funcOid;
	Datum				aclDatum;

	MemoryContext oldMemoryContext = CurrentMemoryContext;

	/* Look up the proc */
	schemaOid = QualifiedNameGetCreationNamespace(stmt->func->objname, &funcname);

	if ((spi_rc = SPI_connect()) != SPI_OK_CONNECT)
		elog(ERROR, "SPI_connect() failed in pltsql_proc_get_oid_proname_proacl with return code %d", spi_rc);

	query = psprintf("SELECT oid, proacl FROM pg_catalog.pg_proc WHERE proname = %s AND pronamespace = %d", quote_literal_cstr(funcname), schemaOid);
	SPI_execute(query, true, 0);

	if (SPI_processed > 1)
		ereport(ERROR, 
			(errcode(ERRCODE_AMBIGUOUS_FUNCTION),
				errmsg("Multiple procedures are defined with the same name and different parameters. Please ensure that there is only one procedure with the target name before calling ALTER PROCEDURE")));

	if (SPI_processed == 0)
		ereport(ERROR,
			(errcode(ERRCODE_INVALID_FUNCTION_DEFINITION),
				errmsg("No existing procedure found with the name for ALTER PROCEDURE")));

	/* exactly one existing procedure with the given name found, retrieve its oid and acl */
	*oid = DatumGetObjectId(SPI_getbinval(SPI_tuptable->vals[0], SPI_tuptable->tupdesc, 1, &isnull));

	MemoryContextSwitchTo(oldMemoryContext);
	aclDatum = SPI_getbinval(SPI_tuptable->vals[0], SPI_tuptable->tupdesc, 2, &isnull);
	if(DatumGetPointer(aclDatum) == NULL)
		*acl = NULL;
	else
		*acl = aclcopy(DatumGetAclP(aclDatum));

	if ((spi_rc = SPI_finish()) != SPI_OK_FINISH)
		elog(ERROR, "SPI_finish() failed in pltsql_proc_get_oid_proname_proacl with return code %d", spi_rc);

	/* now we need to check if the function is exactly the same proc (i.e. the params match as well) or else
	 * we will run into issues if we try to delete it.
	 */
	funcOid = LookupFuncWithArgs(stmt->objtype, stmt->func, true);

	*isSameFunc = OidIsValid(funcOid);
}

/*
 * Get the acl of view from pg_class given its oid
 */
static Acl *
get_old_view_acl(Oid oldViewOid)
{
	HeapTuple tuple;
	Datum aclDatum;
	bool isNull;
	Acl *oldViewAcl = NULL;

	tuple = SearchSysCache1(RELOID, ObjectIdGetDatum(oldViewOid));
	if (!HeapTupleIsValid(tuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_TABLE),
					errmsg("cache lookup failed for relation %u", oldViewOid)));

	aclDatum = SysCacheGetAttr(RELOID, tuple, Anum_pg_class_relacl, &isNull);
	if (!isNull)
		oldViewAcl = DatumGetAclPCopy(aclDatum);

	ReleaseSysCache(tuple);

	return oldViewAcl;
}

/*
 * Update the acl info of view in pg_class given its oid and acl info
 */
static void
pg_class_update_acl(Oid newViewOid, Acl *oldViewAcl)
{
	Relation pg_class_rel;
	HeapTuple classtup;

	Datum values[Natts_pg_class];
	bool nulls[Natts_pg_class];
	bool replaces[Natts_pg_class];
	HeapTuple newtup;

	/* Get the tuple from syscache */
	classtup = SearchSysCache1(RELOID, ObjectIdGetDatum(newViewOid));
	if (!HeapTupleIsValid(classtup))
		elog(ERROR, "cache lookup failed for relation %u", newViewOid);

	pg_class_rel = table_open(RelationRelationId, RowExclusiveLock);

	memset(values, 0, sizeof(values));
	memset(nulls, false, sizeof(nulls));
	memset(replaces, false, sizeof(replaces));

	if (oldViewAcl != NULL)
		values[Anum_pg_class_relacl - 1] = PointerGetDatum(oldViewAcl);
	else
		nulls[Anum_pg_class_relacl - 1] = true;
	replaces[Anum_pg_class_relacl - 1] = true;    

	newtup = heap_modify_tuple(classtup, RelationGetDescr(pg_class_rel),
							values, nulls, replaces);

	CatalogTupleUpdate(pg_class_rel, &newtup->t_self, newtup);

	ReleaseSysCache(classtup);
	heap_freetuple(newtup);
	table_close(pg_class_rel, RowExclusiveLock);
}

static List *
get_old_view_column_acls(Oid oldViewOid)
{
	CatCList *catlist;
	List *column_acls = NIL;
	int i;

	catlist = SearchSysCacheList1(ATTNUM, ObjectIdGetDatum(oldViewOid));

	for (i = 0; i < catlist->n_members; i++)
	{
		HeapTuple tuple = &catlist->members[i]->tuple;
		Form_pg_attribute att = (Form_pg_attribute) GETSTRUCT(tuple);
		Datum aclDatum;
		bool isNull;
		ColumnAclInfo *info;

		/* Skip system columns */
		if (att->attnum <= InvalidAttrNumber)
			continue;

		aclDatum = SysCacheGetAttr(ATTNUM, tuple, 
								Anum_pg_attribute_attacl, &isNull);

		info = (ColumnAclInfo *) palloc0(sizeof(ColumnAclInfo));
		info->attname = pstrdup(NameStr(att->attname));
		info->acl = isNull ? NULL : DatumGetAclPCopy(aclDatum);

		column_acls = lappend(column_acls, info);
	}

	ReleaseCatCacheList(catlist);
	return column_acls;
}

static void
restore_view_column_acls(Oid newViewOid, List *column_acls)
{
	ListCell *lc;
	
	foreach(lc, column_acls)
	{
		ColumnAclInfo *info = (ColumnAclInfo *) lfirst(lc);
		Relation pg_attribute_rel;
		HeapTuple attTup = NULL;
		CatCList *catlist;
		bool found = false;
		Datum values[Natts_pg_attribute];
		bool nulls[Natts_pg_attribute];
		bool replaces[Natts_pg_attribute];
		HeapTuple newTuple;
		
		catlist = SearchSysCacheList1(ATTNUM, ObjectIdGetDatum(newViewOid));
		
		/* Search for case-insensitive match */
		for (int i = 0; i < catlist->n_members; i++)
		{
			HeapTuple  tuple = &catlist->members[i]->tuple;
			Form_pg_attribute att = (Form_pg_attribute) GETSTRUCT(tuple);
			
			/* Skip system columns */
			if (att->attnum <= InvalidAttrNumber)
				continue;
				
			/* Case-insensitive comparison */
			if (pg_strcasecmp(NameStr(att->attname), info->attname) == 0)
			{
				attTup = SearchSysCacheCopy2(ATTNUM,
										ObjectIdGetDatum(newViewOid),
										Int16GetDatum(att->attnum));
				found = true;
				break;
			}
		}
		
		ReleaseCatCacheList(catlist);
		
		if (!found || !HeapTupleIsValid(attTup))
			continue;
		
		/* Update the ACL */
		pg_attribute_rel = table_open(AttributeRelationId, RowExclusiveLock);
		
		memset(values, 0, sizeof(values));
		memset(nulls, false, sizeof(nulls));
		memset(replaces, false, sizeof(replaces));
		
		if (info->acl != NULL)
			values[Anum_pg_attribute_attacl - 1] = PointerGetDatum(info->acl);
		else
			nulls[Anum_pg_attribute_attacl - 1] = true;
			
		replaces[Anum_pg_attribute_attacl - 1] = true;
		
		newTuple = heap_modify_tuple(attTup, RelationGetDescr(pg_attribute_rel),
								values, nulls, replaces);
								
		CatalogTupleUpdate(pg_attribute_rel, &newTuple->t_self, newTuple);
		heap_freetuple(newTuple);
		heap_freetuple(attTup);
		
		table_close(pg_attribute_rel, RowExclusiveLock);
	}
}

/*
 * Update the pg_type catalog entry for the given name to have
 * typbyval set to the given value.
 */
static void
set_pgtype_byval(List *name, bool byval)
{
	Relation	catalog;
	TypeName   *typename;
	HeapTuple	tup;

	Datum		values[Natts_pg_type];
	bool		nulls[Natts_pg_type];
	bool		replaces[Natts_pg_type];
	HeapTuple	newtup;

	/*
	 * Table types need to set the typbyval column in pg_type to 't'
	 */
	catalog = table_open(TypeRelationId, RowExclusiveLock);
	typename = makeTypeNameFromNameList(name);
	tup = typenameType(NULL, typename, NULL);

	/* Update the current type's tuple */
	memset(values, 0, sizeof(values));
	memset(nulls, 0, sizeof(nulls));
	memset(replaces, 0, sizeof(replaces));
	replaces[Anum_pg_type_typbyval - 1] = true;
	values[Anum_pg_type_typbyval - 1] = BoolGetDatum(byval);

	newtup = heap_modify_tuple(tup, RelationGetDescr(catalog), values, nulls, replaces);
	CatalogTupleUpdate(catalog, &newtup->t_self, newtup);

	/* Clean up */
	ReleaseSysCache(tup);

	table_close(catalog, RowExclusiveLock);

}

/*
 * Hook to truncate identifer whose length is more than 63.
 * We will generate a truncated identifier by
 * substr(identifier, 0, 31) || md5(identifier).
 */
#define MD5_HASH_LEN 32

static bool
pltsql_truncate_identifier(char *ident, int len, bool warn)
{
	char		md5[MD5_HASH_LEN + 1];
	char		buf[NAMEDATALEN];
	bool		success;
	const char *errstr = NULL;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return false;			/* will rely on existing PG behavior */

	Assert(len >= NAMEDATALEN); /* should be already checked */

	/*
	 * Restrict TSQL identifier length to 128 characters.
	 * Only enforce for user-supplied identifiers (warn=true from scanner).
	 * Internally constructed identifiers (warn=false) such as combined
	 * index+table names may exceed 128 chars and should just be truncated.
	 */
	if (warn && pg_mbstrlen_with_len(ident, len) > 128)
	{
		int		cliplen = pg_mbcliplen(ident, len, 128);

		ereport(ERROR,
				(errcode(ERRCODE_NAME_TOO_LONG),
				 errmsg("The identifier that starts with '%.*s' is too long. Maximum length is 128.",
						cliplen, ident)));
	}

	if (tsql_is_database_or_server_collation_CI())
	{
		/* md5 should be generated by case-insensitive way */
		char	   *downcased_ident = downcase_identifier(ident, len, false, false);

		success = pg_md5_hash(downcased_ident, strlen(downcased_ident), md5, &errstr);
	}
	else
		success = pg_md5_hash(ident, len, md5, &errstr);

	if (unlikely(!success))		/* OOM */
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("could not compute %s hash: %s", "MD5", errstr)));

	len = pg_mbcliplen(ident, len, NAMEDATALEN - MD5_HASH_LEN - 1);
	Assert(len + MD5_HASH_LEN < NAMEDATALEN);
	memcpy(buf, ident, len);
	memcpy(buf + len, md5, MD5_HASH_LEN);
	buf[len + MD5_HASH_LEN] = '\0';

	if (warn)
		ereport(NOTICE,
				(errcode(ERRCODE_NAME_TOO_LONG),
				 errmsg("identifier \"%s\" will be truncated to \"%s\"",
						ident, buf)));

	memcpy(ident, buf, len + MD5_HASH_LEN + 1);
	return true;
}

Name
pltsql_cstr_to_name(char *s, int len)
{
	Name result;
	char		buf[NAMEDATALEN];

	/* Truncate oversize input */
	if (len >= NAMEDATALEN)
	{
		if (sql_dialect == SQL_DIALECT_TSQL)
		{
			char		md5[MD5_HASH_LEN + 1];
			bool		success;
			const char *errstr = NULL;

			/* Identifier should already be validated at the entry point */
			Assert(pg_mbstrlen_with_len(s, len) <= 128);

			if (tsql_is_database_or_server_collation_CI())
			{
				/* md5 should be generated in a case-insensitive way */
				char	   *downcased_s = downcase_identifier(s, len, false, false);

				success = pg_md5_hash(downcased_s, strlen(downcased_s), md5, &errstr);
			}
			else
				success = pg_md5_hash(s, len, md5, &errstr);

			if (unlikely(!success)) /* OOM */
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("could not compute %s hash: %s", "MD5", errstr)));

			len = pg_mbcliplen(s, len, NAMEDATALEN - MD5_HASH_LEN - 1);
			Assert(len + MD5_HASH_LEN < NAMEDATALEN);
			memcpy(buf, s, len);
			memcpy(buf + len, md5, MD5_HASH_LEN);
			buf[len + MD5_HASH_LEN] = '\0';

			s = buf;
			len += MD5_HASH_LEN;

		}
		else
		{
			/* PG default implementation */
			len = pg_mbcliplen(s, len, NAMEDATALEN - 1);
		}
	}

	/* We use palloc0 here to ensure result is zero-padded */
	result = (Name) palloc0(NAMEDATALEN);

	memcpy(NameStr(*result), s, len);

	return result;
}

PG_FUNCTION_INFO_V1(pltsql_truncate_identifier_func);

Datum
pltsql_truncate_identifier_func(PG_FUNCTION_ARGS)
{
	char	   *name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	int			len = strlen(name);
	int			saved_dialect = sql_dialect;

	PG_TRY();
	{
		/* this is BBF help function. use BBF truncation logic */
		sql_dialect = SQL_DIALECT_TSQL;
		truncate_identifier(name, len, false);
	}
	PG_FINALLY();
	{
		sql_dialect = saved_dialect;
	}
	PG_END_TRY();

	PG_RETURN_TEXT_P(cstring_to_text(name));
}

/*
 * _PG_init()			- library load-time initialization
 *
 * DO NOT make this static nor change its name!
 */
void
_PG_init(void)
{
	/* Be sure we do initialization only once (should be redundant now) */
	static bool inited = false;
	FunctionCallInfo fcinfo = NULL; /* empty interface */

	if (inited)
		return;

	/* Fixme: Handle loading of pgtsql_common_library_name library cleanly. */
	load_libraries("babelfishpg_common", NULL, false);
	init_and_check_common_utility();

	if (OidIsValid(get_extension_oid("vector", true)))
		load_libraries("vector", NULL, false);

	pg_bindtextdomain(TEXTDOMAIN);

	DefineCustomBoolVariable("babelfishpg_tsql.debug_parser",
							 gettext_noop("Write PL/tsql parser messages to server log (for debugging)."),
							 NULL,
							 &pltsql_debug_parser,
							 false,
							 PGC_SUSET,
							 GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							 NULL, NULL, NULL);


	DefineCustomEnumVariable("babelfishpg_tsql.variable_conflict",
							 gettext_noop("Sets handling of conflicts between PL/tsql variable names and table column names."),
							 NULL,
							 &pltsql_variable_conflict,
							 PLTSQL_RESOLVE_ERROR,
							 variable_conflict_options,
							 PGC_SUSET, 0,
							 NULL, NULL, NULL);

	DefineCustomEnumVariable("babelfishpg_tsql.schema_mapping",
							 gettext_noop("Sets the db schema in babelfishpg_tsql"),
							 NULL,
							 &pltsql_schema_mapping,
							 PLTSQL_RESOLVE_ERROR,
							 schema_mapping_options,
							 PGC_SUSET,
							 GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							 NULL, NULL, NULL);

	DefineCustomStringVariable("babelfishpg_tsql.identity_insert",
							   gettext_noop("Enable inserts into identity columns."),
							   NULL,
							   &identity_insert_string,
							   "",
							   PGC_USERSET,
							   GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							   check_identity_insert,
							   assign_identity_insert,
							   NULL);

	DefineCustomBoolVariable("babelfishpg_tsql.trace_tree",
							 gettext_noop("Dump compiled parse tree prior to code generation"),
							 NULL,
							 &pltsql_trace_tree,
							 false,
							 PGC_SUSET,
							 GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							 NULL, NULL, NULL);

	DefineCustomBoolVariable("babelfishpg_tsql.trace_exec_codes",
							 gettext_noop("Trace execution code of iterative executor"),
							 NULL,
							 &pltsql_trace_exec_codes,
							 false,
							 PGC_SUSET,
							 GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							 NULL, NULL, NULL);

	DefineCustomBoolVariable("babelfishpg_tsql.trace_exec_counts",
							 gettext_noop("Trace execution count of each code for iterative executor"),
							 NULL,
							 &pltsql_trace_exec_counts,
							 false,
							 PGC_SUSET,
							 GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							 NULL, NULL, NULL);

	DefineCustomBoolVariable("babelfishpg_tsql.trace_exec_time",
							 gettext_noop("Trace execution time of each code for iterative executor"),
							 NULL,
							 &pltsql_trace_exec_time,
							 false,
							 PGC_SUSET,
							 GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							 NULL, NULL, NULL);

	DefineCustomIntVariable("babelfishpg_tsql.textsize",
							gettext_noop("set TEXTSIZE"),
							NULL,
							&text_size,
							0, -1, INT_MAX,
							PGC_USERSET,
							GUC_NO_SHOW_ALL | GUC_NOT_IN_SAMPLE | GUC_DISALLOW_IN_FILE | GUC_DISALLOW_IN_AUTO_FILE,
							NULL, assign_textsize, NULL);

	define_custom_variables();

	EmitWarningsOnPlaceholders("pltsql");

	pltsql_HashTableInit();

	init_tsql_coerce_hash_tab(fcinfo);
	init_tsql_datatype_precedence_hash_tab(fcinfo);
	init_tsql_cursor_hash_tab(fcinfo);
	RegisterXactCallback(pltsql_xact_cb, NULL);
	RegisterSubXactCallback(pltsql_subxact_cb, NULL);
	assign_object_access_hook_drop_relation();
	assign_tablecmds_hook();
	install_backend_gram_hooks();
	init_catalog(fcinfo);

	/* Set up a rendezvous point with optional instrumentation plugin */
	pltsql_plugin_ptr = (PLtsql_plugin **) find_rendezvous_variable("PLtsql_plugin");
	pltsql_instr_plugin_ptr = (PLtsql_instr_plugin **) find_rendezvous_variable("PLtsql_instr_plugin");

	/* Set up a rendezvous point with optional protocol plugin */
	pltsql_protocol_plugin_ptr = (PLtsql_protocol_plugin **)
		find_rendezvous_variable("PLtsql_protocol_plugin");

	/* If a protocol extension is loaded, initialize the inline handler. */
	if (*pltsql_protocol_plugin_ptr)
	{
		(*pltsql_protocol_plugin_ptr)->pltsql_nocount_addr = &pltsql_nocount;
		(*pltsql_protocol_plugin_ptr)->sql_batch_callback = &pltsql_inline_handler;
		(*pltsql_protocol_plugin_ptr)->sp_executesql_callback = &pltsql_inline_handler;
		(*pltsql_protocol_plugin_ptr)->sp_prepare_callback = &sp_prepare;
		(*pltsql_protocol_plugin_ptr)->sp_execute_callback = &pltsql_inline_handler;
		(*pltsql_protocol_plugin_ptr)->sp_prepexec_callback = &pltsql_inline_handler;
		(*pltsql_protocol_plugin_ptr)->sp_unprepare_callback = &sp_unprepare;
		(*pltsql_protocol_plugin_ptr)->reset_session_properties = &reset_session_properties;
		(*pltsql_protocol_plugin_ptr)->bulk_load_callback = &execute_bulk_load_insert;
		(*pltsql_protocol_plugin_ptr)->pltsql_rollback_txn_callback = &pltsql_rollback_txn;
		(*pltsql_protocol_plugin_ptr)->pltsql_abort_any_transaction_callback = &pltsql_abort_any_transaction;
		(*pltsql_protocol_plugin_ptr)->pltsql_declare_var_callback = &pltsql_declare_variable;
		(*pltsql_protocol_plugin_ptr)->pltsql_read_out_param_callback = &pltsql_read_composite_out_param;
		(*pltsql_protocol_plugin_ptr)->sqlvariant_set_metadata = common_utility_plugin_ptr->TdsSetMetaData;
		(*pltsql_protocol_plugin_ptr)->sqlvariant_get_metadata = common_utility_plugin_ptr->TdsGetMetaData;
		(*pltsql_protocol_plugin_ptr)->sqlvariant_inline_pg_base_type = common_utility_plugin_ptr->TdsPGbaseType;
		(*pltsql_protocol_plugin_ptr)->sqlvariant_get_pg_base_type = common_utility_plugin_ptr->TdsGetPGbaseType;
		(*pltsql_protocol_plugin_ptr)->sqlvariant_get_variant_base_type = common_utility_plugin_ptr->TdsGetVariantBaseType;
		(*pltsql_protocol_plugin_ptr)->pltsql_read_proc_return_status = &pltsql_proc_return_code;
		(*pltsql_protocol_plugin_ptr)->sp_cursoropen_callback = &execute_sp_cursoropen_old;
		(*pltsql_protocol_plugin_ptr)->sp_cursorclose_callback = &execute_sp_cursorclose;
		(*pltsql_protocol_plugin_ptr)->sp_cursorfetch_callback = &execute_sp_cursorfetch;
		(*pltsql_protocol_plugin_ptr)->sp_cursorexecute_callback = &execute_sp_cursorexecute;
		(*pltsql_protocol_plugin_ptr)->sp_cursorprepexec_callback = &execute_sp_cursorprepexec;
		(*pltsql_protocol_plugin_ptr)->sp_cursorunprepare_callback = &execute_sp_cursorunprepare;
		(*pltsql_protocol_plugin_ptr)->sp_cursorprepare_callback = &execute_sp_cursorprepare;
		(*pltsql_protocol_plugin_ptr)->sp_cursoroption_callback = &execute_sp_cursoroption;
		(*pltsql_protocol_plugin_ptr)->sp_cursor_callback = &execute_sp_cursor;
		(*pltsql_protocol_plugin_ptr)->pltsql_read_procedure_info = &pltsql_read_procedure_info;
		(*pltsql_protocol_plugin_ptr)->pltsql_current_lineno = &CurrentLineNumber;
		(*pltsql_protocol_plugin_ptr)->pltsql_read_numeric_typmod = &probin_read_ret_typmod;
		(*pltsql_protocol_plugin_ptr)->pltsql_get_errdata = &pltsql_get_errdata;
		(*pltsql_protocol_plugin_ptr)->pltsql_get_database_oid = &get_db_id;
		(*pltsql_protocol_plugin_ptr)->pltsql_get_login_default_db = &get_login_default_db;
		(*pltsql_protocol_plugin_ptr)->pltsql_is_login = &is_login;
		(*pltsql_protocol_plugin_ptr)->pltsql_get_generic_typmod = &probin_read_ret_typmod;
		(*pltsql_protocol_plugin_ptr)->pltsql_get_logical_schema_name = &get_logical_schema_name;
		(*pltsql_protocol_plugin_ptr)->pltsql_is_fmtonly_stmt = &pltsql_fmtonly;
		(*pltsql_protocol_plugin_ptr)->pltsql_no_browsetable = &pltsql_no_browsetable;
		(*pltsql_protocol_plugin_ptr)->pltsql_get_user_for_database = &get_user_for_database;
		(*pltsql_protocol_plugin_ptr)->switch_database_context = &switch_database_context;
		(*pltsql_protocol_plugin_ptr)->get_insert_bulk_rows_per_batch = &get_insert_bulk_rows_per_batch;
		(*pltsql_protocol_plugin_ptr)->get_insert_bulk_kilobytes_per_batch = &get_insert_bulk_kilobytes_per_batch;
		(*pltsql_protocol_plugin_ptr)->tsql_varchar_input = common_utility_plugin_ptr->tsql_varchar_input;
		(*pltsql_protocol_plugin_ptr)->tsql_char_input = common_utility_plugin_ptr->tsql_bpchar_input;
		(*pltsql_protocol_plugin_ptr)->get_cur_db_name = &get_cur_db_name;
		(*pltsql_protocol_plugin_ptr)->get_physical_schema_name = &get_physical_schema_name;
		(*pltsql_protocol_plugin_ptr)->get_tvp_typename_typeschemaname = &get_tvp_typename_typeschemaname;
		(*pltsql_protocol_plugin_ptr)->pltsql_resolve_numeric_typmod_from_exp = &resolve_numeric_typmod_from_exp;

		(*pltsql_protocol_plugin_ptr)->quoted_identifier = pltsql_quoted_identifier;
		(*pltsql_protocol_plugin_ptr)->arithabort = pltsql_arithabort;
		(*pltsql_protocol_plugin_ptr)->ansi_null_dflt_on = pltsql_ansi_null_dflt_on;
		(*pltsql_protocol_plugin_ptr)->ansi_defaults = pltsql_ansi_defaults;
		(*pltsql_protocol_plugin_ptr)->ansi_warnings = pltsql_ansi_warnings;
		(*pltsql_protocol_plugin_ptr)->ansi_padding = pltsql_ansi_padding;
		(*pltsql_protocol_plugin_ptr)->ansi_nulls = pltsql_ansi_nulls;
		(*pltsql_protocol_plugin_ptr)->concat_null_yields_null = pltsql_concat_null_yields_null;
		(*pltsql_protocol_plugin_ptr)->textsize = text_size;
		(*pltsql_protocol_plugin_ptr)->datefirst = pltsql_datefirst;
		(*pltsql_protocol_plugin_ptr)->lock_timeout = pltsql_lock_timeout;
		(*pltsql_protocol_plugin_ptr)->language = pltsql_language;
		(*pltsql_protocol_plugin_ptr)->UpdateToNextDayHelper = common_utility_plugin_ptr->UpdateToNextDayHelper;
		(*pltsql_protocol_plugin_ptr)->sql_bytea_from_geometry = common_utility_plugin_ptr->bytea_from_geometry;
		(*pltsql_protocol_plugin_ptr)->sql_bytea_from_geography = common_utility_plugin_ptr->bytea_from_geography;
		(*pltsql_protocol_plugin_ptr)->sql_geometry_from_bytea = common_utility_plugin_ptr->geometry_from_bytea;
		(*pltsql_protocol_plugin_ptr)->sql_geography_from_bytea = common_utility_plugin_ptr->geography_from_bytea;
		(*pltsql_protocol_plugin_ptr)->pltsql_insert_exec_active = &pltsql_insert_exec_active;
	}

	get_language_procs("pltsql", &lang_handler_oid, &lang_validator_oid);

	/* Install hooks. */
	raw_parser_hook = babelfishpg_tsql_raw_parser;

	check_or_set_default_typmod_hook = &pltsql_check_or_set_default_typmod;

	prev_pre_parse_analyze_hook = pre_parse_analyze_hook;
	pre_parse_analyze_hook = pltsql_pre_parse_analyze;

	prev_post_parse_analyze_hook = post_parse_analyze_hook;
	post_parse_analyze_hook = pltsql_post_parse_analyze;

	prev_pltsql_sequence_validate_increment_hook = pltsql_sequence_validate_increment_hook;
	pltsql_sequence_validate_increment_hook = pltsql_sequence_validate_increment;

	prev_pltsql_identity_datatype_hook = pltsql_identity_datatype_hook;
	pltsql_identity_datatype_hook = pltsql_identity_datatype_map;

	prev_pltsql_sequence_datatype_hook = pltsql_sequence_datatype_hook;
	pltsql_sequence_datatype_hook = pltsql_sequence_datatype_map;

	prev_plansource_complete_hook = plansource_complete_hook;
	plansource_complete_hook = pltsql_add_guc_plan;

	prev_plansource_revalidate_hook = plansource_revalidate_hook;
	plansource_revalidate_hook = pltsql_check_guc_plan;

	prev_planner_node_transformer_hook = planner_node_transformer_hook;
	planner_node_transformer_hook = pltsql_planner_node_transformer;

	eval_const_expressions_in_preprocess_hook = pltsql_simplify_const_expression;

	prev_pltsql_nextval_hook = pltsql_nextval_hook;
	pltsql_nextval_hook = pltsql_nextval_identity;

	prev_pltsql_resetcache_hook = pltsql_resetcache_hook;
	pltsql_resetcache_hook = pltsql_resetcache_identity;

	prev_pltsql_setval_hook = pltsql_setval_hook;
	pltsql_setval_hook = pltsql_setval_identity;

	suppress_string_truncation_error_hook = pltsql_suppress_string_truncation_error;
	prev_relname_lookup_hook = relname_lookup_hook;
	relname_lookup_hook = bbf_table_var_lookup;
	prev_ProcessUtility = ProcessUtility_hook;
	ProcessUtility_hook = bbf_ProcessUtility;
	check_lang_as_clause_hook = pltsql_function_as_checker;
	write_stored_proc_probin_hook = pltsql_function_probin_writer;
	make_fn_arguments_from_stored_proc_probin_hook = pltsql_function_probin_reader;
	truncate_identifier_hook = pltsql_truncate_identifier;
	cstr_to_name_hook = pltsql_cstr_to_name;
	tsql_has_pgstat_permissions_hook = tsql_has_pgstat_permissions;

	if (pltsql_enable_linked_servers)
	{
		prev_tsql_has_linked_srv_permissions_hook = tsql_has_linked_srv_permissions_hook;
		tsql_has_linked_srv_permissions_hook = tsql_has_linked_srv_permissions;
	}

	InstallExtendedHooks();

	prev_guc_push_old_value_hook = guc_push_old_value_hook;
	guc_push_old_value_hook = pltsql_guc_push_old_value;

	prev_validate_set_config_function_hook = validate_set_config_function_hook;
	validate_set_config_function_hook = pltsql_validate_set_config_function;

	prev_non_tsql_proc_entry_hook = non_tsql_proc_entry_hook;
	non_tsql_proc_entry_hook = pltsql_non_tsql_proc_entry;

	prev_get_func_language_oids_hook = get_func_language_oids_hook;
	get_func_language_oids_hook = get_func_language_oids;
	coalesce_typmod_hook = coalesce_typmod_hook_impl;

	check_pltsql_support_tsql_transactions_hook = pltsql_support_tsql_transactions;

	/*
	 * Batch query cache: attach to the shared memory created during server
	 * start (only when babelfishpg_tds.enable_antlr_batch_parse_cache is on).
	 */
	antlr_batch_parse_cache_shmem_startup();

	inited = true;
}

void
_PG_fini(void)
{
	/* Uninstall hooks */
	pre_parse_analyze_hook = prev_pre_parse_analyze_hook;
	post_parse_analyze_hook = prev_post_parse_analyze_hook;
	pltsql_sequence_validate_increment_hook = prev_pltsql_sequence_validate_increment_hook;
	pltsql_identity_datatype_hook = prev_pltsql_identity_datatype_hook;
	pltsql_sequence_datatype_hook = prev_pltsql_sequence_datatype_hook;
	plansource_complete_hook = prev_plansource_complete_hook;
	plansource_revalidate_hook = prev_plansource_revalidate_hook;
	planner_node_transformer_hook = prev_planner_node_transformer_hook;
	pltsql_nextval_hook = prev_pltsql_nextval_hook;
	pltsql_resetcache_hook = prev_pltsql_resetcache_hook;
	pltsql_setval_hook = prev_pltsql_setval_hook;
	relname_lookup_hook = prev_relname_lookup_hook;
	uninstall_object_access_hook_drop_relation();
	ProcessUtility_hook = prev_ProcessUtility;
	guc_push_old_value_hook = prev_guc_push_old_value_hook;
	validate_set_config_function_hook = prev_validate_set_config_function_hook;
	non_tsql_proc_entry_hook = prev_non_tsql_proc_entry_hook;
	get_func_language_oids_hook = prev_get_func_language_oids_hook;
	tsql_has_linked_srv_permissions_hook = prev_tsql_has_linked_srv_permissions_hook;

	UninstallExtendedHooks();
}

/*
 * Send error to client at batch end for failures
 * We use exec_state_call_stack to distinguish
 * top batch execution from sp_* execution.
 * Also, cleanup aborted transaction here.
 */

static void
terminate_batch(bool send_error, bool compile_error, int SPI_depth)
{
	bool		error_mapping_failed = false;
	int			rc;
	int 		current_spi_stack_depth;

	HOLD_INTERRUPTS();

	elog(DEBUG2, "TSQL TXN finish current batch, error : %d compilation error : %d", send_error, compile_error);

	/*
	 * Disconnect from SPI manager
	 * Also cleanup remnant SPI connections
	 * Ideally current depth should be same as 
	 * when caller was connecting to SPI Manager
	 */
	current_spi_stack_depth = SPI_get_depth();
	
	if (current_spi_stack_depth < SPI_depth)
		elog(FATAL, "SPI connection stack is inconsistent, spi stack depth" 
			 "expected count:%d, current count:%d",
			 SPI_depth, current_spi_stack_depth);
	
	if (current_spi_stack_depth > SPI_depth)
		elog(LOG, "SPI connection leak found, expected count:%d, current count:%d",
			 SPI_depth, current_spi_stack_depth);
		
	while (current_spi_stack_depth-- >= SPI_depth)
		if ((rc = SPI_finish_safe()) != SPI_OK_FINISH)
			elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));

	/*
	 * For background workers, MessageContext is not set up. 
	 * For Background worker errors are handled via PG_RE_THROW() since
	 * IS_TDS_CLIENT() will be false, bypassing TSQL transaction handling. Without the
	 * !AmBackgroundWorkerProcess check, attempting to use MessageContext in a background
	 * worker would cause a crash.
	 */
	if (send_error && !AmBackgroundWorkerProcess())
	{
		ErrorData  *edata;
		MemoryContext oldCtx = CurrentMemoryContext;

		MemoryContextSwitchTo(MessageContext);
		edata = CopyErrorData();
		MemoryContextSwitchTo(oldCtx);
		latest_pg_error_code = edata->sqlerrcode;
		if (!get_tsql_error_code(edata, &latest_error_code))
			error_mapping_failed = true;
		FreeErrorData(edata);
	}

	if (IS_TDS_CLIENT() && exec_state_call_stack == NULL)
	{
		elog(DEBUG3, "TSQL TXN finish command, PG procedures : %d rollback transaction : %d", pltsql_non_tsql_proc_entry_count, AbortCurTransaction);

		pltsql_non_tsql_proc_entry_count = 0;
		Assert(pltsql_sys_func_entry_count == 0);

		/*
		 * Clear stale INSERT EXEC context at the end of each top-level batch.
		 * This is a safety net to prevent context from leaking between batches.
		 */
		if (pltsql_insert_exec_active())
			pltsql_insert_exec_reset_all();

		if (pltsql_snapshot_portal != NULL)
		{
			/* Must be active portal, otherwise should not be installed */
			Assert(ActivePortal == pltsql_snapshot_portal);
			/* Clean pending snapshot from portal */
			if (pltsql_snapshot_portal->portalSnapshot != NULL && ActiveSnapshotSet())
			{
				/*
				 * Cleanup all snapshots, some might have been leaked during
				 * SPI execution
				 */
				while (ActiveSnapshotSet())
					PopActiveSnapshot();
				pltsql_snapshot_portal->portalSnapshot = NULL;
			}
			MarkPortalDone(pltsql_snapshot_portal);
			PortalDrop(pltsql_snapshot_portal, false);
			pltsql_snapshot_portal = NULL;
			ActivePortal = NULL;
		}

		if (compile_error && IsTransactionBlockActive())
		{
			if (error_mapping_failed ||
				is_txn_aborting_compilation_error(latest_error_code) ||
				(pltsql_xact_abort && is_xact_abort_txn_compilation_error(latest_error_code)))
				AbortCurTransaction = true;
		}

		if (AbortCurTransaction)
		{
			MemoryContext oldcontext = CurrentMemoryContext;

			pltsql_xact_cb(XACT_EVENT_ABORT, NULL);
			PLTsqlRollbackTransaction(NULL, NULL, false);
			CommitTransactionCommand();
			StartTransactionCommand();
			MemoryContextSwitchTo(oldcontext);

			AbortCurTransaction = false;

			if (!send_error)
			{
				RESUME_INTERRUPTS();
				ereport(ERROR,
						(errcode(ERRCODE_TRANSACTION_ROLLBACK),
						 errmsg("Uncommittable transaction is detected at the end of the batch. The transaction is rolled back.")));
			}
		}
		else if (send_error && !IsTransactionBlockActive())
		{
			/*
			 * In case of error without active transaction, cleanup active
			 * transaction state
			 */
			MemoryContext oldcontext = CurrentMemoryContext;

			AbortCurrentTransaction();
			StartTransactionCommand();
			MemoryContextSwitchTo(oldcontext);
		}
	}

	RESUME_INTERRUPTS();
	if (send_error)
	{
		PG_RE_THROW();
	}
}

void
static
pltsql_non_tsql_proc_entry(int proc_count, int sys_func_count)
{
	elog(DEBUG4, "TSQL TXN PG procedure entry PG count : %d SYS count : %d", proc_count, sys_func_count);

	pltsql_non_tsql_proc_entry_count += proc_count;
	pltsql_sys_func_entry_count += sys_func_count;
}

bool
pltsql_support_tsql_transactions(void)
{
	if (IS_TDS_CLIENT())
	{
		return (pltsql_non_tsql_proc_entry_count == 0 && pltsql_sys_func_entry_count == 0);
	}
	return false;
}

bool
pltsql_sys_function_pop(void)
{
	if (pltsql_sys_func_entry_count > 0)
	{
		pltsql_sys_func_entry_count = 0;
		if (pltsql_non_tsql_proc_entry_count == 0 && IS_TDS_CLIENT())
			return true;
	}
	return false;
}

/* ----------
 * pltsql_call_handler
 *
 * The PostgreSQL function manager and trigger manager
 * call this function for execution of PL/tsql procedures.
 * ----------
 */
PG_FUNCTION_INFO_V1(pltsql_call_handler);

Datum
pltsql_call_handler(PG_FUNCTION_ARGS)
{
	bool		nonatomic;
	PLtsql_function *func = NULL;
	PLtsql_execstate *save_cur_estate;
	Datum		retval;
	int			rc;
	int			save_nestlevel;
	int			scope_level;
	MemoryContext savedPortalCxt;
	bool		support_tsql_trans = pltsql_support_tsql_transactions();
	Oid			prev_procid = InvalidOid;
	int			save_pltsql_trigger_depth = pltsql_trigger_depth;
	int			saved_dialect = sql_dialect;
	int 		current_spi_stack_depth;
	bool 		send_error = false;
	char 		*saved_search_path = MemoryContextStrdup(TopMemoryContext, namespace_search_path);
	int16		saved_dbid = get_cur_db_id();

	nonatomic = support_tsql_trans ||
		(fcinfo->context &&
		 IsA(fcinfo->context, CallContext) &&
		 !castNode(CallContext, fcinfo->context)->atomic);

	/*
	 * Connect to SPI manager
	 */

	/*
	 * Override portal context with message context when portal context is
	 * NULL otherwise SPI connect will create procedure context as top context
	 * without any parent. Ideally should be done inside SPI connect but is it
	 * OK to modify SPI connect?
	 */
	savedPortalCxt = PortalContext;
	if (PortalContext == NULL)
		PortalContext = MessageContext;
	if ((rc = SPI_connect_ext(nonatomic ? SPI_OPT_NONATOMIC : 0)) != SPI_OK_CONNECT)
		elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));
	PortalContext = savedPortalCxt;

	create_queryEnv2(CacheMemoryContext, false);

	SPI_setCurrentInternalTxnMode(true);
	current_spi_stack_depth = SPI_get_depth();

	elog(DEBUG2, "TSQL TXN call handler, nonatomic : %d Tsql transaction support %d", nonatomic, support_tsql_trans);

	PG_TRY();
	{
		/*
		 * Set the dialect to tsql - we have to do that here because the fmgr
		 * has set the dialect to postgres. That happens when we are
		 * validating a PL/tsql program because the validator function is not
		 * written in PL/tsql, it's written in C.
		 */
		sql_dialect = SQL_DIALECT_TSQL;

		/* Find or compile the function */
		func = pltsql_compile(fcinfo, false);

		/* Must save and restore prior value of cur_estate */
		save_cur_estate = func->cur_estate;

		/* Mark the function as busy, so it can't be deleted from under us */
		func->use_count++;

		save_nestlevel = pltsql_new_guc_nest_level();
		scope_level = pltsql_new_scope_identity_nest_level();

		prev_procid = procid_var;
		PG_TRY(2);
		{
			set_procid(func->fn_oid);

			/* for cross db func/proc calls switch to that db */
			if (DbidIsValid(func->fn_dbid) && get_cur_db_id() != func->fn_dbid)
				set_cur_user_db_and_path(get_db_name(func->fn_dbid), false, CALLED_AS_TRIGGER(fcinfo));

			/*
			 * Determine if called as function or trigger and call appropriate
			 * subhandler
			 */
			if (CALLED_AS_TRIGGER(fcinfo))
			{
				if (!pltsql_recursive_triggers && save_cur_estate != NULL
					&& is_recursive_trigger(save_cur_estate))
				{
					retval = (Datum) 0;
				}
				else
				{
					pltsql_trigger_depth++;
					retval = PointerGetDatum(pltsql_exec_trigger(func,
																 (TriggerData *) fcinfo->context));
					pltsql_trigger_depth = save_pltsql_trigger_depth;
				}
			}
			else if (CALLED_AS_EVENT_TRIGGER(fcinfo))
			{
				pltsql_exec_event_trigger(func,
										  (EventTriggerData *) fcinfo->context);
				retval = (Datum) 0;
			}
			else
				retval = pltsql_exec_function(func, fcinfo, NULL, false);

			set_procid(prev_procid);
		}
		PG_CATCH(2);
		{
			set_procid(prev_procid);
			pltsql_trigger_depth = save_pltsql_trigger_depth;

			send_error = true;
		}
		PG_END_TRY(2);
		
		/* Decrement use-count, restore cur_estate, and propagate error */
		func->use_count--;

		func->cur_estate = save_cur_estate;

		pltsql_remove_current_query_env();
		pltsql_revert_guc(save_nestlevel);
		pltsql_revert_last_scope_identity(scope_level);

		/* reset db context must always be the last line in this block */
		if (get_cur_db_id() != saved_dbid)
			set_cur_user_db_and_path(get_db_name((saved_dbid)), false, CALLED_AS_TRIGGER(fcinfo));
		if (saved_search_path != NULL && strcmp(saved_search_path, namespace_search_path) != 0
			&& !IsAbortedTransactionBlockState())
		{
			pltsql_check_search_path = false;
			SetConfigOption("search_path", saved_search_path,
							PGC_SUSET, PGC_S_SESSION);
		}
		pfree(saved_search_path);
	}
	PG_FINALLY();
	{
		sql_dialect = saved_dialect;
		pltsql_check_search_path = true;

		/* If func is NULL then we have encountered a parser error. */
		if (!func)
			terminate_batch(true /* send_error */ , true /* compile_error */ , current_spi_stack_depth);

	}
	PG_END_TRY();

	terminate_batch(send_error /* send_error */ , false /* compile_error */ , current_spi_stack_depth);

	return retval;
}

/* ----------
 * pltsql_inline_handler
 *
 * Called by PostgreSQL to execute an anonymous code block
 * ----------
 */

Datum
pltsql_inline_handler(PG_FUNCTION_ARGS)
{
	InlineCodeBlock *codeblock = castNode(InlineCodeBlock, DatumGetPointer(PG_GETARG_DATUM(0)));
	InlineCodeBlockArgs *codeblock_args = NULL;
	PLtsql_function *func;
	FmgrInfo	flinfo;
	EState	   *simple_eval_estate;
	Datum		retval = 0;
	int			rc;
	int			saved_dialect = sql_dialect;
	int			nargs = PG_NARGS();
	int			i;
	int 		current_spi_stack_depth;
	MemoryContext savedPortalCxt;
	FunctionCallInfo fake_fcinfo = palloc0(SizeForFunctionCallInfo(nargs));
	bool		nonatomic;
	bool		support_tsql_trans = pltsql_support_tsql_transactions();

	/*
	 * FIXME: We leak sp_describe_first_result_set_inprogress if CREATE VIEW
	 * fails internally when executing sp_describe_first_result_set procedure.
	 * So we reset sp_describe_first_result_set_inprogress here to work around
	 * this.
	 */
	sp_describe_first_result_set_inprogress = false;

	Assert((nargs > 2 ? nargs - 2 : 0) <= PREPARE_STMT_MAX_ARGS);
	Assert(exec_state_call_stack != NULL || !AbortCurTransaction);

	/* TSQL transactions are always non atomic */
	nonatomic = support_tsql_trans || !codeblock->atomic;

	/* Set statement_timestamp() */
	SetCurrentStatementStartTimestamp();

	set_ps_display("active");
	pgstat_report_activity(STATE_RUNNING, codeblock->source_text);

	if (nargs > 1)
		codeblock_args = (InlineCodeBlockArgs *) DatumGetPointer(PG_GETARG_DATUM(1));

	sql_dialect = SQL_DIALECT_TSQL;

	/*
	 * Connect to SPI manager
	 */
	savedPortalCxt = PortalContext;
	if (PortalContext == NULL)
		PortalContext = MessageContext;
	if ((rc = SPI_connect_ext(nonatomic ? SPI_OPT_NONATOMIC : 0)) != SPI_OK_CONNECT)
		elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));
	PortalContext = savedPortalCxt;

	SPI_setCurrentInternalTxnMode(true);
	current_spi_stack_depth = SPI_get_depth();

	elog(DEBUG2, "TSQL TXN inline handler, nonatomic : %d Tsql transaction support %d", nonatomic, support_tsql_trans);

	PG_TRY();
	{
		if (OPTION_ENABLED(codeblock_args, EXEC_CACHED_PLAN))
		{
			func = find_cached_batch(codeblock_args->handle);
			if (!func)
				ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
								errmsg("Prepared statement not found: %d", codeblock_args->handle)));
			/* Mark the function as busy, just pro forma */
			func->use_count++;
		}
		else
		{
			/* Compile the anonymous code block */
			func = pltsql_compile_inline(codeblock->source_text, codeblock_args);

			/* Mark the function as busy, just pro forma */
			func->use_count++;

			apply_post_compile_actions(func, codeblock_args);

			if (OPTION_ENABLED(codeblock_args, NO_EXEC))
			{
				func->use_count--;

				/*
				 * Disconnect from SPI manager
				 */
				if ((rc = SPI_finish()) != SPI_OK_FINISH)
					elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));

				sql_dialect = saved_dialect;
				fcinfo->isnull = false;
				return (Datum) 0;
			}
		}
	}
	PG_CATCH();
	{
		terminate_batch(true /* send_error */ , true /* compile_error */ , current_spi_stack_depth);
		return retval;
	}
	PG_END_TRY();

	/*
	 * Set up a fake fcinfo with just enough info to satisfy
	 * pltsql_exec_function().  In particular note that this sets things up
	 * with no arguments passed.
	 */
	MemSet(fake_fcinfo, 0, SizeForFunctionCallInfo(nargs));
	MemSet(&flinfo, 0, sizeof(flinfo));
	fake_fcinfo->flinfo = &flinfo;
	flinfo.fn_oid = InvalidOid;
	flinfo.fn_mcxt = CurrentMemoryContext;
	fake_fcinfo->nargs = nargs > 2 ? nargs - 2 : 0;
	for (i = 0; i < fake_fcinfo->nargs; i++)
	{
		fake_fcinfo->args[i].value = PG_GETARG_DATUM(i + 2);
		fake_fcinfo->args[i].isnull = PG_ARGISNULL(i + 2);
	}

	/* Create a private EState for simple-expression execution */
	if (OPTION_ENABLED(codeblock_args, NO_FREE))
		simple_eval_estate = NULL;
	else
		simple_eval_estate = CreateExecutorState();

	/* And run the function */
	PG_TRY();
	{
		/*
		 * If the number of arguments supplied are not equal to what is
		 * expected then throw error.
		 */
		if (fake_fcinfo->nargs != func->fn_nargs)
			ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							errmsg("The parameterized query expects %d number of parameters, but %d were supplied", func->fn_nargs, fake_fcinfo->nargs)));

		retval = pltsql_exec_function(func, fake_fcinfo, simple_eval_estate, codeblock->atomic);
		fcinfo->isnull = false;
	}
	PG_CATCH();
	{
		/*
		 * We need to clean up what would otherwise be long-lived resources
		 * accumulated by the failed DO block, principally cached plans for
		 * statements (which can be flushed with pltsql_free_function_memory)
		 * and execution trees for simple expressions, which are in the
		 * private EState.
		 *
		 * Before releasing the private EState, we must clean up any
		 * simple_econtext_stack entries pointing into it. It is done inside
		 * pltsql_exec_function
		 */

		/* Function should now have no remaining use-counts ... */
		func->use_count--;
		Assert(func->use_count == 0);

		/* ... so we can free subsidiary storage */
		if (!OPTION_ENABLED(codeblock_args, NO_FREE))
		{
			/* Clean up the private EState */
			FreeExecutorState(simple_eval_estate);
			pltsql_free_function_memory(func);
		}
		sql_dialect = saved_dialect;

		terminate_batch(true /* send_error */ , false /* compile_error */ , current_spi_stack_depth);
		return retval;
	}
	PG_END_TRY();

	/* Function should now have no remaining use-counts ... */
	func->use_count--;
	Assert(func->use_count == 0);

	/* ... so we can free subsidiary storage */
	if (!OPTION_ENABLED(codeblock_args, NO_FREE))
	{
		FreeExecutorState(simple_eval_estate);
		pltsql_free_function_memory(func);
	}
	sql_dialect = saved_dialect;

	terminate_batch(false /* send_error */ , false /* compile_error */ , current_spi_stack_depth);

	return retval;
}

/* ----------
 * pltsql_validator
 *
 * This function attempts to validate a PL/tsql function at
 * CREATE FUNCTION time.
 * ----------
 */
PG_FUNCTION_INFO_V1(pltsql_validator);

Datum
pltsql_validator(PG_FUNCTION_ARGS)
{
	Oid			funcoid = PG_GETARG_OID(0);
	HeapTuple	tuple;
	Form_pg_proc proc;
	char		functyptype;
	int			numargs;
	Oid		   *argtypes;
	char	  **argnames;
	char	   *argmodes;
	bool		is_dml_trigger = false;
	bool		is_event_trigger = false;
	bool		has_table_var = false;
	char		prokind;
	int			i;

	/* Special handling is neede for Inline Table-Valued Functions */
	bool 		is_itvf;
	char		*prosrc = NULL;
	bool		is_mstvf = false;

	MemoryContext oldMemoryContext = CurrentMemoryContext;
	int			saved_dialect = sql_dialect;
	int 		save_sec_context;
	Oid 		save_userid;

	/* Get the new function's pg_proc entry */
	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcoid));
	if (!HeapTupleIsValid(tuple))
		elog(ERROR, "cache lookup failed for function %u", funcoid);
	proc = (Form_pg_proc) GETSTRUCT(tuple);

	GetUserIdAndSecContext(&save_userid, &save_sec_context);
	PG_TRY();
	{
		if (GetUserId() != proc->proowner && IS_TDS_CONN() &&
			has_privs_of_role(GetUserId(), get_db_ddladmin_oid(get_current_pltsql_db_name(), false)))
			SetUserIdAndSecContext(proc->proowner, save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

		if (!CheckFunctionValidatorAccess(fcinfo->flinfo->fn_oid, funcoid))
			PG_RETURN_VOID();
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
	}
	PG_END_TRY();

	prokind = proc->prokind;

	/* Disallow text, ntext, and image type result */
	if (!babelfish_dump_restore &&
		((*common_utility_plugin_ptr->is_tsql_text_datatype) (proc->prorettype) ||
		 (*common_utility_plugin_ptr->is_tsql_ntext_datatype) (proc->prorettype) ||
		 (*common_utility_plugin_ptr->is_tsql_image_datatype) (proc->prorettype)))
	{
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_FUNCTION_DEFINITION),
				 errmsg("PL/tsql functions cannot return type %s",
						format_type_be(proc->prorettype))));
	}

	functyptype = get_typtype(proc->prorettype);

	/* Disallow pseudotype result */
	/* except for TRIGGER, RECORD, VOID, or polymorphic */
	if (functyptype == TYPTYPE_PSEUDO)
	{
		/*
		 * we assume OPAQUE with no arguments means a trigger.
		 */
		if (proc->prorettype == TRIGGEROID)
			is_dml_trigger = true;
		else if (proc->prorettype == EVENT_TRIGGEROID)
			is_event_trigger = true;
		else if (proc->prorettype != RECORDOID &&
				 proc->prorettype != VOIDOID &&
				 !IsPolymorphicType(proc->prorettype))
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("PL/tsql functions cannot return type %s",
							format_type_be(proc->prorettype))));
	}

	/* Disallow pseudotypes in arguments (either IN or OUT) */
	/* except for RECORD and polymorphic */
	numargs = get_func_arg_info(tuple,
								&argtypes, &argnames, &argmodes);
	for (i = 0; i < numargs; i++)
	{
		if (get_typtype(argtypes[i]) == TYPTYPE_PSEUDO)
		{
			if (argtypes[i] != RECORDOID &&
				!IsPolymorphicType(argtypes[i]))
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("PL/tsql functions cannot accept type %s",
								format_type_be(argtypes[i]))));
		}
	}

	is_itvf = proc->prokind == PROKIND_FUNCTION && proc->proretset &&
		get_typtype(proc->prorettype) != TYPTYPE_COMPOSITE;

	PG_TRY();
	{
		/*
		 * Set the dialect to tsql - we have to do that here because the fmgr
		 * has set the dialect to postgres. That happens when we are
		 * validating a PL/tsql program because the validator function is not
		 * written in PL/tsql, it's written in C.
		 */
		sql_dialect = SQL_DIALECT_TSQL;

		/*
		 * Postpone body checks if !check_function_bodies, except for itvf
		 * which we always needs to test-compile to record the query.
		 */
		if (check_function_bodies || is_itvf)
		{
			LOCAL_FCINFO(fake_fcinfo, 0);
			FmgrInfo	flinfo;
			int			rc;
			TriggerData trigdata;
			EventTriggerData etrigdata;
			PLtsql_function *func;

			/*
			 * Connect to SPI manager (is this needed for compilation?)
			 */
			if ((rc = SPI_connect()) != SPI_OK_CONNECT)
				elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));

			/*
			 * Set up a fake fcinfo with just enough info to satisfy
			 * pltsql_compile().
			 */
			MemSet(fake_fcinfo, 0, SizeForFunctionCallInfo(0));
			MemSet(&flinfo, 0, sizeof(flinfo));
			fake_fcinfo->flinfo = &flinfo;
			flinfo.fn_oid = funcoid;
			flinfo.fn_mcxt = CurrentMemoryContext;
			if (is_dml_trigger)
			{
				MemSet(&trigdata, 0, sizeof(trigdata));
				trigdata.type = T_TriggerData;
				fake_fcinfo->context = (Node *) &trigdata;
			}
			else if (is_event_trigger)
			{
				MemSet(&etrigdata, 0, sizeof(etrigdata));
				etrigdata.type = T_EventTriggerData;
				fake_fcinfo->context = (Node *) &etrigdata;
			}

			/* Test-compile the function */
			if (is_itvf && !babelfish_dump_restore)
			{
				PLtsql_stmt_return_query *returnQueryStmt;

				/*
				 * For inline table-valued function, we need to record its
				 * query so that we can construct the column definition list.
				 */
				func = pltsql_compile(fake_fcinfo, true);
				returnQueryStmt = (PLtsql_stmt_return_query *) linitial(func->action->body);

				/*
				 * ITVF should contain 2 statements - RETURN QUERY and PUSH
				 * RESULT
				 */
				if (list_length(func->action->body) != 2 ||
					(returnQueryStmt && returnQueryStmt->cmd_type != PLTSQL_STMT_RETURN_QUERY))
					ereport(ERROR,
							(errcode(ERRCODE_RESTRICT_VIOLATION),
							 errmsg("Inline table-valued function must have a single RETURN SELECT statement")));

				prosrc = MemoryContextStrdup(oldMemoryContext, returnQueryStmt->query->itvf_query);
			}
			else
				func = pltsql_compile(fake_fcinfo, true);

			if(func && func->table_varnos)
			{
				is_mstvf = func->is_mstvf;
				/*
				 * if a function has tvp declared or as argument in the function
				 * or it is a TVF has_table_var will be true
				 */
				has_table_var = true;
			}

			/*
			 * Disconnect from SPI manager
			 */
			if ((rc = SPI_finish()) != SPI_OK_FINISH)
				elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));
		}

		ReleaseSysCache(tuple);

		/*
		 * If the function has TVP in its arguments or function body
		 * it should be declared as VOLATILE by default
		 * TVF are VOLATILE by default so we donot need to update tuple for it
		 */
		if(prokind == PROKIND_FUNCTION && (has_table_var && !is_itvf && !is_mstvf))
		{
			Relation rel;
			HeapTuple tup;
			HeapTuple oldtup;
			bool nulls[Natts_pg_proc];
			Datum values[Natts_pg_proc];
			bool replaces[Natts_pg_proc];
			TupleDesc tupDesc;
			char volatility = PROVOLATILE_VOLATILE;

			/* Existing atts in pg_proc entry - no need to replace */
			for (i = 0; i < Natts_pg_proc; ++i)
			{
				nulls[i] = false;
				values[i] = PointerGetDatum(NULL);
				replaces[i] = false;
			}

			rel = table_open(ProcedureRelationId, RowExclusiveLock);
			tupDesc = RelationGetDescr(rel);
			oldtup = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcoid));

			values[Anum_pg_proc_provolatile - 1] = CharGetDatum(volatility);
			replaces[Anum_pg_proc_provolatile - 1] = true;

			tup = heap_modify_tuple(oldtup, tupDesc, values, nulls, replaces);
			CatalogTupleUpdate(rel, &tup->t_self, tup);

			ReleaseSysCache(oldtup);

			heap_freetuple(tup);
			table_close(rel, RowExclusiveLock);
		}

		/*
		 * For inline table-valued function, we need to construct the column
		 * definition list by planning the query in the function, and
		 * modifying the pg_proc entry for this function.
		 */
		if (is_itvf && !babelfish_dump_restore)
		{
			SPIPlanPtr	spi_plan;
			int			spi_rc;
			Relation	rel;
			HeapTuple	tup;
			HeapTuple	oldtup;
			bool		nulls[Natts_pg_proc];
			Datum		values[Natts_pg_proc];
			bool		replaces[Natts_pg_proc];
			TupleDesc	tupDesc;
			ArrayType  *allParameterTypesPointer;
			ArrayType  *parameterModesPointer;
			ArrayType  *parameterNamesPointer;
			Datum	   *allTypesNew;
			Datum	   *paramModesNew;
			Datum	   *paramNamesNew;
			int			parameterCountNew;
			List	   *plansources;
			CachedPlanSource *plansource;
			Query	   *query;
			TupleDesc	tupdesc;
			int			targetListLength;
			ListCell   *lc;
			MemoryContext SPIMemoryContext;
			Oid			rettypeNew = InvalidOid;
			int			numresjunks = 0;

			if ((spi_rc = SPI_connect()) != SPI_OK_CONNECT)
				elog(ERROR, "SPI_connect() failed in pltsql_validator with return code %d", spi_rc);

			spi_plan = SPI_prepare(prosrc, numargs, argtypes);
			if (spi_plan == NULL)
				elog(WARNING, "SPI_prepare_params failed for \"%s\": %s",
					 prosrc, SPI_result_code_string(SPI_result));

			plansources = SPI_plan_get_plan_sources(spi_plan);
			Assert(list_length(plansources) == 1);
			plansource = (CachedPlanSource *) linitial(plansources);
			Assert(list_length(plansource->query_list) == 1);
			query = (Query *) linitial(plansource->query_list);
			tupdesc = ExecCleanTypeFromTL(query->targetList);
			targetListLength = list_length(query->targetList);

			/* Existing atts in pg_proc entry - no need to replace */
			for (i = 0; i < Natts_pg_proc; ++i)
			{
				nulls[i] = false;
				values[i] = PointerGetDatum(NULL);
				replaces[i] = false;
			}

			rel = table_open(ProcedureRelationId, RowExclusiveLock);
			tupDesc = RelationGetDescr(rel);
			oldtup = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcoid));

			parameterCountNew = numargs + targetListLength;
			SPIMemoryContext = MemoryContextSwitchTo(oldMemoryContext);
			allTypesNew = (Datum *) palloc(parameterCountNew * sizeof(Datum));
			paramModesNew = (Datum *) palloc(parameterCountNew * sizeof(Datum));
			paramNamesNew = (Datum *) palloc(parameterCountNew * sizeof(Datum));

			/* Copy existing args into the array */
			for (i = 0; i < numargs; ++i)
			{
				allTypesNew[i] = ObjectIdGetDatum(argtypes[i]);
				paramModesNew[i] = argmodes ? CharGetDatum(argmodes[i]) : CharGetDatum(PROARGMODE_IN);
				paramNamesNew[i] = argnames ? CStringGetTextDatum(argnames[i]) : PointerGetDatum(NULL);
			}

			/* Copy new table args into the array */
			i = 0;
			foreach(lc, query->targetList)
			{
				TargetEntry *te = (TargetEntry *) lfirst(lc);
				int			new_i;
				Oid			new_type;
				ListCell   *prev_lc;

				/*
				 * If resjunk is true then the column is a working column and
				 * should be removed from the final output of the query,
				 * according to the definition of TargetEntry.
				 */
				if (te->resjunk)
				{
					numresjunks += 1;
					continue;
				}

				if (!te->resname || strcmp(te->resname, "?column?") == 0)
				{
					pfree(prosrc);
					pfree(allTypesNew);
					pfree(paramModesNew);
					pfree(paramNamesNew);
					elog(ERROR,
						 "CREATE FUNCTION failed because a column name is not specified for column %d",
						 i + 1);
				}

				foreach(prev_lc, query->targetList)
				{
					TargetEntry *prev_te = (TargetEntry *) lfirst(prev_lc);
					char	   *te_name;
					char	   *prev_name;

					if (prev_te == te)
						break;

					if (prev_te->resjunk)
						continue;

					/*
					 * BABEL-5975: compare on the full original names (and
					 * report them) so duplicate long column names are detected
					 * and messaged in the identifier the user actually wrote,
					 * not the MD5-truncated form.
					 */
					te_name = te->resorigname ? te->resorigname : te->resname;
					prev_name = prev_te->resorigname ? prev_te->resorigname : prev_te->resname;

					if (strcmp(prev_name, te_name) == 0)
						ereport(ERROR,
								(errcode(ERRCODE_INVALID_FUNCTION_DEFINITION),
								 errmsg("parameter name \"%s\" used more than once",
										te_name)));
				}

				new_i = i + numargs;
				new_type = SPI_gettypeid(tupdesc, te->resno);

				/*
				 * Record the type in case we need to change the function
				 * return type to it later
				 */
				rettypeNew = new_type;

				allTypesNew[new_i] = ObjectIdGetDatum(new_type);
				paramModesNew[new_i] = CharGetDatum(PROARGMODE_TABLE);
				/*
				 * BABEL-5975: prefer the full original name for the return
				 * column. For a long (> NAMEDATALEN) column name, te->resname
				 * holds the MD5-truncated form while te->resorigname (set by
				 * post_transform_target_entry_hook when the body SELECT was
				 * parsed above) holds the full identifier. proargnames is a
				 * text[] (not NameData), so it can carry the full name, which
				 * is what the caller sees when selecting from the inline TVF.
				 */
				paramNamesNew[new_i] = CStringGetTextDatum(te->resorigname ? te->resorigname : te->resname);
				++i;
			}
			MemoryContextSwitchTo(SPIMemoryContext);

			if ((spi_rc = SPI_finish()) != SPI_OK_FINISH)
				elog(ERROR, "SPI_finish() failed in pltsql_validator with return code %d", spi_rc);

			/*
			 * For table functions whose return table only has one column,
			 * Postgres considers them as scalar functions. So, we need to
			 * update the function's return type to be the type of that
			 * column, instead of RECORD.
			 */
			if (i == 1)
			{
				values[Anum_pg_proc_prorettype - 1] = ObjectIdGetDatum(rettypeNew);
				replaces[Anum_pg_proc_prorettype - 1] = true;
			}

			parameterCountNew -= numresjunks;
			allParameterTypesPointer = construct_array(allTypesNew, parameterCountNew, OIDOID,
													   sizeof(Oid), true, 'i');
			parameterModesPointer = construct_array(paramModesNew, parameterCountNew, CHAROID,
													1, true, 'c');
			parameterNamesPointer = construct_array(paramNamesNew, parameterCountNew, TEXTOID,
													-1, false, 'i');

			values[Anum_pg_proc_proallargtypes - 1] = PointerGetDatum(allParameterTypesPointer);
			values[Anum_pg_proc_proargmodes - 1] = PointerGetDatum(parameterModesPointer);
			values[Anum_pg_proc_proargnames - 1] = PointerGetDatum(parameterNamesPointer);
			replaces[Anum_pg_proc_proallargtypes - 1] = true;
			replaces[Anum_pg_proc_proargmodes - 1] = true;
			replaces[Anum_pg_proc_proargnames - 1] = true;

			tup = heap_modify_tuple(oldtup, tupDesc, values, nulls, replaces);
			CatalogTupleUpdate(rel, &tup->t_self, tup);

			ReleaseSysCache(oldtup);

			heap_freetuple(tup);
			table_close(rel, RowExclusiveLock);

			pfree(prosrc);
			pfree(allTypesNew);
			pfree(paramModesNew);
			pfree(paramNamesNew);
		}
	}
	PG_FINALLY();
	{
		sql_dialect = saved_dialect;
	}
	PG_END_TRY();

	PG_RETURN_VOID();
}

/*
 * Returns the OID of the handler proc, and, if defined, the OID of the
 * validator for the given language
 */

static void
get_language_procs(const char *langname, Oid *compiler, Oid *validator)
{
	HeapTuple	langTup = SearchSysCache1(LANGNAME, PointerGetDatum(langname));

	if (HeapTupleIsValid(langTup))
	{
		Form_pg_language langStruct = (Form_pg_language) GETSTRUCT(langTup);

		*compiler = langStruct->oid;
		*validator = langStruct->lanvalidator;

		ReleaseSysCache(langTup);
	}
	else
	{
		*compiler = InvalidOid;
		*validator = InvalidOid;
	}
}

/*
 * Engine hook to get OID for language handler and validator for
 * TSQL language
 */
static void
get_func_language_oids(Oid *lang_handler, Oid *lang_validator)
{
	if (lang_handler_oid == InvalidOid || lang_validator_oid == InvalidOid)
	{
		get_language_procs("pltsql", &lang_handler_oid, &lang_validator_oid);
	}
	*lang_handler = lang_handler_oid;
	*lang_validator = lang_validator_oid;
}

/*
 * Map custom PLTSQL datatype OIDs to built-in PG sequence types based on the
 * schema name and type name. This is to ensure we map the correct DOMAIN type.
 * Return InvalidOid if there is no match.
 */
static Oid
pltsql_seq_type_map(Oid typid)
{
	HeapTuple	tp;
	Form_pg_type typtup;
	char	   *typname;
	char	   *nspname;

	tp = SearchSysCache1(TYPEOID, ObjectIdGetDatum(typid));
	if (!HeapTupleIsValid(tp))
		elog(ERROR, "cache lookup failed for type %u", typid);
	typtup = (Form_pg_type) GETSTRUCT(tp);
	typname = NameStr(typtup->typname);

	nspname = get_namespace_name(typtup->typnamespace);
	if (!nspname)
		elog(ERROR, "cache lookup failed for namespace %u",
			 typtup->typnamespace);

	ReleaseSysCache(tp);

	if (strcmp(nspname, "sys") != 0)
		return InvalidOid;

	/* Sequences do not support tinyint so we map it to smallint */
	if (strcmp(typname, "smallint") == 0 ||
		strcmp(typname, "tinyint") == 0)
		return INT2OID;
	else if (strcmp(typname, "int") == 0)
		return INT4OID;
	else if (strcmp(typname, "bigint") == 0)
		return INT8OID;
	else
		return InvalidOid;
}

/*
 * 	canCommitTransaction
 *
 *	This returns true if transaction can be committed
 *
 *	TODO: Implementation
 */
bool
canCommitTransaction(void)
{
	return (AbortCurTransaction == false);
}

static void
pltsql_guc_push_old_value(struct config_generic *gconf, GucAction action)
{
	GucStack   *stack;

	/* If we're not inside a nest level, do nothing */
	if (PltsqlGUCNestLevel == 0)
		return;

	/* Do we already have a stack entry of the current nest level? */
	stack = gconf->session_stack;
	if (stack && stack->nest_level >= PltsqlGUCNestLevel)
	{
		/* Yes, so adjust its state if necessary */
		Assert(stack->nest_level == PltsqlGUCNestLevel);
		switch (action)
		{
			case GUC_ACTION_SET:
				stack->state = GUC_SET;
				break;
			case GUC_ACTION_SAVE:
				stack->state = GUC_SAVE;
				break;
			default:
				ereport(ERROR,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("Set action not supported")));
		}
		return;
	}

	/*
	 * Push a new stack entry
	 *
	 */
	stack = (GucStack *) MemoryContextAllocZero(TopMemoryContext,
												sizeof(GucStack));

	stack->prev = gconf->session_stack;
	stack->nest_level = PltsqlGUCNestLevel;
	switch (action)
	{
		case GUC_ACTION_SET:
			stack->state = GUC_SET;
			break;
		case GUC_ACTION_SAVE:
			stack->state = GUC_SAVE;
			break;
		default:
			Assert(false);
	}
	stack->source = gconf->source;
	stack->scontext = gconf->scontext;
	guc_set_stack_value(gconf, &stack->prior);

	if (gconf->session_stack == NULL)
		slist_push_head(&guc_stack_list, &gconf->stack_link);
	gconf->session_stack = stack;
}

int
pltsql_new_guc_nest_level(void)
{
	return ++PltsqlGUCNestLevel;
}

void
pltsql_revert_guc(int nest_level)
{
	slist_mutable_iter iter;

	Assert(nest_level > 0 && nest_level == PltsqlGUCNestLevel);

	slist_foreach_modify(iter, &guc_stack_list)
	{
		struct config_generic *gconf = slist_container(struct config_generic,
													   stack_link, iter.cur);
		GucStack   *stack = gconf->session_stack;

		if (stack != NULL && stack->nest_level == nest_level)
		{
			GucStack   *prev = stack->prev;

			/* Perform appropriate restoration of the stacked value */
			config_var_value newvalue = stack->prior;
			GucSource	newsource = stack->source;
			GucContext	newscontext = stack->scontext;

			switch (gconf->vartype)
			{
				case PGC_BOOL:
					{
						struct config_bool *conf = (struct config_bool *) gconf;
						bool		newval = newvalue.val.boolval;
						void	   *newextra = newvalue.extra;

						if (*conf->variable != newval || conf->gen.extra != newextra)
						{
							if (conf->assign_hook)
								conf->assign_hook(newval, newextra);
							*conf->variable = newval;
							guc_set_extra_field(&conf->gen, &conf->gen.extra, newextra);
						}
						break;
					}
				case PGC_INT:
					{
						struct config_int *conf = (struct config_int *) gconf;
						int			newval = newvalue.val.intval;
						void	   *newextra = newvalue.extra;

						if (*conf->variable != newval || conf->gen.extra != newextra)
						{
							if (conf->assign_hook)
								conf->assign_hook(newval, newextra);
							*conf->variable = newval;
							guc_set_extra_field(&conf->gen, &conf->gen.extra, newextra);
						}
						break;
					}
				case PGC_REAL:
					{
						struct config_real *conf = (struct config_real *) gconf;
						double		newval = newvalue.val.realval;
						void	   *newextra = newvalue.extra;

						if (*conf->variable != newval || conf->gen.extra != newextra)
						{
							if (conf->assign_hook)
								conf->assign_hook(newval, newextra);
							*conf->variable = newval;
							guc_set_extra_field(&conf->gen, &conf->gen.extra, newextra);
						}
						break;
					}
				case PGC_STRING:
					{
						struct config_string *conf = (struct config_string *) gconf;
						char	   *newval = newvalue.val.stringval;
						void	   *newextra = newvalue.extra;

						/* Special case for identity_insert */
						if (strcmp(gconf->name, "babelfishpg_tsql.identity_insert") == 0)
						{
							tsql_identity_insert = (tsql_identity_insert_fields)
							{
								false, InvalidOid, InvalidOid
							};
						}

						if (*conf->variable != newval || conf->gen.extra != newextra)
						{
							if (conf->assign_hook)
								conf->assign_hook(newval, newextra);
							guc_set_string_field(conf, conf->variable, newval);
							guc_set_extra_field(&conf->gen, &conf->gen.extra, newextra);
						}

						/*
						 * Release stacked values if not used anymore. We
						 * could use discard_stack_value() here, but since we
						 * have type-specific code anyway, might as well
						 * inline it.
						 */
						guc_set_string_field(conf, &stack->prior.val.stringval, NULL);
						guc_set_string_field(conf, &stack->masked.val.stringval, NULL);
						break;
					}
				case PGC_ENUM:
					{
						struct config_enum *conf = (struct config_enum *) gconf;
						int			newval = newvalue.val.enumval;
						void	   *newextra = newvalue.extra;

						if (*conf->variable != newval || conf->gen.extra != newextra)
						{
							if (conf->assign_hook)
								conf->assign_hook(newval, newextra);
							*conf->variable = newval;
							guc_set_extra_field(&conf->gen, &conf->gen.extra, newextra);
						}
						break;
					}
			}

			/*
			 * Release stacked extra values if not used anymore.
			 */
			guc_set_extra_field(gconf, &(stack->prior.extra), NULL);
			guc_set_extra_field(gconf, &(stack->masked.extra), NULL);

			/* And restore source information */
			babelfish_set_guc_source(gconf, newsource);
			gconf->scontext = newscontext;

			/* Finish popping the state stack */
			gconf->session_stack = prev;

			if (prev == NULL)
				slist_delete_current(&iter);
			pfree(stack);
		}						/* end of stack-popping loop */
	}

	/* Update nesting level */
	PltsqlGUCNestLevel = nest_level - 1;
}

static char *
get_oid_type_string(int type_oid)
{
	char *type_string = NULL;
	if ((*common_utility_plugin_ptr->is_tsql_decimal_datatype) (type_oid))
	{
		type_string = "decimal";
		return type_string;
	}

	switch(type_oid)
	{
		case INT2OID:
			type_string = "pg_catalog.int2";
			break;
		case INT4OID:
			type_string = "pg_catalog.int4";
			break;
		case INT8OID:
			type_string = "pg_catalog.int8";
			break;
		case NUMERICOID:
			type_string = "pg_catalog.numeric";
			break;
		default:
			ereport(ERROR, (errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				errmsg("A user-defined data type for an IDENTITY column is not currently supported")));
			break;
	}
	return type_string;
}

static int64
get_identity_into_args(Node *node)
{
	int64 val = 0;
	Const *con = NULL;
	FuncExpr *fxpr = NULL;
	OpExpr *opxpr = NULL;
	Node *n = NULL;

	switch (nodeTag(node))
	{
		case T_Const:
			con = (Const *)node;
			val = (int64)DatumGetInt64(con->constvalue);
			break;
		case T_FuncExpr:
			fxpr = (FuncExpr *)node;
			if ((fxpr->args)->length != 1)
				ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("syntax error near 'identity'")));
			n = (Node *)list_nth(fxpr->args, 0);
			val = get_identity_into_args(n);
			break;
		case T_OpExpr:
			opxpr = (OpExpr *)node;
			if ((opxpr->args)->length != 1)
				ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("syntax error near 'identity'")));
			n = (Node *)list_nth(opxpr->args, 0);
			val = get_identity_into_args(n);
			break;
		default:
			ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("syntax error near 'identity'")));
			break;
		}
	return val;
}

static List *
transformSelectIntoStmt(CreateTableAsStmt *stmt)
{
	List *result;
	ListCell *elements;
	AlterTableStmt *altstmt;
	IntoClause *into;
	Node *n;

	n = stmt->query;
	into = stmt->into;
	result = NIL;
	altstmt = NULL;

	if (n && n->type == T_Query)
	{
		Query *q = (Query *)n;
		bool seen_identity = false;
		bool ordinality_changed = false;
		AttrNumber current_resno = 0;
		Index identity_ressortgroupref = 0;
		List *modifiedTargetList = NIL;

		/*
		 * currently we only carry over identity and nullability for
		 * simple query with a single relation in from expression
		 */
		bool persist_identity_and_nullability = false;

		/*
		 * In T-SQL, identity property of column in destination
		 * table is not persisted if the SELECT ... INTO statement
		 * does not contain a single base relation
		 */
		if (q->jointree && q->jointree->fromlist != NIL && list_length(q->jointree->fromlist) == 1)
		{
			RangeTblRef		*rtr = linitial(q->jointree->fromlist);
			if (IsA(rtr, RangeTblRef))
			{
				RangeTblEntry	*rte = rt_fetch(rtr->rtindex, q->rtable);
				if (rte->rtekind == RTE_RELATION && rte->relkind == RELKIND_RELATION)
					persist_identity_and_nullability = true;
			}
		}

		altstmt = makeNode(AlterTableStmt);
		altstmt->relation = into->rel;
		altstmt->objtype = OBJECT_TABLE;
		altstmt->cmds = NIL;

		foreach (elements, q->targetList)
		{
			TargetEntry *tle = (TargetEntry *)lfirst(elements);
			if(tle->resname != NULL && !tle->resjunk)
				tle->resname = downcase_identifier(tle->resname, strlen(tle->resname), false, false);

			if (tle->expr && IsA(tle->expr, FuncExpr) && strcasecmp(get_func_name(((FuncExpr *)(tle->expr))->funcid), "identity_into_bigint") == 0)
			{
				FuncExpr *funcexpr;
				List *seqoptions = NIL;
				ListCell *arg;
				int typeoid = 0;

				TypeName *typename = NULL;
				int64 seedvalue = 0, incrementvalue = 0;
				int argnum;
				AlterTableCmd *lcmd;
				ColumnDef *def;
				Constraint *constraint;

				if (seen_identity)
					ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR),
									errmsg("Attempting to add multiple identity columns to table \"%s\" using the SELECT INTO statement.", into->rel->relname)));

				if (tle->resname == NULL)
					ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("Incorrect syntax near the keyword 'INTO'")));

				funcexpr = (FuncExpr *)tle->expr;
				argnum = 0;
				foreach (arg, funcexpr->args)
				{
					Node *farg_node = (Node *)lfirst(arg);
					argnum++;
					switch (argnum)
					{
					case 1:
						typeoid = get_identity_into_args(farg_node);
						typename = typeStringToTypeName(get_oid_type_string(typeoid), NULL);
						break;
					case 2:
						seedvalue = get_identity_into_args(farg_node);
						seqoptions = lappend(seqoptions, makeDefElem("start", (Node *)makeFloat(psprintf(INT64_FORMAT, seedvalue)), -1));
						break;
					case 3:
						incrementvalue = get_identity_into_args(farg_node);
						seqoptions = lappend(seqoptions, makeDefElem("increment", (Node *)makeFloat(psprintf(INT64_FORMAT, incrementvalue)), -1));
						if (incrementvalue > 0)
						{
							seqoptions = lappend(seqoptions, makeDefElem("minvalue", (Node *)makeFloat(psprintf(INT64_FORMAT, seedvalue)), -1));
						}
						else
						{
							seqoptions = lappend(seqoptions, makeDefElem("maxvalue", (Node *)makeFloat(psprintf(INT64_FORMAT, seedvalue)), -1));
						}
						break;
					}
				}

				seen_identity = true;
				ordinality_changed = true;
				identity_ressortgroupref = tle->ressortgroupref; /** Save this Index to modify sortClause and distinctClause*/

				/** Add alter table add identity node after Select Into statement */
				constraint = makeNode(Constraint);
				constraint->contype = CONSTR_IDENTITY;
				constraint->generated_when = ATTRIBUTE_IDENTITY_ALWAYS;
				constraint->options = seqoptions;
				constraint->location = -1;

				def = makeNode(ColumnDef);
				def->colname = tle->resname;
				def->typeName = typename;
				def->identity = ATTRIBUTE_IDENTITY_ALWAYS;
				def->is_not_null = true;
				def->constraints = lappend(def->constraints, constraint);
				def->location = -1;

				lcmd = makeNode(AlterTableCmd);
				lcmd->subtype = AT_AddColumn;
				lcmd->missing_ok = false;
				lcmd->def = (Node *)def;
				altstmt->cmds = lappend(altstmt->cmds, lcmd);
			}
			else if (persist_identity_and_nullability && tle->expr && IsA(tle->expr, Var) && OidIsValid(tle->resorigtbl))
			{
				HeapTuple	attrtup = SearchSysCacheAttNum(tle->resorigtbl, tle->resorigcol);
				/* set to false if same column appears twice in select list */
				bool     	persists_identity = true;

				if (HeapTupleIsValid(attrtup))
				{
					AlterTableCmd *lcmd;
					Form_pg_attribute attrStruct = (Form_pg_attribute) GETSTRUCT(attrtup);

					if (attrStruct->attnotnull)
					{
						/*
						 * Add ALTER TABLE ... ALTER COLUMN ... SET NOT NULL
						 * after SELECT INTO statement
						 */
						lcmd = makeNode(AlterTableCmd);
						lcmd->subtype = AT_SetNotNull;
						lcmd->name = tle->resname;
						altstmt->cmds = lappend(altstmt->cmds, lcmd);
					}

					if (attrStruct->attidentity)
					{
						ListCell *lc;

						/*
						 * Validate that this column does not appear again in the target list
						 * For cases like SELECT id, id INTO new_table FROM source_table; and
						 * id is an identity column, we do not want to throw an error for
						 * multiple identity instead silently skip persisting the identity property
						 */
						foreach (lc, q->targetList)
						{
							TargetEntry *tle_inner_loop = (TargetEntry *)lfirst(lc);
							if (tle_inner_loop->resno != tle->resno && tle_inner_loop->expr && IsA(tle_inner_loop->expr, Var) &&
							    tle_inner_loop->resorigtbl == tle->resorigtbl && tle_inner_loop->resorigcol == tle->resorigcol)
								persists_identity = false;
						}
					}
					if (attrStruct->attidentity && persists_identity)
					{
						Constraint *constraint;

						/* Identity function already seen in target list */
						if (seen_identity)
							ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR),
									errmsg("Attempting to add multiple identity columns to table \"%s\" using the SELECT INTO statement.", into->rel->relname)));

						seen_identity = true;

						constraint = makeNode(Constraint);
						constraint->contype = CONSTR_IDENTITY;
						constraint->generated_when = attrStruct->attidentity;
						constraint->options = sequence_options(get_table_identity(tle->resorigtbl));
						constraint->location = -1;

						/*
						 * Add ALTER TABLE ... ALTER COLUMN ... after SELECT INTO
						 * statement where the column is made an IDENTITY column
						 */
						lcmd = makeNode(AlterTableCmd);
						lcmd->subtype = AT_AddIdentity;
						lcmd->name = tle->resname;
						lcmd->def = (Node *) constraint;
						altstmt->cmds = lappend(altstmt->cmds, lcmd);
					}

					current_resno += 1;
					tle->resno = current_resno;
					modifiedTargetList = lappend(modifiedTargetList, tle);

					ReleaseSysCache(attrtup);
				}
			}
			else
			{
				current_resno += 1;
				tle->resno = current_resno;
				modifiedTargetList = lappend(modifiedTargetList, tle);
			}
		}
		q->targetList = modifiedTargetList;

		if (ordinality_changed)
		{
			if (q->sortClause)
			{
				List *modifiedSortClause = NIL;
				ListCell *olitem;
				foreach (olitem, q->sortClause)
				{
					Node *sortnode = (Node *)lfirst(olitem);
					if (IsA(sortnode, SortGroupClause))
					{
						SortGroupClause *sortcl = (SortGroupClause *)sortnode;
						if (sortcl->tleSortGroupRef != identity_ressortgroupref)
							modifiedSortClause = lappend(modifiedSortClause, sortcl);
					}
				}
				q->sortClause = modifiedSortClause;
			}

			if (q->distinctClause && list_length(q->distinctClause) > (identity_ressortgroupref - 1))
				q->distinctClause = list_delete_nth_cell(q->distinctClause, identity_ressortgroupref - 1);
		}
	}

	result = lappend(result, stmt);
	if (altstmt && list_length(altstmt->cmds) > 0)
		result = lappend(result, altstmt);

	return result;
}

/*
 * store_select_into_original_names
 *
 * Persist the original (pre-truncation, original-case) identifiers for a
 * SELECT INTO target so long/mixed-case names survive T-SQL metadata lookups:
 *   - the table's original name is stored in the bbf_original_rel_name
 *     reloption (extracted from the query text at the target relation's
 *     location), and
 *   - each column's original name is stored in the bbf_original_name attoption
 *     (recovered from the SELECT targetlist's resorigname, which survives
 *     transformSelectIntoStmt since that only lowercases resname).
 *
 * This mirrors what CREATE VIEW does (store_view_original_name /
 * store_view_column_original_names); it is best-effort and only runs in the
 * T-SQL dialect outside dump/restore.
 *
 * The options are stored as the table's owner: a user with only CREATE on the
 * schema can run SELECT INTO, but the new table is owned by the schema owner.
 */
static void
store_select_into_original_names(CreateTableAsStmt *ctas, const char *queryString,
								 Oid relid)
{
	Node	   *ctas_query;
	Query	   *query;
	ListCell   *lc;
	List	   *cmds = NIL;

	if (sql_dialect != SQL_DIALECT_TSQL || !OidIsValid(relid))
		return;

	/* Store the original table name (reloption), skipped during dump/restore. */
	if (!babelfish_dump_restore && queryString &&
		ctas->into && ctas->into->rel && ctas->into->rel->location >= 0 &&
		(size_t) ctas->into->rel->location < strlen(queryString))
	{
		char	   *original_name = extract_multipart_identifier_name(queryString + ctas->into->rel->location);

		if (original_name &&
			strcmp(ctas->into->rel->relname, original_name) != 0)
		{
			AlterTableCmd *cmd = build_set_option_cmd(AT_SetRelOptions,
													  ATTOPTION_BBF_ORIGINAL_TABLE_NAME,
													  original_name);
			exec_bbf_original_name_stamp(relid, list_make1(cmd));
			CommandCounterIncrement();
		}
		if (original_name)
			pfree(original_name);
	}

	/*
	 * Store the original column names (attoptions). resorigname survives
	 * transformSelectIntoStmt (which only lowercases resname), so we read it
	 * directly from the targetlist and compare against resname (the lowercased
	 * attname).
	 */
	ctas_query = ctas->query;
	if (!ctas_query || !IsA(ctas_query, Query))
		return;
	query = (Query *) ctas_query;

	foreach(lc, query->targetList)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);

		if (tle->resjunk)
			continue;

		if (tle->resorigname && tle->resname &&
			strcmp(tle->resname, tle->resorigname) != 0)
		{
			AlterTableCmd *cmd = build_set_option_cmd(AT_SetOptions,
													  ATTOPTION_BBF_ORIGINAL_NAME,
													  tle->resorigname);
			cmd->name = pstrdup(tle->resname);
			cmds = lappend(cmds, cmd);
		}
	}

	if (cmds != NIL)
	{
		exec_bbf_original_name_stamp(relid, cmds);
		CommandCounterIncrement();
	}
}

void pltsql_bbfSelectIntoUtility(ParseState *pstate, PlannedStmt *pstmt, const char *queryString, QueryEnvironment *queryEnv,
								 ParamListInfo params, QueryCompletion *qc, ObjectAddress *address)
{

	Node *parsetree = pstmt->utilityStmt;
	List *stmts;
	stmts = transformSelectIntoStmt((CreateTableAsStmt *)parsetree);
	while (stmts != NIL)
	{
		Node *stmt = (Node *)linitial(stmts);
		stmts = list_delete_first(stmts);
		if (IsA(stmt, CreateTableAsStmt))
		{
			*address = ExecCreateTableAs(pstate, (CreateTableAsStmt *)parsetree, params, queryEnv, qc);
		}
		else
		{
			PlannedStmt *wrapper;
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = pstmt->stmt_location;
			wrapper->stmt_len = pstmt->stmt_len;

			ProcessUtility(wrapper, queryString, false, PROCESS_UTILITY_SUBCOMMAND, params, NULL, None_Receiver, NULL);
		}

		CommandCounterIncrement();
	}

	reseed_identity_post_select_into(address->objectId);

	/* Persist original (long/mixed-case) table and column identifiers. */
	store_select_into_original_names((CreateTableAsStmt *) parsetree, queryString,
									 address->objectId);
}

void
set_current_query_is_create_tbl_check_constraint(Node *expr)
{
	CreateStmt *stmt = (CreateStmt *) expr;
	ListCell   *elements;

	foreach(elements, stmt->tableElts)
	{
		Node	   *element = lfirst(elements);

		if (nodeTag(element) == T_Constraint)
		{
			Constraint *c = (Constraint *) element;

			if (c->contype == CONSTR_CHECK)
			{
				current_query_is_create_tbl_check_constraint = true;
				break;
			}
		}
	}
}

void
pltsql_remove_current_query_env(void)
{
	bool old_abort_curr_txn = AbortCurTransaction;

	PG_TRY();
	{
		// see pltsql_clean_table_variables()
		AbortCurTransaction = false;

		ENRDropTempTables(currentQueryEnv);
	}
	PG_FINALLY();
	{
		remove_queryEnv();

		if (!currentQueryEnv ||
			(currentQueryEnv == topLevelQueryEnv && get_namedRelList() == NIL))
		{
			destroy_failed_transactions_map();
		}
	
		AbortCurTransaction = old_abort_curr_txn;
	}
	PG_END_TRY();
}

/*
 * Drop statement of babelfish, currently delete extended property as well.
 */
static void
bbf_ExecDropStmt(DropStmt *stmt)
{
	int16			db_id;
	const char		*type = NULL;
	char			*schema_name = NULL,
					*major_name = NULL;
	ObjectAddress	address;
	Relation		relation = NULL;
	Oid				schema_oid;
	ListCell		*cell;
	const char		*logicalschema = NULL;
	bool			is_missing = sql_dialect == SQL_DIALECT_TSQL ? true : stmt->missing_ok;

	db_id = get_cur_db_id();

	if (stmt->removeType == OBJECT_SCHEMA && sql_dialect == SQL_DIALECT_TSQL)
	{
		foreach(cell, stmt->objects)
		{
			schema_name = strVal(lfirst(cell));

			if (get_namespace_oid(schema_name, true) == InvalidOid)
				return;

			type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_SCHEMA];
			delete_extended_property(db_id, type, schema_name, NULL, NULL);
		}
	}
	else if (stmt->removeType == OBJECT_TABLE ||
			 stmt->removeType == OBJECT_VIEW ||
			 stmt->removeType == OBJECT_SEQUENCE)
	{
		foreach(cell, stmt->objects)
		{
			relation = NULL;
			address = get_object_address(stmt->removeType,
										 lfirst(cell),
										 &relation,
										 AccessShareLock,
										 is_missing);

			if (!relation)
				continue;

			if (!OidIsValid(address.objectId))
				continue;
			
			/* Restrict dropping of system views for non-superuser roles */
			if (stmt->removeType == OBJECT_VIEW)
				check_restricted_object(address.objectId, OBJECT_VIEW);

			/* Get major_name */
			major_name = pstrdup(RelationGetRelationName(relation));
			relation_close(relation, AccessShareLock);

			/* Get schema_name */
			schema_oid = get_object_namespace(&address);
			if (OidIsValid(schema_oid))
				schema_name = get_namespace_name(schema_oid);
			if (sql_dialect == SQL_DIALECT_TSQL)
			{
				if (schema_name != NULL)
					logicalschema = get_logical_schema_name(schema_name, true);

				if (schema_name && major_name)
				{
					if (stmt->removeType == OBJECT_TABLE)
					{
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TABLE];
						delete_extended_property(db_id, type, schema_name,
												major_name, NULL);
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TABLE_COLUMN];
						delete_extended_property(db_id, type, schema_name,
												major_name, NULL);
					}
					else if (stmt->removeType == OBJECT_VIEW)
					{
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_VIEW];
						delete_extended_property(db_id, type, schema_name,
												major_name, NULL);
					}
					else if (stmt->removeType == OBJECT_SEQUENCE)
					{
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_SEQUENCE];
						delete_extended_property(db_id, type, schema_name,
												major_name, NULL);
					}

					/*
					 * Remove any babelfish_identifier_mapping rows for the
					 * dropped object; the helper picks the mapped object class
					 * and delete form from removeType (no-op for VIEW).
					 */
					delete_bbf_ident_mapping_for_drop(stmt->removeType,
													  schema_name, major_name);
				}
				clean_up_bbf_schema_permissions(logicalschema, major_name, false);
			}
			else if (stmt->removeType == OBJECT_TABLE)
			{
				/*
				 * The T-SQL cleanup above does not run here: forget the
				 * DEFAULT names of the table and of the children and
				 * partitions that go with it. A failed DROP rolls this back.
				 */
				List	   *inheritors = find_all_inheritors(address.objectId,
															 NoLock, NULL);
				ListCell   *ilc;

				foreach(ilc, inheritors)
					forget_table_default_names(lfirst_oid(ilc));
				list_free(inheritors);
			}
		}
	}
	else if (stmt->removeType == OBJECT_PROCEDURE ||
			 stmt->removeType == OBJECT_FUNCTION ||
			 stmt->removeType == OBJECT_TYPE)
	{
		HeapTuple	tuple;

		foreach(cell, stmt->objects)
		{
			relation = NULL;
			address = get_object_address(stmt->removeType,
										 lfirst(cell),
										 &relation,
										 AccessShareLock,
										 is_missing);
			Assert(relation == NULL);
			if (!OidIsValid(address.objectId))
				continue;
				
			/* Restrict dropping of system procedures and functions for non-superuser roles */
			if ((stmt->removeType == OBJECT_PROCEDURE || stmt->removeType == OBJECT_FUNCTION))
				check_restricted_object(address.objectId, stmt->removeType);

			/* Get major_name */
			relation = table_open(address.classId, AccessShareLock);
			tuple = get_catalog_object_by_oid(relation,
											  get_object_attnum_oid(address.classId),
											  address.objectId);
			if (!HeapTupleIsValid(tuple))
			{
				table_close(relation, AccessShareLock);
				continue;
			}

			if (stmt->removeType == OBJECT_PROCEDURE ||
				stmt->removeType == OBJECT_FUNCTION)
				major_name = pstrdup(NameStr(((Form_pg_proc) GETSTRUCT(tuple))->proname));
			else if (stmt->removeType == OBJECT_TYPE)
				major_name = pstrdup(NameStr(((Form_pg_type) GETSTRUCT(tuple))->typname));

			table_close(relation, AccessShareLock);

			/* Get schema_name */
			schema_oid = get_object_namespace(&address);
			if (OidIsValid(schema_oid))
				schema_name = get_namespace_name(schema_oid);

			if (sql_dialect == SQL_DIALECT_TSQL)
			{
				if (schema_name != NULL)
					logicalschema = get_logical_schema_name(schema_name, true);

				if (schema_name && major_name)
				{
					if (stmt->removeType == OBJECT_PROCEDURE)
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_PROCEDURE];
					else if (stmt->removeType == OBJECT_FUNCTION)
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_FUNCTION];
					else if (stmt->removeType == OBJECT_TYPE)
						type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TYPE];

					delete_extended_property(db_id, type, schema_name, major_name,
											NULL);

					/*
					 * Remove any babelfish_identifier_mapping rows for the
					 * dropped object; the helper picks the mapped object class
					 * and delete form from removeType.
					 */
					delete_bbf_ident_mapping_for_drop(stmt->removeType,
													  schema_name, major_name);
				}
				clean_up_bbf_schema_permissions(logicalschema, major_name, false);
			}
		}
	}
}

static int
isolation_to_int(char *isolation_level)
{
	if (strcmp(isolation_level, "serializable") == 0)
		return XACT_SERIALIZABLE;
	else if (strcmp(isolation_level, "repeatable read") == 0)
		return XACT_REPEATABLE_READ;
	else if (strcmp(isolation_level, "read committed") == 0)
		return XACT_READ_COMMITTED;
	else if (strcmp(isolation_level, "read uncommitted") == 0)
		return XACT_READ_UNCOMMITTED;

	return 0;
}

static void
bbf_set_tran_isolation(char *new_isolation_level_str)
{
	const int 		new_isolation_int_val = isolation_to_int(new_isolation_level_str);

	if(new_isolation_int_val != DefaultXactIsoLevel)
	{
		if(FirstSnapshotSet || IsSubTransaction() ||
				(new_isolation_int_val == XACT_SERIALIZABLE && RecoveryInProgress()))
		{
			if(escape_hatch_set_transaction_isolation_level == EH_IGNORE)
				return;
			else
				elog(ERROR, "SET TRANSACTION ISOLATION failed, transaction aborted, set escape hatch "
					"'escape_hatch_set_transaction_isolation_level' to ignore such error");
		}
		else
		{
			SetConfigOption("transaction_isolation", new_isolation_level_str, PGC_USERSET, PGC_S_SESSION);
			SetConfigOption("default_transaction_isolation", new_isolation_level_str, PGC_USERSET, PGC_S_SESSION);
		}
	}
	return ;
}

/* 
 * Generate command to grant/revoke required 
 * privileges to/from the login on the basis of
 * that login's privilege.
 */
static void 
gen_command_grant_revoke_priv_to_role(StringInfo query, const char *rolename,
							bool is_grant, Oid login_oid)
{
	int createrole = 0, createdb = 0;
	int prev_createrole = 0, prev_createdb = 0;
	bool grant_createrole, revoke_createrole, grant_createdb, revoke_createdb;
	bool is_sysadmin = 0, is_securityadmin = 0, is_dbcreator = 0; 

	if (has_privs_of_role(login_oid, get_sysadmin_oid()))
	{
		createrole++;
		createdb++;
		is_sysadmin = true;
	}
	if (has_privs_of_role(login_oid, get_securityadmin_oid()))
	{
		createrole++;
		is_securityadmin = true;
	}
	if (has_privs_of_role(login_oid, get_dbcreator_oid()))
	{
		createdb++;
		is_dbcreator = true;
	}

	/* keep granted attribute count*/
	prev_createrole = createrole;
	prev_createdb = createdb;

	/* If sysadmin, provide attribute for role and database priv */
	if (IS_ROLENAME_SYSADMIN(rolename))
	{
		createrole += ((is_grant) ? 1 : (is_sysadmin) ? -1 : 0);
		createdb += ((is_grant) ? 1 : ((is_sysadmin) ? -1 : 0));
	}
	else if (IS_ROLENAME_SECURITYADMIN(rolename))
	{
		createrole += ((is_grant) ? 1 : ((is_securityadmin) ? -1 : 0));
	}
	else if (IS_ROLENAME_DBCREATOR(rolename))
	{
		createdb += ((is_grant) ? 1: ((is_dbcreator) ? -1 : 0));
	}
	else
	{
		ereport(ERROR,
			(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
			errmsg("\"%s\" is not a supported fixed server role.", rolename)));
	}

	grant_createrole = (prev_createrole == 0 && createrole == 1);
	grant_createdb = (prev_createdb == 0 && createdb == 1);
	revoke_createrole = (prev_createrole == 1 && createrole == 0);
	revoke_createdb = (prev_createdb == 1 && createdb == 0);

	/* Genarate grante/revoke required attribute to the required role query */
	appendStringInfo(query, "ALTER ROLE dummy WITH %s %s; ", grant_createrole ? "createrole" : 
				(revoke_createrole ? "nocreaterole" : ""), grant_createdb ? "createdb" : 
					(revoke_createdb ? "nocreatedb" : ""));

}

Node *
pltsql_simplify_const_expression(PlannerInfo *root,
								Node *expr,
								int kind)
{
	int		prev_expr_kind = saved_expr_kind;

	if (expr == NULL)
		return NULL;

	PG_TRY();
	{
		if (kind == EXPRKIND_TARGET)
		{
			saved_expr_kind = EXPRKIND_TARGET;
		}
		expr = eval_const_expressions(root, expr);
	}
	PG_FINALLY();
	{
		saved_expr_kind = prev_expr_kind;
	}
	PG_END_TRY();

	return expr;
}

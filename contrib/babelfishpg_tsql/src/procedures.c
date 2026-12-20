/*-------------------------------------------------------------------------
 *
 * procedures.c
 *   Built-in Procedures for Babel
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "access/tupdesc.h"
#include "access/printtup.h"
#include "access/relation.h"
#include "access/table.h"
#include "access/xact.h"
#include "access/heapam.h"
#include "catalog/partition.h"
#include "catalog/pg_type.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_constraint.h"
#include "catalog/pg_inherits.h"
#include "catalog/pg_foreign_server.h"
#include "catalog/dependency.h"
#include "catalog/pg_depend.h"
#include "common/hashfn.h"
#include "utils/snapmgr.h"
#include "catalog/indexing.h"
#include "catalog/index.h"
#include "catalog/namespace.h"
#include "catalog/pg_namespace.h"
#include "commands/defrem.h"
#include "commands/prepare.h"
#include "commands/tablecmds.h"
#include "commands/view.h"
#include "common/string.h"
#include "executor/spi.h"
#include "foreign/foreign.h"
#include "fmgr.h"
#include "funcapi.h"
#include "hooks.h"
#include "miscadmin.h"
#include "nodes/makefuncs.h"
#include "nodes/value.h"
#include "utils/acl.h"
#include "utils/builtins.h"
#include "utils/guc.h"
#include "utils/inval.h"
#include "utils/lsyscache.h"
#include "utils/rel.h"
#include "utils/catcache.h"
#include "utils/syscache.h"
#include "utils/fmgroids.h"
#include "utils/formatting.h"
#include "pltsql_instr.h"
#include "pltsql.h"
#include "parser/parser.h"
#include "parser/parse_relation.h"
#include "parser/parse_target.h"
#include "parser/parse_relation.h"
#include "parser/scansup.h"
#include "storage/lmgr.h"
#include "tcop/pquery.h"
#include "tcop/tcopprot.h"
#include "tcop/utility.h"
#include "tsearch/ts_locale.h"
#include "utils/xml.h"
#include "common/hashfn.h"
#include "common/md5.h"
#include "utils/datum.h"

#include "catalog.h"
#include "catalog/toasting.h"
#include "extendedproperty.h"
#include "guc.h"
#include "multidb.h"
#include "session.h"
#include "rolecmds.h"

PG_FUNCTION_INFO_V1(sp_unprepare);
PG_FUNCTION_INFO_V1(sp_prepare);
PG_FUNCTION_INFO_V1(sp_babelfish_configure);
PG_FUNCTION_INFO_V1(sp_describe_first_result_set_internal);
PG_FUNCTION_INFO_V1(sp_describe_undeclared_parameters_internal);
PG_FUNCTION_INFO_V1(xp_qv_internal);
PG_FUNCTION_INFO_V1(create_xp_qv_in_master_dbo_internal);
PG_FUNCTION_INFO_V1(xp_instance_regread_internal);
PG_FUNCTION_INFO_V1(create_xp_instance_regread_in_master_dbo_internal);
PG_FUNCTION_INFO_V1(sp_addrole);
PG_FUNCTION_INFO_V1(sp_droprole);
PG_FUNCTION_INFO_V1(sp_addrolemember);
PG_FUNCTION_INFO_V1(sp_droprolemember);
PG_FUNCTION_INFO_V1(sp_addlinkedserver_internal);
PG_FUNCTION_INFO_V1(sp_addlinkedsrvlogin_internal);
PG_FUNCTION_INFO_V1(sp_droplinkedsrvlogin_internal);
PG_FUNCTION_INFO_V1(sp_dropserver_internal);
PG_FUNCTION_INFO_V1(sp_serveroption_internal);
PG_FUNCTION_INFO_V1(sp_babelfish_volatility);
PG_FUNCTION_INFO_V1(sp_rename_internal);
PG_FUNCTION_INFO_V1(sp_rename_raise_not_found);
PG_FUNCTION_INFO_V1(sp_rename_default_visible);
PG_FUNCTION_INFO_V1(sp_rename_relation_visible);
PG_FUNCTION_INFO_V1(sp_rename_check_endpoint);
PG_FUNCTION_INFO_V1(sp_execute_postgresql);
PG_FUNCTION_INFO_V1(sp_enum_oledb_providers_internal);
PG_FUNCTION_INFO_V1(sp_reset_connection_internal);
PG_FUNCTION_INFO_V1(sp_renamedb_internal);
PG_FUNCTION_INFO_V1(sp_xml_preparedocument);
PG_FUNCTION_INFO_V1(sp_xml_removedocument);
PG_FUNCTION_INFO_V1(tsql_openxml_get_colpattern);
PG_FUNCTION_INFO_V1(tsql_openxml_get_xmldoc);

extern bool babelfish_dump_restore;
extern void delete_cached_batch(int handle);
extern InlineCodeBlockArgs *create_args(int numargs);
extern void read_param_def(InlineCodeBlockArgs *args, const char *paramdefstr);
extern int	execute_batch(PLtsql_execstate *estate, char *batch, InlineCodeBlockArgs *args, List *params);
extern PLtsql_execstate *get_current_tsql_estate(void);
static List *gen_sp_addrole_subcmds(const char *user);
static List *gen_sp_droprole_subcmds(const char *user);
static List *gen_sp_addrolemember_subcmds(const char *user, const char *member);
static List *gen_sp_droprolemember_subcmds(const char *user, const char *member);
static List *gen_sp_rename_subcmds(const char *objname, const char *newname, const char *schemaname, ObjectType objtype, const char *curr_relname);
static void update_bbf_server_options(char *servername, char *optname, char *optvalue, bool isInsert);
static void clean_up_bbf_server_option(char *servername);
static void rename_extended_property(ObjectType objtype,
									 const char *var_schema_name,
									 const char *var_major_name,
									 const char *old_name, const char *new_name);
static void remangle_table_indexes_after_rename(const char *schema_name,
												const char *new_table_name);
static char *get_physical_schema_from_logical(const char *schema_name);
static void sp_rename_constraint(const char *obj_name, const char *new_name,
								 const char *schema_name, Oid only_relid);
static void sp_rename_default(const char *obj_name, const char *new_name,
							  const char *schema_name);
static bool not_null_constraint_name_in_use(const char *conname, Oid nspoid);
static bool constraint_name_on_table_tree(Oid relid, const char *conname,
										  bool recurse);
static bool is_key_constraint_index(const char *obj_name, const char *schema_name,
									const char *relname, Oid *relid);
static void rename_fk_partition_copies(Oid parent_conoid, const char *old_conname,
									   const char *new_conname);
static bool constraint_new_name_in_use(const char *new_conname, Oid nspoid,
									   bool allow_table_type, Oid relid);
static bool rename_caller_sees_relation(Oid relid, Oid nspoid);
static void check_rename_endpoint(void);
static void check_rename_permission_all(List *matches, Oid nspoid,
										const char *objtype);
static void check_constraint_rename_permission(Oid relid, Oid nspoid,
											   const char *objtype);
static void report_rename_not_found(const char *objtype);
static void lock_for_rename(Oid relid, Oid nspoid, const char *name);
static bool index_name_in_use_on_table(Oid relid, Oid skip_indexoid,
									   const char *new_name);
static void reset_original_index_name(char *idxname, char *schemaname);

List	   *handle_bool_expr_rec(BoolExpr *expr, List *list, bool is_sp_describe_undeclared_parameters);
List	   *handle_where_clause_attnums(ParseState *pstate, Node *w_clause, List *target_attnums, bool is_sp_describe_undeclared_parameters);
List	   *handle_where_clause_restargets_left(ParseState *pstate, Node *w_clause, List *extra_restargets, bool is_sp_describe_undeclared_parameters);
List	   *handle_where_clause_restargets_right(ParseState *pstate, Node *w_clause, List *extra_restargets, bool is_sp_describe_undeclared_parameters);
extern char *construct_unique_index_name(char *index_name, char *relation_name);

bool		sp_describe_first_result_set_inprogress = false;
char	   *orig_proc_funcname = NULL;
static bool is_supported_case_sp_describe_undeclared_parameters = true;

#define Anum_xml_handle_temp_table_document_id 1
#define Anum_xml_handle_temp_table_xml_data 6
#define Anum_xml_handle_temp_table_ns_data 7

#define MD5_HASH_LEN 32
#define XML_HANDLE_COUNTER_START 0
#define XML_HANDLE_COUNTER_INVALID (INT_MAX / 2)

static int   current_xml_handle_counter = XML_HANDLE_COUNTER_INVALID;
Bitmapset   *active_xml_handles_counter = NULL;
static char *xml_handle_temp_table_name = NULL;
int          get_next_xml_handle_counter(void);
void         create_xml_handle_temp_table(void);
void         delete_xml_handle_entry(int  handle);
int          insert_xml_handle_entry(xmltype *xml_data,xmltype *ns_data, int xml_data_length, int ns_data_length);

/* server options and their default values for babelfish_server_options catalog insert */
char	   * srvOptions_optname[BBF_SERVERS_DEF_NUM_COLS - 1] = {"query timeout", "connect timeout"};
char	   * srvOptions_optvalue[BBF_SERVERS_DEF_NUM_COLS - 1] = {"0", "0"};

Datum
sp_unprepare(PG_FUNCTION_ARGS)
{
	int32_t		handle;

	TSQLInstrumentation(INSTR_TSQL_SP_UNPREPARE);
	if (PG_ARGISNULL(0))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("expect handle as integer")));

	handle = PG_GETARG_INT32(0);

	delete_cached_batch(handle);

	PG_RETURN_VOID();
}

Datum
sp_prepare(PG_FUNCTION_ARGS)
{
	char	   *params = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));
	char	   *batch = PG_ARGISNULL(2) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(2));

	/* int  options = PG_GETARG_INT32(3); */
	InlineCodeBlockArgs *args;
	HeapTuple	tuple;
	HeapTupleHeader result;
	TupleDesc	tupdesc;
	bool		isnull = false;
	Datum		values[1];
	const char *old_dialect;

	if (!batch)
		ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
						errmsg("query argument of sp_prepare is null")));

	old_dialect = GetConfigOption("babelfishpg_tsql.sql_dialect", true, true);
	set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
					  GUC_CONTEXT_CONFIG,
					  PGC_S_SESSION,
					  GUC_ACTION_SAVE,
					  true,
					  0,
					  false);

	args = create_args(0);
	if (params)
		read_param_def(args, params);

	args->options = (BATCH_OPTION_CACHE_PLAN |
					 BATCH_OPTION_PREPARE_PLAN |
					 BATCH_OPTION_SEND_METADATA |
					 BATCH_OPTION_NO_EXEC);

	PG_TRY();
	{
		PLtsql_execstate *estate = get_current_tsql_estate();

		execute_batch(estate, batch, args, NULL);
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", old_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION,
						  GUC_ACTION_SAVE,
						  true,
						  0,
						  false);
	}
	PG_END_TRY();

	values[0] = Int32GetDatum(args->handle);

	/* 5. Return back handle */
	tupdesc = CreateTemplateTupleDesc(1);
	TupleDescInitEntry(tupdesc, (AttrNumber) 1, "prep_handle", INT4OID, -1, 0);
	tupdesc = BlessTupleDesc(tupdesc);
	tuple = heap_form_tuple(tupdesc, values, &isnull);

	result = (HeapTupleHeader) palloc(tuple->t_len);

	memcpy(result, tuple->t_data, tuple->t_len);

	heap_freetuple(tuple);
	ReleaseTupleDesc(tupdesc);

	PG_RETURN_HEAPTUPLEHEADER(result);
}

Datum
sp_babelfish_configure(PG_FUNCTION_ARGS)
{
	int			rc;
	int			nargs;
	MemoryContext savedPortalCxt;

	/* SPI call input */
	const char *query = "SELECT name, setting, short_desc FROM sys.babelfish_configurations_view WHERE name like $1";
	Datum		arg;
	Oid			argoid = TEXTOID;
	char		nulls = 0;

	SPIPlanPtr	plan;
	Portal		portal;
	DestReceiver *receiver;

	nargs = PG_NARGS();
	if (nargs == 0)
	{
		arg = PointerGetDatum(cstring_to_text("%"));
	}
	else if (nargs == 1)
	{
		const char *common_prefix = "babelfishpg_tsql.";

		char	   *arg0 = PG_ARGISNULL(0) ? "%" : text_to_cstring(PG_GETARG_TEXT_PP(0));

		if (strncmp(arg0, common_prefix, strlen(common_prefix)) == 0)
			arg = PointerGetDatum(cstring_to_text(arg0));
		else
		{
			char		buf[1024];

			snprintf(buf, 1024, "%s%s", common_prefix, arg0);
			arg = PointerGetDatum(cstring_to_text(buf));
		}
	}
	else
	{
		elog(ERROR, "unexpected number of arguments: %d", nargs);
	}

	savedPortalCxt = PortalContext;
	if (PortalContext == NULL)
		PortalContext = MessageContext;
	if ((rc = SPI_connect()) != SPI_OK_CONNECT)
		elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));
	PortalContext = savedPortalCxt;

	if ((plan = SPI_prepare(query, 1, &argoid)) == NULL)
		elog(ERROR, "SPI_prepare(\"%s\") failed", query);

	if ((portal = SPI_cursor_open(NULL, plan, &arg, &nulls, true)) == NULL)
		elog(ERROR, "SPI_cursor_open(\"%s\") failed", query);

	/*
	 * According to specifictation, sp_babelfish_configure returns a
	 * result-set. If there is no destination, it will send the result-set to
	 * client, which is not allowed behavior of PG procedures. To implement
	 * this behavior, we added a code to push the result.
	 */
	receiver = CreateDestReceiver(DestRemote);
	SetRemoteDestReceiverParams(receiver, portal);

	/* fetch the result and return the result-set */
	PortalRun(portal, FETCH_ALL, true, receiver, receiver, NULL);

	receiver->rDestroy(receiver);

	SPI_cursor_close(portal);

	if ((rc = SPI_finish()) != SPI_OK_FINISH)
		elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));

	PG_RETURN_VOID();
}

/*
 * Structure used to store state in the SRF (Set-Returning-Function)
 * sp_describe_undeclared_parameters_internal
 */
typedef struct UndeclaredParams
{
	/* Names of the undeclared parameters */
	char	  **paramnames;

	/* Indexes of the undeclared parameters in the targetattnums array */
	int		   *paramindexes;

	/*
	 * The relevant attnums in the target table. For 'INSERT INTO t1 ...' it
	 * is all the attnums in the target table t1; for 'INSERT INTO t1 (a, c)
	 * ...' it is the attnums of columns a and c in the target table t1.
	 */
	int		   *targetattnums;

	/* The relevant colume names in the target table. */
	char	  **targetcolnames;

	/* Name of the target table */
	char	   *tablename;

	/* The Oid of the table's schema */
	Oid			schemaoid;

	/* The Oid of the table */
	Oid			reloid;
} UndeclaredParams;

/*
 * Metadata query for the scratch view of sp_describe_first_result_set.
 *
 * The scratch view lives in the session's temporary namespace, which has no
 * row in babelfish_namespace_ext, so the catalog views that join it
 * (information_schema_tsql.columns, sys.columns) cannot see it.  The view is
 * therefore resolved by OID and its columns are read from pg_attribute,
 * computing each value the way those catalog views do.  Every relation and
 * function is schema-qualified so that the session's search_path cannot
 * redirect any of them.
 */
static char *
sp_describe_first_result_set_query(Oid viewOid)
{
	return
		psprintf(
				 "SELECT "
				 "CAST(0 AS sys.bit) AS is_hidden, "
				 "CAST(col.\"ORDINAL_POSITION\" AS int) AS column_ordinal, "
				 "CAST(col.\"COLUMN_NAME\" AS sys.sysname) AS name, "
				 "case "
				 "when col.is_nullable collate sys.database_default = \'YES\' AND col.\"DATA_TYPE\" collate sys.database_default <> \'timestamp\' then CAST(1 AS sys.bit) "
				 "else CAST(0 AS sys.bit) "
				 "end as is_nullable, "
				 "col.system_type_id::int as system_type_id, "
				 "CAST(col.\"DATA_TYPE\" as sys.nvarchar(256)) as system_type_name, "
				 "CAST(CASE WHEN col.\"DATA_TYPE\" collate sys.database_default IN (\'text\', \'ntext\', \'image\') THEN -1 ELSE col.max_length END AS smallint) AS max_length, "
				 "CAST(col.precision AS sys.tinyint) AS precision, "
				 "CAST(col.scale AS sys.tinyint) AS scale, "
				 "CAST(col.collation_name AS sys.sysname) as collation_name, "
				 "CAST(CASE WHEN col.system_type_id = col.user_type_id THEN NULL "
				 "ELSE col.user_type_id END as int) as user_type_id, "
				 "CAST(NULL as sys.sysname) as user_type_database, "
				 "CAST(NULL as sys.sysname) as user_type_schema, "
				 "CAST(CASE WHEN col.system_type_id = col.user_type_id THEN NULL "
				 "ELSE sys.OBJECT_NAME(col.user_type_id::int) END as sys.sysname) as user_type_name, "
				 "CAST(NULL as sys.nvarchar(4000)) as assembly_qualified_type_name, "
				 "CAST(NULL as int) as xml_collection_id, "
				 "CAST(NULL as sys.sysname) as xml_collection_database, "
				 "CAST(NULL as sys.sysname) as xml_collection_schema, "
				 "CAST(NULL as sys.sysname) as xml_collection_name, "
				 "case "
				 "when col.\"DATA_TYPE\" collate sys.database_default = \'xml\' then CAST(1 AS sys.bit) "
				 "else CAST(0 AS sys.bit) "
				 "end as is_xml_document, "
				 "0::sys.bit as is_case_sensitive, "
				 "CAST(0 as sys.bit) as is_fixed_length_clr_type, "
				 "CAST(NULL as sys.sysname) as source_server,  "
				 "CAST(NULL as sys.sysname) as source_database, "
				 "CAST(NULL as sys.sysname) as source_schema, "
				 "CAST(NULL as sys.sysname) as source_table, "
				 "CAST(NULL as sys.sysname) as source_column, "
				 "case "
				 "when col.is_identity collate sys.database_default = \'YES\' then CAST(1 AS sys.bit) "
				 "else CAST(0 AS sys.bit) "
				 "end as is_identity_column, "
				 "CAST(NULL as sys.bit) as is_part_of_unique_key, " /* pg_constraint */
				 "case  "
				 "when col.is_updatable collate sys.database_default = \'YES\' AND col.is_generated collate sys.database_default = \'NEVER\' AND col.is_identity collate sys.database_default = \'NO\' AND col.\"DATA_TYPE\" collate sys.database_default <> \'timestamp\' then CAST(1 AS sys.bit) "
				 "else CAST(0 AS sys.bit) "
				 "end as is_updateable, "
				 "case "
				 "when col.is_generated collate sys.database_default = \'NEVER\' then CAST(0 AS sys.bit) "
				 "else CAST(1 AS sys.bit) "
				 "end as is_computed_column, "
				 "CAST(0 as sys.bit) as is_sparse_column_set, "
				 "CAST(NULL as smallint) ordinal_in_order_by_list, "
				 "CAST(NULL as smallint) order_by_list_length, "
				 "CAST(NULL as smallint) order_by_is_descending, "
	/* below are for internal usage */
				 "CAST(sys.get_tds_id(col.\"DATA_TYPE\") as int) as tds_type_id, "
				 "CAST( "
				 "CASE "
				 "WHEN col.\"DATA_TYPE\" collate sys.database_default = \'xml\' THEN 8100 "
				 "WHEN col.\"DATA_TYPE\" collate sys.database_default = \'sql_variant\' THEN 8009 "
				 "WHEN col.\"DATA_TYPE\" collate sys.database_default = \'numeric\' THEN 17 "
				 "WHEN col.\"DATA_TYPE\" collate sys.database_default = \'decimal\' THEN 17 "
				 "ELSE col.max_length END as int) "
				 "as tds_length, "
				 "CAST(sys.COLLATIONPROPERTY(col.collation_name, 'CollationId') as int) as tds_collation_id, "
				 "CAST(sys.COLLATIONPROPERTY(col.collation_name, 'SortId') as int) AS tds_collation_sort_id "
				 "FROM ("
	/* values of PG information_schema.columns */
				 "SELECT "
				 "CAST(CASE WHEN a.attnotnull OR (t.typtype = 'd' AND t.typnotnull) THEN 'NO' ELSE 'YES' END AS pg_catalog.text) AS is_nullable, "
				 "CAST(CASE WHEN a.attidentity IN ('a', 'd') THEN 'YES' ELSE 'NO' END AS pg_catalog.text) AS is_identity, "
				 "CAST(CASE WHEN a.attgenerated <> '' THEN 'ALWAYS' ELSE 'NEVER' END AS pg_catalog.text) AS is_generated, "
				 "CAST(CASE WHEN c.relkind IN ('r', 'p') OR (c.relkind IN ('v', 'f') AND pg_catalog.pg_column_is_updatable(c.oid, a.attnum, false)) "
				 "THEN 'YES' ELSE 'NO' END AS pg_catalog.text) AS is_updatable, "
	/* values of information_schema_tsql.columns */
				 "CAST(a.attnum AS int) AS \"ORDINAL_POSITION\", "
				 "CAST(COALESCE((SELECT pg_catalog.string_agg(pg_catalog.substring(o, 19), ',') "
				 "FROM pg_catalog.unnest(a.attoptions) AS o WHERE pg_catalog.starts_with(o, 'bbf_original_name=')), "
				 "a.attname::pg_catalog.text) AS sys.nvarchar(128)) AS \"COLUMN_NAME\", "
				 "CAST(CASE WHEN tsql_type_name = 'sysname' THEN sys.translate_pg_type_to_tsql(t.typbasetype) "
				 "WHEN tsql_type_name IS NULL THEN pg_catalog.format_type(t.oid, NULL::integer) "
				 "ELSE tsql_type_name END AS sys.nvarchar(128)) AS \"DATA_TYPE\", "
	/* values of sys.columns */
				 "CASE WHEN attr_type_name IS NOT NULL OR t.typbasetype = 0 THEN CAST(a.atttypid AS int) "
				 "ELSE CAST(t.typbasetype AS int) END AS system_type_id, "
				 "CAST(a.atttypid AS int) AS user_type_id, "
				 "CAST(sys.tsql_type_max_length_helper(COALESCE(attr_type_name, base_type_name), a.attlen, "
				 "CASE WHEN a.atttypmod != -1 THEN a.atttypmod ELSE t.typtypmod END) AS smallint) AS max_length, "
				 "CAST(sys.tsql_type_precision_helper(COALESCE(attr_type_name, base_type_name), "
				 "CASE WHEN a.atttypmod != -1 THEN a.atttypmod ELSE t.typtypmod END) AS sys.tinyint) AS precision, "
				 "CAST(sys.tsql_type_scale_helper(COALESCE(attr_type_name, base_type_name), "
				 "CASE WHEN a.atttypmod != -1 THEN a.atttypmod ELSE t.typtypmod END, false) AS sys.tinyint) AS scale, "
				 "CAST(coll.collname AS sys.sysname) AS collation_name "
				 "FROM pg_catalog.pg_attribute a "
				 "JOIN pg_catalog.pg_class c ON c.oid = a.attrelid "
				 "JOIN (pg_catalog.pg_type t JOIN pg_catalog.pg_namespace nt ON t.typnamespace = nt.oid) ON a.atttypid = t.oid "
				 "LEFT JOIN pg_catalog.pg_collation coll ON coll.oid = a.attcollation, "
				 "information_schema_tsql._pgtsql_truetypid(nt, a, t) AS true_typid, "
				 "sys.translate_pg_type_to_tsql(true_typid) AS tsql_type_name, "
				 "sys.translate_pg_type_to_tsql(a.atttypid) AS attr_type_name, "
				 "sys.translate_pg_type_to_tsql(t.typbasetype) AS base_type_name "
				 "WHERE a.attrelid = %u AND a.attnum > 0 AND NOT a.attisdropped"
				 ") AS col;",
				 viewOid);
}

/*
 * Create the scratch view that sp_describe_first_result_set reads the
 * column metadata from.
 *
 * The view is created in the session's temporary namespace: it needs no
 * permission on any schema, the caller owns it, and an aborted transaction
 * drops it.  It is not recorded in babelfish_view_def and has no original
 * view name stored.  Original column names are stored, as the metadata query
 * reads them.
 */
static ObjectAddress
sp_describe_first_result_set_create_view(const char *query_string)
{
	List	   *raw_parsetree_list;
	RawStmt    *rawstmt;
	ViewStmt   *viewstmt;
	ObjectAddress address;

	raw_parsetree_list = raw_parser(query_string, RAW_PARSE_DEFAULT);
	if (list_length(raw_parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("sp_describe_first_result_set expects a single SELECT statement")));

	rawstmt = linitial_node(RawStmt, raw_parsetree_list);
	if (!IsA(rawstmt->stmt, SelectStmt))
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("sp_describe_first_result_set expects a single SELECT statement")));

	viewstmt = makeNode(ViewStmt);
	viewstmt->view = makeRangeVar(NULL,
								  psprintf("sp_describe_first_result_set_view_%d", rand()),
								  -1);
	viewstmt->view->relpersistence = RELPERSISTENCE_TEMP;
	viewstmt->aliases = NIL;
	viewstmt->query = copyObject(rawstmt->stmt);
	viewstmt->replace = false;
	viewstmt->options = list_make1(makeDefElem("security_invoker",
											   (Node *) makeBoolean(true), -1));
	viewstmt->withCheckOption = NO_CHECK_OPTION;
	viewstmt->createOrAlter = false;

	sp_describe_first_result_set_inprogress = true;
	PG_TRY();
	{
		address = DefineView(copyObject(viewstmt), query_string,
							 rawstmt->stmt_location, rawstmt->stmt_len);
		CommandCounterIncrement();
		store_view_column_original_names(viewstmt, query_string, -1);
	}
	PG_FINALLY();
	{
		sp_describe_first_result_set_inprogress = false;
	}
	PG_END_TRY();

	return address;
}

/*
 * Internal function used by procedure sys.sp_describe_first_result_set.
 */
Datum
sp_describe_first_result_set_internal(PG_FUNCTION_ARGS)
{
	/* SRF related things to keep enough state between calls */
	FuncCallContext *funcctx;
	int			call_cntr = 0;
	int			max_calls = 0;
	TupleDesc	tupdesc;
	AttInMetadata *attinmeta;

	SPITupleTable *tuptable;
	char	   *batch;
	char	   *query;
	int			rc;
	ANTLR_result result;
	char	   *parsedbatch = NULL;

	/* stuff done only on the first call of the function */
	if (SRF_IS_FIRSTCALL())
	{
		MemoryContext oldcontext;

		funcctx = SRF_FIRSTCALL_INIT();
		oldcontext = MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);

		batch = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));

		/*
		 * TODO: params and browseMode has to be still implemented in this
		 * C-type function
		 */
		get_call_result_type(fcinfo, NULL, &tupdesc);
		attinmeta = TupleDescGetAttInMetadata(tupdesc);
		funcctx->attinmeta = attinmeta;

		/* First, pass the batch to the ANTLR parser. */
		if (batch)
		{
			result = antlr_parser_cpp(batch);

			if (!result.success)
				report_antlr_error(result);

			/* Skip if NULL query was passed or the batch shape is unexpected. */
			if (pltsql_parse_result->body &&
				list_length(pltsql_parse_result->body) >= 2 &&
				((PLtsql_stmt *) lsecond(pltsql_parse_result->body))->cmd_type == PLTSQL_STMT_EXECSQL)
			{
				PLtsql_expr *sqlstmt = ((PLtsql_stmt_execsql *) lsecond(pltsql_parse_result->body))->sqlstmt;
				if (sqlstmt)
					parsedbatch = sqlstmt->query;
			}
		}

		/*
		 * If TSQL Query is NULL string or a non-select query then send no
		 * rows.
		 */
		if (parsedbatch && strncasecmp(parsedbatch, "select", 6) == 0)
		{
			ObjectAddress view_address;

			/*
			 * Switch Dialect so that the view is created as a TSQL View,
			 * obeying TSQL Syntax.
			 */
			set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
							  GUC_CONTEXT_CONFIG,
							  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

			view_address = sp_describe_first_result_set_create_view(parsedbatch);

			set_config_option("babelfishpg_tsql.sql_dialect", "postgres",
							  GUC_CONTEXT_CONFIG,
							  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

			/*
			 * Now execute the actual query which fetches us the result.  An
			 * error aborts the transaction, which also drops the view.
			 */
			query = sp_describe_first_result_set_query(view_address.objectId);
			if ((rc = SPI_execute(query, false, 0)) != SPI_OK_SELECT)
				elog(ERROR, "SPI_execute failed: %s", SPI_result_code_string(rc));

			if (SPI_processed == 0)
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("SPI_execute returned no rows: %s", query)));
			pfree(query);

			/*
			 * The rows are fetched, so drop the view now rather than after
			 * the last row: a caller may stop reading early.
			 */
			performDeletion(&view_address, DROP_RESTRICT, PERFORM_DELETION_INTERNAL);
			CommandCounterIncrement();

			funcctx->user_fctx = (void *) SPI_tuptable;
			funcctx->max_calls = SPI_processed;
		}
		else
			funcctx->max_calls = 0;

		MemoryContextSwitchTo(oldcontext);

	}


	funcctx = SRF_PERCALL_SETUP();
	call_cntr = funcctx->call_cntr;
	max_calls = funcctx->max_calls;
	attinmeta = funcctx->attinmeta;
	tuptable = funcctx->user_fctx;

	if (call_cntr < max_calls)
	{
		char	  **values;
		HeapTuple	tuple;
		Datum result;
		int			col;
		int			numCols = 39;

		values = (char **) palloc(numCols * sizeof(char *));

		for (col = 0; col < numCols; col++)
			values[col] = SPI_getvalue(tuptable->vals[call_cntr],
									   tuptable->tupdesc, col + 1);

		tuple = BuildTupleFromCStrings(attinmeta, values);
		result = HeapTupleGetDatum(tuple);

		SRF_RETURN_NEXT(funcctx, result);
	}
	else
	{
		if (max_calls != 0)
			SPI_freetuptable(tuptable);
		SRF_RETURN_DONE(funcctx);
	}
}

/*
 * Recurse down the BoolExpr if needed, and append all relevant ColumnRef->fields
 * to the list.
 */
List *
handle_bool_expr_rec(BoolExpr *expr, List *list, bool is_sp_describe_undeclared_parameters)
{
	List	   *args = expr->args;
	ListCell   *lc;
	A_Expr	   *xpr;
	ColumnRef  *ref;

	if (is_sp_describe_undeclared_parameters && !is_supported_case_sp_describe_undeclared_parameters)
		return list;

	foreach(lc, args)
	{
		Expr	   *arg = (Expr *) lfirst(lc);

		switch (arg->type)
		{
			case T_A_Expr:
				xpr = (A_Expr *) arg;

				if (nodeTag(xpr->rexpr) != T_ColumnRef)
				{
					if (is_sp_describe_undeclared_parameters)
					{
						is_supported_case_sp_describe_undeclared_parameters = false;
						return list;
					}
				}
				ref = (ColumnRef *) xpr->rexpr;
				list = list_concat(list, ref->fields);
				break;
			case T_BoolExpr:
				list = handle_bool_expr_rec((BoolExpr *) arg, list, is_sp_describe_undeclared_parameters);
				break;
			default:
				break;
		}
	}
	return list;
}

/*
 * Returns a list of attnums constructed from the where clause provided, using
 * the column names given on the left hand side of the assignments
 */
List *
handle_where_clause_attnums(ParseState *pstate, Node *w_clause, List *target_attnums, bool is_sp_describe_undeclared_parameters)
{
	/*
	 * Append attnos from WHERE clause into target_attnums
	 */
	ColumnRef  *ref;
	String	   *field;
	char	   *name;
	int			attrno;

	if (is_sp_describe_undeclared_parameters && !is_supported_case_sp_describe_undeclared_parameters)
		return target_attnums;

	if (w_clause && nodeTag(w_clause) == T_A_Expr)
	{
		A_Expr	   *where_clause = (A_Expr *) w_clause;

		if (nodeTag(where_clause->lexpr) != T_ColumnRef)
		{
			if (is_sp_describe_undeclared_parameters)
			{
				is_supported_case_sp_describe_undeclared_parameters = false;
				return target_attnums;
			}
		}
		ref = (ColumnRef *) where_clause->lexpr;
		field = linitial(ref->fields);
		name = field->sval;
		attrno = attnameAttNum(pstate->p_target_relation, name, false);
		if (attrno == InvalidAttrNumber)
		{
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_COLUMN),
					 errmsg("column \"%s\" of relation \"%s\" does not exist",
							name,
							RelationGetRelationName(pstate->p_target_relation))));
		}

		return lappend_int(target_attnums, attrno);
	}
	else if (w_clause && nodeTag(w_clause) == T_BoolExpr)
	{
		BoolExpr   *where_clause = (BoolExpr *) w_clause;
		ListCell   *lc;

		foreach(lc, where_clause->args)
		{
			Expr	   *arg = (Expr *) lfirst(lc);
			A_Expr	   *xpr;

			switch (arg->type)
			{
				case T_A_Expr:
					{
						xpr = (A_Expr *) arg;

						if (nodeTag(xpr->lexpr) != T_ColumnRef)
						{
							if (is_sp_describe_undeclared_parameters)
							{
								is_supported_case_sp_describe_undeclared_parameters = false;
								return target_attnums;
							}
						}
						ref = (ColumnRef *) xpr->lexpr;
						field = linitial(ref->fields);
						name = field->sval;
						attrno = attnameAttNum(pstate->p_target_relation, name, false);
						if (attrno == InvalidAttrNumber)
						{
							ereport(ERROR,
									(errcode(ERRCODE_UNDEFINED_COLUMN),
									 errmsg("column \"%s\" of relation \"%s\" does not exist",
											name,
											RelationGetRelationName(pstate->p_target_relation))));
						}
						target_attnums = lappend_int(target_attnums, attrno);
						break;
					}
				case T_BoolExpr:
					target_attnums = handle_where_clause_attnums(pstate, (Node *) arg, target_attnums, is_sp_describe_undeclared_parameters);
					break;
				default:
					break;
			}
		}
		return target_attnums;
	}
	else
	{
		if (is_sp_describe_undeclared_parameters)
			is_supported_case_sp_describe_undeclared_parameters = false;
	}
	return target_attnums;
}

/*
 * Returns a list of ResTargets constructed from the where clause provided, using
 * the left hand side of the assignment (assumed to be intended as column names).
 */
List *
handle_where_clause_restargets_left(ParseState *pstate, Node *w_clause, List *extra_restargets, bool is_sp_describe_undeclared_parameters)
{
	/*
	 * Construct a ResTarget and append it to the list.
	 */
	ColumnRef  *ref;
	String	   *field;
	char	   *name;
	int			attrno;

	if (is_sp_describe_undeclared_parameters && !is_supported_case_sp_describe_undeclared_parameters)
		return extra_restargets;

	if (w_clause && nodeTag(w_clause) == T_A_Expr)
	{
		A_Expr	   *where_clause = (A_Expr *) w_clause;
		ResTarget  *res;

		if (nodeTag(where_clause->lexpr) != T_ColumnRef)
		{
			if (is_sp_describe_undeclared_parameters)
			{
				is_supported_case_sp_describe_undeclared_parameters = false;
				return extra_restargets;
			}
		}
		ref = (ColumnRef *) where_clause->lexpr;
		field = linitial(ref->fields);
		name = field->sval;
		attrno = attnameAttNum(pstate->p_target_relation, name, false);
		if (attrno == InvalidAttrNumber)
		{
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_COLUMN),
					 errmsg("column \"%s\" of relation \"%s\" does not exist",
							name,
							RelationGetRelationName(pstate->p_target_relation))));
		}
		res = (ResTarget *) palloc(sizeof(ResTarget));
		res->type = ref->type;
		res->name = field->sval;
		res->indirection = NIL; /* Unused for now */
		res->val = (Node *) ref;	/* Store the ColumnRef here if needed */
		res->location = ref->location;

		return lappend(extra_restargets, res);
	}
	else if (w_clause && nodeTag(w_clause) == T_BoolExpr)
	{
		BoolExpr   *where_clause = (BoolExpr *) w_clause;
		ListCell   *lc;

		foreach(lc, where_clause->args)
		{
			Expr	   *arg = (Expr *) lfirst(lc);
			A_Expr	   *xpr;
			ResTarget  *res;

			switch (arg->type)
			{
				case T_A_Expr:
					{
						xpr = (A_Expr *) arg;

						if (nodeTag(xpr->lexpr) != T_ColumnRef)
						{
							if (is_sp_describe_undeclared_parameters)
							{
								is_supported_case_sp_describe_undeclared_parameters = false;
								return extra_restargets;
							}
						}
						ref = (ColumnRef *) xpr->lexpr;
						field = linitial(ref->fields);
						name = field->sval;
						attrno = attnameAttNum(pstate->p_target_relation, name, false);
						if (attrno == InvalidAttrNumber)
						{
							ereport(ERROR,
									(errcode(ERRCODE_UNDEFINED_COLUMN),
									 errmsg("column \"%s\" of relation \"%s\" does not exist",
											name,
											RelationGetRelationName(pstate->p_target_relation))));
						}
						res = (ResTarget *) palloc(sizeof(ResTarget));
						res->type = ref->type;
						res->name = field->sval;
						res->indirection = NIL; /* Unused for now */
						res->val = (Node *) ref;	/* Store the ColumnRef
													 * here if needed */
						res->location = ref->location;

						extra_restargets = lappend(extra_restargets, res);
						break;
					}
				case T_BoolExpr:
					extra_restargets = handle_where_clause_restargets_left(pstate, (Node *) arg, extra_restargets, is_sp_describe_undeclared_parameters);
					break;
				default:
					break;
			}
		}
		return extra_restargets;
	}
	else
	{
		if (is_sp_describe_undeclared_parameters)
			is_supported_case_sp_describe_undeclared_parameters = false;
	}
	return extra_restargets;
}

/*
 * Returns a list of ResTargets constructed from the where clause provided, using
 * the right hand side of the assignment (assumed to be values/parameters).
 */
List *
handle_where_clause_restargets_right(ParseState *pstate, Node *w_clause, List *extra_restargets, bool is_sp_describe_undeclared_parameters)
{
	/*
	 * Construct a ResTarget and append it to the list.
	 */
	ColumnRef  *ref;
	String	   *field;
	ResTarget  *res;

	if (is_sp_describe_undeclared_parameters && !is_supported_case_sp_describe_undeclared_parameters)
		return extra_restargets;

	if (w_clause && nodeTag(w_clause) == T_A_Expr)
	{
		A_Expr	   *where_clause = (A_Expr *) w_clause;

		if (nodeTag(where_clause->rexpr) != T_ColumnRef)
		{
			if (is_sp_describe_undeclared_parameters)
			{
				is_supported_case_sp_describe_undeclared_parameters = false;
				return extra_restargets;
			}
		}
		ref = (ColumnRef *) where_clause->rexpr;
		field = linitial(ref->fields);
		res = (ResTarget *) palloc(sizeof(ResTarget));
		res->type = ref->type;
		res->name = field->sval;
		res->indirection = NIL; /* Unused for now */
		res->val = (Node *) ref;	/* Store the ColumnRef here if needed */
		res->location = ref->location;

		return lappend(extra_restargets, res);
	}
	else if (w_clause && nodeTag(w_clause) == T_BoolExpr)
	{
		BoolExpr   *where_clause = (BoolExpr *) w_clause;
		ListCell   *lc;

		foreach(lc, where_clause->args)
		{
			Expr	   *arg = (Expr *) lfirst(lc);
			A_Expr	   *xpr;

			switch (arg->type)
			{
				case T_A_Expr:
					{
						xpr = (A_Expr *) arg;

						if (nodeTag(xpr->rexpr) != T_ColumnRef)
						{
							if (is_sp_describe_undeclared_parameters)
							{
								is_supported_case_sp_describe_undeclared_parameters = false;
								return extra_restargets;
							}
						}
						ref = (ColumnRef *) xpr->rexpr;
						field = linitial(ref->fields);
						res = (ResTarget *) palloc(sizeof(ResTarget));
						res->type = ref->type;
						res->name = field->sval;
						res->indirection = NIL; /* Unused for now */
						res->val = (Node *) ref;	/* Store the ColumnRef
													 * here if needed */
						res->location = ref->location;

						extra_restargets = lappend(extra_restargets, res);
						break;
					}
				case T_BoolExpr:
					extra_restargets = handle_where_clause_restargets_right(pstate, (Node *) arg, extra_restargets, is_sp_describe_undeclared_parameters);
					break;
				default:
					break;
			}
		}
		return extra_restargets;
	}
	else
	{
		if (is_sp_describe_undeclared_parameters)
			is_supported_case_sp_describe_undeclared_parameters = false;
	}
	return extra_restargets;
}

/*
 * Internal function used by procedure sys.sp_describe_undeclared_parameters
 * Currently only support the use case of 'INSERT ... VALUES (@P1, @P2, ...)'.
 */
Datum
sp_describe_undeclared_parameters_internal(PG_FUNCTION_ARGS)
{
	/* SRF related things to keep enough state between calls */
	FuncCallContext *funcctx;
	int			call_cntr;
	int			max_calls;
	TupleDesc	tupdesc;
	AttInMetadata *attinmeta;

	ANTLR_result result;
	List	   *raw_parsetree_list;
	ListCell   *list_item;
	InlineCodeBlockArgs *args;
	UndeclaredParams *undeclaredparams;

	PG_TRY();
	{
		if (SRF_IS_FIRSTCALL())
		{
			/*
			 * In the first call of the SRF, we do all the processing, and store
			 * the result and state information in a UndeclaredParams struct in
			 * funcctx->user_fctx
			 */
			MemoryContext oldcontext;
			char	   *batch;
			char	   *parsedbatch;
			char	   *params;
			int			sql_dialect_value_old;

			SelectStmt *select_stmt;
			List	   *values_list = NIL;
			ListCell   *lc;
			int			numresults = 0;
			int			num_target_attnums = 0;
			RawStmt    *parsetree;
			InsertStmt *insert_stmt = NULL;
			UpdateStmt *update_stmt = NULL;
			DeleteStmt *delete_stmt = NULL;
			RangeVar   *relation;
			Oid			relid;
			Relation	r;
			List	   *target_attnums = NIL;
			List	   *extra_restargets = NIL;
			ParseState *pstate;
			int			relname_len;
			List	   *cols;
			int			target_attnum_i;
			int			target_attnums_len;
			NodeTag		node_type = T_Invalid;


			funcctx = SRF_FIRSTCALL_INIT();
			oldcontext = MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);

			get_call_result_type(fcinfo, NULL, &tupdesc);
			attinmeta = TupleDescGetAttInMetadata(tupdesc);
			funcctx->attinmeta = attinmeta;

			undeclaredparams = (UndeclaredParams *) palloc0(sizeof(UndeclaredParams));
			funcctx->user_fctx = (void *) undeclaredparams;

			batch = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
			params = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));

			/* First, pass the batch to the ANTLR parser */
			if (batch)
				result = antlr_parser_cpp(batch);
			else
			{
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_FUNCTION),
						 errmsg("Procedure expects parameter '@tsql' of type 'nvarchar(max)'")));
			}

			if (!result.success)
				report_antlr_error(result);

			/*
			 * For the currently supported use case, the parse result should
			 * contain two statements, INIT and EXECSQL. The EXECSQL statement
			 * should be an INSERT statement with VALUES clause.
			 */
			if (!pltsql_parse_result ||
				list_length(pltsql_parse_result->body) != 2 ||
				((PLtsql_stmt *) lsecond(pltsql_parse_result->body))->cmd_type != PLTSQL_STMT_EXECSQL)
			{
				is_supported_case_sp_describe_undeclared_parameters = false;
			}
			else
			{
				parsedbatch = ((PLtsql_stmt_execsql *) lsecond(pltsql_parse_result->body))->sqlstmt->query;

				args = create_args(0);
				if (params)
					read_param_def(args, params);

				/* Next, pass the ANTLR-parsed batch to the backend parser */
				sql_dialect_value_old = sql_dialect;
				sql_dialect = SQL_DIALECT_TSQL;
				raw_parsetree_list = pg_parse_query(parsedbatch);
				is_supported_case_sp_describe_undeclared_parameters = list_length(raw_parsetree_list) != 1 ? false: true;
				if (is_supported_case_sp_describe_undeclared_parameters)
				{
					list_item = list_head(raw_parsetree_list);
					parsetree = lfirst_node(RawStmt, list_item);
					node_type = nodeTag(parsetree->stmt);
				}
			}

			if (is_supported_case_sp_describe_undeclared_parameters)
			{
				/*
				 * Analyze the parsed statement to suggest types for undeclared
				 * parameters
				 */
				switch (node_type)
				{
					case T_InsertStmt:
						rewrite_object_refs(parsetree->stmt);
						sql_dialect = sql_dialect_value_old;
						insert_stmt = (InsertStmt *) parsetree->stmt;
						relation = insert_stmt->relation;
						relid = RangeVarGetRelid(relation, NoLock, false);
						r = relation_open(relid, AccessShareLock);
						pstate = (ParseState *) palloc0(sizeof(ParseState));
						pstate->p_target_relation = r;
						cols = checkInsertTargets(pstate, insert_stmt->cols, &target_attnums);
						break;
					case T_UpdateStmt:
						rewrite_object_refs(parsetree->stmt);
						sql_dialect = sql_dialect_value_old;
						update_stmt = (UpdateStmt *) parsetree->stmt;
						relation = update_stmt->relation;
						relid = RangeVarGetRelid(relation, NoLock, false);
						r = relation_open(relid, AccessShareLock);
						pstate = (ParseState *) palloc0(sizeof(ParseState));
						pstate->p_target_relation = r;
						cols = list_copy(update_stmt->targetList);

						/*
						 * Add attnums to cols based on targetList
						 */
						foreach(lc, cols)
						{
							ResTarget  *col = (ResTarget *) lfirst(lc);
							char	   *name = col->name;
							int			attrno;

							attrno = attnameAttNum(pstate->p_target_relation, name, false);
							if (attrno == InvalidAttrNumber)
							{
								ereport(ERROR,
										(errcode(ERRCODE_UNDEFINED_COLUMN),
										errmsg("column \"%s\" of relation \"%s\" does not exist",
												name,
												RelationGetRelationName(pstate->p_target_relation))));
							}
							target_attnums = lappend_int(target_attnums, attrno);
						}
						target_attnums = handle_where_clause_attnums(pstate, update_stmt->whereClause, target_attnums, true);
						extra_restargets = handle_where_clause_restargets_left(pstate, update_stmt->whereClause, extra_restargets, true);

						cols = list_concat_copy(cols, extra_restargets);
						break;
					case T_DeleteStmt:
						rewrite_object_refs(parsetree->stmt);
						sql_dialect = sql_dialect_value_old;
						delete_stmt = (DeleteStmt *) parsetree->stmt;
						relation = delete_stmt->relation;
						relid = RangeVarGetRelid(relation, NoLock, false);
						r = relation_open(relid, AccessShareLock);
						pstate = (ParseState *) palloc0(sizeof(ParseState));
						pstate->p_target_relation = r;
						cols = NIL;

						/*
						 * Add attnums to cols based on targetList
						 */
						foreach(lc, cols)
						{
							ResTarget  *col = (ResTarget *) lfirst(lc);
							char	   *name = col->name;
							int			attrno;

							attrno = attnameAttNum(pstate->p_target_relation, name, false);
							if (attrno == InvalidAttrNumber)
							{
								ereport(ERROR,
										(errcode(ERRCODE_UNDEFINED_COLUMN),
										errmsg("column \"%s\" of relation \"%s\" does not exist",
												name,
												RelationGetRelationName(pstate->p_target_relation))));
							}
							target_attnums = lappend_int(target_attnums, attrno);
						}
						target_attnums = handle_where_clause_attnums(pstate, delete_stmt->whereClause, target_attnums, true);
						extra_restargets = handle_where_clause_restargets_left(pstate, delete_stmt->whereClause, extra_restargets, true);

						cols = list_concat_copy(cols, extra_restargets);
						break;
					default:
						is_supported_case_sp_describe_undeclared_parameters = false;
						break;
				}
			}

			if (is_supported_case_sp_describe_undeclared_parameters)
			{
				undeclaredparams->tablename = (char *) palloc(NAMEDATALEN);
				relname_len = strlen(relation->relname);
				strncpy(undeclaredparams->tablename, relation->relname, NAMEDATALEN);
				undeclaredparams->tablename[relname_len] = '\0';
				undeclaredparams->schemaoid = RelationGetNamespace(r);
				undeclaredparams->reloid = RelationGetRelid(r);

				undeclaredparams->targetattnums = (int *) palloc(sizeof(int) * list_length(target_attnums));
				undeclaredparams->targetcolnames = (char **) palloc(sizeof(char *) * list_length(target_attnums));
			

				/* Record attnums and column names of the target table */
				target_attnum_i = 0;
				target_attnums_len = list_length(target_attnums);
				while (target_attnum_i < target_attnums_len)
				{
					ListCell   *lc1;
					ResTarget  *col;
					int			colname_len;

					lc1 = list_nth_cell(target_attnums, target_attnum_i);
					undeclaredparams->targetattnums[num_target_attnums] = lfirst_int(lc1);

					col = (ResTarget *) list_nth(cols, target_attnum_i);
					colname_len = strlen(col->name);
					undeclaredparams->targetcolnames[num_target_attnums] = (char *) palloc(NAMEDATALEN);
					strncpy(undeclaredparams->targetcolnames[num_target_attnums], col->name, NAMEDATALEN);
					undeclaredparams->targetcolnames[num_target_attnums][colname_len] = '\0';

					target_attnum_i += 1;
					num_target_attnums += 1;
				}

				relation_close(r, AccessShareLock);
				pfree(pstate);

				/*
				 * Parse the list of parameters, and determine which and how many are
				 * undeclared.
				 */
				switch (nodeTag(parsetree->stmt))
				{
					case T_InsertStmt:
						select_stmt = (SelectStmt *) insert_stmt->selectStmt;
						values_list = select_stmt->valuesLists;
						break;
					case T_UpdateStmt:

						/*
						 * In an UPDATE statement, we could have both SET and WHERE
						 * with undeclared parameters. That's targetList (SET ...) and
						 * whereClause (WHERE ...)
						 */
						values_list = list_make1(handle_where_clause_restargets_right(pstate, update_stmt->whereClause, update_stmt->targetList, true));
						break;
					case T_DeleteStmt:
						values_list = list_make1(handle_where_clause_restargets_right(pstate, delete_stmt->whereClause, NIL, true));
						break;
					default:
						is_supported_case_sp_describe_undeclared_parameters = false;
						break;
				}

				if (is_supported_case_sp_describe_undeclared_parameters && !(list_length(values_list) > 1))
				{
					foreach(lc, values_list)
					{
						List	   *sublist = lfirst(lc);
						ListCell   *sublc;
						int			numvalues = 0;
						int			numtotalvalues = list_length(sublist);

						if (!is_supported_case_sp_describe_undeclared_parameters)
							break;

						undeclaredparams->paramnames = (char **) palloc(sizeof(char *) * numtotalvalues);
						undeclaredparams->paramindexes = (int *) palloc(sizeof(int) * numtotalvalues);
						if (list_length(sublist) != num_target_attnums)
						{
							ereport(ERROR,
									(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
									errmsg("Column name or number of supplied values does not match table definition.")));
						}
						foreach(sublc, sublist)
						{
							ColumnRef  *columnref = NULL;
							ResTarget  *res;
							List	   *fields;
							ListCell   *fieldcell;

							if (!is_supported_case_sp_describe_undeclared_parameters)
								break;

							/*
							 * Tack on WHERE clause for the same as above, for UPDATE and
							 * DELETE statements.
							 */
							switch (nodeTag(parsetree->stmt))
							{
								case T_InsertStmt:
									columnref = lfirst(sublc);
									break;
								case T_UpdateStmt:
								case T_DeleteStmt:
									res = lfirst(sublc);
									if (nodeTag(res->val) != T_ColumnRef)
									{
										is_supported_case_sp_describe_undeclared_parameters = false;
										break;
									}
									columnref = (ColumnRef *) res->val;
									break;
								default:
									break;
							}

							if (is_supported_case_sp_describe_undeclared_parameters)
								fields = columnref->fields;

							if (is_supported_case_sp_describe_undeclared_parameters &&
								!(nodeTag(columnref) != T_ColumnRef &&
								nodeTag(parsetree->stmt) != T_DeleteStmt))
							{
								foreach(fieldcell, fields)
								{
									String	   *field = lfirst(fieldcell);

									/* Make sure it's a parameter reference */
									if (field->sval && field->sval[0] == '@')
									{
										int			i;
										bool		undeclared = true;

										/* Make sure it is not declared in @params */
										for (i = 0; i < args->numargs; ++i)
										{
											if (args->argnames && args->argnames[i] &&
												(strcmp(args->argnames[i], field->sval) == 0))
											{
												undeclared = false;
												break;
											}
										}
										if (undeclared)
										{
											int			paramname_len = strlen(field->sval);

											undeclaredparams->paramnames[numresults] = (char *) palloc(NAMEDATALEN);
											strncpy(undeclaredparams->paramnames[numresults], field->sval, NAMEDATALEN);
											undeclaredparams->paramnames[numresults][paramname_len] = '\0';
											undeclaredparams->paramindexes[numresults] = numvalues;
											numresults += 1;
										}
									}
								}
							}
							else
							{
								is_supported_case_sp_describe_undeclared_parameters = false;
								break;
							}
							numvalues += 1;
						}
					}
				}
				else
					is_supported_case_sp_describe_undeclared_parameters = false;
			}

			funcctx->max_calls = is_supported_case_sp_describe_undeclared_parameters ? numresults: 0;
			MemoryContextSwitchTo(oldcontext);
		}

		funcctx = SRF_PERCALL_SETUP();
		call_cntr = funcctx->call_cntr;
		max_calls = funcctx->max_calls;
		attinmeta = funcctx->attinmeta;
		undeclaredparams = funcctx->user_fctx;

		/*
		 * This is the main recursive work, to determine the appropriate parameter
		 * type for each parameter.
		 */
		if (call_cntr < max_calls)
		{
			char	  **values;
			HeapTuple	tuple;
			Datum result;
			int			col;
			int			numresultcols = 24;
			char	   *tempq =
			"SELECT "
			"CAST( 0 AS INT ) "		/* AS "parameter_ordinal"  -- Need to get
									* correct ordinal number in code. */
			", CAST( NULL AS sysname ) COLLATE sys.database_default "	/* AS "name"  -- Need to get correct
											* parameter name in code. */
			", CASE T2.name COLLATE sys.database_default "
			"WHEN \'bigint\' COLLATE sys.database_default THEN 127 "
			"WHEN \'binary\' COLLATE sys.database_default THEN 173 "
			"WHEN \'bit\' COLLATE sys.database_default THEN 104 "
			"WHEN \'char\' COLLATE sys.database_default THEN 175 "
			"WHEN \'date\' COLLATE sys.database_default THEN 40 "
			"WHEN \'datetime\' COLLATE sys.database_default THEN 61 "
			"WHEN \'datetime2\' COLLATE sys.database_default THEN 42 "
			"WHEN \'datetimeoffset\' COLLATE sys.database_default THEN 43 "
			"WHEN \'decimal\' COLLATE sys.database_default THEN 106 "
			"WHEN \'float\' COLLATE sys.database_default THEN 62 "
			"WHEN \'image\' COLLATE sys.database_default THEN 34 "
			"WHEN \'int\' COLLATE sys.database_default THEN 56 "
			"WHEN \'money\' COLLATE sys.database_default THEN 60 "
			"WHEN \'nchar\' COLLATE sys.database_default THEN 239 "
			"WHEN \'ntext\' COLLATE sys.database_default THEN 99 "
			"WHEN \'numeric\' COLLATE sys.database_default THEN 108 "
			"WHEN \'nvarchar\' COLLATE sys.database_default THEN 231 "
			"WHEN \'real\' COLLATE sys.database_default THEN 59 "
			"WHEN \'smalldatetime\' COLLATE sys.database_default THEN 58 "
			"WHEN \'smallint\' COLLATE sys.database_default THEN 52 "
			"WHEN \'smallmoney\' COLLATE sys.database_default THEN 122 "
			"WHEN \'text\' COLLATE sys.database_default THEN 35 "
			"WHEN \'time\' COLLATE sys.database_default THEN 41 "
			"WHEN \'tinyint\' COLLATE sys.database_default THEN 48 "
			"WHEN \'uniqueidentifier\' COLLATE sys.database_default THEN 36 "
			"WHEN \'varbinary\' COLLATE sys.database_default THEN 165 "
			"WHEN \'varchar\' COLLATE sys.database_default THEN 167 "
			"WHEN \'xml\' COLLATE sys.database_default THEN 241 "
			"ELSE CASE "
				"WHEN t.typbasetype = 0 THEN "
					"CAST(a.atttypid AS int) "
				"ELSE "
					"CAST(t.typbasetype AS int) "
				"END " 
			"END "					/* AS "suggested_system_type_id" */
			", CASE T2.name COLLATE sys.database_default "
			"WHEN \'decimal\' COLLATE sys.database_default THEN \'decimal(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_precision_helper(T2.name, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_precision_helper(T2.name, t.typtypmod) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \',\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_scale_helper(T2.name, a.atttypmod, false) "
					"ELSE "
						"sys.tsql_type_scale_helper(T2.name, t.typtypmod, false) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'numeric\' COLLATE sys.database_default THEN \'numeric(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_precision_helper(T2.name, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_precision_helper(T2.name, t.typtypmod) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \',\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_scale_helper(T2.name, a.atttypmod, false) "
					"ELSE "
						"sys.tsql_type_scale_helper(T2.name, t.typtypmod, false) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'char\' COLLATE sys.database_default THEN \'char(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'nchar\' COLLATE sys.database_default THEN \'nchar(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END /2 AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'binary\' COLLATE sys.database_default THEN \'binary(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'datetime2\' COLLATE sys.database_default THEN \'datetime2(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_scale_helper(T2.name, a.atttypmod, false) "
					"ELSE "
						"sys.tsql_type_scale_helper(T2.name, t.typtypmod, false) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'datetimeoffset\' COLLATE sys.database_default THEN \'datetimeoffset(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_scale_helper(T2.name, a.atttypmod, false) "
					"ELSE "
						"sys.tsql_type_scale_helper(T2.name, t.typtypmod, false) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default  + \')\' COLLATE sys.database_default "
			"WHEN \'time\' COLLATE sys.database_default THEN \'time(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_scale_helper(T2.name, a.atttypmod, false) "
					"ELSE "
						"sys.tsql_type_scale_helper(T2.name, t.typtypmod, false) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"WHEN \'varchar\' COLLATE sys.database_default THEN "
			"CASE WHEN CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  = -1 THEN \'varchar(max)\' COLLATE sys.database_default "
			"ELSE \'varchar(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"END "
			"WHEN \'nvarchar\' COLLATE sys.database_default THEN "
			"CASE WHEN CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  = -1 THEN \'nvarchar(max)\' COLLATE sys.database_default "
			"ELSE \'nvarchar(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END /2 AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"END "
			"WHEN \'varbinary\' COLLATE sys.database_default THEN "
			"CASE WHEN CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  = -1 THEN \'varbinary(max)\' COLLATE sys.database_default "
			"ELSE \'varbinary(\' COLLATE sys.database_default + CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  AS sys.VARCHAR(10) ) COLLATE sys.database_default + \')\' COLLATE sys.database_default "
			"END "
			"ELSE T2.name COLLATE sys.database_default "
			"END "					/* AS "suggested_system_type_name" */
			", CASE T2.name COLLATE sys.database_default "
			"WHEN \'image\' COLLATE sys.database_default THEN -1 "
			"WHEN \'ntext\' COLLATE sys.database_default THEN -1 "
			"WHEN \'text\' COLLATE sys.database_default THEN -1 "
			"ELSE CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  "
			"END  "					/* AS "suggested_max_length" */
			", CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_precision_helper(T2.name, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_precision_helper(T2.name, t.typtypmod) "
				"END "		/* AS "suggested_precision" */
			", CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_scale_helper(T2.name, a.atttypmod, false) "
					"ELSE "
						"sys.tsql_type_scale_helper(T2.name, t.typtypmod, false) "
				"END "			/* AS "suggested_scale" */
			", CASE WHEN T2.user_type_id = T2.system_type_id THEN CAST( NULL AS INT ) ELSE T2.user_type_id END "	/* AS
																												* "suggested_user_type_id" */
			", CASE WHEN T2.user_type_id = T2.system_type_id THEN CAST( NULL AS sysname) COLLATE sys.database_default ELSE DB_NAME() COLLATE sys.database_default END " /* AS
																											* "suggested_user_type_database" */
			", CASE WHEN T2.user_type_id = T2.system_type_id THEN CAST( NULL AS sysname) COLLATE sys.database_default ELSE SCHEMA_NAME( T2.schema_id ) COLLATE sys.database_default END "	/* AS
																																* "suggested_user_type_schema" */
			", CASE WHEN T2.user_type_id = T2.system_type_id THEN CAST( NULL AS sysname) COLLATE sys.database_default ELSE T2.name COLLATE sys.database_default END "	/* AS
																											* "suggested_user_type_name" */
			", CAST( NULL AS NVARCHAR(4000) ) COLLATE sys.database_default " /* AS
												* "suggested_assembly_qualified_type_name" */
			", CAST( NULL AS INT )  "				/* AS "suggested_xml_collection_id", equivalent to sys.columns.xml_collection_id */
			", CAST( NULL AS sysname ) COLLATE sys.database_default "	/* AS
											* "suggested_xml_collection_database" */
			", CAST( NULL AS sysname ) COLLATE sys.database_default "	/* AS
											* "suggested_xml_collection_schema" */
			", CAST( NULL AS sysname ) COLLATE sys.database_default "	/* AS "suggested_xml_collection_name" */
			", CAST(0 AS sys.bit) "	/* AS "suggested_is_xml_document", equivalent to sys.columns.is_xml_document */
			", CAST( 0 AS BIT ) "	/* AS "suggested_is_case_sensitive" */
			", CAST( 0 AS BIT ) "	/* AS "suggested_is_fixed_length_clr_type" */
			", CAST( 1 AS BIT ) "	/* AS "suggested_is_input" */
			", CAST( 0 AS BIT ) "	/* AS "suggested_is_output" */
			", CAST( NULL AS sysname ) COLLATE sys.database_default "	/* AS "formal_parameter_name" */
			", CASE T2.name COLLATE sys.database_default "
			"WHEN \'tinyint\' COLLATE sys.database_default THEN 38 "
			"WHEN \'smallint\' COLLATE sys.database_default THEN 38 "
			"WHEN \'int\' COLLATE sys.database_default THEN 38 "
			"WHEN \'bigint\' COLLATE sys.database_default THEN 38 "
			"WHEN \'float\' COLLATE sys.database_default THEN 109 " 
			"WHEN \'real\' COLLATE sys.database_default THEN 109 "
			"WHEN \'smallmoney\' COLLATE sys.database_default THEN 110 "
			"WHEN \'money\' COLLATE sys.database_default THEN 110 "
			"WHEN \'smalldatetime\' COLLATE sys.database_default THEN 111 "
			"WHEN \'datetime\' COLLATE sys.database_default THEN 111 "
			"WHEN \'binary\' COLLATE sys.database_default THEN 173 "
			"WHEN \'bit\' COLLATE sys.database_default THEN 104 "
			"WHEN \'char\' COLLATE sys.database_default THEN 175 "
			"WHEN \'date\' COLLATE sys.database_default THEN 40 "
			"WHEN \'datetime2\' COLLATE sys.database_default THEN 42 "
			"WHEN \'datetimeoffset\' COLLATE sys.database_default THEN 43 "
			"WHEN \'decimal\' COLLATE sys.database_default THEN 106 "
			"WHEN \'image\' COLLATE sys.database_default THEN 34 "
			"WHEN \'nchar\' COLLATE sys.database_default THEN 239 "
			"WHEN \'ntext\' COLLATE sys.database_default THEN 99 "
			"WHEN \'numeric\' COLLATE sys.database_default THEN 108 "
			"WHEN \'nvarchar\' COLLATE sys.database_default THEN 231 "
			"WHEN \'text\' COLLATE sys.database_default THEN 35 "
			"WHEN \'time\' COLLATE sys.database_default THEN 41 "
			"WHEN \'uniqueidentifier\' COLLATE sys.database_default THEN 36 "
			"WHEN \'varbinary\' COLLATE sys.database_default THEN 165 "
			"WHEN \'varchar\' COLLATE sys.database_default THEN 167 "
			"WHEN \'xml\' COLLATE sys.database_default THEN 241 "
			"ELSE CASE "
					"WHEN t.typbasetype = 0 THEN " 
						"CAST(a.atttypid AS int) "
					"ELSE "
						"CAST(t.typbasetype AS int) "
				"END " 
			"END "					/* AS "suggested_tds_type_id" */
			", CASE T2.name COLLATE sys.database_default "
			"WHEN \'nvarchar\' COLLATE sys.database_default THEN "
				"CASE WHEN CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  = -1 THEN 65535 "
				"ELSE CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  "
				"END "
			"WHEN \'varbinary\' COLLATE sys.database_default THEN "
				"CASE WHEN CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  = -1 THEN 65535 "
				"ELSE CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  "
				"END "
			"WHEN \'varchar\' COLLATE sys.database_default THEN "
				"CASE WHEN CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  = -1 THEN 65535 "
				"ELSE CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  "
				"END "
			"WHEN \'decimal\' COLLATE sys.database_default THEN 17 "
			"WHEN \'numeric\' COLLATE sys.database_default THEN 17 "
			"WHEN \'xml\' COLLATE sys.database_default THEN 8100 "
			"WHEN \'image\' COLLATE sys.database_default THEN 2147483647 "
			"WHEN \'text\' COLLATE sys.database_default THEN 2147483647 "
			"WHEN \'ntext\' COLLATE sys.database_default THEN 2147483646 "
			"ELSE CAST( CASE "
					"WHEN a.atttypmod != -1 THEN "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, a.atttypmod) "
					"ELSE "
						"sys.tsql_type_max_length_helper(T2.name, a.attlen, t.typtypmod) "
				"END  AS INT ) "
			"END "					/* AS "suggested_tds_length" */
			"FROM pg_attribute AS a "
			"JOIN sys.types AS T2 ON a.atttypid = T2.user_type_id "
			"JOIN pg_type AS t ON T2.user_type_id = t.oid "
			", sys.translate_pg_type_to_tsql(t.typbasetype) AS tsql_base_type_name "
			"WHERE a.attrelid = %d "
			"AND T2.system_type_id = T2.user_type_id "
			"AND a.attname = \'%s\' COLLATE sys.database_default ";

			char       *query = psprintf(tempq,
										undeclaredparams->reloid,
										undeclaredparams->targetcolnames[undeclaredparams->paramindexes[call_cntr]]);

			int			rc = SPI_execute(query, true, 1);

			if (rc != SPI_OK_SELECT)
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("SPI_execute failed: %s", SPI_result_code_string(rc))));
			if (SPI_processed == 0)
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("SPI_execute returned no rows: %s", query)));

			values = (char **) palloc(numresultcols * sizeof(char *));

			/*
			 * This sets the parameter ordinal attribute correctly, since the
			 * above query can't infer that information
			 */
			values[0] = psprintf("%d", call_cntr + 1);
			/* Then, pull the appropriate parameter name from the data type */
			values[1] = undeclaredparams->paramnames[call_cntr];
			for (col = 2; col < numresultcols; col++)
			{
				values[col] = SPI_getvalue(SPI_tuptable->vals[0],
										SPI_tuptable->tupdesc, col + 1);
			}

			tuple = BuildTupleFromCStrings(attinmeta, values);
			result = HeapTupleGetDatum(tuple);

			SPI_freetuptable(SPI_tuptable);
			SRF_RETURN_NEXT(funcctx, result);
		}
		else
		{
			/* Set the value again so that it is not left as false */
			is_supported_case_sp_describe_undeclared_parameters = true;
			SRF_RETURN_DONE(funcctx);
		}
	}
	PG_CATCH();
	{
		is_supported_case_sp_describe_undeclared_parameters = true;
		PG_RE_THROW();
	}
	PG_END_TRY();
}

/*
 * Internal function used by procedure xp_qv.
 * The xp_qv procedure is called by SSMS. Only the minimum implementation is required.
 */
Datum
xp_qv_internal(PG_FUNCTION_ARGS)
{
	PG_RETURN_INT32(0);
}

/*
 * Internal function to create the xp_qv procedure in master.dbo schema.
 * Some applications invoke this referencing master.dbo.xp_qv
 */
Datum
create_xp_qv_in_master_dbo_internal(PG_FUNCTION_ARGS)
{
	char	   *query = NULL;
	int			rc = -1;

	char	   *tempq = "CREATE OR REPLACE PROCEDURE %s.xp_qv(IN SYS.NVARCHAR(256), IN SYS.NVARCHAR(256))"
	"AS \'babelfishpg_tsql\', \'xp_qv_internal\' LANGUAGE C";

	char	   *dbo_scm = get_dbo_schema_name("master");

	query = psprintf(tempq, dbo_scm);

	pfree(dbo_scm);

	if ((rc = SPI_connect()) != SPI_OK_CONNECT)
		elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));

	if ((rc = SPI_execute(query, false, 1)) < 0)
		elog(ERROR, "SPI_execute failed: %s", SPI_result_code_string(rc));

	if ((rc = SPI_finish()) != SPI_OK_FINISH)
		elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));

	PG_RETURN_INT32(0);
}

/*
 * Internal function used by procedure xp_instance_regread.
 * The xp_instance_regread procedure is called by SSMS. Only the minimum implementation is required.
 */
Datum
xp_instance_regread_internal(PG_FUNCTION_ARGS)
{
	int			nargs = PG_NARGS() - 1;

	/* Get data type OID of last parameter, which should be the OUT parameter. */
	Oid			argtypeid = get_fn_expr_argtype(fcinfo->flinfo, nargs);

	HeapTuple	tuple;
	HeapTupleHeader result;
	TupleDesc	tupdesc;
	bool		isnull = true;
	Datum		values[1];

	tupdesc = CreateTemplateTupleDesc(1);

	if (argtypeid == INT4OID)
	{
		values[0] = (Datum) NULL;
		TupleDescInitEntry(tupdesc, (AttrNumber) 1, "out_param", INT4OID, -1, 0);
	}

	else
	{
		values[0] = CStringGetDatum(NULL);
		TupleDescInitEntry(tupdesc, (AttrNumber) 1, "out_param", CSTRINGOID, -1, 0);
	}

	tupdesc = BlessTupleDesc(tupdesc);
	tuple = heap_form_tuple(tupdesc, values, &isnull);

	result = (HeapTupleHeader) palloc(tuple->t_len);

	memcpy(result, tuple->t_data, tuple->t_len);

	heap_freetuple(tuple);
	ReleaseTupleDesc(tupdesc);

	PG_RETURN_HEAPTUPLEHEADER(result);
}

/*
 * Internal function to create the xp_instance_regread procedure in master.dbo schema.
 * Some applications invoke this referencing master.dbo.xp_instance_regread
 */
Datum
create_xp_instance_regread_in_master_dbo_internal(PG_FUNCTION_ARGS)
{
	char	   *query = NULL;
	char	   *query2 = NULL;
	int			rc = -1;

	char	   *tempq = "CREATE OR REPLACE PROCEDURE %s.xp_instance_regread(IN p1 sys.nvarchar(512), IN p2 sys.sysname, IN p3 sys.nvarchar(512), INOUT out_param int)"
	"AS \'babelfishpg_tsql\', \'xp_instance_regread_internal\' LANGUAGE C";

	char	   *tempq2 = "CREATE OR REPLACE PROCEDURE %s.xp_instance_regread(IN p1 sys.nvarchar(512), IN p2 sys.sysname, IN p3 sys.nvarchar(512), INOUT out_param sys.nvarchar(512))"
	"AS \'babelfishpg_tsql\', \'xp_instance_regread_internal\' LANGUAGE C";

	char	   *dbo_scm = get_dbo_schema_name("master");

	query = psprintf(tempq, dbo_scm);
	query2 = psprintf(tempq2, dbo_scm);

	pfree(dbo_scm);

	if ((rc = SPI_connect()) != SPI_OK_CONNECT)
		elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));

	if ((rc = SPI_execute(query, false, 1)) < 0)
		elog(ERROR, "SPI_execute failed: %s", SPI_result_code_string(rc));

	if ((rc = SPI_execute(query2, false, 1)) < 0)
		elog(ERROR, "SPI_execute failed: %s", SPI_result_code_string(rc));

	if ((rc = SPI_finish()) != SPI_OK_FINISH)
		elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));

	PG_RETURN_INT32(0);
}

/* 
 * For Long Term, we might want to restrict some of the
 * extensions to be created only in sys.
 */
typedef struct allowed_extensions_data
{
	char *extn_name;
	bool restricted_to_sys;
} allowed_extensions_data;

/* Maintaining a proper defined list of supported extns. */
const allowed_extensions_data allowed_extns[] =
{
	{"pg_stat_statements", false},
	{"tds_fdw", false},
	{"fuzzystrmatch", false},
	{"vector", true}
};

const int allowed_extns_size = sizeof(allowed_extns) / sizeof(allowed_extensions_data);

Datum
sp_execute_postgresql(PG_FUNCTION_ARGS)
{
	List	   *parsetree_list;
	char	   *postgresStmt;
	Node	   *stmt;
	Node	   *parsetree;
	size_t		len;
	PlannedStmt *wrapper;
	const char *saved_dialect = GetConfigOption("babelfishpg_tsql.sql_dialect", true, true);
	Oid			current_user_id = GetUserId();
	const char *new_path = "public, \"$user\", sys, pg_catalog";
	int        save_nestlevel;

	save_nestlevel = NewGUCNestLevel();
	PG_TRY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", "postgres",
						GUC_CONTEXT_CONFIG,
						PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		postgresStmt = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));

		if (postgresStmt == NULL)
				ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
								errmsg("statement cannot be NULL")));

		/* Remove trailing whitespaces */
		len = strlen(postgresStmt);
		while (len > 0 && isspace(postgresStmt[len - 1]))
			postgresStmt[--len] = 0;

		/* check if input statement is empty after removing trailing spaces */
		if (len == 0)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("statement cannot be NULL")));

		parsetree_list = raw_parser(postgresStmt, RAW_PARSE_DEFAULT);

		if (list_length(parsetree_list) != 1)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					errmsg("expected 1 statement but got %d statements after parsing", list_length(parsetree_list))));

		stmt = ((RawStmt *) linitial(parsetree_list))->stmt;

		/* need to make a wrapper PlannedStmt */
		wrapper = makeNode(PlannedStmt);
		wrapper->commandType = CMD_UTILITY;
		wrapper->canSetTag = false;
		wrapper->utilityStmt = stmt;
		wrapper->stmt_location = 0;
		wrapper->stmt_len = len;

		parsetree = wrapper->utilityStmt;

		switch (nodeTag(parsetree))
		{
			case T_CreateExtensionStmt:
			{
				CreateExtensionStmt *crstmt = (CreateExtensionStmt *) parsetree;
				DefElem    *d_schema = NULL;
				ListCell   *lc;
				char	   *schemaName = NULL;
				bool ext_found = false;
				int i;

				for(i = 0; i < allowed_extns_size; i++)
				{
					if(!(strcmp(crstmt->extname, allowed_extns[i].extn_name)))
					{
						ext_found = true;
						break;
					}
				}

				if(!ext_found)
				{
					ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 		errmsg("'%s' extension creation is not supported", crstmt->extname)));
				}

				if (allowed_extns[i].restricted_to_sys)
				{
					bool explicit_opt = false;

					foreach (lc, crstmt->options)
					{
						DefElem *defel = (DefElem *) lfirst(lc);

						if (strcmp(defel->defname, "schema") == 0 && strcmp(defGetString(defel), "sys") == 0)
						{
							explicit_opt = true;
							break;
						}
					}

					if (!explicit_opt)
						ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 			errmsg("'%s' extension creation is restricted to 'sys' schema", crstmt->extname)));
				}

				if (!superuser_arg(GetSessionUserId()) || !role_is_sa(GetSessionUserId()))
				{
					ereport(ERROR,
						(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
	 					errmsg("permission denied to create extension")));
				}

				SetCurrentRoleId(GetSessionUserId(), false);
				set_config_option("search_path", new_path,
								   PGC_USERSET, PGC_S_SESSION,
								   GUC_ACTION_SAVE, true, 0, false);

				foreach(lc, crstmt->options)
				{
					DefElem    *defel = (DefElem *) lfirst(lc);
					if (strcmp(defel->defname, "schema") == 0)
					{
						d_schema = defel;
						schemaName = defGetString(d_schema);
					}
					if (strcmp(defel->defname, "cascade") == 0)
					{
						ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							errmsg("'cascade' is not yet supported in Babelfish")));
					}
				}

				if(schemaName != NULL && !(is_shared_schema(schemaName)))
				{
					ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							errmsg("extension creation in '%s' is not supported from TSQL", schemaName)));
				}

				/* do this step */
				ProcessUtility(wrapper,
							postgresStmt,
							false,
							PROCESS_UTILITY_QUERY,
							NULL,
							NULL,
							None_Receiver,
							NULL);

				/* make sure later steps can see the object created here */
				CommandCounterIncrement();
				break;
			}
			case T_DropStmt:
			{
				DropStmt *drstmt = (DropStmt *) parsetree;
				if (drstmt->removeType != OBJECT_EXTENSION)
				{
					ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						errmsg("only create/alter/drop extension statements are currently supported in Babelfish")));
				}
				SetCurrentRoleId(GetSessionUserId(), false);

				if(drstmt->behavior == DROP_CASCADE)
				{
					ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
								errmsg("'cascade' is not yet supported in Babelfish")));
				}

				/* do this step */
				ProcessUtility(wrapper,
							postgresStmt,
							false,
							PROCESS_UTILITY_QUERY,
							NULL,
							NULL,
							None_Receiver,
							NULL);

				/* make sure later steps can see the object created here */
				CommandCounterIncrement();
				break;
			}
			case T_AlterExtensionStmt:
			{
				SetCurrentRoleId(GetSessionUserId(), false);
				/* do this step */
				ProcessUtility(wrapper,
							postgresStmt,
							false,
							PROCESS_UTILITY_QUERY,
							NULL,
							NULL,
							None_Receiver,
							NULL);

				/* make sure later steps can see the object created here */
				CommandCounterIncrement();
				break;
			}
			case T_AlterObjectSchemaStmt:
			{
				ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					errmsg("alter extension schema is not currently supported in Babelfish")));
				break;
			}
			case  T_AlterExtensionContentsStmt:
			{
				ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					errmsg("alter extension to Add/Drop object in extension is not currently supported in Babelfish")));
				break;
			}
			default:
				ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						errmsg("only create/alter/drop extension statements are currently supported in Babelfish")));
				break;
		}
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
		SetCurrentRoleId(current_user_id, false);

	}
	AtEOXact_GUC(false, save_nestlevel);
	PG_END_TRY();
	PG_RETURN_VOID();
}

Datum
sp_addrole(PG_FUNCTION_ARGS)
{
	char	   *rolname,
			   *lowercase_rolname,
			   *ownername;
	size_t		len;
	char	   *physical_role_name;
	Oid			role_oid;
	List	   *parsetree_list;
	ListCell   *parsetree_item;
	const char *saved_dialect = GetConfigOption("babelfishpg_tsql.sql_dialect", true, true);

	PG_TRY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		rolname = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
		ownername = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));

		/* Role name is not NULL */
		if (rolname == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/*
		 * Ensure the database name input argument is lower-case, as all Babel
		 * role names are lower-case
		 */
		lowercase_rolname = str_tolower(rolname, strlen(rolname), DEFAULT_COLLATION_OID);

		/* Remove trailing whitespaces */
		len = strlen(lowercase_rolname);
		while (len > 0 && isspace(lowercase_rolname[len - 1]))
			lowercase_rolname[--len] = 0;

		/* check if role name is empty after removing trailing spaces */
		if (strlen(lowercase_rolname) == 0)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/*
		 * @ownername is not yet supported in babelfish. Throw an error if
		 * @ownername is passed either as an empty string or contains value
		 */
		if (ownername)
			ereport(ERROR, (errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							errmsg("The @ownername argument is not yet supported in Babelfish.")));

		/* Role name cannot contain '\' */
		if (strchr(lowercase_rolname, '\\') != NULL)
			ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							errmsg("'%s' is not a valid name because it contains invalid characters.", rolname)));

		/* Map the logical role name to its physical name in the database. */
		physical_role_name = get_physical_user_name(get_cur_db_name(), lowercase_rolname, false, true);
		role_oid = get_role_oid(physical_role_name, true);
		pfree(physical_role_name);

		/* Check if the user, group or role already exists */
		if (role_oid)
			ereport(ERROR,
					(errcode(ERRCODE_DUPLICATE_OBJECT),
					 errmsg("User, group, or role '%s' already exists in the current database.", rolname)));

		/* Remove trailing whitespaces */
		len = strlen(rolname);
		while (len > 0 && isspace(rolname[len - 1]))
			rolname[--len] = 0;

		/* Advance cmd counter to make the delete visible */
		CommandCounterIncrement();

		parsetree_list = gen_sp_addrole_subcmds(rolname);

		/* Run all subcommands */
		foreach(parsetree_item, parsetree_list)
		{
			Node	   *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 16;

			/* do this step */
			ProcessUtility(wrapper,
						   "(CREATE ROLE )",
						   false,
						   PROCESS_UTILITY_QUERY,
						   NULL,
						   NULL,
						   None_Receiver,
						   NULL);

			/* make sure later steps can see the object created here */
			CommandCounterIncrement();
		}
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
	}
	PG_END_TRY();
	PG_RETURN_VOID();
}

static List *
gen_sp_addrole_subcmds(const char *user)
{
	StringInfoData query;
	List	   *res;
	Node	   *stmt;
	CreateRoleStmt *rolestmt;
	List	   *user_options = NIL;

	initStringInfo(&query);
	appendStringInfo(&query, "CREATE ROLE dummy; ");
	res = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing", list_length(res))));

	stmt = parsetree_nth_stmt(res, 0);

	rolestmt = (CreateRoleStmt *) stmt;
	if (!IsA(rolestmt, CreateRoleStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a CreateRoleStmt")));

	rolestmt->role = pstrdup(str_tolower(user, strlen(user), DEFAULT_COLLATION_OID));
	rewrite_object_refs(stmt);

	/*
	 * Add original_user_name before hand because placeholder query "(CREATE
	 * ROLE )" is being passed that doesn't contain the user name.
	 */
	user_options = lappend(user_options,
						   makeDefElem("original_user_name",
									   (Node *) makeString((char *) user),
									   -1));
	rolestmt->options = list_concat(rolestmt->options, user_options);

	return res;
}

Datum
sp_droprole(PG_FUNCTION_ARGS)
{
	char	   *rolname,
			   *lowercase_rolname;
	size_t		len;
	char	   *physical_role_name;
	char	   *db_name = get_cur_db_name();
	Oid			role_oid;
	List	   *parsetree_list;
	ListCell   *parsetree_item;
	const char *saved_dialect = GetConfigOption("babelfishpg_tsql.sql_dialect", true, true);

	PG_TRY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		rolname = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));

		/* Role name is not NULL */
		if (rolname == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/*
		 * Ensure the database name input argument is lower-case, as all Babel
		 * role names are lower-case
		 */
		lowercase_rolname = str_tolower(rolname, strlen(rolname), DEFAULT_COLLATION_OID);

		/* Remove trailing whitespaces */
		len = strlen(lowercase_rolname);
		while (len > 0 && isspace(lowercase_rolname[len - 1]))
			lowercase_rolname[--len] = 0;

		/* check if role name is empty after removing trailing spaces */
		if (strlen(lowercase_rolname) == 0)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/* Map the logical role name to its physical name in the database. */
		physical_role_name = get_physical_user_name(db_name, lowercase_rolname, false, true);
		role_oid = get_role_oid(physical_role_name, true);
		pfree(physical_role_name);

		/* Check if the role does not exists */
		if (role_oid == InvalidOid || get_db_principal_kind(role_oid, db_name) != BBF_ROLE)
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("Cannot drop the role '%s', because it does not exist or you do not have permission.", rolname)));

		pfree(db_name);

		/* Advance cmd counter to make the delete visible */
		CommandCounterIncrement();

		parsetree_list = gen_sp_droprole_subcmds(lowercase_rolname);

		/* Run all subcommands */
		foreach(parsetree_item, parsetree_list)
		{
			Node	   *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 16;

			/* do this step */
			ProcessUtility(wrapper,
						   "(DROP ROLE )",
						   false,
						   PROCESS_UTILITY_QUERY,
						   NULL,
						   NULL,
						   None_Receiver,
						   NULL);

			/* make sure later steps can see the object created here */
			CommandCounterIncrement();
		}
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
	}
	PG_END_TRY();
	PG_RETURN_VOID();
}

static List *
gen_sp_droprole_subcmds(const char *user)
{
	StringInfoData query;
	List	   *res;
	Node	   *stmt;
	DropRoleStmt *dropstmt;

	initStringInfo(&query);
	appendStringInfo(&query, "DROP ROLE dummy; ");
	res = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing", list_length(res))));

	stmt = parsetree_nth_stmt(res, 0);
	dropstmt = (DropRoleStmt *) stmt;

	if (!IsA(dropstmt, DropRoleStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a DropRoleStmt")));

	if (user && dropstmt->roles)
	{
		RoleSpec   *tmp;

		/* Update the statement with given role name */
		tmp = (RoleSpec *) llast(dropstmt->roles);
		tmp->rolename = pstrdup(user);
	}
	return res;
}

Datum
sp_addrolemember(PG_FUNCTION_ARGS)
{
	char	   *rolname,
			   *lowercase_rolname;
	char	   *membername,
			   *lowercase_membername;
	size_t		len;
	char	   *physical_member_name;
	char	   *physical_role_name;
	char	   *db_name = get_cur_db_name();
	Oid			role_oid,
				member_oid;
	List	   *parsetree_list;
	ListCell   *parsetree_item;
	const char *saved_dialect = GetConfigOption("babelfishpg_tsql.sql_dialect", true, true);

	PG_TRY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		rolname = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
		membername = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));

		/* Role name, member name is not NULL */
		if (rolname == NULL || membername == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/*
		 * Ensure the database name input argument is lower-case, as all Babel
		 * role names, user names are lower-case
		 */
		lowercase_rolname = str_tolower(rolname, strlen(rolname), DEFAULT_COLLATION_OID);
		lowercase_membername = str_tolower(membername, strlen(membername), DEFAULT_COLLATION_OID);

		/* Remove trailing whitespaces in rolename and membername */
		len = strlen(lowercase_rolname);
		while (len > 0 && isspace(lowercase_rolname[len - 1]))
			lowercase_rolname[--len] = 0;
		len = strlen(lowercase_membername);
		while (len > 0 && isspace(lowercase_membername[len - 1]))
			lowercase_membername[--len] = 0;

		/*
		 * check if rolename/membername is empty after removing trailing
		 * spaces
		 */
		if (strlen(lowercase_rolname) == 0 || strlen(lowercase_membername) == 0)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/* Throws an error if role name and member name are same */
		if (strcmp(lowercase_rolname, lowercase_membername) == 0)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("Cannot make a role a member of itself.")));

		/* Map the logical member name to its physical name in the database. */
		physical_member_name = get_physical_user_name(db_name, lowercase_membername, false, true);
		member_oid = get_role_oid(physical_member_name, true);

		/*
		 * Check if the user, group or role does not exists and given member
		 * name is an role or user
		 */
		if (member_oid == InvalidOid || !get_db_principal_kind(member_oid, db_name))
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("User or role '%s' does not exist in this database.", membername)));

		/* Map the logical role name to its physical name in the database. */
		physical_role_name = get_physical_user_name(db_name, lowercase_rolname, false, true);
		role_oid = get_role_oid(physical_role_name, true);

		/* Check if the role does not exists and given role name is an role */
		if (role_oid == InvalidOid || get_db_principal_kind(role_oid, db_name) != BBF_ROLE)
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("Cannot alter the role '%s', because it does not exist or you do not have permission.", rolname)));

		/* Check if the member oid is already a member of given role oid */
		if (is_member_of_role_nosuper(role_oid, member_oid) && role_oid != get_db_owner_oid(db_name, false))
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("Cannot make a role a member of itself.")));

		pfree(db_name);

		/* Advance cmd counter to make the delete visible */
		CommandCounterIncrement();

		parsetree_list = gen_sp_addrolemember_subcmds(lowercase_rolname, lowercase_membername);

		/* Run all subcommands */
		foreach(parsetree_item, parsetree_list)
		{
			Node	   *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 16;

			/* do this step */
			ProcessUtility(wrapper,
						   "(ALTER ROLE )",
						   false,
						   PROCESS_UTILITY_QUERY,
						   NULL,
						   NULL,
						   None_Receiver,
						   NULL);

			/* make sure later steps can see the object created here */
			CommandCounterIncrement();
		}
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
	}
	PG_END_TRY();
	pfree(physical_member_name);
	pfree(physical_role_name);
	PG_RETURN_VOID();
}

static List *
gen_sp_addrolemember_subcmds(const char *user, const char *member)
{
	StringInfoData query;
	List	   *res;
	Node	   *stmt;
	AccessPriv *granted;
	RoleSpec   *grantee;
	GrantRoleStmt *grant_role;

	initStringInfo(&query);
	appendStringInfo(&query, "ALTER ROLE dummy ADD MEMBER dummy; ");
	res = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing", list_length(res))));

	stmt = parsetree_nth_stmt(res, 0);
	grant_role = (GrantRoleStmt *) stmt;
	granted = (AccessPriv *) linitial(grant_role->granted_roles);

	/* This is ALTER ROLE statement */
	grantee = (RoleSpec *) linitial(grant_role->grantee_roles);

	/* Rewrite granted and grantee roles */
	pfree(granted->priv_name);
	granted->priv_name = (char *) user;

	pfree(grantee->rolename);
	grantee->rolename = (char *) member;

	rewrite_object_refs(stmt);

	return res;
}

Datum
sp_droprolemember(PG_FUNCTION_ARGS)
{
	char	   *rolname,
			   *lowercase_rolname;
	char	   *membername,
			   *lowercase_membername;
	size_t		len;
	char	   *physical_name;
	char	   *db_name= get_cur_db_name();
	Oid			role_oid;
	List	   *parsetree_list;
	ListCell   *parsetree_item;
	const char *saved_dialect = GetConfigOption("babelfishpg_tsql.sql_dialect", true, true);

	PG_TRY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		rolname = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
		membername = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));

		/* Role name, member name is not NULL */
		if (rolname == NULL || membername == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/*
		 * Ensure the database name input argument is lower-case, as all Babel
		 * role names, user names are lower-case
		 */
		lowercase_rolname = str_tolower(rolname, strlen(rolname), DEFAULT_COLLATION_OID);
		lowercase_membername = str_tolower(membername, strlen(membername), DEFAULT_COLLATION_OID);

		/* Remove trailing whitespaces in rolename and membername */
		len = strlen(lowercase_rolname);
		while (len > 0 && isspace(lowercase_rolname[len - 1]))
			lowercase_rolname[--len] = 0;
		len = strlen(lowercase_membername);
		while (len > 0 && isspace(lowercase_membername[len - 1]))
			lowercase_membername[--len] = 0;

		/*
		 * check if rolename/membername is empty after removing trailing
		 * spaces
		 */
		if (strlen(lowercase_rolname) == 0 || strlen(lowercase_membername) == 0)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Name cannot be NULL.")));

		/* Map the logical role name to its physical name in the database. */
		physical_name = get_physical_user_name(db_name, lowercase_rolname, false, true);
		role_oid = get_role_oid(physical_name, true);

		/* Throw an error id the given role name doesn't exist or isn't a role */
		if (role_oid == InvalidOid || get_db_principal_kind(role_oid, db_name) != BBF_ROLE)
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("Cannot alter the role '%s', because it does not exist or you do not have permission.", rolname)));

		/* Map the logical member name to its physical name in the database. */
		pfree(physical_name);
		physical_name = get_physical_user_name(db_name, lowercase_membername, false, true);
		role_oid = get_role_oid(physical_name, true);

		/*
		 * Throw an error id the given member name doesn't exist or isn't a
		 * role or user
		 */
		if (role_oid == InvalidOid || !get_db_principal_kind(role_oid, db_name))
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("Cannot drop the principal '%s', because it does not exist or you do not have permission.", membername)));


		pfree(db_name);

		/* Advance cmd counter to make the delete visible */
		CommandCounterIncrement();

		parsetree_list = gen_sp_droprolemember_subcmds(lowercase_rolname, lowercase_membername);

		/* Run all subcommands */
		foreach(parsetree_item, parsetree_list)
		{
			Node	   *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 16;

			/* do this step */
			ProcessUtility(wrapper,
						   "(ALTER ROLE )",
						   false,
						   PROCESS_UTILITY_QUERY,
						   NULL,
						   NULL,
						   None_Receiver,
						   NULL);

			/* make sure later steps can see the object created here */
			CommandCounterIncrement();
		}
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
	}
	PG_END_TRY();
	pfree(physical_name);
	PG_RETURN_VOID();
}

static List *
gen_sp_droprolemember_subcmds(const char *user, const char *member)
{
	StringInfoData query;
	List	   *res;
	Node	   *stmt;
	AccessPriv *granted;
	RoleSpec   *grantee;
	GrantRoleStmt *grant_role;

	initStringInfo(&query);
	appendStringInfo(&query, "ALTER ROLE dummy DROP MEMBER dummy; ");
	res = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing", list_length(res))));

	stmt = parsetree_nth_stmt(res, 0);
	grant_role = (GrantRoleStmt *) stmt;
	granted = (AccessPriv *) linitial(grant_role->granted_roles);

	/* This is ALTER ROLE statement */
	grantee = (RoleSpec *) linitial(grant_role->grantee_roles);

	/* Rewrite granted and grantee roles */
	pfree(granted->priv_name);
	granted->priv_name = (char *) user;

	pfree(grantee->rolename);
	grantee->rolename = (char *) member;

	rewrite_object_refs(stmt);
	return res;
}

static void
update_bbf_server_options(char *servername, char *optname, char *optvalue, bool isInsert)
{
	Relation	bbf_servers_def_rel;
	TupleDesc	bbf_servers_def_rel_dsc;
	Datum		new_record[BBF_SERVERS_DEF_NUM_COLS];
	bool		new_record_nulls[BBF_SERVERS_DEF_NUM_COLS];
	bool		new_record_repl[BBF_SERVERS_DEF_NUM_COLS];
	ScanKeyData		key;
	HeapTuple		tuple, old_tuple;
	TableScanDesc	tblscan;
	int		nargs = BBF_SERVERS_DEF_NUM_COLS - 1;

	MemSet(new_record_repl, false, sizeof(new_record_repl));

	/* need not check for optname and optvalue when isInsert = true */
	if(isInsert)
	{
		for(int i = 0; i < nargs; i++)
		{
			/* check required to allow only timeout server options inside the if block */
			if((strlen(srvOptions_optname[i]) == 13 && strncmp(srvOptions_optname[i], "query timeout", 13) == 0) || (strlen(srvOptions_optname[i]) == 15 && strncmp(srvOptions_optname[i], "connect timeout", 15) == 0))
			{
				int32	timeout = atoi(srvOptions_optvalue[i]);
				if(strlen(srvOptions_optname[i]) == 13 && strncmp(srvOptions_optname[i], "query timeout", 13) == 0)
					new_record[Anum_bbf_servers_def_query_timeout - 1] = Int32GetDatum(timeout);
				else
					new_record[Anum_bbf_servers_def_connect_timeout - 1] = Int32GetDatum(timeout);
			}
		}
	}
	else
	{
		if (optname && ((strlen(optname) == 13 && strncmp(optname, "query timeout", 13) == 0 ) || (strlen(optname) == 15 && strncmp(optname, "connect timeout", 15) == 0)))
		{
			int32	timeout;

			/* we throw error when optvalue == NULL or empty */
			if (strlen(optvalue) == 0)
				ereport(ERROR,
					(errcode(ERRCODE_FDW_ERROR),
					errmsg("Invalid option value for %s", optname)));

			if (optvalue[0] == '+')
				optvalue++;

			if (strspn(optvalue, "0123456789") != strlen(optvalue))
				ereport(ERROR,
					(errcode(ERRCODE_FDW_ERROR),
					errmsg("Invalid option value for %s", optname)));
			else
				timeout = atoi(optvalue);

			if (timeout < 0)
				ereport(ERROR,
					(errcode(ERRCODE_FDW_ERROR),
					errmsg("%s value provided is out of range",optname)));

			if(strlen(optname) == 13 && strncmp(optname, "query timeout", 13) == 0)
			{
				new_record_repl[Anum_bbf_servers_def_query_timeout - 1] = true;
				new_record[Anum_bbf_servers_def_query_timeout - 1] = Int32GetDatum(timeout);
			}
			else
			{
				new_record_repl[Anum_bbf_servers_def_connect_timeout - 1] = true;
				new_record[Anum_bbf_servers_def_connect_timeout - 1] = Int32GetDatum(timeout);
			}
		}
		else
		{
			ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("Invalid option provided for sp_serveroption")));
		}
	}

	bbf_servers_def_rel = table_open(get_bbf_servers_def_oid(),RowExclusiveLock);
	bbf_servers_def_rel_dsc = RelationGetDescr(bbf_servers_def_rel);

	MemSet(new_record_nulls, false, sizeof(new_record_nulls));
	new_record[Anum_bbf_servers_def_servername - 1] = CStringGetTextDatum(servername);

	if(isInsert)
	{
		tuple = heap_form_tuple(bbf_servers_def_rel_dsc,
								new_record, new_record_nulls);
		CatalogTupleInsert(bbf_servers_def_rel, tuple);
	}
	else
	{
		ScanKeyInit(&key,
					Anum_bbf_servers_def_servername,
					BTEqualStrategyNumber, F_TEXTEQ,
					CStringGetTextDatum(servername));
		tblscan = table_beginscan_catalog(bbf_servers_def_rel, 1, &key);
		old_tuple = heap_getnext(tblscan, ForwardScanDirection);

		if (!old_tuple)
		{
			table_endscan(tblscan);
			table_close(bbf_servers_def_rel, RowExclusiveLock);
			ereport(ERROR,
					(errcode(ERRCODE_FDW_ERROR),
					errmsg("The server '%s' does not exist. Use sp_linkedservers to show available servers.", servername)));
		}

		for(int i = 1; i < BBF_SERVERS_DEF_NUM_COLS; i++)
		{
			if(!new_record_repl[i])
			{
				bool isNull;
				new_record[i] = heap_getattr(old_tuple, i+1,
												RelationGetDescr(bbf_servers_def_rel), &isNull);
			}
		}

		tuple = heap_modify_tuple(old_tuple, bbf_servers_def_rel_dsc,
									new_record, new_record_nulls, new_record_repl);

		CatalogTupleUpdate(bbf_servers_def_rel, &tuple->t_self, tuple);
		table_endscan(tblscan);

	}

	heap_freetuple(tuple);
	table_close(bbf_servers_def_rel, RowExclusiveLock);

}

static void
clean_up_bbf_server_option(char *servername)
{
	Relation		bbf_servers_def_rel;
	HeapTuple		scantup;
	ScanKeyData		key;
	TableScanDesc		tblscan;

	/* Fetch the relation */
	bbf_servers_def_rel = table_open(get_bbf_servers_def_oid(), RowExclusiveLock);

	/* Search and drop the definition */
	ScanKeyInit(&key,
				Anum_bbf_servers_def_servername,
				BTEqualStrategyNumber, F_TEXTEQ,
				CStringGetTextDatum(servername));

	tblscan = table_beginscan_catalog(bbf_servers_def_rel, 1, &key);
	scantup = heap_getnext(tblscan, ForwardScanDirection);
	if (HeapTupleIsValid(scantup))
	{
		CatalogTupleDelete(bbf_servers_def_rel, &scantup->t_self);
	}
	table_endscan(tblscan);
	table_close(bbf_servers_def_rel, RowExclusiveLock);
}

Datum
sp_addlinkedserver_internal(PG_FUNCTION_ARGS)
{
	char	   *linked_server = PG_ARGISNULL(0) ? NULL : str_tolower(text_to_cstring(PG_GETARG_TEXT_P(0)), strlen(text_to_cstring(PG_GETARG_TEXT_P(0))), DEFAULT_COLLATION_OID);
	char	   *srv_product = PG_ARGISNULL(1) ? NULL : str_tolower(text_to_cstring(PG_GETARG_TEXT_P(1)), strlen(text_to_cstring(PG_GETARG_TEXT_P(1))), DEFAULT_COLLATION_OID);
	char	   *provider = PG_ARGISNULL(2) ? NULL : str_tolower(text_to_cstring(PG_GETARG_TEXT_P(2)), strlen(text_to_cstring(PG_GETARG_TEXT_P(2))), DEFAULT_COLLATION_OID);
	char	   *data_src = PG_ARGISNULL(3) ? NULL : text_to_cstring(PG_GETARG_TEXT_P(3));
	char	   *provstr = PG_ARGISNULL(5) ? NULL : text_to_cstring(PG_GETARG_TEXT_P(5));
	char	   *catalog = PG_ARGISNULL(6) ? NULL : text_to_cstring(PG_GETARG_TEXT_P(6));

	StringInfoData query;

	bool		provider_warning = false,
				provstr_warning = false;

	if (!pltsql_enable_linked_servers)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("'sp_addlinkedserver' is not currently supported in Babelfish")));

	if (linked_server == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("@server parameter cannot be NULL")));

	if (srv_product && (strlen(srv_product) == 10) && (strncmp(srv_product, "sql server", 10) == 0))
	{
		/*
		 * if server product is "SQL Server", rest of the arguments need not
		 * be specified except the linked server name. The linked server name
		 * in such a case, also doubles up as the linked server data source.
		 */
		data_src = pstrdup(linked_server);
	}
	else
	{
		if (provider && (((strlen(provider) == 7) && (strncmp(provider, "sqlncli", 7) == 0)) ||
						 ((strlen(provider) == 10) && (strncmp(provider, "msoledbsql", 10) == 0)) ||
						 ((strlen(provider) == 8) && (strncmp(provider, "sqloledb", 8) == 0))))
		{
			/*
			 * if provider is a valid T-SQL provider, we throw a warning
			 * indicating internally, we will be using tds_fdw
			 */
			provider_warning = true;
		}
		else if (!provider || (strlen(provider) != 7) || (strncmp(provider, "tds_fdw", 7) != 0))
			ereport(ERROR,
					(errcode(ERRCODE_FDW_ERROR),
					 errmsg("Unsupported provider '%s'. Supported provider is 'tds_fdw'", provider)));

		if (provstr != NULL)
		{
			/* we ignore provider string in any case */
			provstr_warning = true;
		}
	}

	initStringInfo(&query);

	/*
	 * We prepare the following query to create a foreign server. This will be
	 * executed using ProcessUtility():
	 *
	 * CREATE SERVER <server name> FOREIGN DATA WRAPPER tds_fdw OPTIONS
	 * (servername '<remote data source endpoint>', database '<catalog name>')
	 *
	 */
	appendStringInfo(&query, "CREATE SERVER \"%s\" FOREIGN DATA WRAPPER tds_fdw ", linked_server);

	/* Add the relevant options */
	if (data_src || catalog)
	{
		appendStringInfoString(&query, "OPTIONS ( ");

		/*
		 * The servername option is required for foreign server creation, but
		 * we leave it to the FDW's validator function to check for that
		 */
		if (data_src)
			appendStringInfo(&query, "servername '%s' ", data_src);

		if (catalog)
		{
			if (data_src)
				appendStringInfoString(&query, ", ");

			appendStringInfo(&query, "database '%s' ", catalog);
		}

		appendStringInfoString(&query, ")");
	}

	exec_utility_cmd_helper(query.data);

	update_bbf_server_options(linked_server, NULL, NULL, true);

	/* We throw warnings only if foreign server object creation succeeds */
	if (provider_warning)
		report_info_or_warning(WARNING, "Warning: Using the TDS Foreign data wrapper (tds_fdw) as provider");

	if (provstr_warning)
		report_info_or_warning(WARNING, "Warning: Ignoring @provstr argument value");

	if (linked_server)
		pfree(linked_server);

	if (srv_product)
		pfree(srv_product);

	if (provider)
		pfree(provider);

	if (data_src)
		pfree(data_src);

	if (provstr)
		pfree(provstr);

	if (catalog)
		pfree(catalog);

	pfree(query.data);

	return (Datum) 0;
}

Datum
sp_addlinkedsrvlogin_internal(PG_FUNCTION_ARGS)
{
	char	   *servername = PG_ARGISNULL(0) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(0)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(0))), DEFAULT_COLLATION_OID);
	char	   *useself = PG_ARGISNULL(1) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(1)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(1))), DEFAULT_COLLATION_OID);
	char	   *locallogin = PG_ARGISNULL(2) ? NULL : text_to_cstring(PG_GETARG_VARCHAR_PP(2));
	char	   *username = PG_ARGISNULL(3) ? NULL : text_to_cstring(PG_GETARG_VARCHAR_PP(3));
	char	   *password = PG_ARGISNULL(4) ? NULL : text_to_cstring(PG_GETARG_VARCHAR_PP(4));
	Oid 		save_userid;
	int 		save_sec_context;

	StringInfoData query;

	if (!pltsql_enable_linked_servers)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("'sp_addlinkedsrvlogin' is not currently supported in Babelfish")));

	if (servername == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("@rmtsrvname parameter cannot be NULL")));

	/* We do not support login using user's self credentials */
	if ((useself == NULL) || (strlen(useself) != 5) || (strncmp(useself, "false", 5) != 0))
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("Only @useself = FALSE is supported. Remote login using user's self credentials is not supported.")));

	if (locallogin != NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Only @locallogin = NULL is supported. Configuring remote server access specific to local login is not yet supported")));

	initStringInfo(&query);

	/*
	 * check privileges for login
	 * allow if has privileges of sysadmin or securityadmin.
	 */
	if (!has_privs_of_role(GetSessionUserId(), get_sysadmin_oid()) &&
				!has_privs_of_role(GetSessionUserId(), get_securityadmin_oid()))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
					errmsg("User does not have permission to perform this action.")));

	/*
	 * We prepare the following query to create a user mapping. This will be
	 * executed using ProcessUtility():
	 *
	 * CREATE USER MAPPING FOR PUBLIC SERVER <servername> OPTIONS
	 * (username '<remote server user name>', password '<remote server user
	 * password>')
	 *
	 */
	appendStringInfo(&query, "CREATE USER MAPPING FOR PUBLIC SERVER \"%s\" ", servername);

	/*
	 * Add the relevant options
	 *
	 * The username and password options are required for user mapping
	 * creation, (according to tds_fdw documentation) but we leave it to the
	 * FDW's validator function to check for that
	 */
	if (username || password)
	{
		appendStringInfoString(&query, "OPTIONS ( ");

		if (username)
			appendStringInfo(&query, "username '%s' ", username);

		if (password)
		{
			if (username)
				appendStringInfoString(&query, ", ");

			appendStringInfo(&query, "password '%s' ", password);
		}

		appendStringInfoString(&query, ")");
	}
	/*
	* We have performed all the permissions checks.
	* Set current user to bbf_role_admin for mapping permissions.
	*/
	GetUserIdAndSecContext(&save_userid, &save_sec_context);
	SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

	PG_TRY();
	{
		exec_utility_cmd_helper(query.data);
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
	}
	PG_END_TRY();

	if (servername)
		pfree(servername);

	if (useself)
		pfree(useself);

	if (username)
		pfree(username);

	if (password)
		pfree(password);

	pfree(query.data);

	return (Datum) 0;
}

Datum
sp_droplinkedsrvlogin_internal(PG_FUNCTION_ARGS)
{
	char	   *servername = PG_ARGISNULL(0) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(0)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(0))), DEFAULT_COLLATION_OID);
	char	   *locallogin = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_VARCHAR_PP(1));
	Oid 		save_userid;
	int 		save_sec_context;

	StringInfoData query;

	if (!pltsql_enable_linked_servers)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("'sp_droplinkedsrvlogin' is not currently supported in Babelfish")));

	if (servername == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("@servername cannot be NULL")));

	if (locallogin != NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Only @locallogin = NULL is supported. Configuring remote server access specific to local login is not yet supported")));

	remove_trailing_spaces(servername);

	/*
	 * check privileges for login
	 * allow if has privileges of sysadmin or securityadmin.
	 */
	if (!has_privs_of_role(GetSessionUserId(), get_sysadmin_oid()) &&
				!has_privs_of_role(GetSessionUserId(), get_securityadmin_oid()))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
					errmsg("User does not have permission to perform this action.")));

	/* Check if servername is valid */
	get_foreign_server_oid(servername, false);

	initStringInfo(&query);

	/*
	* We have performed all the permissions checks.
	* Set current user to bbf_role_admin for mapping permissions.
	*/
	GetUserIdAndSecContext(&save_userid, &save_sec_context);
	SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

	PG_TRY();
	{
		/*
		* We prepare the following queries to drop a linked server login. This will
		* be executed using ProcessUtility():
		*
		* DROP USER MAPPING IF EXISTS FOR CURRENT_USER SERVER @SERVERNAME
		* DROP USER MAPPING IF EXISTS FOR PUBLIC SERVER @SERVERNAME
		*
		* Linked logins were first implemented as PG USER MAPPINGs for the CURRENT_USER which
		* was not entirely correct because T-SQL linked logins are not user or login specific.
		* To address this we now create user mapping for the PG PUBLIC role internally.
		*
		* To ensure sp_droplinkedsrvlogin works in accordance with both the older and newer
		* implementation of linked logins, we try to drop USER MAPPINGs for both the CURRENT_USER
		* and PUBLIC PG roles.
		*/
		appendStringInfo(&query, "DROP USER MAPPING IF EXISTS FOR CURRENT_USER SERVER \"%s\"", servername);
		exec_utility_cmd_helper(query.data);

		resetStringInfo(&query);

		appendStringInfo(&query, "DROP USER MAPPING IF EXISTS FOR PUBLIC SERVER \"%s\"", servername);
		exec_utility_cmd_helper(query.data);
	}

	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
	}
	PG_END_TRY();

	if (locallogin)
		pfree(locallogin);

	if (servername)
		pfree(servername);

	pfree(query.data);

	return (Datum) 0;
}

Datum
sp_dropserver_internal(PG_FUNCTION_ARGS)
{
	char	   *linked_srv = PG_ARGISNULL(0) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(0)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(0))), DEFAULT_COLLATION_OID);
	char	   *droplogins = PG_ARGISNULL(1) ? NULL : str_tolower(text_to_cstring(PG_GETARG_BPCHAR_PP(1)), strlen(text_to_cstring(PG_GETARG_BPCHAR_PP(1))), DEFAULT_COLLATION_OID);

	StringInfoData query;

	if (!pltsql_enable_linked_servers)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("'sp_dropserver' is not currently supported in Babelfish")));

	if (linked_srv == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("@server parameter cannot be NULL")));

	initStringInfo(&query);

	/*
	 * We prepare the following query to drop foreign server. This will be
	 * executed using ProcessUtility():
	 *
	 * DROP SERVER <servername> CASCADE
	 *
	 * linked logins along with server are dropped if @droplogins = 'NULL' or
	 * @droplogins = 'droplogins' so we add CASCADE.
	 */
	if ((droplogins == NULL) || ((strlen(droplogins) == 10) && (strncmp(droplogins, "droplogins", 10) == 0)))
	{
		/* Remove the server entry from sys.babelfish_server_options catalog */
		appendStringInfo(&query, "DROP SERVER \"%s\" CASCADE", linked_srv);

		exec_utility_cmd_helper(query.data);
		clean_up_bbf_server_option(linked_srv);
		pfree(query.data);

		if (linked_srv)
			pfree(linked_srv);

		if (droplogins)
			pfree(droplogins);

	}
	else
	{
		pfree(query.data);

		if (linked_srv)
			pfree(linked_srv);

		if (droplogins)
			pfree(droplogins);

		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("Invalid parameter value for @droplogins specified in procedure 'sys.sp_dropserver', acceptable values are 'droplogins' or NULL.")));
	}

	return (Datum) 0;
}

Datum
sp_serveroption_internal(PG_FUNCTION_ARGS)
{
	char *servername = PG_ARGISNULL(0) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(0)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(0))), DEFAULT_COLLATION_OID);
	char *optionname = PG_ARGISNULL(1) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(1)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(1))), DEFAULT_COLLATION_OID);
	char *optionvalue = PG_ARGISNULL(2) ? NULL : str_tolower(text_to_cstring(PG_GETARG_VARCHAR_PP(2)), strlen(text_to_cstring(PG_GETARG_VARCHAR_PP(2))), DEFAULT_COLLATION_OID);
	char *newoptionvalue = optionvalue;

	if(!pltsql_enable_linked_servers)
		ereport(ERROR,
			(errcode(ERRCODE_FDW_ERROR),
				errmsg("'sp_serveroption' is not currently supported in Babelfish")));

	if (servername == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("@server parameter cannot be NULL")));

	if (optionname == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("@optname parameter cannot be NULL")));

	if (optionvalue == NULL)
		ereport(ERROR,
				(errcode(ERRCODE_FDW_ERROR),
				 errmsg("@optvalue parameter cannot be NULL")));

	/* we need to ignore trailing spaces in all the arguments */
	remove_trailing_spaces(servername);
	remove_trailing_spaces(optionname);
	remove_trailing_spaces(newoptionvalue);

	/* we need to ignore leading spaces in optionvalue argument */
	while (*newoptionvalue != '\0' && isspace((unsigned char) *newoptionvalue))
		newoptionvalue++;

	if (optionname && ((strlen(optionname) == 13 && strncmp(optionname, "query timeout", 13) == 0 ) || (strlen(optionname) == 15 && strncmp(optionname, "connect timeout", 15) == 0)))
		update_bbf_server_options(servername, optionname, newoptionvalue, false);
	else
		ereport(ERROR,
			(errcode(ERRCODE_FDW_ERROR),
				errmsg("Invalid option provided for sp_serveroption. Only 'query timeout' and 'connect timeout' are currently supported.")));

	if(servername)
		pfree(servername);

	if(optionname)
		pfree(optionname);

	if(optionvalue)
		pfree(optionvalue);

	return (Datum) 0;
}

Datum
sp_babelfish_volatility(PG_FUNCTION_ARGS)
{
	int			rc;
	int			i;
	char	   *db_name = get_cur_db_name();
	char	   *function_signature = NULL;
	char	   *query = NULL;
	char	   *function_name = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
	char	   *volatility = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));
	Oid			function_id = InvalidOid;
	Oid			user_id = GetUserId();

	if (function_name != NULL)
	{
		/* strip trailing whitespace */
		remove_trailing_spaces(function_name);

		/* if function name is empty */
		i = strlen(function_name);
		if (i == 0)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("function name is not valid")));

		/* length should be restricted to 4000 */
		if (i > 4000)
			ereport(ERROR,
					(errcode(ERRCODE_STRING_DATA_LENGTH_MISMATCH),
					 errmsg("input value is too long for function name")));
	}
	if (volatility != NULL)
	{
		/* strip trailing whitespace */
		remove_trailing_spaces(volatility);

		/* if volatility is empty */
		i = strlen(volatility);
		if (i == 0)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("volatility is not valid")));

		/* its length is greater than 9 (len of immutable) */
		if (i > 9)
			ereport(ERROR,
					(errcode(ERRCODE_STRING_DATA_LENGTH_MISMATCH),
					 errmsg("input value is too long for volatility")));
	}
	if (function_name == NULL && volatility != NULL)
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("function name cannot be NULL")));

	if (function_name != NULL)
	{
		List	   *function_name_list;
		FuncCandidateList candidates = NULL;
		char	   *full_function_name = NULL;
		char	   *logical_schema_name = NULL;
		char	   *physical_schema_name = NULL;
		char	   *server_name;
		char	   *object_name;
		char	   *database_name;

		/*
		* Split the function name, downcase and truncate if needed
		* and return the server_name, db_name, schema_name and object_name.
		*/
		downcase_truncate_split_object_name(function_name, &server_name, &database_name, &logical_schema_name, &object_name);

		if (strcmp(server_name, "") || strcmp(database_name, ""))
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("function \"%s\" is not a valid two part name", function_name)));

		pfree(function_name);

		function_name = object_name;

		if (!strcmp(function_name, ""))
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("function name is not valid")));

		/* find the default schema for current user */
		if (!strcmp(logical_schema_name, ""))
		{
			const char *user = get_user_for_database(db_name);
			char	   *guest_role_name = get_guest_role_name(db_name);

			if (!user)
				ereport(ERROR,
						(errcode(ERRCODE_UNDEFINED_OBJECT),
						 errmsg("user does not exist")));

			pfree(logical_schema_name);
			if ((guest_role_name && strcmp(user, guest_role_name) == 0))
			{
				physical_schema_name = pstrdup(get_guest_schema_name(db_name));
			}
			else
			{
				logical_schema_name = get_authid_user_ext_schema_name((const char *) db_name, user);
				physical_schema_name = get_physical_schema_name(db_name, logical_schema_name);
				pfree(logical_schema_name);
			}
			
			pfree(guest_role_name);
		}
		else
		{
			physical_schema_name = get_physical_schema_name(db_name, logical_schema_name);
			pfree(logical_schema_name);
		}

		/* get function id from function name */
		function_name_list = list_make2(makeString(physical_schema_name), makeString(function_name));
		candidates = FuncnameGetCandidates(function_name_list, -1, NIL, false, false, false, true);

		/* if no function is found */
		if (candidates == NULL)
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("function does not exist")));

		/* check if the current user has priviledge on the function */
		if (object_aclcheck(ProcedureRelationId, candidates->oid, user_id, ACL_EXECUTE) != ACLCHECK_OK)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("current user does not have priviledges on the function")));

		/* check if multiple function with same function name exits */
		if (candidates->next != NULL)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("multiple functions with same function name exits")));

		function_id = candidates->oid;
		full_function_name = psprintf("\"%s\".\"%s\"", physical_schema_name, function_name);
		function_signature = (char *) get_pltsql_function_signature_internal(full_function_name, candidates->nargs, candidates->args);

		list_free(function_name_list);
		pfree(candidates);
		pfree(full_function_name);
		pfree(physical_schema_name);
	}

	/*
	 * If both volatility and function name is not provided then it will
	 * return a list of functions present in current database. else if only
	 * volatility is not provided the it will return the volatility of the
	 * specified function. If both volatility and function name is provided it
	 * will set the function volatility to the specified volatility
	 */
	if (volatility == NULL)
	{
		if (function_name == NULL)
		{
			query = psprintf(
							 "SELECT t3.orig_name as SchemaName, t1.proname as FunctionName, "
							 "CASE "
							 "WHEN t1.provolatile = 'v' THEN 'volatile' "
							 "WHEN t1.provolatile = 's' THEN 'stable' "
							 "ELSE 'immutable' "
							 "END AS Volatility "
							 "from pg_proc t1 "
							 "JOIN pg_namespace t2 ON t1.pronamespace = t2.oid "
							 "JOIN sys.babelfish_namespace_ext t3 ON t3.nspname = t2.nspname "
							 "where has_function_privilege(t1.oid, CAST('EXECUTE' as text)) "
							 "AND t3.dbid = sys.db_id() AND prokind = 'f' "
							 "ORDER BY t3.orig_name, t1.proname"
				);
		}
		else
		{
			query = psprintf(
							 "SELECT t3.orig_name as SchemaName, CAST('%s' as sys.varchar) as FunctionName, "
							 "CASE "
							 "WHEN provolatile = 'v' THEN 'volatile' "
							 "WHEN provolatile = 's' THEN 'stable' "
							 "ELSE 'immutable' "
							 "END AS Volatility from pg_proc t1 "
							 "JOIN pg_namespace t2 ON t1.pronamespace = t2.oid "
							 "JOIN sys.babelfish_namespace_ext t3 ON t3.nspname = t2.nspname "
							 "where t1.oid = %u", function_name, function_id
				);
		}

		{
			char		nulls = 0;
			MemoryContext savedPortalCxt;
			SPIPlanPtr	plan;
			Portal		portal;
			DestReceiver *receiver;

			savedPortalCxt = PortalContext;
			if (PortalContext == NULL)
				PortalContext = MessageContext;
			if ((rc = SPI_connect()) != SPI_OK_CONNECT)
			{
				PortalContext = savedPortalCxt;
				elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));
			}
			PortalContext = savedPortalCxt;

			if ((plan = SPI_prepare(query, 0, NULL)) == NULL)
				elog(ERROR, "SPI_prepare(\"%s\") failed", query);

			if ((portal = SPI_cursor_open(NULL, plan, NULL, &nulls, true)) == NULL)
				elog(ERROR, "SPI_cursor_open(\"%s\") failed", query);

			/*
			 * According to specifictation, sp_babelfish_volatility returns a
			 * result-set. If there is no destination, it will send the
			 * result-set to client, which is not allowed behavior of PG
			 * procedures. To implement this behavior, we added a code to push
			 * the result.
			 */
			receiver = CreateDestReceiver(DestRemote);
			SetRemoteDestReceiverParams(receiver, portal);

			/* fetch the result and return the result-set */
			PortalRun(portal, FETCH_ALL, true, receiver, receiver, NULL);

			receiver->rDestroy(receiver);
			SPI_cursor_close(portal);

			if ((rc = SPI_finish()) != SPI_OK_FINISH)
				elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));
		}
	}
	else
	{
		/* downcase identifier if needed */
		volatility = downcase_identifier(volatility, strlen(volatility), false, false);

		if (strcmp(volatility, "volatile") && strcmp(volatility, "stable") && strcmp(volatility, "immutable"))
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("\"%s\" is not a valid volatility", volatility)));

		query = psprintf("ALTER FUNCTION %s %s;", function_signature, volatility);

		if ((rc = SPI_connect()) != SPI_OK_CONNECT)
			elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));

		if ((rc = SPI_execute(query, false, 1)) < 0)
			elog(ERROR, "SPI_execute failed: %s", SPI_result_code_string(rc));

		if ((rc = SPI_finish()) != SPI_OK_FINISH)
			elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));
	}

	if (function_name)
	{
		pfree(function_name);
		pfree(function_signature);
	}
	if (volatility)
		pfree(volatility);
	if (query)
		pfree(query);
	pfree(db_name);

	PG_RETURN_VOID();
}

Datum
sp_renamedb_internal(PG_FUNCTION_ARGS)
{
	char		*old_db_name = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
	char		*new_db_name = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));
	char		*orig_new_db_name = NULL;
	char	  **splited_object_name;
	const char *saved_dialect = GetConfigOption("babelfish_tsql.sql_dialect", true, true);
	int len;

	if (!IS_TDS_CLIENT() && !babelfish_dump_restore && !pltsql_enable_rename_from_pg && !superuser())
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("sp_renamedb is not supported from PostgreSQL endpoint.")));

	/* sp_rename is not allowed inside a transaction. */
	PreventInTransactionBlock(true, "SP_RENAME/SP_RENAMEDB");

	if (!old_db_name)
		ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
			errmsg("The database '(null)' does not exist. Supply a valid database name. To see available databases, use sys.databases.")));
	if(!new_db_name)
		ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
			errmsg("The value for the @newname parameter contains invalid characters or violates a basic restriction ((null)).")));

	len = strlen(old_db_name);
	/* Truncate Trailing white spaces. */
	while (len > 0 && isspace((unsigned char) old_db_name[len - 1]))
		old_db_name[--len] = '\0';
	len = strlen(new_db_name);
	/* Truncate Trailing white spaces. */
	while (len > 0 && isspace((unsigned char) new_db_name[len - 1]))
		new_db_name[--len] = '\0';

	/* Sanity checks. */
	splited_object_name = split_object_name(old_db_name);

	/* First 3 parts should be empty strings while object name should not be. */
	if (strcmp(splited_object_name[0], "") || strcmp(splited_object_name[1], "")
			|| strcmp(splited_object_name[2], "") || strcmp(splited_object_name[3], "") == 0)
		ereport(ERROR,
					(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
					 errmsg("The value for the @objname parameter contains invalid characters or violates a basic restriction ((%s)).", old_db_name)));

	pfree(old_db_name);
	old_db_name = !pltsql_case_insensitive_identifiers ?
					pstrdup(splited_object_name[3]) :
					downcase_identifier(splited_object_name[3], strlen(splited_object_name[3]), false, false);

	for (int j = 0; j < 4; j++)
		pfree(splited_object_name[j]);
	pfree(splited_object_name);

	splited_object_name = split_object_name(new_db_name);

	/* First 3 parts should be empty strings while object name should not be. */
	if (strcmp(splited_object_name[0], "") || strcmp(splited_object_name[1], "")
			|| strcmp(splited_object_name[2], "") || strcmp(splited_object_name[3], "") == 0)
		ereport(ERROR,
					(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
					 errmsg("The value for the @newname parameter contains invalid characters or violates a basic restriction ((%s)).", new_db_name)));

	pfree(new_db_name);
	/*
	 * Preserve the user-typed new name (case and length) for the orig_name
	 * column before it is downcased/truncated into the physical key.
	 */
	orig_new_db_name = pstrdup(splited_object_name[3]);
	new_db_name = !pltsql_case_insensitive_identifiers ?
					pstrdup(splited_object_name[3]) :
					downcase_identifier(splited_object_name[3], strlen(splited_object_name[3]), false, false);

	for (int j = 0; j < 4; j++)
		pfree(splited_object_name[j]);
	pfree(splited_object_name);

	/* length should be restricted to 4000 */
	if (strlen(old_db_name) > 4000 || strlen(new_db_name) > 4000)
		ereport(ERROR,
				(errcode(ERRCODE_STRING_DATA_LENGTH_MISMATCH),
				 errmsg("Value is too long for database name")));

	/* Truncate the database name if needed. */
	truncate_tsql_identifier(old_db_name);
	truncate_tsql_identifier(new_db_name);

	PG_TRY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
								GUC_CONTEXT_CONFIG,
								PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		/*
		 * Only carry the original name if it actually differs from the
		 * physical (downcased/truncated) key; otherwise the physical name is
		 * already an accurate representation and orig_name defaults to it.
		 */
		rename_tsql_db(old_db_name, new_db_name,
					   (orig_new_db_name && strcmp(orig_new_db_name, new_db_name) != 0) ?
					   orig_new_db_name : NULL);
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
					GUC_CONTEXT_CONFIG,
					PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
	}
	PG_END_TRY();

	if (old_db_name)
		pfree(old_db_name);
	if (new_db_name)
		pfree(new_db_name);

	PG_RETURN_VOID();
}

Datum
sp_rename_internal(PG_FUNCTION_ARGS)
{
	char	   *obj_name,
			   *new_name,
			   *schema_name,
			   *objtype,
			   *curr_relname,
			   *process_util_querystr;
	ObjectType	objtype_code;
	Oid			key_relid = InvalidOid;
	size_t		len;
	List	   *parsetree_list;
	ListCell   *parsetree_item;
	const char *saved_dialect = GetConfigOption("babelfish_tsql.sql_dialect", true, true);

	check_rename_endpoint();

	PG_TRY();
	{
		/* 1. set dialect to TSQL */
		set_config_option("babelfishpg_tsql.sql_dialect", "tsql",
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		/* 2. read the input arguments */
		obj_name = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
		new_name = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));
		schema_name = PG_ARGISNULL(2) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(2));
		objtype = PG_ARGISNULL(3) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(3));
		curr_relname = PG_ARGISNULL(4) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(4));

		/* 3. check if the input arguments are valid, and parse the objname */
		/* objname can have at most 3 parts */
		if (obj_name == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Procedure or function 'sp_rename' expects parameter '@objname', which was not supplied.")));
		if (new_name == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Procedure or function 'sp_rename' expects parameter '@newname', which was not supplied.")));

		/*
		 * @schemaname is dereferenced below (strlen). sys.sp_rename always
		 * passes it, but this procedure is granted to PUBLIC and can be
		 * called directly with NULL, which crashed the backend.
		 */
		if (schema_name == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Procedure or function 'sp_rename' expects parameter '@schemaname', which was not supplied.")));
		if (objtype == NULL)
			objtype = "OBJECT";

		/* remove trailing whitespaces for both input */
		len = strlen(obj_name);
		while (len > 0 && isspace(obj_name[len - 1]))
			obj_name[--len] = 0;
		len = strlen(schema_name);
		while (len > 0 && isspace(schema_name[len - 1]))
			schema_name[--len] = 0;
		len = strlen(new_name);
		while (len > 0 && isspace(new_name[len - 1]))
			new_name[--len] = 0;
		len = strlen(objtype);
		while (len > 0 && isspace(objtype[len - 1]))
			objtype[--len] = 0;
		if (curr_relname != NULL) {
			len = strlen(curr_relname);
			while(len > 0 && isspace(curr_relname[len - 1]))
				curr_relname[--len] = 0;
		}

		/* check if inputs are empty after removing trailing spaces */
		if (obj_name == NULL)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Procedure or function 'sp_rename' expects parameter '@objname', which was not supplied.")));
		if (new_name == NULL || strlen(new_name) == 0)
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Procedure or function 'sp_rename' expects parameter '@newname', which was not supplied.")));
		/*
		 * For TRIGGER (TA/TR), INDEX (IX) and COLUMN (CO) renames the containing
		 * relation name (@curr_relname) is required: it is dereferenced later
		 * via downcase_truncate_identifier(curr_relname, strlen(curr_relname)).
		 * @curr_relname defaults to NULL and this procedure is granted to
		 * PUBLIC, so a missing value would otherwise crash the backend on
		 * strlen(NULL). Reject it here alongside the other required parameters.
		 */
		if (curr_relname == NULL &&
			(strcmp(objtype, "TR") == 0 || strcmp(objtype, "TA") == 0 ||
			 strcmp(objtype, "IX") == 0 || strcmp(objtype, "CO") == 0))
			ereport(ERROR, (errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
							errmsg("Procedure or function 'sp_rename' expects parameter '@curr_relname', which was not supplied.")));

		/* 4. for each obj type, generate the corresponding RenameStmt */
		/* update variables based on the target objtype */
		if (strcmp(objtype, "U") == 0 || strcmp(objtype, "IT") == 0 || strcmp(objtype, "S") == 0 ||
			strcmp(objtype, "ET") == 0 || strcmp(objtype, "TT") == 0)
		{
			objtype_code = OBJECT_TABLE;
			process_util_querystr = "(ALTER TABLE )";
		}
		else if (strcmp(objtype, "IX") == 0)
		{
			objtype_code = OBJECT_INDEX;
			process_util_querystr = "(ALTER INDEX )";
		}
		else if (strcmp(objtype, "V") == 0)
		{
			objtype_code = OBJECT_VIEW;
			process_util_querystr = "(ALTER VIEW )";
		}
		else if (strcmp(objtype, "P") == 0 || strcmp(objtype, "PC") == 0 || strcmp(objtype, "RF") == 0 ||
				 strcmp(objtype, "X") == 0)
		{
			objtype_code = OBJECT_PROCEDURE;
			process_util_querystr = "(ALTER PROCEDURE )";
		}
		else if (strcmp(objtype, "AF") == 0 || strcmp(objtype, "FN") == 0 || strcmp(objtype, "FS") == 0 ||
				 strcmp(objtype, "FT") == 0 || strcmp(objtype, "IF") == 0 || strcmp(objtype, "TF") == 0)
		{
			objtype_code = OBJECT_FUNCTION;
			process_util_querystr = "(ALTER FUNCTION )";
		}
		else if (strcmp(objtype, "SO") == 0)
		{
			objtype_code = OBJECT_SEQUENCE;
			process_util_querystr = "(ALTER SEQUENCE )";
		}
		else if (strcmp(objtype, "TA") == 0 || strcmp(objtype, "TR") == 0)
		{
			/* TRIGGER */
			objtype_code = OBJECT_TRIGGER;
			process_util_querystr = "(ALTER TRIGGER )";
		}
		else if (strcmp(objtype, "C") == 0 || strcmp(objtype, "F") == 0 ||
				 strcmp(objtype, "PK") == 0 || strcmp(objtype, "UQ") == 0)
		{
			/*
			 * CHECK, FOREIGN KEY, PRIMARY KEY and UNIQUE constraints, renamed
			 * by sp_rename_constraint() below.
			 */
			objtype_code = OBJECT_TABCONSTRAINT;
			process_util_querystr = "(ALTER TABLE )";
		}
		else if (strcmp(objtype, "D") == 0)
		{
			/* DEFAULT constraints, renamed by sp_rename_default() below. */
			objtype_code = OBJECT_DEFAULT;
			process_util_querystr = "(ALTER TABLE )";
		}
		else if (strcmp(objtype, "EC") == 0)
		{
			/* edge constraints do not exist in Babelfish */
			ereport(ERROR, (errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							errmsg("Feature not supported: renaming object type Constraint")));
		}
		else if (strcmp(objtype, "AL") == 0)
		{
			/* USER DEFINED TYPES ALIAS*/
			objtype_code = OBJECT_TYPE;
			process_util_querystr = "(ALTER TYPE )";
		}
		else if (strcmp(objtype, "CO") == 0)
		{
			objtype_code = OBJECT_COLUMN;
			process_util_querystr = "(ALTER TABLE )";
		}
		else
		{
			ereport(ERROR, (errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							errmsg("Provided '@objtype' is currently not supported in Babelfish.")));
		}


		/* Advance cmd counter to make the delete visible */
		CommandCounterIncrement();

		if (objtype_code == OBJECT_TABCONSTRAINT)
		{
			/* The constraint's table is looked up by name. */
			sp_rename_constraint(obj_name, new_name, schema_name, InvalidOid);
			parsetree_list = NIL;
		}
		else if (objtype_code == OBJECT_DEFAULT)
		{
			sp_rename_default(obj_name, new_name, schema_name);
			parsetree_list = NIL;
		}
		else if (objtype_code == OBJECT_INDEX &&
				 is_key_constraint_index(obj_name, schema_name, curr_relname, &key_relid))
		{
			/*
			 * The index of a PRIMARY KEY or UNIQUE constraint has the
			 * constraint's name, not a mangled one. As in T-SQL, renaming it
			 * renames the constraint too.
			 */
			sp_rename_constraint(obj_name, new_name, schema_name, key_relid);
			parsetree_list = NIL;
		}
		else
			parsetree_list = gen_sp_rename_subcmds(obj_name, new_name, schema_name, objtype_code, curr_relname);

		/* 5. run all commands */
		foreach(parsetree_item, parsetree_list)
		{
			Node	   *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 16;

			/* do this step */
			ProcessUtility(wrapper,
						   pstrdup(process_util_querystr),
						   false,
						   PROCESS_UTILITY_QUERY,
						   NULL,
						   NULL,
						   None_Receiver,
						   NULL);

			/* make sure later steps can see the object created here */
			CommandCounterIncrement();
		}

		rename_extended_property(objtype_code, schema_name, curr_relname,
								 obj_name, new_name);

		/*
		 * Maintain babelfish_identifier_mapping on rename for SEQUENCE / TYPE.
		 * Both the delete of the old entry and the insert of the new entry are
		 * keyed on the PHYSICAL schema (matching store_sequence_original_name /
		 * the CREATE DOMAIN path and how the sys views resolve names). Doing
		 * both here with a single physical-schema resolution keeps the delete
		 * and insert consistent; renaming to a shorter name still removes any
		 * stale long-name row.
		 */
		if ((objtype_code == OBJECT_SEQUENCE || objtype_code == OBJECT_TYPE) &&
			schema_name != NULL)
		{
			BbfIdentMappingObjType	catalog_type = (objtype_code == OBJECT_SEQUENCE) ? BBF_IDENT_SEQUENCE : BBF_IDENT_TYPE;
			char	   *physical_schema = get_physical_schema_from_logical(schema_name);

			if (physical_schema)
			{
				/* Remove the old entry (if the old name was long). */
				char	   *old_truncated = downcase_truncate_identifier(obj_name, strlen(obj_name), false);

				delete_bbf_ident_mapping(old_truncated, physical_schema, catalog_type, NULL);
				pfree(old_truncated);

				/* Insert the new entry if the new name is long. */
				if (strlen(new_name) >= NAMEDATALEN)
				{
					char	   *new_truncated = downcase_truncate_identifier(new_name, strlen(new_name), false);

					insert_bbf_ident_mapping(new_truncated, new_name, physical_schema, catalog_type, NULL);
					pfree(new_truncated);
				}
				pfree(physical_schema);
			}
		}
		/*
		 * BABEL-5052: a table's physical index names embed the table name
		 * (index_name + table_name + md5(index_name), see
		 * construct_unique_index_name). Renaming the table above does not
		 * update those index names, so a later DROP/ALTER INDEX ... ON
		 * <new_table> recomputes a physical name from the new table name and
		 * fails to find the index. Re-mangle each dependent index to encode
		 * the new table name.
		 */
		if (objtype_code == OBJECT_TABLE)
			remangle_table_indexes_after_rename(schema_name, new_name);

		/*
		 * BABEL-5975: constraint original-name mappings are keyed on the
		 * PHYSICAL parent table name. Renaming the table changes that physical
		 * name, so re-point the constraint mapping rows to the new physical
		 * name; otherwise DROP TABLE cleanup (which keys on the new physical
		 * name) would miss them and leak a stale row that could later resolve
		 * to the wrong original constraint name.
		 */
		if (objtype_code == OBJECT_TABLE && schema_name != NULL)
		{
			char	   *physical_schema = get_physical_schema_from_logical(schema_name);

			if (physical_schema)
			{
				char	   *old_phys = downcase_truncate_identifier(obj_name, strlen(obj_name), false);
				char	   *new_phys = downcase_truncate_identifier(new_name, strlen(new_name), false);

				update_bbf_ident_mapping_key(NULL, new_phys, physical_schema,
											 BBF_IDENT_CONSTRAINT, old_phys);
				/* DEFAULT names are kept per table as well */
				update_bbf_ident_mapping_key(NULL, new_phys, physical_schema,
											 BBF_IDENT_DEFAULT, old_phys);
				pfree(old_phys);
				pfree(new_phys);
				pfree(physical_schema);
			}
		}

		/* a DEFAULT name is kept per column, so it moves with the column */
		if (objtype_code == OBJECT_COLUMN && schema_name != NULL)
		{
			char	   *physical_schema = get_physical_schema_from_logical(schema_name);

			if (physical_schema)
			{
				char	   *phys_rel = downcase_truncate_identifier(curr_relname, strlen(curr_relname), false);
				char	   *old_att = downcase_truncate_identifier(obj_name, strlen(obj_name), false);
				char	   *new_att = downcase_truncate_identifier(new_name, strlen(new_name), false);

				update_bbf_ident_mapping_key(old_att, new_att, physical_schema,
											 BBF_IDENT_DEFAULT, phys_rel);
				pfree(phys_rel);
				pfree(old_att);
				pfree(new_att);
				pfree(physical_schema);
			}
		}
	}
	PG_FINALLY();
	{
		set_config_option("babelfishpg_tsql.sql_dialect", saved_dialect,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
		/*
		 * orig_proc_funcname is a file-scope global set (via pstrdup) on the
		 * PROCEDURE/FUNCTION/TRIGGER rename paths and consumed later when the
		 * original name is written to the catalog. If an error is thrown
		 * between the assignment and that write, the transaction abort frees
		 * the pstrdup'd memory but the global would keep pointing at it, so a
		 * later successful rename in the same session could read a dangling
		 * pointer. Clear it unconditionally here on every exit.
		 */
		orig_proc_funcname = NULL;
	}
	PG_END_TRY();
	PG_RETURN_VOID();
}

/*
 * rename_fk_partition_copies
 *
 * A FOREIGN KEY on a partitioned table has a copy on each partition (and on
 * their partitions), linked through conparentid. PostgreSQL's RENAME
 * CONSTRAINT leaves the copies alone, so rename every copy that still has
 * the parent's old name, which a later rename or DROP of the parent's name
 * finds. Copies with another name
 * (PostgreSQL picks one when the old name was taken) are left as they are.
 */
static void
rename_fk_partition_copies(Oid parent_conoid, const char *old_conname,
						   const char *new_conname)
{
	List	   *parents = list_make1_oid(parent_conoid);

	while (parents != NIL)
	{
		Oid			parentid = linitial_oid(parents);
		List	   *copies = NIL;
		Relation	conrel;
		ScanKeyData skey;
		SysScanDesc scan;
		HeapTuple	tup;
		ListCell   *lc;

		parents = list_delete_first(parents);

		conrel = table_open(ConstraintRelationId, AccessShareLock);
		ScanKeyInit(&skey, Anum_pg_constraint_conparentid, BTEqualStrategyNumber,
					F_OIDEQ, ObjectIdGetDatum(parentid));
		scan = systable_beginscan(conrel, ConstraintParentIndexId, true, NULL, 1, &skey);
		while (HeapTupleIsValid(tup = systable_getnext(scan)))
		{
			Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tup);

			if (con->contype == CONSTRAINT_FOREIGN &&
				strcmp(NameStr(con->conname), old_conname) == 0)
				copies = lappend(copies, list_make2_oid(con->oid, con->conrelid));
		}
		systable_endscan(scan);
		table_close(conrel, AccessShareLock);

		foreach(lc, copies)
		{
			Oid			copyid = linitial_oid((List *) lfirst(lc));
			Oid			copyrelid = lsecond_oid((List *) lfirst(lc));

			/*
			 * Partitions can have their own owner; check each one as RENAME
			 * CONSTRAINT does for CHECK copies, then lock it the same way.
			 */
			if (!object_ownercheck(RelationRelationId, copyrelid, GetUserId()) &&
				!IS_BBF_DB_DDLADMIN(get_rel_namespace(copyrelid)))
				ereport(ERROR,
						(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
						 errmsg("The user does not have permission to perform this action.")));
			lock_for_rename(copyrelid, InvalidOid, NULL);
			RenameConstraintById(copyid, new_conname);
			CacheInvalidateRelcacheByRelid(copyrelid);
			parents = lappend_oid(parents, copyid);
		}
		list_free_deep(copies);
		CommandCounterIncrement();
	}
}

/*
 * constraint_new_name_in_use
 *
 * Whether new_conname (a physical name) is taken in the schema nspoid by
 * something sys.objects shows with that name: a CHECK, FOREIGN KEY, PRIMARY
 * KEY, UNIQUE or DEFAULT constraint, a relation, or a routine (which
 * includes trigger functions). PostgreSQL itself only checks the constraints of one table.
 * NOT NULL and domain constraints are not in sys.objects and do not count.
 * A table type is not in sys.objects either, so with allow_table_type (a
 * CHECK or FOREIGN KEY, which has no relation of its own) its name is free.
 */
static bool
constraint_new_name_in_use(const char *new_conname, Oid nspoid,
						   bool allow_table_type, Oid relid)
{
	Oid			rel_oid;
	Relation	conrel;
	ScanKeyData skey[2];
	SysScanDesc scan;
	HeapTuple	tup;
	CatCList   *catlist;
	bool		in_use = false;
	int			i;

	conrel = table_open(ConstraintRelationId, AccessShareLock);
	ScanKeyInit(&skey[0], Anum_pg_constraint_conname, BTEqualStrategyNumber,
				F_NAMEEQ, CStringGetDatum(new_conname));
	ScanKeyInit(&skey[1], Anum_pg_constraint_connamespace, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(nspoid));
	scan = systable_beginscan(conrel, ConstraintNameNspIndexId, true, NULL, 2, skey);
	while (!in_use && HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tup);
		bool		hidden_copy;

		if (!OidIsValid(con->conrelid) ||
			(con->contype != CONSTRAINT_CHECK && con->contype != CONSTRAINT_FOREIGN &&
			 con->contype != CONSTRAINT_PRIMARY && con->contype != CONSTRAINT_UNIQUE))
			continue;

		/*
		 * The copies PostgreSQL makes on partitions (CHECK: not local;
		 * FOREIGN KEY: with a parent constraint) are not shown in
		 * sys.objects, so their names are free, as in the views, except on
		 * the renamed constraint's table and its partitions, where PostgreSQL
		 * itself refuses a constraint name used twice.
		 */
		hidden_copy = (con->contype == CONSTRAINT_CHECK && !con->conislocal) ||
			(con->contype == CONSTRAINT_FOREIGN && OidIsValid(con->conparentid));
		in_use = !hidden_copy ||
			(OidIsValid(relid) &&
			 (con->conrelid == relid ||
			  (get_rel_relispartition(con->conrelid) &&
			   list_member_oid(get_partition_ancestors(con->conrelid), relid))));
	}
	systable_endscan(scan);
	table_close(conrel, AccessShareLock);

	if (!in_use)
	{
		rel_oid = get_relname_relid(new_conname, nspoid);
		in_use = OidIsValid(rel_oid) &&
			!(allow_table_type && is_table_type_relation(rel_oid));
	}

	/*
	 * a DEFAULT's name, kept in the identifier mapping, or the DF_ name shown
	 * for a default with no stored name
	 */
	if (!in_use)
		in_use = default_constraint_name_taken(nspoid, new_conname);
	if (!in_use && pg_strncasecmp(new_conname, "df_", 3) == 0)
	{
		Oid			df_relid;
		char	   *df_att = NULL;

		in_use = find_default_constraints(nspoid, new_conname, &df_relid, &df_att, NULL) > 0;
		if (df_att)
			pfree(df_att);
	}

	if (!in_use)
	{
		catlist = SearchSysCacheList1(PROCNAMEARGSNSP, CStringGetDatum(new_conname));
		for (i = 0; i < catlist->n_members && !in_use; i++)
		{
			Form_pg_proc proc = (Form_pg_proc) GETSTRUCT(&catlist->members[i]->tuple);

			in_use = (proc->pronamespace == nspoid);
		}
		ReleaseSysCacheList(catlist);
	}

	return in_use;
}

/*
 * index_name_in_use_on_table
 *
 * Whether an index of table relid other than skip_indexoid has the T-SQL
 * name new_name (compared without case, as sys.indexes names are). Other
 * indexes are physically mangled, so PostgreSQL would not see the clash.
 */
static bool
index_name_in_use_on_table(Oid relid, Oid skip_indexoid, const char *new_name)
{
	Relation	rel = try_relation_open(relid, AccessShareLock);
	List	   *indexoidlist;
	ListCell   *lc;
	bool		in_use = false;

	if (rel == NULL)
		return false;
	indexoidlist = RelationGetIndexList(rel);
	relation_close(rel, AccessShareLock);

	foreach(lc, indexoidlist)
	{
		Oid			indexoid = lfirst_oid(lc);
		char	   *idxname;

		if (indexoid == skip_indexoid)
			continue;
		idxname = get_original_relname(indexoid, false);
		if (idxname != NULL && pg_strcasecmp(idxname, new_name) == 0)
		{
			in_use = true;
			break;
		}
	}
	list_free(indexoidlist);

	return in_use;
}

/*
 * reset_original_index_name
 *
 * Remove the bbf_original_rel_name reloption from the index idxname of the
 * physical schema schemaname (no error if it is not set). The counterpart of
 * exec_add_original_index_name, built as a parse node like it.
 */
static void
reset_original_index_name(char *idxname, char *schemaname)
{
	AlterTableStmt *stmt = makeNode(AlterTableStmt);
	AlterTableCmd *cmd = makeNode(AlterTableCmd);
	PlannedStmt *wrapper;

	cmd->subtype = AT_ResetRelOptions;
	cmd->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_ORIGINAL_TABLE_NAME), NULL, -1));
	stmt->relation = makeRangeVar(schemaname, idxname, -1);
	stmt->cmds = list_make1(cmd);
	stmt->objtype = OBJECT_INDEX;

	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = (Node *) stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = 16;

	ProcessUtility(wrapper, "(ALTER INDEX )", false, PROCESS_UTILITY_QUERY,
				   NULL, NULL, None_Receiver, NULL);
	CommandCounterIncrement();
}

/*
 * clear_key_constraint_original_name
 *
 * A PRIMARY KEY or UNIQUE constraint or its index indexoid was renamed from
 * the PostgreSQL endpoint, from old_name. Drop the long-name mapping row
 * keyed on old_name and the index's bbf_original_rel_name, so that
 * sys.key_constraints and sys.indexes both show the new physical name. Both
 * stay when the new physical name is still the one the stored name gives,
 * as after sys.babelfish_repair_constraint_index_names.
 */
void
clear_key_constraint_original_name(Oid indexoid, const char *old_name)
{
	char	   *idxname;
	char	   *orig;
	char	   *nspname;
	char	   *relname;

	if (!OidIsValid(get_index_constraint(indexoid)))
		return;
	idxname = get_rel_name(indexoid);
	if (idxname == NULL)
		return;

	orig = get_original_relname(indexoid, false);
	if (orig != NULL && strcmp(orig, idxname) != 0)
	{
		char	   *lower = downcase_identifier(orig, strlen(orig), false, false);
		char	   *phys_lower = TextDatumGetCString(DirectFunctionCall1(pltsql_truncate_identifier_func,
																		 CStringGetTextDatum(lower)));
		char	   *phys = TextDatumGetCString(DirectFunctionCall1(pltsql_truncate_identifier_func,
																   CStringGetTextDatum(orig)));

		if (strcmp(idxname, phys_lower) == 0 || strcmp(idxname, phys) == 0)
			return;
	}
	else
		orig = NULL;

	nspname = get_namespace_name(get_rel_namespace(indexoid));
	relname = get_rel_name(IndexGetRelation(indexoid, false));
	if (nspname == NULL || relname == NULL)
		return;

	delete_bbf_ident_mapping(old_name, nspname, BBF_IDENT_CONSTRAINT, relname);

	/*
	 * Not for a partitioned index: its reloption can be reset only from a TDS
	 * connection, so trying would make the PostgreSQL rename fail. It then
	 * keeps showing its T-SQL name in sys.indexes.
	 */
	if (orig != NULL && get_rel_relkind(indexoid) == RELKIND_INDEX)
	{
		/*
		 * The PostgreSQL dialect refuses this reloption; sp_rename resets it
		 * in the T-SQL dialect, so do the same here.
		 */
		int			saved_dialect = sql_dialect;

		PG_TRY();
		{
			sql_dialect = SQL_DIALECT_TSQL;
			reset_original_index_name(idxname, nspname);
		}
		PG_FINALLY();
		{
			sql_dialect = saved_dialect;
		}
		PG_END_TRY();
	}
}

/*
 * is_key_constraint_index
 *
 * Whether obj_name is the index of a PRIMARY KEY or UNIQUE constraint of the
 * table relname in the logical schema schema_name; if so, set *relid.
 */
static bool
is_key_constraint_index(const char *obj_name, const char *schema_name,
						const char *relname, Oid *relid)
{
	char	   *physical_schema = get_physical_schema_from_logical(schema_name);
	Oid			nspoid;
	char	   *lower_relname;
	char	   *lower_name;
	Oid			conoid = InvalidOid;
	char		contype = 0;

	if (physical_schema == NULL)
		return false;
	nspoid = get_namespace_oid(physical_schema, true);
	pfree(physical_schema);
	if (!OidIsValid(nspoid))
		return false;

	lower_relname = downcase_truncate_identifier(relname, strlen(relname), false);
	lower_name = downcase_truncate_identifier(obj_name, strlen(obj_name), false);
	*relid = get_relname_relid(lower_relname, nspoid);
	if (OidIsValid(*relid))
		conoid = get_relation_constraint_oid(*relid, lower_name, true);
	if (OidIsValid(conoid))
	{
		HeapTuple	tup = SearchSysCache1(CONSTROID, ObjectIdGetDatum(conoid));

		if (HeapTupleIsValid(tup))
		{
			contype = ((Form_pg_constraint) GETSTRUCT(tup))->contype;
			ReleaseSysCache(tup);
		}
	}
	pfree(lower_relname);
	pfree(lower_name);

	if (contype != CONSTRAINT_PRIMARY && contype != CONSTRAINT_UNIQUE)
		return false;

	/*
	 * An ordinary index can share the constraint's name here (its physical
	 * name is mangled), which T-SQL never allows; do not guess which one.
	 */
	if (index_name_in_use_on_table(*relid, get_constraint_index(conoid), obj_name))
		report_rename_not_found("INDEX");

	return true;
}

/*
 * sp_rename_constraint
 *
 * Rename the CHECK, FOREIGN KEY, PRIMARY KEY or UNIQUE constraint obj_name of
 * the logical schema schema_name to new_name. sys.sp_rename has already found
 * exactly one such object in sys.objects; here we find its table through
 * pg_constraint and run PostgreSQL's ALTER TABLE ... RENAME CONSTRAINT, which
 * also renames the backing index of a PK/UQ (as T-SQL does) and checks
 * that the caller owns the table. As in T-SQL, the new name must not be
 * used by another object of the schema. If only_relid is valid (@objtype
 * INDEX), only that table's constraints are searched. Errors use T-SQL's
 * numbers: 15248 when nothing is found, 15335 when the name is taken.
 */
static void
sp_rename_constraint(const char *obj_name, const char *new_name,
					 const char *schema_name, Oid only_relid)
{
	char	   *physical_schema = get_physical_schema_from_logical(schema_name);
	Oid			nspoid;
	char	   *old_conname;
	char	   *new_conname;
	Oid			relid = InvalidOid;
	Oid			conoid = InvalidOid;
	char		contype = 0;
	bool		noinherit = false;
	int			found = 0;
	char	   *relname;
	Relation	conrel;
	ScanKeyData skey[2];
	SysScanDesc scan;
	HeapTuple	tup;
	List	   *matches = NIL;
	const char *objtype = OidIsValid(only_relid) ? "INDEX" : "OBJECT";

	/*
	 * The schema must be a user schema of the current database that the
	 * caller may use: sys.babelfish_sp_rename_internal is granted to PUBLIC
	 * and can be called directly, so neither the shared schemas (sys,
	 * pg_catalog, ...) nor a schema the caller cannot see are searched.
	 */
	if (physical_schema == NULL ||
		is_shared_schema(physical_schema) ||
		!OidIsValid(nspoid = get_namespace_oid(physical_schema, true)) ||
		object_aclcheck(NamespaceRelationId, nspoid, GetUserId(), ACL_USAGE) != ACLCHECK_OK)
		report_rename_not_found(objtype);

	/* Physical names, folded and truncated the way CREATE stored them. */
	old_conname = downcase_truncate_identifier(obj_name, strlen(obj_name), false);
	new_conname = downcase_truncate_identifier(new_name, strlen(new_name), false);

	conrel = table_open(ConstraintRelationId, AccessShareLock);

	/* Find the table that owns the constraint. */
	ScanKeyInit(&skey[0], Anum_pg_constraint_conname, BTEqualStrategyNumber,
				F_NAMEEQ, CStringGetDatum(old_conname));
	ScanKeyInit(&skey[1], Anum_pg_constraint_connamespace, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(nspoid));
	scan = systable_beginscan(conrel, ConstraintNameNspIndexId, true, NULL, 2, skey);
	while (HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tup);

		/* Domain constraints and other types are not table constraints. */
		if (!OidIsValid(con->conrelid) ||
			(con->contype != CONSTRAINT_CHECK && con->contype != CONSTRAINT_FOREIGN &&
			 con->contype != CONSTRAINT_PRIMARY && con->contype != CONSTRAINT_UNIQUE))
			continue;

		/*
		 * Skip the copies PostgreSQL keeps on the partitions of a partitioned
		 * table; they are renamed with the parent's constraint below.
		 */
		if (!con->conislocal || OidIsValid(con->conparentid))
			continue;

		if (OidIsValid(only_relid) && con->conrelid != only_relid)
			continue;

		conoid = con->oid;
		relid = con->conrelid;
		contype = con->contype;
		matches = lappend_oid(matches, relid);
		found++;
	}
	systable_endscan(scan);
	table_close(conrel, AccessShareLock);

	if (found == 0)
		report_rename_not_found(objtype);

	/*
	 * Check that the caller may alter the table before checking the new name
	 * or taking a lock. This is the check RENAME CONSTRAINT makes
	 * (renameatt_check); it also covers the case-only rename, which skips
	 * RENAME CONSTRAINT below. It is made on every match before "multiple
	 * objects", so that a caller without rights does not learn that the name
	 * is used more than once.
	 */
	check_rename_permission_all(matches, nspoid, objtype);
	if (found > 1)
		ereport(ERROR,
				(errcode(ERRCODE_DUPLICATE_OBJECT),
				 errmsg("There are multiple objects with the given @objname.")));

	relname = get_rel_name(relid);

	/*
	 * Lock the table as RENAME CONSTRAINT does, and make sure the constraint
	 * found above was not dropped or moved to another schema meanwhile, so
	 * the checks below hold.
	 */
	lock_for_rename(relid, InvalidOid, NULL);
	tup = SearchSysCache1(CONSTROID, ObjectIdGetDatum(conoid));
	if (!HeapTupleIsValid(tup))
		report_rename_not_found(objtype);
	if (((Form_pg_constraint) GETSTRUCT(tup))->conrelid != relid ||
		((Form_pg_constraint) GETSTRUCT(tup))->connamespace != nspoid ||
		strcmp(NameStr(((Form_pg_constraint) GETSTRUCT(tup))->conname), old_conname) != 0)
	{
		ReleaseSysCache(tup);
		report_rename_not_found(objtype);
	}
	noinherit = ((Form_pg_constraint) GETSTRUCT(tup))->connoinherit;
	ReleaseSysCache(tup);

	/* The table may have been renamed before the lock; use its name now. */
	pfree(relname);
	relname = get_rel_name(relid);

	/*
	 * T-SQL rejects a new name already used by another object of the schema
	 * (Msg 15335), or for a PK/UQ by another index of the table; the message
	 * names the @objtype given. A rename that only changes the case keeps the
	 * physical name and is allowed. The name lock makes a concurrent
	 * sp_rename to the same name wait until this transaction ends; CREATE and
	 * ALTER TABLE take only the table lock (see lock_for_rename).
	 */
	if (strcmp(old_conname, new_conname) != 0)
		lock_for_rename(InvalidOid, nspoid, new_conname);
	if (strcmp(old_conname, new_conname) != 0 &&
		(constraint_new_name_in_use(new_conname, nspoid,
									contype == CONSTRAINT_CHECK || contype == CONSTRAINT_FOREIGN,
									relid) ||
		 constraint_name_on_table_tree(relid, new_conname,
									   (contype == CONSTRAINT_CHECK && !noinherit) ||
									   (contype == CONSTRAINT_FOREIGN &&
										get_rel_relkind(relid) == RELKIND_PARTITIONED_TABLE)) ||
		 ((contype == CONSTRAINT_PRIMARY || contype == CONSTRAINT_UNIQUE) &&
		  index_name_in_use_on_table(relid, get_constraint_index(conoid), new_name))))
		ereport(ERROR,
				(errcode(ERRCODE_DUPLICATE_OBJECT),
				 errmsg("Error: The new name '%s' is already in use as a %s name and would cause a duplicate that is not permitted.",
						new_name, OidIsValid(only_relid) ? "INDEX" : "OBJECT")));

	if (strcmp(old_conname, new_conname) != 0)
	{
		RenameStmt *stmt = makeNode(RenameStmt);
		PlannedStmt *wrapper;

		/* Built as a parse node: no SQL text, so no quoting is involved. */
		stmt->renameType = OBJECT_TABCONSTRAINT;
		stmt->relationType = OBJECT_TABLE;
		stmt->relation = makeRangeVar(physical_schema, relname, -1);
		stmt->subname = old_conname;
		stmt->newname = new_conname;
		stmt->missing_ok = false;

		wrapper = makeNode(PlannedStmt);
		wrapper->commandType = CMD_UTILITY;
		wrapper->canSetTag = false;
		wrapper->utilityStmt = (Node *) stmt;
		wrapper->stmt_location = 0;
		wrapper->stmt_len = 16;

		/*
		 * RenameConstraint checks the caller again. It renames the CHECK
		 * copies on partitions and the PK/UQ index, but not the FOREIGN KEY
		 * copies on partitions.
		 */
		ProcessUtility(wrapper, "(ALTER TABLE )", false, PROCESS_UTILITY_QUERY,
					   NULL, NULL, None_Receiver, NULL);
		CommandCounterIncrement();

		if (contype == CONSTRAINT_FOREIGN)
			rename_fk_partition_copies(conoid, old_conname, new_conname);
	}

	/* Keep the long-name mapping (names of 64 bytes or more) in step. */
	delete_bbf_ident_mapping(old_conname, physical_schema, BBF_IDENT_CONSTRAINT, relname);
	if (strlen(new_name) >= NAMEDATALEN)
		insert_bbf_ident_mapping(new_conname, new_name, physical_schema,
								 BBF_IDENT_CONSTRAINT, relname);

	/*
	 * PostgreSQL renamed the PK/UQ backing index with the constraint. As on
	 * CREATE, the index keeps the original name in its bbf_original_rel_name
	 * reloption (shown by sys.indexes) only when the name is long; otherwise
	 * drop any old one. A short name must not be stored there: a later table
	 * rename would take the index for a Babelfish-mangled one and rename it.
	 */
	if (contype == CONSTRAINT_PRIMARY || contype == CONSTRAINT_UNIQUE)
	{
		if (strlen(new_name) >= NAMEDATALEN)
			exec_add_original_index_name(new_conname, physical_schema, (char *) new_name);
		else
			reset_original_index_name(new_conname, physical_schema);
	}

	pfree(relname);
	pfree(old_conname);
	pfree(new_conname);
	pfree(physical_schema);
}

/*
 * sp_rename_default
 *
 * Rename the DEFAULT constraint obj_name of the logical schema schema_name
 * to new_name. pg_attrdef has no name: the name is kept in
 * babelfish_identifier_mapping, so only those rows change. Lookup,
 * permission, locking and errors are as in sp_rename_constraint().
 */
static void
sp_rename_default(const char *obj_name, const char *new_name,
				  const char *schema_name)
{
	char	   *physical_schema = get_physical_schema_from_logical(schema_name);
	Oid			nspoid;
	char	   *old_key;
	char	   *new_key;
	Oid			relid;
	Oid			relid2;
	char	   *attname;
	char	   *attname2;
	int			found;
	List	   *matches = NIL;

	if (physical_schema == NULL ||
		is_shared_schema(physical_schema) ||
		!OidIsValid(nspoid = get_namespace_oid(physical_schema, true)) ||
		object_aclcheck(NamespaceRelationId, nspoid, GetUserId(), ACL_USAGE) != ACLCHECK_OK)
		report_rename_not_found("OBJECT");

	/* the stored form: folded and truncated as the T-SQL scanner does */
	old_key = downcase_truncate_identifier(obj_name, strlen(obj_name), false);
	new_key = downcase_truncate_identifier(new_name, strlen(new_name), false);

	found = find_default_constraints(nspoid, old_key, &relid, &attname, &matches);
	if (found == 0)
		report_rename_not_found("OBJECT");

	/*
	 * The permission check comes first, on every match, so that a caller
	 * without rights does not learn that the name is used more than once.
	 */
	check_rename_permission_all(matches, nspoid, "OBJECT");
	if (found > 1)
		ereport(ERROR,
				(errcode(ERRCODE_DUPLICATE_OBJECT),
				 errmsg("There are multiple objects with the given @objname.")));

	/*
	 * Lock the table, as ALTER TABLE does: DROP CONSTRAINT, a column change
	 * and another rename of this default wait. Then look again, since the
	 * default may have been dropped or renamed meanwhile.
	 */
	lock_for_rename(relid, InvalidOid, NULL);
	found = find_default_constraints(nspoid, old_key, &relid2, &attname2, NULL);
	if (found != 1 || relid2 != relid || strcmp(attname, attname2) != 0)
		report_rename_not_found("OBJECT");
	pfree(attname2);

	/*
	 * A rename that only changes the case keeps a user-given name, which is
	 * in lower case like every other constraint name; a generated name is
	 * stored again as the user's.
	 */
	if (strcmp(old_key, new_key) == 0)
	{
		if (default_constraint_is_system_named(relid, attname))
			rename_default_constraint_name(relid, attname, new_key, new_name);
	}
	else
	{
		/*
		 * T-SQL rejects a name used by another object of the schema (Msg
		 * 15335). A named NOT NULL counts too: DROP CONSTRAINT would find it
		 * before the DEFAULT. A DEFAULT, like a CHECK, has no relation, so it
		 * may take a table type's name.
		 */
		lock_for_rename(InvalidOid, nspoid, new_key);
		if (constraint_new_name_in_use(new_key, nspoid, true, InvalidOid) ||
			not_null_constraint_name_in_use(new_key, nspoid))
			ereport(ERROR,
					(errcode(ERRCODE_DUPLICATE_OBJECT),
					 errmsg("Error: The new name '%s' is already in use as a %s name and would cause a duplicate that is not permitted.",
							new_name, "OBJECT")));

		rename_default_constraint_name(relid, attname, new_key, new_name);
	}

	pfree(attname);
	pfree(old_key);
	pfree(new_key);
	pfree(physical_schema);
}

/*
 * sp_rename_default_visible
 *
 * sys.babelfish_sp_rename_default_visible(@name, @schemaname): 1 when the
 * logical schema has exactly one DEFAULT named @name and the caller would
 * not be refused with 15248 (it owns the table, is db_ddladmin or db_owner,
 * or has some privilege on it). sys.sp_rename asks this when sys.objects
 * shows no such object: sys.objects lists a DEFAULT only to a caller with a
 * privilege on its column, but T-SQL lets db_ddladmin rename it.
 */
Datum
sp_rename_default_visible(PG_FUNCTION_ARGS)
{
	char	   *name;
	char	   *schema_name;
	char	   *physical_schema;
	char	   *key;
	char	   *attname = NULL;
	Oid			nspoid;
	Oid			relid = InvalidOid;
	bool		visible = false;

	if (PG_ARGISNULL(0) || PG_ARGISNULL(1))
		PG_RETURN_INT32(0);
	name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	schema_name = text_to_cstring(PG_GETARG_TEXT_PP(1));
	physical_schema = get_physical_schema_from_logical(schema_name);

	if (physical_schema != NULL && !is_shared_schema(physical_schema) &&
		OidIsValid(nspoid = get_namespace_oid(physical_schema, true)) &&
		object_aclcheck(NamespaceRelationId, nspoid, GetUserId(), ACL_USAGE) == ACLCHECK_OK)
	{
		key = downcase_truncate_identifier(name, strlen(name), false);
		if (find_default_constraints(nspoid, key, &relid, &attname, NULL) == 1)
			visible = rename_caller_sees_relation(relid, nspoid);
		if (attname)
			pfree(attname);
		pfree(key);
	}
	if (physical_schema)
		pfree(physical_schema);
	PG_RETURN_INT32(visible ? 1 : 0);
}

/*
 * sp_rename_relation_visible
 *
 * sys.babelfish_sp_rename_relation_visible(@relid): 1 when relid is a
 * relation of a user schema the caller may use and the caller would not be
 * refused with 15248 (rename_caller_sees_relation). sys.sp_rename asks this
 * before it looks for a COLUMN or INDEX, so that a caller with no rights on
 * the table gets the same 15248 whether or not the column or index exists.
 */
Datum
sp_rename_relation_visible(PG_FUNCTION_ARGS)
{
	Oid			relid;
	Oid			nspoid;
	char	   *nspname;
	bool		visible = false;

	if (PG_ARGISNULL(0))
		PG_RETURN_INT32(0);
	relid = (Oid) PG_GETARG_INT32(0);
	if (!OidIsValid(relid) || !SearchSysCacheExists1(RELOID, ObjectIdGetDatum(relid)))
		PG_RETURN_INT32(0);
	nspoid = get_rel_namespace(relid);
	nspname = get_namespace_name(nspoid);
	if (nspname != NULL && !is_shared_schema(nspname) &&
		object_aclcheck(NamespaceRelationId, nspoid, GetUserId(), ACL_USAGE) == ACLCHECK_OK)
		visible = rename_caller_sees_relation(relid, nspoid);
	PG_RETURN_INT32(visible ? 1 : 0);
}

/*
 * not_null_constraint_name_in_use
 *
 * Whether a NOT NULL constraint of a table in schema nspoid is named conname.
 */
static bool
not_null_constraint_name_in_use(const char *conname, Oid nspoid)
{
	Relation	conrel;
	ScanKeyData skey[2];
	SysScanDesc scan;
	HeapTuple	tup;
	bool		in_use = false;

	conrel = table_open(ConstraintRelationId, AccessShareLock);
	ScanKeyInit(&skey[0], Anum_pg_constraint_conname, BTEqualStrategyNumber,
				F_NAMEEQ, CStringGetDatum(conname));
	ScanKeyInit(&skey[1], Anum_pg_constraint_connamespace, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(nspoid));
	scan = systable_beginscan(conrel, ConstraintNameNspIndexId, true, NULL, 2, skey);
	while (!in_use && HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tup);

		in_use = OidIsValid(con->conrelid) && con->contype == CONSTRAINT_NOTNULL;
	}
	systable_endscan(scan);
	table_close(conrel, AccessShareLock);
	return in_use;
}

/*
 * constraint_name_on_table_tree
 *
 * Whether relid, or with recurse a table that inherits from it, has a
 * constraint named conname of any type, NOT NULL included. Those are the
 * tables the rename works on (RENAME CONSTRAINT recurses for an inheritable
 * CHECK, rename_fk_partition_copies for the FOREIGN KEY copies on the
 * partitions of a partitioned table), where
 * PostgreSQL refuses a duplicate name. NOT NULL names are not T-SQL objects,
 * so other tables' ones are not checked. The inheritors are locked as the
 * rename would lock them, so none can take the name before the rename.
 */
static bool
constraint_name_on_table_tree(Oid relid, const char *conname, bool recurse)
{
	List	   *rels = recurse ? find_all_inheritors(relid, NoLock, NULL) :
		list_make1_oid(relid);
	ListCell   *lc;
	bool		in_use = false;

	foreach(lc, rels)
	{
		if (lfirst_oid(lc) != relid)
			lock_for_rename(lfirst_oid(lc), InvalidOid, NULL);
		if (OidIsValid(get_relation_constraint_oid(lfirst_oid(lc), conname, true)))
		{
			in_use = true;
			break;
		}
	}
	list_free(rels);
	return in_use;
}

/*
 * report_rename_not_found
 *
 * T-SQL's Msg 15248 for a name sp_rename cannot resolve; mapped to 15248 in
 * the TDS error mapping, so it ends only the statement.
 */
static void
report_rename_not_found(const char *objtype)
{
	ereport(ERROR,
			(errcode(ERRCODE_UNDEFINED_OBJECT),
			 errmsg("Either the parameter @objname is ambiguous or the claimed @objtype (%s) is wrong.",
					objtype ? objtype : "")));
}

/*
 * check_rename_endpoint
 *
 * sp_rename may only be called from the T-SQL endpoint, unless the
 * PostgreSQL-endpoint rename is enabled, during a restore, or by a superuser.
 */
static void
check_rename_endpoint(void)
{
	if (!IS_TDS_CLIENT() && !babelfish_dump_restore && !pltsql_enable_rename_from_pg && !superuser())
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("sp_rename is not supported from PostgreSQL endpoint.")));
}

/*
 * sp_rename_check_endpoint
 *
 * sys.babelfish_sp_rename_check_endpoint(): sys.sp_rename makes the endpoint
 * check of sys.babelfish_sp_rename_internal first, so that a call from the
 * PostgreSQL endpoint gets that error and not one of the lookup errors,
 * which cannot see T-SQL objects from there.
 */
Datum
sp_rename_check_endpoint(PG_FUNCTION_ARGS)
{
	check_rename_endpoint();
	PG_RETURN_VOID();
}

/*
 * sp_rename_raise_not_found
 *
 * sys.babelfish_sp_rename_raise_not_found(@objtype, @objname, @objtype_null,
 * @error) lets sys.sp_rename raise T-SQL's errors for a name it cannot use;
 * THROW refuses numbers below 50000:
 *	- 15223 for a NULL @objname;
 *	- 15225 when @objtype_null is set (itemtype '(null)') or @error is 15225
 *	  (itemtype @objtype);
 *	- 15253 when @error is 15253 (@objname cannot be parsed);
 *	- 15333 when @error is 15333 (@objname is then the database name);
 *	- 15248 otherwise.
 */
Datum
sp_rename_raise_not_found(PG_FUNCTION_ARGS)
{
	int			error = (PG_NARGS() > 3 && !PG_ARGISNULL(3)) ? PG_GETARG_INT32(3) : 0;
	char	   *objtype = PG_ARGISNULL(0) ? "" : TextDatumGetCString(PG_GETARG_DATUM(0));

	if (PG_ARGISNULL(1))
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("Error: The input parameter 'OldName' is not allowed to be null.")));
	if (error == 15253)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_NAME),
				 errmsg("Syntax error parsing SQL identifier '%s'.",
						TextDatumGetCString(PG_GETARG_DATUM(1)))));
	if (error == 15333)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Error: The qualified @oldname references a database (%s) other than the current database.",
						TextDatumGetCString(PG_GETARG_DATUM(1)))));
	if ((!PG_ARGISNULL(2) && PG_GETARG_BOOL(2)) || error == 15225)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("No item by the name of '%s' could be found in the current database '%s', given that @itemtype was input as '%s'.",
						TextDatumGetCString(PG_GETARG_DATUM(1)),
						get_cur_db_name(),
						(!PG_ARGISNULL(2) && PG_GETARG_BOOL(2)) ? "(null)" : objtype)));
	report_rename_not_found(objtype);
	PG_RETURN_VOID();
}

/*
 * rename_caller_sees_relation
 *
 * Whether sp_rename tells the caller about table relid of schema nspoid
 * (anything else is reported as not found, 15248): the caller owns it, is
 * db_ddladmin or db_owner, or has some privilege on the table or one of its
 * columns.
 */
static bool
rename_caller_sees_relation(Oid relid, Oid nspoid)
{
	return object_ownercheck(RelationRelationId, relid, GetUserId()) ||
		IS_BBF_DB_DDLADMIN(nspoid) ||
		pg_class_aclmask(relid, GetUserId(), ACL_ALL_RIGHTS_RELATION, ACLMASK_ANY) != 0 ||
		pg_attribute_aclcheck_all(relid, GetUserId(), ACL_ALL_RIGHTS_COLUMN, ACLMASK_ANY) == ACLCHECK_OK;
}

/*
 * check_rename_permission_all
 *
 * check_constraint_rename_permission for each table in matches: 15248 if the
 * caller may not see one of them, else 297 if it may not alter one of them.
 * The result does not depend on the order of the matches.
 */
static void
check_rename_permission_all(List *matches, Oid nspoid, const char *objtype)
{
	ListCell   *lc;

	foreach(lc, matches)
	{
		if (!rename_caller_sees_relation(lfirst_oid(lc), nspoid))
			report_rename_not_found(objtype);
	}
	foreach(lc, matches)
		check_constraint_rename_permission(lfirst_oid(lc), nspoid, objtype);
}

/*
 * check_constraint_rename_permission
 *
 * The caller must own table relid or be db_ddladmin, as for other Babelfish
 * DDL (RENAME CONSTRAINT makes the same check). As in T-SQL, a caller with no
 * permission at all on the table is told the object does not exist (15248),
 * and one with some permission gets Msg 297.
 */
static void
check_constraint_rename_permission(Oid relid, Oid nspoid, const char *objtype)
{
	if (object_ownercheck(RelationRelationId, relid, GetUserId()) ||
		IS_BBF_DB_DDLADMIN(nspoid))
		return;
	if (!rename_caller_sees_relation(relid, nspoid))
		report_rename_not_found(objtype);
	ereport(ERROR,
			(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
			 errmsg("The user does not have permission to perform this action.")));
}

/*
 * lock_for_rename
 *
 * Take AccessExclusiveLock on relation relid or, if relid is invalid, an
 * exclusive lock on constraint name name in schema nspoid, so that two
 * renames to the same name, of constraints of different tables, cannot both
 * find the name free and take it. DDL takes only the table lock, since it
 * checks a constraint name within its table. A lock timeout is reported with
 * the T-SQL Msg 1222 text, mapped to 1222.
 */
static void
lock_for_rename(Oid relid, Oid nspoid, const char *name)
{
	MemoryContext oldcxt = CurrentMemoryContext;

	PG_TRY();
	{
		if (OidIsValid(relid))
			LockRelationOid(relid, AccessExclusiveLock);
		else
		{
			uint32		h = hash_combine(murmurhash32((uint32) nspoid),
										 hash_bytes((const unsigned char *) name,
													strlen(name)));

			LockDatabaseObject(get_bbf_ident_mapping_oid(), (Oid) h, 0,
							   ExclusiveLock);
			/* see the rows committed by a rename that held the lock */
			InvalidateCatalogSnapshot();
		}
	}
	PG_CATCH();
	{
		ErrorData  *edata;

		MemoryContextSwitchTo(oldcxt);
		edata = CopyErrorData();
		if (edata->sqlerrcode != ERRCODE_LOCK_NOT_AVAILABLE)
		{
			FreeErrorData(edata);
			PG_RE_THROW();
		}
		FlushErrorState();
		FreeErrorData(edata);
		ereport(ERROR,
				(errcode(ERRCODE_LOCK_NOT_AVAILABLE),
				 errmsg("Lock request time out period exceeded.")));
	}
	PG_END_TRY();
}

/*
 * is_table_type_relation
 *
 * Whether relid is the relation behind a T-SQL table type: an ordinary table
 * with an internal dependency on its composite type, the rule
 * sys.table_types_internal uses.
 */
bool
is_table_type_relation(Oid relid)
{
	Relation	deprel;
	ScanKeyData skey[2];
	SysScanDesc scan;
	HeapTuple	tup;
	bool		result = false;

	if (get_rel_relkind(relid) != RELKIND_RELATION)
		return false;

	deprel = table_open(DependRelationId, AccessShareLock);
	ScanKeyInit(&skey[0], Anum_pg_depend_classid, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(RelationRelationId));
	ScanKeyInit(&skey[1], Anum_pg_depend_objid, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(relid));
	scan = systable_beginscan(deprel, DependDependerIndexId, true, NULL, 2, skey);
	while (!result && HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		Form_pg_depend dep = (Form_pg_depend) GETSTRUCT(tup);

		result = dep->refclassid == TypeRelationId &&
			dep->deptype == DEPENDENCY_INTERNAL;
	}
	systable_endscan(scan);
	table_close(deprel, AccessShareLock);

	return result;
}

/*
 * get_physical_schema_from_logical
 *
 * Resolve the physical schema name (<db>_<schema>) for a logical T-SQL schema
 * name in the current database. The logical name is normalized with
 * downcase_truncate_identifier (consistent with how object names are folded)
 * before mapping to the physical name. Returns a palloc'd string the caller
 * must pfree, or NULL if the schema cannot be resolved.
 */
static char *
get_physical_schema_from_logical(const char *schema_name)
{
	char	   *schema_lower;
	char	   *physical_schema;

	if (schema_name == NULL)
		return NULL;

	schema_lower = downcase_truncate_identifier(schema_name, strlen(schema_name), false);
	physical_schema = get_physical_schema_name(get_cur_db_name(), schema_lower);
	pfree(schema_lower);

	return physical_schema;
}

/*
 * remangle_table_indexes_after_rename
 *
 * BABEL-5052 helper. After a table has been renamed via sp_rename, walk each
 * of its indexes and update the physical index name so that it encodes the new
 * table name. Babelfish stores physical index names as
 *   construct_unique_index_name(original_index_name, table_name)
 *      = original_index_name || table_name || md5(original_index_name)
 * The original (user-provided) index name is stored in the index relation's
 * bbf_original_rel_name reloption (set by the long-identifier support), which
 * we read directly here (the gated get_original_relname() helper only reads it
 * for physically-long names, but short index names carry the reloption too).
 */
static void
remangle_table_indexes_after_rename(const char *schema_name,
									const char *new_table_name)
{
	char	   *physical_schema;
	char	   *lower_newtable;
	Oid			nspoid;
	Oid			reloid;
	Relation	rel;
	List	   *indexoidlist;
	ListCell   *lc;

	if (schema_name == NULL || new_table_name == NULL)
		return;

	/*
	 * sp_rename passes the logical (T-SQL) schema name (e.g. "dbo"); map it to
	 * the physical PostgreSQL schema (e.g. "master_dbo") before catalog lookup.
	 */
	physical_schema = get_physical_schema_from_logical(schema_name);
	if (physical_schema == NULL)
		return;

	nspoid = get_namespace_oid(physical_schema, true);
	pfree(physical_schema);
	if (!OidIsValid(nspoid))
		return;

	lower_newtable = downcase_truncate_identifier(new_table_name, strlen(new_table_name), false);

	reloid = get_relname_relid(lower_newtable, nspoid);
	if (!OidIsValid(reloid))
	{
		pfree(lower_newtable);
		return;
	}

	rel = try_relation_open(reloid, AccessShareLock);
	if (rel == NULL)
	{
		pfree(lower_newtable);
		return;
	}

	/* Snapshot the index list; we close the relation before renaming. */
	indexoidlist = list_copy(RelationGetIndexList(rel));
	relation_close(rel, AccessShareLock);

	foreach(lc, indexoidlist)
	{
		Oid			indexoid = lfirst_oid(lc);
		char	   *orig_index_name;
		char	   *cur_index_name;
		char	   *new_index_name;

		cur_index_name = get_rel_name(indexoid);
		if (cur_index_name == NULL)
			continue;

		/*
		 * Recover the original (user-provided) index name from the
		 * bbf_original_rel_name reloption via the shared helper. For indexes
		 * get_original_relname() always reads the reloption (its length gate
		 * is bypassed for index relkinds), and falls back to the physical
		 * relname when no original name is stored.
		 */
		orig_index_name = get_original_relname(indexoid, false);

		/*
		 * If the helper returned the physical name itself, the index has no
		 * stored original name (e.g. an internal/constraint index not created
		 * through the Babelfish mangling path), so leave it untouched.
		 */
		if (orig_index_name == NULL ||
			strcmp(orig_index_name, cur_index_name) == 0)
			continue;

		/*
		 * A PRIMARY KEY or UNIQUE index is named after its constraint, not
		 * mangled; a long constraint name only stores the original name here.
		 */
		if (OidIsValid(get_index_constraint(indexoid)))
			continue;

		new_index_name = construct_unique_index_name(
			downcase_truncate_identifier(orig_index_name, strlen(orig_index_name), false),
			lower_newtable);

		/* Only rename when the physical name actually changes. */
		if (strcmp(cur_index_name, new_index_name) != 0)
		{
			RenameRelationInternal(indexoid, new_index_name, true, true);
			CommandCounterIncrement();
		}
	}

	list_free(indexoidlist);
	pfree(lower_newtable);
}


/*
 * Rename record in extended property as well when calling sp_rename.
 */
static void
rename_extended_property(ObjectType objtype, const char *var_schema_name,
						 const char *var_major_name,
						 const char *old_name, const char *new_name)
{
	int			db_id = get_cur_db_id();
	char		*db_name = get_cur_db_name();
	const char	*type;

	if (objtype == OBJECT_TABLE ||
		objtype == OBJECT_VIEW ||
		objtype == OBJECT_SEQUENCE ||
		objtype == OBJECT_PROCEDURE ||
		objtype == OBJECT_FUNCTION ||
		objtype == OBJECT_TYPE)
	{
		/*
		 * Use old_name as major_name in this routine.
		 * (refer to gen_sp_rename_subcmds)
		 */
		if (var_schema_name && old_name)
		{
			char *schema_name = get_physical_schema_name(db_name,
														 str_tolower(var_schema_name, strlen(var_schema_name), DEFAULT_COLLATION_OID));
			char *major_name = str_tolower(old_name, strlen(old_name), DEFAULT_COLLATION_OID);
			char *new_major_name = str_tolower(new_name, strlen(new_name), DEFAULT_COLLATION_OID);

			/* schema_name doesn't need to truncate again. */
			truncate_tsql_identifier(major_name);
			truncate_tsql_identifier(new_major_name);

			if (objtype == OBJECT_TABLE)
			{
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TABLE];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TABLE_COLUMN];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
			}
			else if (objtype == OBJECT_VIEW)
			{
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_VIEW];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
			}
			else if (objtype == OBJECT_SEQUENCE)
			{
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_SEQUENCE];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
			}
			else if (objtype == OBJECT_PROCEDURE)
			{
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_PROCEDURE];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
			}
			else if (objtype == OBJECT_FUNCTION)
			{
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_FUNCTION];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
			}
			else if (objtype == OBJECT_TYPE)
			{
				type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TYPE];
				update_extended_property(db_id, type, schema_name,
										 major_name, NULL,
										 Anum_bbf_extended_properties_major_name,
										 new_major_name);
			}
		}
	}
	else if (objtype == OBJECT_COLUMN)
	{
		if (var_schema_name && var_major_name && old_name)
		{
			char *schema_name = get_physical_schema_name(db_name,
														 str_tolower(var_schema_name, strlen(var_schema_name), DEFAULT_COLLATION_OID));
			char *major_name = str_tolower(var_major_name, strlen(var_major_name), DEFAULT_COLLATION_OID);
			char *minor_name = str_tolower(old_name, strlen(old_name), DEFAULT_COLLATION_OID);
			char *new_minor_name = str_tolower(new_name, strlen(new_name), DEFAULT_COLLATION_OID);

			/* schema_name doesn't need to truncate again. */
			truncate_tsql_identifier(major_name);
			truncate_tsql_identifier(minor_name);
			truncate_tsql_identifier(new_minor_name);

			type = ExtendedPropertyTypeNames[EXTENDED_PROPERTY_TABLE_COLUMN];
			update_extended_property(db_id, type, schema_name,
									 major_name, minor_name,
									 Anum_bbf_extended_properties_minor_name,
									 new_minor_name);
		}
	}
}

static List *
gen_sp_rename_subcmds(const char *objname, const char *newname, const char *schemaname, ObjectType objtype, const char *curr_relname)
{
	StringInfoData query;
	List	   *res;
	Node	   *stmt;
	RenameStmt *renamestmt;
	int old_dialect;

	initStringInfo(&query);
	switch (objtype)
	{
		case OBJECT_TABLE:
			appendStringInfo(&query, "ALTER TABLE dummy RENAME TO dummy; ");
			appendStringInfo(&query, "ALTER TABLE dummy SET (dummy = 'dummy'); ");
			break;
		case OBJECT_INDEX:
			appendStringInfo(&query, "ALTER INDEX dummy RENAME TO dummy; ");
			appendStringInfo(&query, "ALTER INDEX dummy SET (dummy = 'dummy'); ");
			break;
		case OBJECT_VIEW:
			appendStringInfo(&query, "ALTER VIEW dummy RENAME TO dummy; ");
			appendStringInfo(&query, "ALTER VIEW dummy SET (dummy = 'dummy'); ");
			break;
		case OBJECT_PROCEDURE:
			appendStringInfo(&query, "ALTER PROCEDURE dummy RENAME TO dummy; ");
			break;
		case OBJECT_FUNCTION:
			appendStringInfo(&query, "ALTER FUNCTION dummy RENAME TO dummy; ");
			break;
		case OBJECT_SEQUENCE:
			appendStringInfo(&query, "ALTER SEQUENCE dummy RENAME TO dummy; ");
			break;
		case OBJECT_TRIGGER:
			appendStringInfo(&query, "ALTER TRIGGER dummy ON dummy RENAME TO dummy; ");
			appendStringInfo(&query, "ALTER FUNCTION dummy RENAME TO dummy; ");
			break;
		case OBJECT_COLUMN:
			appendStringInfo(&query, "ALTER TABLE dummy RENAME COLUMN dummy TO dummy; ");
			appendStringInfo(&query, "ALTER TABLE dummy ALTER COLUMN dummy SET (dummy = 'dummy'); ");
			break;
		case OBJECT_TYPE:
			appendStringInfo(&query, "ALTER TYPE dummy RENAME TO dummy; ");
			break;
		default:
			ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Provided objtype is not supported for sp_rename")));
			break;
	}
	old_dialect = sql_dialect;
	sql_dialect = SQL_DIALECT_PG;
	/* this query must be run in PG dialect or we will get a syntax error due to different
	 * ALTER behavior between PG and TSQL
	 */
	res = raw_parser(query.data, RAW_PARSE_DEFAULT);
	sql_dialect = old_dialect;

	if ((objtype != OBJECT_TABLE) &&
		(objtype != OBJECT_INDEX) &&
		(objtype != OBJECT_VIEW) &&
		(objtype != OBJECT_COLUMN) &&
		(objtype != OBJECT_TRIGGER) &&
		(list_length(res) != 1))
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing", list_length(res))));

	stmt = parsetree_nth_stmt(res, 0);

	renamestmt = (RenameStmt *) stmt;
	if (!IsA(renamestmt, RenameStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a RenameStmt")));

	if ((objtype == OBJECT_TABLE) || (objtype == OBJECT_INDEX) ||
		(objtype == OBJECT_VIEW) || (objtype == OBJECT_SEQUENCE))
	{
		char *newobjname = downcase_truncate_identifier(newname, strlen(newname), false);

		renamestmt->renameType = objtype;
		renamestmt->relation->schemaname = str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID);

		if (objtype == OBJECT_INDEX)
		{
			char *lower_relname = downcase_truncate_identifier(curr_relname, strlen(curr_relname), false);

			newobjname = construct_unique_index_name(newobjname, lower_relname);
			renamestmt->subname = NULL;
			renamestmt->newname = newobjname;
			renamestmt->relation->relname = construct_unique_index_name(downcase_truncate_identifier(objname, strlen(objname), false), lower_relname);
		}
		else
		{
			renamestmt->subname = downcase_truncate_identifier(objname, strlen(objname), false);
			renamestmt->newname = downcase_truncate_identifier(newobjname, strlen(newobjname), false);
			renamestmt->relation->relname = downcase_truncate_identifier(objname, strlen(objname), false);
		}

		if (objtype == OBJECT_TABLE || objtype == OBJECT_INDEX ||
			objtype == OBJECT_VIEW)
		{
			AlterTableStmt *altertablestmt;
			AlterTableCmd *cmd;
			ListCell *lc = NULL;

			rewrite_object_refs(stmt);
			/* extra query nodes for modifying reloption */
			stmt = parsetree_nth_stmt(res, 1);
			altertablestmt = (AlterTableStmt *) stmt;
			if (!IsA(altertablestmt, AlterTableStmt))
				ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a AlterTableStmt")));

			altertablestmt->relation->schemaname = str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID);
			altertablestmt->relation->relname = downcase_truncate_identifier(newobjname, strlen(newobjname), false);
			/* get data of the first node */
			lc = list_head(altertablestmt->cmds);
			cmd = (AlterTableCmd *) lfirst(lc);
			cmd->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_ORIGINAL_TABLE_NAME), (Node *) makeString(pstrdup(newname)), -1));
		}
	}
	else if ((objtype == OBJECT_PROCEDURE) || (objtype == OBJECT_FUNCTION))
	{
		ObjectWithArgs *objwargs = (ObjectWithArgs *) renamestmt->object;

		renamestmt->renameType = objtype;
		objwargs->objname = list_make2(makeString(pstrdup(str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID))), 
											makeString(downcase_truncate_identifier(objname, strlen(objname), false)));
		orig_proc_funcname = pstrdup(newname);
		renamestmt->subname = downcase_truncate_identifier(objname, strlen(objname), false);
		renamestmt->newname = downcase_truncate_identifier(newname, strlen(newname), false);
	}
	else if ((objtype == OBJECT_TRIGGER))
	{
		ObjectWithArgs *objwargs;
		orig_proc_funcname = pstrdup(newname);
		renamestmt->renameType = objtype;
		renamestmt->relation->schemaname = pstrdup(str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID));
		renamestmt->relation->relname = downcase_truncate_identifier(curr_relname, strlen(curr_relname), false);
		renamestmt->subname = downcase_truncate_identifier(objname, strlen(objname), false);
		renamestmt->newname = downcase_truncate_identifier(newname, strlen(newname), false);
		rewrite_object_refs(stmt);

		// extra query nodes for ALTER FUNCTION
		stmt = parsetree_nth_stmt(res, 1);
		renamestmt = (RenameStmt *) stmt;
		if (!IsA(renamestmt, RenameStmt))
			ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a RenameStmt")));
		objwargs = (ObjectWithArgs *) renamestmt->object;
		renamestmt->renameType = OBJECT_FUNCTION;
		objwargs->objname = list_make2(makeString(pstrdup(str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID))), 
											makeString(downcase_truncate_identifier(objname, strlen(objname), false)));
		renamestmt->subname = downcase_truncate_identifier(objname, strlen(objname), false);
		renamestmt->newname = downcase_truncate_identifier(newname, strlen(newname), false);
	}
	else if (objtype == OBJECT_TYPE)
	{
		renamestmt->renameType = objtype;
		renamestmt->object = (Node *)list_make2(makeString(pstrdup(str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID))), 
													makeString(downcase_truncate_identifier(objname, strlen(objname), false)));
		renamestmt->subname = downcase_truncate_identifier(objname, strlen(objname), false);
		renamestmt->newname = downcase_truncate_identifier(newname, strlen(newname), false);
	}
	else
	{
		/* COLUMN */
		AlterTableStmt *altertablestmt;
		AlterTableCmd *cmd;
		ListCell *lc = NULL;

		renamestmt->renameType = objtype;
		renamestmt->relationType = OBJECT_TABLE;
		renamestmt->subname = downcase_truncate_identifier(objname, strlen(objname), false);
		renamestmt->newname = downcase_truncate_identifier(newname, strlen(newname), false);
		renamestmt->relation->schemaname = pstrdup(str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID));
		renamestmt->relation->relname = downcase_truncate_identifier(curr_relname, strlen(curr_relname), false);
		rewrite_object_refs(stmt);

		/* extra query nodes for modifying attoption column */
		stmt = parsetree_nth_stmt(res, 1);
		altertablestmt = (AlterTableStmt *) stmt;
		if (!IsA(altertablestmt, AlterTableStmt))
			ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a AlterTableStmt")));

		altertablestmt->relation->schemaname = pstrdup(str_tolower(schemaname, strlen(schemaname), DEFAULT_COLLATION_OID));
		altertablestmt->relation->relname = downcase_truncate_identifier(curr_relname, strlen(curr_relname), false);
		altertablestmt->objtype = OBJECT_TABLE;
		/* get data of the first node */
		lc = list_head(altertablestmt->cmds);
		cmd = (AlterTableCmd *) lfirst(lc);
		cmd->subtype = AT_SetOptions;
		cmd->name = downcase_truncate_identifier(newname, strlen(newname), false);
		cmd->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_ORIGINAL_NAME), (Node *) makeString(pstrdup(newname)), -1)); //column->location));
	}
	/* name mapping */
	rewrite_object_refs(stmt);

	return res;
}

Datum
sp_enum_oledb_providers_internal(PG_FUNCTION_ARGS)
{
	/* SPI call input */
	StringInfoData	buf;

	const char*	provider_name = "tds_fdw";

	if(!role_is_sa(GetSessionUserId()))
		ereport(ERROR, (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
						errmsg("Only members of the sysadmin role can execute this stored procedure.")));

	if(GetForeignDataWrapperByName(provider_name, true) == NULL){
		PG_RETURN_VOID();
	}
	
	initStringInfo(&buf);
	appendStringInfo(&buf, "SELECT "
							"CAST('%s' AS sys.nvarchar(255)) AS \"Provider Name\", "
							"CAST('{' || uuid_in(md5(subquery.provider_desc::text)::cstring) || '}' AS sys.nvarchar(255)) AS \"Parse Name\", "
							"CAST(subquery.provider_desc AS sys.nvarchar(255)) AS \"Provider Description\" "
						"FROM ("
							"SELECT "
							"extversion, 'A PostgreSQL foreign data wrapper to connect to TDS databases ' || extversion AS provider_desc "
							"FROM pg_catalog.pg_extension "
							"WHERE extname = '%s'"
						") subquery;"
			, str_toupper(provider_name, strlen(provider_name), C_COLLATION_OID), provider_name);

	{
		MemoryContext	savedPortalCxt;
		SPIPlanPtr	plan;
		Portal		portal;
		DestReceiver	*receiver;

		int		rc;

		savedPortalCxt = PortalContext;

		if (PortalContext == NULL)
			PortalContext = MessageContext;

		if ((rc = SPI_connect()) != SPI_OK_CONNECT)
			elog(ERROR, "SPI_connect failed: %s", SPI_result_code_string(rc));
		PortalContext = savedPortalCxt;

		if ((plan = SPI_prepare(buf.data, 0, NULL)) == NULL)
			elog(ERROR, "SPI_prepare(\"%s\") failed", buf.data);

		if ((portal = SPI_cursor_open(NULL, plan, NULL, NULL, true)) == NULL)
			elog(ERROR, "SPI_cursor_open(\"%s\") failed", buf.data);

		pfree(buf.data);

		receiver = CreateDestReceiver(DestRemote);
		SetRemoteDestReceiverParams(receiver, portal);

		/* fetch the result and return the result-set */
		PortalRun(portal, FETCH_ALL, true, receiver, receiver, NULL);

		receiver->rDestroy(receiver);

		SPI_cursor_close(portal);

		if ((rc = SPI_finish()) != SPI_OK_FINISH)
			elog(ERROR, "SPI_finish failed: %s", SPI_result_code_string(rc));
	}

	PG_RETURN_VOID();
}

Datum
sp_reset_connection_internal(PG_FUNCTION_ARGS)
{
	if (*pltsql_protocol_plugin_ptr) 
	{
		(*pltsql_protocol_plugin_ptr)->set_reset_tds_connection_flag();
	}

	PG_RETURN_VOID();
}

/*
 * get_next_xml_handle_counter - Allocates unique XML handle counters using circular allocation strategy.
 * 
 * This function manages XML document handles by tracking them in a bitmap set.
 * It increments the current handle counter and verifies its availability through two checks:
 * 1. If the handle is not in the active set, it's considered valid
 * 2. If the handle is in the active set but has no corresponding entry in the table,
 *    it's considered valid (handles stale bitmap entries)
 * 
 * This approach ensures we don't leak handles and can recover from situations where
 * the bitmap contains handles that no longer have corresponding table entries.
 *
 * Returns: Next available XML handle counter (integer)
 * Errors: Throws error when all possible handle counters are in use
 */
int 
get_next_xml_handle_counter()
{
	int           old_handle_counter = current_xml_handle_counter;
	bool          handle_valid = false;

	while (!handle_valid)
	{
		++current_xml_handle_counter;

		if (current_xml_handle_counter == XML_HANDLE_COUNTER_INVALID)
		{
			current_xml_handle_counter = XML_HANDLE_COUNTER_START + 1;
		}

		if (unlikely(current_xml_handle_counter == old_handle_counter))
		{
			ereport(ERROR,
				   (errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					errmsg("Out of XML Handles")));
		}

		/* Check if the handle is in the active set and table exists */
		if (xml_handle_temp_table_name != NULL && bms_is_member(current_xml_handle_counter, active_xml_handles_counter))
		{
			/* Handle is in active set, check if it actually exists in the table */
			int                    document_id = 2 * current_xml_handle_counter - 1;
			Relation               relation = NULL;
			ScanKeyData            skey[1];
			SysScanDesc            scan;
			HeapTuple              tuple;
			bool                   entry_exists = false;
			EphemeralNamedRelation enr = NULL;
			
			enr = get_ENR(currentQueryEnv, xml_handle_temp_table_name, true);
			if (enr)
			{
				relation = relation_open(enr->md.reliddesc, AccessShareLock);
			
				/* Set up scan key to look for this document_id */
				ScanKeyInit(&skey[0],
							1,
							BTEqualStrategyNumber, F_INT4EQ,
							Int32GetDatum(document_id));
				
				/* Scan the table for this document_id */
				scan = systable_beginscan(relation, InvalidOid, false, NULL, 1, skey);
				tuple = systable_getnext(scan);
				
				/* If we find a tuple, the entry exists */
				if (HeapTupleIsValid(tuple))
				{
					entry_exists = true;
				}

				systable_endscan(scan);
				relation_close(relation, AccessShareLock);
			}
			/* If no entry exists in the table, we can use this handle */
			if (!entry_exists)
			{
				handle_valid = true;
			}
			/* Otherwise, continue to the next potential handle */
		}
		else
		{
			/* Handle is not in active set or table doesn't exist, we can use it */
			handle_valid = true;
		}
	}

	return current_xml_handle_counter;
}

/* Define column definitions for #xml_handle_temp_table
 The table has the following structure:
 *
 * - document_id: A unique identifier for the XML document (INT, NOT NULL)
 * - namespace_id: An identifier for the namespace, if present (INT)
 * - doc_size: The size of the XML document in bytes (BIGINT)
 * - ns_size: The size of the namespace in bytes (BIGINT)
 * - is_namespace_null: Flag indicating if namespace is NULL (BOOLEAN)
 * - xml_data: The actual XML document content (XML)
 * - ns_data: The namespace content, if any (XML)
 */
static List *
create_xml_handle_columns(void)
{
	List      *columns = NIL;
	ColumnDef *docIdCol;
	
	/* Create column definitions */
	docIdCol = makeColumnDef("document_id", INT4OID, -1, InvalidOid);
	docIdCol->is_not_null = true;
	columns = lappend(columns, docIdCol);
	columns = lappend(columns, makeColumnDef("namespace_id", INT4OID, -1, InvalidOid));
	columns = lappend(columns, makeColumnDef("doc_size", INT8OID, -1, InvalidOid));
	columns = lappend(columns, makeColumnDef("ns_size", INT8OID, -1, InvalidOid));
	columns = lappend(columns, makeColumnDef("is_namespace_null", BOOLOID, -1, InvalidOid));
	columns = lappend(columns, makeColumnDef("xml_data", XMLOID, -1, InvalidOid));
	columns = lappend(columns, makeColumnDef("ns_data", XMLOID, -1, InvalidOid));
	
	return columns;
}

/*
 * generate_unique_table_name - Creates a unique table name using MD5 hash
 *
 * This function generates a unique table name by creating an MD5 hash of
 * a base name combined with a random number. This ensures that each session
 * gets a unique temp table name, avoiding conflicts when multiple sessions are
 * creating these tables simultaneously.
 *
 * Parameters:
 *   base_name - The base name to use for the table
 *
 * Returns:
 *   A unique table name with the base name and an MD5 hash suffix
 */
static char *
generate_unique_table_name(const char *base_name)
{
	char          md5[MD5_HASH_LEN + 1];
	const char   *errstr = NULL;
	bool          success;
	
	/* Generate a unique input string for the MD5 hash */
	char *random_input = psprintf("%s%d", base_name, rand());
	
	/* Generate MD5 hash */
	success = pg_md5_hash(random_input, strlen(random_input), md5, &errstr);
	
	if (unlikely(!success))
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("could not compute MD5 hash for XML handle table name generation: %s", errstr ? errstr : "unknown error"),
				 errdetail("Failed to generate unique table name for base name \"%s\"", base_name)));

	/* Create and return table name with prefix and MD5 hash */
	return psprintf("%s_%s", base_name, md5);
}

/*
 * create_xml_handle_temp_table:
 *     Creates a temporary table to store XML document handles and their associated data.
 *
 * This function creates a temporary table with a unique name generated using an MD5 hash
 * that persists for the duration of the session. The table stores XML documents and their 
 * associated namespace information for use with the sp_xml_preparedocument and 
 * sp_xml_removedocument procedures. 
 * 
 * The unique table name helps avoid conflicts when multiple sessions are creating these
 * tables simultaneously. The table name follows the pattern "#xml_handle_temp_table_[MD5 hash]".
 * 
 * The function temporarily elevates privileges to "bbf_role_admin" to ensure it has
 * the necessary permissions to create the table. It also sets the SQL dialect
 * to TSQL to ensure proper table creation semantics.
 */
void 
create_xml_handle_temp_table()  
{
	CreateStmt         *stmt = makeNode(CreateStmt);
	RangeVar           *relation;
	Oid                 save_userid;
	int                 save_sec_context;
	int                 saved_dialect = sql_dialect;
	ObjectAddress       address;
	QueryEnvironment   *saved_queryEnv = currentQueryEnv;
	MemoryContext       oldContext;
	char               *table_name;

	/* Generate a unique table name */
	table_name = generate_unique_table_name("#xml_handle_temp_table");
	relation = makeRangeVar(NULL, table_name, -1);

	/* Switch to the top-level query environment */
	currentQueryEnv = topLevelQueryEnv;

	/* This makes it temporary table */
	relation->relpersistence = RELPERSISTENCE_TEMP;

	/* Set up the CreateStmt */
	stmt->relation = relation;
	stmt->tableElts = create_xml_handle_columns();
	stmt->constraints = NIL;
	stmt->inhRelations = NIL; 
	stmt->partspec = NULL;
	stmt->ofTypename = NULL;
	stmt->oncommit = ONCOMMIT_PRESERVE_ROWS;
	stmt->tablespacename = NULL;
	stmt->if_not_exists = false; 
	stmt->options = NIL;
	stmt->accessMethod = NULL;

	GetUserIdAndSecContext(&save_userid, &save_sec_context);

	PG_TRY();
	{
		sql_dialect = SQL_DIALECT_TSQL;
		/* Create the relation (table) with the specified attributes &
		 * Set current user to bbf_role_admin for create permissions
		*/
		address = DefineRelation(stmt, RELKIND_RELATION, get_bbf_role_admin_oid(), NULL, NULL);

		/* 
		* Create a TOAST table for the relation if needed.
		* TOAST tables store large values that don't fit in the main table pages.
		* This is important for XML data which can be large.
		* The second parameter (0) means no special options for the TOAST table.
		*/
		NewRelationCreateToastTable(address.objectId, (Datum)0);
		
		/* Store the table name in TopMemoryContext so it persists across transactions */
		oldContext = MemoryContextSwitchTo(TopMemoryContext);
		xml_handle_temp_table_name = pstrdup(table_name);
		MemoryContextSwitchTo(oldContext);
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
		sql_dialect = saved_dialect;
		/* Restore the original query environment */
		currentQueryEnv = saved_queryEnv;
	}
	PG_END_TRY();

	current_xml_handle_counter = XML_HANDLE_COUNTER_START;
}

/*
 * insert_xml_handle_entry - Stores XML document data in the temporary handle table.
 *
 * This function inserts a new XML document and its optional namespace data into
 * the XML handle temporary table. 
 * 
 * Returns:
 *   The document_id that can be used to reference this XML document
 *
 * Errors:
 *   Throws error if the temporary table cannot be created or accessed
 */
int 
insert_xml_handle_entry(xmltype *xml_data, xmltype *ns_data, int xml_data_length, int ns_data_length)
{
	int                     handle_counter;
	int                     document_id;
	int                     namespace_id = 0;
	bool                    is_namespace_null = true;
	Relation                relation;
	Datum                   values[7];
	int                     saved_dialect = sql_dialect;
	HeapTuple               tuple;
	bool                    nulls[7] = {false, true, false, true, true, false, true};
	bool                    table_exists = false;
	EphemeralNamedRelation  enr = NULL;
	MemoryContext           oldContext = NULL;

	/* Check if the table exists using ENR lookup */
	if (xml_handle_temp_table_name != NULL)
	{
		enr = get_ENR(currentQueryEnv, xml_handle_temp_table_name, true);
		if (enr)
		{
			relation = relation_open(enr->md.reliddesc, RowExclusiveLock);
			table_exists = true;
		}
	}

	if (!table_exists)
	{
		/* Table doesn't exist or was dropped, create it */
		create_xml_handle_temp_table();

		/* Look up the newly created table */
		if (xml_handle_temp_table_name != NULL)
		{
			enr = get_ENR(currentQueryEnv, xml_handle_temp_table_name, true);
			if (enr)
			{
				relation = relation_open(enr->md.reliddesc, RowExclusiveLock);
				table_exists = true;
			}
		}
		
		if (!table_exists)
			ereport(ERROR,
				   (errcode(ERRCODE_UNDEFINED_TABLE),
					errmsg("Failed to create XML handle temporary table")));
	}
	
	/* get the next handle */
	handle_counter = get_next_xml_handle_counter();

	/* document_id is always odd and unique */
	document_id = 2 * handle_counter - 1;
	
	if (ns_data_length > 0)
	{
		/* namespace_id is always even and unique if namespace is present */
		namespace_id = 2 * handle_counter;
		is_namespace_null = false;
		nulls[1] = false;
		nulls[3] = false;
		nulls[4] = false;
		nulls[6] = false;
	}
	
	/* Set up the values for insertion */
	values[0] = Int32GetDatum(document_id);
	values[1] = Int32GetDatum(namespace_id);
	values[2] = Int32GetDatum(xml_data_length);
	values[3] = Int32GetDatum(ns_data_length);
	values[4] = BoolGetDatum(is_namespace_null);
	nulls[4] = false;
	
	if (xml_data == NULL)
	{
		nulls[5] = true;
		values[5] = (Datum)0;
	}
	else
	{
		values[5] = PointerGetDatum(xml_data);
	}
	
	/* For namespace data */
	if (!nulls[6])
	{
		values[6] = PointerGetDatum(ns_data);
	}
	else
	{
		values[6] = (Datum)0;
	}
	tuple = heap_form_tuple(RelationGetDescr(relation), values, nulls);

	sql_dialect = SQL_DIALECT_TSQL;
	
	PG_TRY();
	{
		/* Insert the entries into the table */
		simple_heap_insert(relation, tuple);
		CommandCounterIncrement();

		/*
		* Switch to TopMemoryContext to ensure the bitmap set persists across transactions.
		* This prevents the bitmap set from being freed when the current memory context
		* is reset, which would cause the handles to be lost and potentially reused.
		*/
		oldContext = MemoryContextSwitchTo(TopMemoryContext);
		active_xml_handles_counter = bms_add_member(active_xml_handles_counter, handle_counter);
		MemoryContextSwitchTo(oldContext);
	}
	PG_FINALLY();
	{
		sql_dialect = saved_dialect;
	}
	PG_END_TRY();
		
	heap_freetuple(tuple);
	
	relation_close(relation, RowExclusiveLock);
	
	return document_id;
}

/*
 * delete_xml_handle_entry - Removes an XML document from the xml handle temp table.
 *
 * This function deletes an XML document entry from the temporary handle table
 * based on its document_id. It also releases the associated handle by removing
 * it from the active_xml_handles bitmap set, making the handle available for
 * reuse. This is typically called by sp_xml_removedocument to clean up XML
 * documents when they are no longer needed.
 */
void 
delete_xml_handle_entry(int document_id)
{
	Relation               relation;
	ScanKeyData            skey[1];
	SysScanDesc            scan;
	HeapTuple              tuple;
	bool                   found = false;
	int                    curr_handle_counter;
	int                    saved_dialect = sql_dialect;
	MemoryContext          oldContext = NULL;
	bool                   table_exists = false;
	EphemeralNamedRelation enr = NULL;
	
	/* Check for negative & zero document ID */
	if (document_id < 0)
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("Could not find prepared statement with handle %d.", document_id)));
	}

	if (document_id == 0)
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("sp_xml_removedocument: The value supplied for parameter number 1 is invalid.")));
	}

	/* Calculate the handle counter */
	curr_handle_counter = (document_id + 1) / 2;

	/* Check if the handle is still active */
	if (!bms_is_member(curr_handle_counter, active_xml_handles_counter))
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("Could not find prepared statement with handle %d.", document_id)));
	}

	/* Check if the table exists using ENR lookup by name */
	if (xml_handle_temp_table_name != NULL)
	{
		enr = get_ENR(currentQueryEnv, xml_handle_temp_table_name, true);
		if (enr)
		{
			relation = relation_open(enr->md.reliddesc, RowExclusiveLock);
			table_exists = true;
		}
	}

	if (!table_exists)
	{
		/* Table doesn't exist, so the handle definitely doesn't exist */
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("Could not find prepared statement with handle %d.", document_id)));
	}

	ScanKeyInit(&skey[0],
				1,
				BTEqualStrategyNumber, F_INT4EQ,
				Int32GetDatum(document_id));
	

	scan = systable_beginscan(relation, InvalidOid, false, NULL, 1, skey);
	tuple = systable_getnext(scan);
	
	/* Find and delete the tuple */
	if (HeapTupleIsValid(tuple))
	{
		sql_dialect = SQL_DIALECT_TSQL;
		 
		PG_TRY();
		{
			simple_heap_delete(relation, &tuple->t_self);
			CommandCounterIncrement();
			oldContext = MemoryContextSwitchTo(TopMemoryContext);
			active_xml_handles_counter = bms_del_member(active_xml_handles_counter, curr_handle_counter);
			MemoryContextSwitchTo(oldContext);
		}
		PG_FINALLY();
		{
			sql_dialect = saved_dialect;
		}
		PG_END_TRY();
		
		found = true;
	}
	
	systable_endscan(scan);
	relation_close(relation, RowExclusiveLock);
	
	/* If we didn't find the handle or couldn't delete it, throw an error */
	if (!found)
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("Could not find prepared statement with handle %d.", document_id)));
	}
}

/*
 * reset_cached_xml_handle:
 *        Cleans up all the stale states and resets the xml handles.
 *        This function should be called when a connection is reset or terminated.
 */
void
reset_cached_xml_handle()
{
	/* Reset active handles bitmap */
	bms_free(active_xml_handles_counter);
	active_xml_handles_counter = NULL;

	/* Reset xml handles */
	current_xml_handle_counter = XML_HANDLE_COUNTER_INVALID;

	/* Reset the table name */
	xml_handle_temp_table_name = NULL;

	/* Reset the query environment */
	pltsql_remove_current_query_env();
}

Datum
sp_xml_preparedocument(PG_FUNCTION_ARGS)
{
	char            *xml_text = PG_ARGISNULL(1) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(1));
	char            *xpath_namespaces = PG_ARGISNULL(2) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(2));
	bool             is_xml_text_well_formed;
	bool             is_xpath_namespaces_well_formed;
	xmltype         *xml_data;
	xmltype         *ns_data;
	int              document_id;
	int              xml_data_length = xml_text == NULL ? 0 : strlen(xml_text);
	int              ns_data_length  = xpath_namespaces == NULL ? 0 : strlen(xpath_namespaces);

	HeapTuple        tuple;
	HeapTupleHeader  result;
	TupleDesc        tupdesc;
	bool             isnull = false;
	Datum            values[1];

	/* Validating the given xml text string & Handle NULL case */
	if (xml_data_length == 0)
	{
		xml_data = NULL;
	}
	else
	{
		is_xml_text_well_formed = DatumGetBool(DirectFunctionCall1(xml_is_well_formed_document, PG_GETARG_DATUM(1)));
	
		if (is_xml_text_well_formed)
		{
			xml_data = (xmltype *) PG_GETARG_DATUM(1);
		}
		else
		{
			ereport(ERROR, 
				   (errcode(ERRCODE_INVALID_XML_DOCUMENT),
					errmsg("The XML input is not well-formed.")));
		}
	}
	
	/* Validating the given namespaces & Handle NULL case */
	if (ns_data_length == 0) 
	{
		ns_data = NULL;
	}
	else
	{
		is_xpath_namespaces_well_formed = DatumGetBool(DirectFunctionCall1(xml_is_well_formed_document, PG_GETARG_DATUM(2)));
	
		if (is_xpath_namespaces_well_formed)
		{
			ns_data = (xmltype *) PG_GETARG_DATUM(2);
		}
		else
		{
			ereport(ERROR, 
					(errcode(ERRCODE_INVALID_XML_DOCUMENT),
					 errmsg("The XPath namespace declarations are not well-formed.")));
		}
	}
	
	/* Insert the entries into temporary table and return the document_id */
	document_id = insert_xml_handle_entry(xml_data, ns_data, xml_data_length, ns_data_length);
	 
	/* Return back the handle */
	tupdesc = CreateTemplateTupleDesc(1);
	TupleDescInitEntry(tupdesc, (AttrNumber) 1, "document_id", INT4OID, -1, 0);
	tupdesc = BlessTupleDesc(tupdesc);
	values[0] = Int32GetDatum(document_id);
	tuple = heap_form_tuple(tupdesc, values, &isnull);

	result = (HeapTupleHeader) palloc(tuple->t_len);
	memcpy(result, tuple->t_data, tuple->t_len);

	heap_freetuple(tuple);
	ReleaseTupleDesc(tupdesc);

	PG_RETURN_HEAPTUPLEHEADER(result);
}

Datum
sp_xml_removedocument(PG_FUNCTION_ARGS)
{
	int doc_handle;
	
	/* Check if document handle argument is NULL */
	if (PG_ARGISNULL(0))
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("sp_xml_removedocument: The value supplied for parameter number 1 is invalid.")));
	}

	/* Get the document handle */
	doc_handle = PG_GETARG_INT32(0);

	/* Remove the entry from the temporary table */
	delete_xml_handle_entry(doc_handle);

	PG_RETURN_VOID();
}

/*
 * Function to retrieve XML document and namespace from temporary table using document ID
 */
void
get_xml_data_and_namespace_data(int document_id, xmltype **xml_data, xmltype **ns_data)
{
	EphemeralNamedRelation		enr = NULL;
	Relation               		relation;
	ScanKeyData            		skey[1];
	TableScanDesc      		    scan;
	HeapTuple              		tuple;
	Datum                  		datum;
	bool                   		isnull;
	bool              	        table_exists = false;

	/* Unlikely, Just a sanity check */
	if (xml_data == NULL && ns_data == NULL)
		return;

	/*
	 * Initialise xml_data and ns_data to NULL.
	 */
	if (xml_data)
		*xml_data = NULL;
	if (ns_data)
		*ns_data = NULL;

	/* 
	 * Check if the xml_handle_temp_table exists using ENR lookup,
	 * if found get its relation descriptor.
	 */
	if (xml_handle_temp_table_name != NULL)
	{
		enr = get_ENR(currentQueryEnv, xml_handle_temp_table_name, true);
		if (enr)
		{
			relation = relation_open(enr->md.reliddesc, AccessShareLock);
			table_exists = true;
		}
	}

	if (!table_exists)
	{
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("Could not find prepared statement with handle %d.", document_id)));
	}

	/*
	 * Fetch xml data and namespace data from xml_handle_temp_table, for given document id.
	 */
	ScanKeyInit(&skey[0],
				Anum_xml_handle_temp_table_document_id,
				BTEqualStrategyNumber, F_INT4EQ,
				Int32GetDatum(document_id));
	
	scan = table_beginscan_catalog(relation, 1, skey);
	tuple = heap_getnext(scan, ForwardScanDirection);
	
	if (HeapTupleIsValid(tuple))
	{
		/* Get the XML document */
		if (xml_data)
		{
			isnull = true;
			datum = heap_getattr(tuple, Anum_xml_handle_temp_table_xml_data, RelationGetDescr(relation), &isnull);
			
			if (!isnull)
				/*
				 * Copy: an inline datum points into the scan's buffer page,
				 * which is released by table_endscan() below.
				 */
				*xml_data = (xmltype *) PG_DETOAST_DATUM_COPY(datum);
			else
				*xml_data = NULL;
		}
		
		/* Get the namespaces */
		if (ns_data)
		{
			isnull = true;
			datum = heap_getattr(tuple, Anum_xml_handle_temp_table_ns_data, RelationGetDescr(relation), &isnull);
			
			if (!isnull)
				/* Same buffer-page lifetime issue as xml_data above. */
				*ns_data = (xmltype *) PG_DETOAST_DATUM_COPY(datum);
			else
				*ns_data = NULL;
		}
	}
	else
	{
		table_endscan(scan);
		relation_close(relation, AccessShareLock);

		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("Could not find prepared statement with handle %d.", document_id)));
	}

	table_endscan(scan);
	relation_close(relation, AccessShareLock);
}

/*
 * Function to retrieve XML document using document ID
 */
Datum
tsql_openxml_get_xmldoc(PG_FUNCTION_ARGS)
{
	int32                 document_id = PG_GETARG_INT32(0);
	xmltype              *xmldata = NULL;

	get_xml_data_and_namespace_data(document_id, &xmldata, NULL);
	
	/* If we found the document, return it */
	if (xmldata)
		PG_RETURN_XML_P(xmldata);
	
	PG_RETURN_NULL();
}

/*
 * tsql_openxml_get_colpattern - Generate XPath expressions for OPENXML columns
 *
 * This function generates the appropriate XPath expression for a column based on
 * the OPENXML flag value. The flag determines whether to access XML data as
 * attributes, elements, or either.
 *   flag - Controls the XPath pattern generation:
 *   0,1: Use attribute access (@colname)
 *   2: Use element access (colname)
 *   3: Try both element and attribute (colname|@colname)
 */
Datum
tsql_openxml_get_colpattern(PG_FUNCTION_ARGS)
{
	char *xpath_expr;
	int flag = PG_GETARG_INT32(1);
	char *colname;

	/* Check if colname is NULL or empty */
    if (PG_ARGISNULL(0))
          ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("Column name cannot be NULL for OPENXML")));

    colname = text_to_cstring(PG_GETARG_TEXT_PP(0));
	if (strlen(colname) == 0)
	{
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("Column name cannot be empty for OPENXML")));
	}

	/* Check for negative flag values */
	if (flag < 0)
	{
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Invalid flag value %d for OPENXML", flag)));
	}

	/* Normalize the flag value to 0-3 */
	flag = flag % 4;
	
	switch (flag)
	{
		case 0:
		case 1:
			/* For flags 0 and 1, use @colname */
			xpath_expr = psprintf("@%s", colname);
			break;
		case 2:
			/* For flag 2, use colname */
			xpath_expr = pstrdup(colname);
			break;
		case 3:
			/* For flag 3, use colname|@colname */
			xpath_expr = psprintf("%s|@%s", colname, colname);
			break;
		default:
			/* Default to @colname for unknown flags */
			xpath_expr = psprintf("@%s", colname);
			break;
	}
	
	PG_RETURN_TEXT_P(cstring_to_text(xpath_expr));
}
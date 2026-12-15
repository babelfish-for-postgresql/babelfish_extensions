#include "postgres.h"
#include "varatt.h"

#include "access/htup_details.h"
#include "catalog/indexing.h"
#include "catalog/namespace.h"
#include "catalog/pg_namespace.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "catalog/pg_trigger.h"
#include "catalog/pg_constraint.h"
#include "funcapi.h"
#include "parser/parser.h"		/* only needed for GUC variables */
#include "parser/parse_type.h"
#include "mb/pg_wchar.h"
#include "miscadmin.h"
#include "nodes/makefuncs.h"
#include "pltsql.h"
#include "pltsql_permissions.h"
#include "storage/lock.h"
#include "utils/array.h"
#include "utils/builtins.h"
#include "utils/elog.h"
#include "utils/lsyscache.h"
#include "utils/syscache.h"
#include "utils/fmgroids.h"
#include "utils/catcache.h"
#include "utils/acl.h"
#include "access/table.h"
#include "access/genam.h"
#include "catalog.h"
#include "rewrite/rewriteHandler.h"
#include "hooks.h"
#include "guc.h"
#include "tcop/utility.h"

#include "multidb.h"
#include "session.h"
#include "rolecmds.h"
#include "parser/scansup.h"

common_utility_plugin *common_utility_plugin_ptr = NULL;

#define SYS_SCHEMA_NAME "sys"
#define INFORMATION_SCHEMA_TSQL_NAME "information_schema_tsql"

bool		suppress_string_truncation_error = false;

bool		pltsql_suppress_string_truncation_error(void);



bool
pltsql_createFunction(ParseState *pstate, PlannedStmt *pstmt, const char *queryString, ProcessUtilityContext context, 
                          ParamListInfo params);

extern bool restore_tsql_tabletype;
extern bool babelfish_dump_restore;
extern char *get_cur_db_name(void);
extern char *construct_unique_index_name(char *index_name, char *relation_name); 
extern char *get_physical_schema_name(char *db_name, const char *schema_name);
extern char *get_dbo_schema_name(const char *dbname);
PG_FUNCTION_INFO_V1(split_identifier_internal);
PG_FUNCTION_INFO_V1(babelfish_restore_itvf_column_names);

/* To cache oid of sys.varchar */
static Oid sys_varcharoid = InvalidOid;
static Oid sysadmin_oid = InvalidOid;
static Oid sys_nvarcharoid = InvalidOid;

/*
 * Following the rule for locktag fields of advisory locks:
 *	field1: MyDatabaseId ... ensures locks are local to each database
 *	field2: high-order half of an int8 key
 *	field3: low-order half of an int8 key
 *	field4: 1 or 2 are used in advisory lock funcs that user may call, so we use 3
 *	We also add a magic number to the key to avoid collision
 */
const uint64 PLTSQL_LOCKTAG_OFFSET = 0xABCDEF;
#define SET_LOCKTAG_INT16(tag, key16) \
	SET_LOCKTAG_ADVISORY(tag, \
						 MyDatabaseId, \
						 (uint32) ((((int64) key16) + PLTSQL_LOCKTAG_OFFSET) >> 32), \
						 (uint32) (((int64) key16) + PLTSQL_LOCKTAG_OFFSET), \
						 3)
/*
 * During an INSERT EXEC, T-SQL forbids the executed procedure from committing
 * or rolling back the implicit transaction that wraps the statement. Raise the
 * appropriate error when a COMMIT/ROLLBACK is attempted inside an INSERT EXEC.
 */
static void
error_if_xact_stmt_blocked_by_insert_exec(bool is_commit)
{
	if (!pltsql_insert_exec_active())
		return;

	if (is_commit)
	{
		if (NestedTranCount <= 1)
			ereport(ERROR,
					(errcode(ERRCODE_TRANSACTION_ROLLBACK),
					 errmsg("Cannot use the COMMIT statement within an INSERT-EXEC statement unless BEGIN TRANSACTION is used first.")));
	}
	else
		ereport(ERROR,
				(errcode(ERRCODE_TRANSACTION_ROLLBACK),
				 errmsg("Cannot use the ROLLBACK statement within an INSERT-EXEC statement.")));
}

/*
 * Transaction processing using tsql semantics
 */
void
PLTsqlProcessTransaction(Node *parsetree,
						 ParamListInfo params,
						 QueryCompletion *qc)
{
	char	   *txnName = NULL;
	TransactionStmt *stmt = (TransactionStmt *) parsetree;

	if (params != NULL && params->numParams > 0 && !params->params[0].isnull)
	{
		Oid			typOutput;
		bool		typIsVarlena;
		FmgrInfo	finfo;

		Assert(params->numParams == 1);
		getTypeOutputInfo(params->params[0].ptype, &typOutput, &typIsVarlena);
		fmgr_info(typOutput, &finfo);
		txnName = OutputFunctionCall(&finfo, params->params[0].value);
	}
	else
		txnName = stmt->savepoint_name;

	if (txnName != NULL && strlen(txnName) > TSQL_TXN_NAME_LIMIT / 2)
		ereport(ERROR,
				(errcode(ERRCODE_NAME_TOO_LONG),
				 errmsg("Transaction name length %zu above limit %u",
						strlen(txnName), TSQL_TXN_NAME_LIMIT / 2)));

	if (AbortCurTransaction)
	{
		if (stmt->kind == TRANS_STMT_BEGIN ||
			stmt->kind == TRANS_STMT_COMMIT ||
			stmt->kind == TRANS_STMT_SAVEPOINT)
			ereport(ERROR,
					(errcode(ERRCODE_TRANSACTION_ROLLBACK),
					 errmsg("The current transaction cannot be committed and cannot support operations that write to the log file. Roll back the transaction.")));
	}

	switch (stmt->kind)
	{
		case TRANS_STMT_BEGIN:
			{
				PLTsqlStartTransaction(txnName);
			}
			break;

		case TRANS_STMT_COMMIT:
			{
				error_if_xact_stmt_blocked_by_insert_exec(true);
				PLTsqlCommitTransaction(qc, stmt->chain);
			}
			break;

		case TRANS_STMT_ROLLBACK:
			{
				error_if_xact_stmt_blocked_by_insert_exec(false);
				PLTsqlRollbackTransaction(txnName, qc, stmt->chain);
			}
			break;

		case TRANS_STMT_SAVEPOINT:
			RequireTransactionBlock(true, "SAVEPOINT");
			DefineSavepoint(txnName);
			break;

		default:
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_TRANSACTION_INITIATION),
					 errmsg("Unsupported transaction command : %d", stmt->kind)));
			break;
	}
}


bool
pltsql_createFunction(ParseState *pstate, PlannedStmt *pstmt, const char *queryString, ProcessUtilityContext context, 
                          ParamListInfo params)
{
	Node	   *parsetree = pstmt->utilityStmt;
	CreateFunctionStmt *stmt = (CreateFunctionStmt *)parsetree;
	ListCell *option, *location_cell = NULL;
	DefElem    *language_item = NULL;
	char *language = NULL;
	ObjectAddress address;
	bool isCompleteQuery = (context != PROCESS_UTILITY_SUBCOMMAND);
	bool needCleanup;
	Node *tbltypStmt = NULL;
	Node *trigStmt = NULL;
	ObjectAddress tbltyp;
	int origname_location = -1;
	bool with_recompile = false;

	pstate->p_sourcetext = queryString;

	foreach(option, stmt->options)
	{
		DefElem *defel = (DefElem *)lfirst(option); 

		if (strcmp(defel->defname, "language") == 0)
		{
			if (language_item)
				ereport(ERROR,
						(errcode(ERRCODE_SYNTAX_ERROR),
						errmsg("conflicting or redundant options"),
						parser_errposition(pstate, defel->location)));
			language_item = defel;
		}
	}

	if (language_item)
		language = strVal(language_item->arg);

	if(!((language && !strcmp(language,"pltsql")) || sql_dialect == SQL_DIALECT_TSQL))
	{
		return false;
	}
	else
	{
		/* Do not check for duplicate function if REPLACE flag is set and during dump and restore. */
		if (!stmt->replace && !babelfish_dump_restore)
		{
			ObjectWithArgs *func = NULL;
			Oid func_oid = InvalidOid;
			char *schemaname = NULL;
			char *funcname = NULL;
			List *path_oids = NULL;
			char *cur_schema_name = NULL;

			func = makeNode(ObjectWithArgs);

			/* Get the schema name and function name. */
			DeconstructQualifiedName(stmt->funcname, &schemaname, &funcname);

			/* If schema name is not specified, use the current default schema */
			if (schemaname == NULL || !strlen(schemaname))
			{
				path_oids = fetch_search_path(false);
				if (path_oids != NIL)
				{
					cur_schema_name = get_namespace_name(linitial_oid(path_oids));
					if (unlikely(cur_schema_name == NULL))
					{
						ereport(ERROR, (errcode(ERRCODE_UNDEFINED_SCHEMA),
										errmsg("Current schema name could not be determined")));
					}
					func->objname = list_make2(makeString(cur_schema_name), makeString(funcname));
					list_free(path_oids);
				}
			} 
			else
				func->objname = stmt->funcname;

			func->args_unspecified = true;

			func_oid = LookupFuncWithArgs(OBJECT_ROUTINE, func, true);

			if (cur_schema_name)
				pfree(cur_schema_name);

			if (OidIsValid(func_oid))
			{
				/* Restrict duplicate procedure/function. */
				ereport(ERROR, (errcode(ERRCODE_DUPLICATE_FUNCTION),
								errmsg("Function '%s' already exists with the same name", funcname)));
			}
		}

		/* All event trigger calls are done only when isCompleteQuery is true */
		needCleanup = isCompleteQuery && EventTriggerBeginCompleteQuery();

		/* PG_TRY block is to ensure we call EventTriggerEndCompleteQuery */
		PG_TRY();
		{
			if (isCompleteQuery)
				EventTriggerDDLCommandStart(parsetree);

			foreach (option, stmt->options)
			{
				DefElem *defel = (DefElem *)lfirst(option);
				if (strcmp(defel->defname, "tbltypStmt") == 0)
				{
					/*
					* tbltypStmt is an implicit option in tsql dialect,
					* we use this mechanism to create tsql style
					* multi-statement table-valued function and its
					* return (table) type in one statement.
					*/
					tbltypStmt = defel->arg;
				}
				else if (strcmp(defel->defname, "trigStmt") == 0)
				{
					/*
					* trigStmt is an implicit option in tsql dialect,
					* we use this mechanism to create tsql style function
					* and trigger in one statement.
					*/
					trigStmt = defel->arg;
				}
				else if (strcmp(defel->defname, "location") == 0)
				{
					/*
					* location is an implicit option in tsql dialect,
					* we use this mechanism to store location of function
					* name so that we can extract original input function
					* name from queryString.
					*/
					origname_location = intVal((Node *)defel->arg);
					location_cell = option;
					pfree(defel);
				}
				else if (strcmp(defel->defname, "recompile") == 0)
				{
					/*
					 * CREATE PROCEDURE ... WITH RECOMPILE
					 * Record RECOMPILE in catalog
					 */
					with_recompile = true;
				}					
			}

			/* delete location cell if it exists as it is for internal use only */
			if (location_cell)
				stmt->options = list_delete_cell(stmt->options, location_cell);

			/*
			* For tbltypStmt, we need to first process the CreateStmt
			* to create the type that will be used as the function's
			* return type. Then, after the function is created, add a
			* dependency between the type and the function.
			*/
			if (tbltypStmt)
			{
				/* Handle tbltypStmt, which is a CreateStmt */
				PlannedStmt *wrapper;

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

			address = CreateFunction(pstate, stmt);

			/*
			 * Store function/procedure related metadata in babelfish catalog.
			 * This also records long (truncated) parameter names in
			 * sys.babelfish_identifier_mapping, so no separate storage loop is
			 * needed here (it covers both CREATE and ALTER via its callers).
			 */
			pltsql_store_func_default_positions(address, stmt->parameters, queryString, origname_location, with_recompile);

			if (tbltypStmt || restore_tsql_tabletype)
			{
				/*
				* Add internal dependency between the table type and
				* the function.
				*/
				tbltyp.classId = TypeRelationId;
				tbltyp.objectId = typenameTypeId(pstate,
												stmt->returnType);
				tbltyp.objectSubId = 0;
				recordDependencyOn(&tbltyp, &address, DEPENDENCY_INTERNAL);
			}

			/*
			* For trigStmt, we need to process the CreateTrigStmt after
			* the function is created, and record bidirectional
			* dependency so that Drop Trigger CASCADE will drop the
			* implicit trigger function.
			* Create trigger takes care of dependency addition.
			*/
			if (trigStmt)
			{
				(void)CreateTrigger((CreateTrigStmt *)trigStmt,
									pstate->p_sourcetext, InvalidOid, InvalidOid,
									InvalidOid, InvalidOid, address.objectId,
									InvalidOid, NULL, false, false);
			}

			/*
			* Remember the object so that ddl_command_end event triggers have
			* access to it.
			*/
			EventTriggerCollectSimpleCommand(address, InvalidObjectAddress,
											parsetree);

			if (isCompleteQuery)
			{
				EventTriggerSQLDrop(parsetree);
				EventTriggerDDLCommandEnd(parsetree);
			}
		}

		PG_FINALLY();
		{
			if (needCleanup)
				EventTriggerEndCompleteQuery();
		}
		PG_END_TRY();

		return true;
	}
}

/*
 * Helper function to setup default typmod for sys types/domains
 * when typmod isn't specified (that is, typmod = -1).
 * We only care to do this in TSQL dialect, this means sys.varchar
 * defaults to sys.varchar(1) only in TSQL dialect.
 *
 * is_cast indicates if it's a CAST/CONVERT statement, if it's true the default
 * length of string and binary type will be set to 30.
 *
 * is_procedure_or_func indicates if it's a procedure/function statement,
 * if it's true the default length of string and binary type will be set to 1
 * otherwise we will add VARHDRSZ to it.
 *
 * If typmod is TSQLMaxTypmod (-8000), it means MAX is used in the
 * length field of VARCHAR, NVARCHAR or VARBINARY. Set typmod to -1,
 * by default -1 the engine will treat it as unlimited length.
 *
 * Also, length should be restricted to 8000 for sys.varchar and sys.char datatypes.
 * And length should be restricted to 4000 for sys.varchar and sys.char datatypes
 */
void
pltsql_check_or_set_default_typmod_helper(TypeName *typeName, int32 *typmod, bool is_cast, bool is_procedure_or_func)
{
	Assert(sql_dialect == SQL_DIALECT_TSQL);

	/* Do nothing for  internally generated TypeName or %TYPE */
	if (typeName->names == NIL || typeName->pct_type)
	{
		return;
	}
	else
	{
		/* Normal reference to a type name */
		char	   *schemaname;
		char	   *typname;
		bool		is_sys_schema = false;

		/* deconstruct the name list */
		DeconstructQualifiedName(typeName->names, &schemaname, &typname);
		if (schemaname)
			is_sys_schema = strcmp("sys", schemaname) == 0;
		else
		{
			Oid			schema_oid;
			Oid			sys_oid = InvalidOid;

			/* Unqualified type name, search the search path */
			schema_oid = typenameGetSchemaOID(typname, true);
			if (!OidIsValid(sys_oid))
				sys_oid = get_namespace_oid("sys", true);
			is_sys_schema = sys_oid == schema_oid;
		}
		if (is_sys_schema)
		{
			int			max_allowed_varchar_length = 8000;
			int			max_allowed_nvarchar_length = 4000;

			/*
			 * sys types/domains without typmod specification, set the default
			 * accordingly
			 */
			if (*typmod == -1)
			{
				if (strcmp(typname, "varchar") == 0 ||
					strcmp(typname, "nvarchar") == 0 ||
					strcmp(typname, "nchar") == 0 ||
					strcmp(typname, "varbinary") == 0 ||
					strcmp(typname, "binary") == 0 ||
					strcmp(typname, "bpchar") == 0)
				{
					/* Default length is 30 in cast and convert statement */
					if (is_cast)

						/*
						 * atttypmod is the declared length of the type plus
						 * VARHDRSZ.
						 */
						*typmod = 30;
					else
						/* Default length is 1 in the general case */
						*typmod = 1;

					if (!is_procedure_or_func)
						*typmod += VARHDRSZ;
				}
				else if (strcmp(typname, "smalldatetime") == 0)
					*typmod = 0;
				else if (strcmp(typname, "decimal") == 0)
					*typmod = 1179652;	/* decimal(18,0) */
				else if (strcmp(typname, "money") == 0)
					*typmod = TSQL_MONEY_TYPMOD;
				else if (strcmp(typname, "smallmoney") == 0)
					*typmod = TSQL_SMALLMONEY_TYPMOD;
			}
			/* for sys.varchar/nvarchar/varbinary(MAX), set typmod back to -1 */
			else if (*typmod == TSQLMaxTypmod)
			{
				if (strcmp(typname, "varchar") == 0 ||
					strcmp(typname, "nvarchar") == 0 ||
					strcmp(typname, "varbinary") == 0)
					*typmod = -1;
				else
					ereport(ERROR,
							(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							 errmsg("Incorrect syntax near the keyword '%s'.", typname)));
			}
			else if (*typmod > (max_allowed_varchar_length + VARHDRSZ) && (strcmp(typname, "varchar") == 0 || strcmp(typname, "bpchar") == 0 || 
											strcmp(typname, "varbinary") == 0 || strcmp(typname, "binary") == 0))
			{
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("The size '%d' exceeds the maximum allowed (%d) for '%s' datatype.",
								*typmod - VARHDRSZ, max_allowed_varchar_length, typname)));
			}
			else if (*typmod > (max_allowed_nvarchar_length + VARHDRSZ) && (strcmp(typname, "nvarchar") == 0 || strcmp(typname, "nchar") == 0))
			{
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("The size '%d' exceeds the maximum allowed (%d) for '%s' datatype.",
								*typmod - VARHDRSZ, max_allowed_nvarchar_length, typname)));
			}
		}
	}
}

void
pltsql_check_or_set_default_typmod(TypeName *typeName, int32 *typmod, bool is_cast)
{
    pltsql_check_or_set_default_typmod_helper(typeName, typmod, is_cast, false);
}

/*
 * Declare variable API
 *
 * Given a variable's info, build its InlineCodeBlockArgs and FunctionCallInfo
 * Note that you still need to manually fill in the first two argumetns of fcinfo.
 * fcinfo->args[0] is the query string. fcinfo->args[1] is the
 * InlineCodeBlockAgs built here.
 *
 * Sample code for calling this function:
 *
 * InlineCodeBlock *codeblock = ...;
 * InlineCodeBlockArgs *args = ...;
 * LOCAL_FCINFO(fcinfo, FUNC_MAX_ARGS);
 * MemSet(fcinfo, ...);
 *
 * fcinfo->flinfo = ...;
 * fcinfo->args[0].value = PointerGetDatum(codeblock);
 * fcinfo->args[0].isnull = false;
 * fcinfo->nargs = 1;
 *
 * for (p in params)
 *	pltsql_declare_variable(..., &args, &fcinfo);
 *
 * fcinfo->args[1].value = PointerGetDatum(args);
 * fcinfo->args[1].isnull = false;
 * fcinfo->nargs++;
 */
void
pltsql_declare_variable(Oid type, int32 typmod, char *name, char mode, Datum value,
						bool isnull, int index, InlineCodeBlockArgs **args,
						FunctionCallInfo *fcinfo)
{
	/*
	 * In case of sp_execute, we don't need the following info.  Hence, skip
	 * filling InlineCodeBlockArgs if it's not provided.
	 */
	if (args)
	{
		(*args)->argtypes[index] = type;
		(*args)->argtypmods[index] = typmod;
		(*args)->argnames[index] = name;
		(*args)->argmodes[index] = mode;
	}

	if (isnull)
		(*fcinfo)->args[index + 2].value = (Datum) 0;
	else
		(*fcinfo)->args[index + 2].value = value;

	(*fcinfo)->args[index + 2].isnull = isnull;
	(*fcinfo)->nargs++;

	/* Safety check */
	if ((*fcinfo)->nargs - 2 > PREPARE_STMT_MAX_ARGS)
		ereport(ERROR, (errcode(ERRCODE_TOO_MANY_ARGUMENTS),
						errmsg("cannot pass more than %d arguments to a procedure",
							   PREPARE_STMT_MAX_ARGS)));
}

/*
 * Read out param API
 *
 * This function deconstruct the input composite Datum comp_value, and store the
 * info in values and nulls.
 */
void
pltsql_read_composite_out_param(Datum comp_value, Datum **values, bool **nulls)
{
	HeapTupleData tmptup;
	TupleDesc	tupdesc;
	HeapTupleHeader td;
	Oid			tupType;
	int32		tupTypmod;

	/* Get tuple body (note this could involve detoasting) */
	td = DatumGetHeapTupleHeader(comp_value);

	/* Build a temporary HeapTuple control structure */
	tmptup.t_len = HeapTupleHeaderGetDatumLength(td);
	ItemPointerSetInvalid(&(tmptup.t_self));
	tmptup.t_tableOid = InvalidOid;
	tmptup.t_data = td;

	/* Extract rowtype info and find a tupdesc */
	tupType = HeapTupleHeaderGetTypeId(td);
	tupTypmod = HeapTupleHeaderGetTypMod(td);
	tupdesc = lookup_rowtype_tupdesc(tupType, tupTypmod);


	if (tupdesc && HeapTupleIsValid(&tmptup))
	{
		int			td_natts = tupdesc->natts;

		*values = (Datum *) palloc(sizeof(Datum) * td_natts);
		*nulls = (bool *) palloc(sizeof(bool) * td_natts);

		heap_deform_tuple(&tmptup, tupdesc, *values, *nulls);
	}
	else
	{
		*values = NULL;
		*nulls = NULL;
	}
	ReleaseTupleDesc(tupdesc);
}

bool
pltsql_suppress_string_truncation_error()
{
	return suppress_string_truncation_error;
}

void
pltsql_read_procedure_info(StringInfo inout_str,
						   bool *is_proc,
						   Oid *typid,
						   Oid *typmod,
						   int *collation)
{
	Oid			func_oid = InvalidOid;
	Oid			atttypid;
	Oid			atttypmod;
	int			attcollation;
	bool		isStoredProcedure = true;
	HeapTuple	proctup = NULL;
	Form_pg_proc proc = NULL;
	List	   *parsetree;
	CallStmt   *cstmt;
	FuncCall   *funccall;
	FuncCandidateList clist;
	const char *str1 = "EXECUTE ";
	StringInfoData proc_stmt;

	/*
	 * Create a fake EXECUTE statement to get the function name
	 */
	initStringInfo(&proc_stmt);
	appendStringInfoString(&proc_stmt, str1);
	appendStringInfoString(&proc_stmt, inout_str->data);
	parsetree = raw_parser(proc_stmt.data, RAW_PARSE_DEFAULT);
	cstmt = (CallStmt *) ((RawStmt *) linitial(parsetree))->stmt;
	Assert(cstmt);

	if (enable_schema_mapping())
		rewrite_object_refs((Node *) cstmt);

	funccall = cstmt->funccall;

	/*
	 * Parse the name into components and see if it matches any pg_proc
	 * entries in the current search path.
	 */
	clist = FuncnameGetCandidates(funccall->funcname, -1, NIL, false, false, false, false);

	if (clist == NULL)
	{
		/*
		 * We don't store some system procedures in the catalog, ex:
		 * sp_executesql, sp_prepare etc.  We can add a check for them here.
		 * But, let's skip the check from here because when we're going to
		 * execute the procedure, if it doesn't exist or it's not a system
		 * procedure, then anywaay we're going to throw an error.
		 */
		isStoredProcedure = true;
	}
	else
	{
		if (clist->next != NULL)
			ereport(ERROR,
					(errcode(ERRCODE_AMBIGUOUS_FUNCTION),
					 errmsg("more than one function named \"%s\"",
							NameListToString(funccall->funcname))));

		func_oid = clist->oid;
		Assert(func_oid != InvalidOid);

		/* Look up the function */
		proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(func_oid));

		/* shouldn't happen, otherwise regprocin would've thrown error */
		if (!HeapTupleIsValid(proctup))
			elog(ERROR, "cache lookup failed for function %d", func_oid);

		proc = (Form_pg_proc) GETSTRUCT(proctup);

		isStoredProcedure = (proc->prokind == PROKIND_PROCEDURE);
	}

	if (isStoredProcedure)
	{
		/* a procedure always returns integer */
		atttypid = INT4OID;
		atttypmod = -1;
		attcollation = -1;
	}
	else
	{
		Type		retType;
		Form_pg_type typtup;

		if (proc->proretset)
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("The request for procedure \"%s\" failed because \"%s\" is"
							"a SET-returning function", NameStr(proc->proname),
							NameStr(proc->proname))));

		if (proc->prorettype == RECORDOID || proc->prorettype == VOIDOID)
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("The request for procedure \"%s\" failed because \"%s\" is"
							"not a scalar-valued function", NameStr(proc->proname),
							NameStr(proc->proname))));

		retType = typeidType(proc->prorettype);
		typtup = (Form_pg_type) GETSTRUCT(retType);

		atttypid = proc->prorettype;
		attcollation = typtup->typcollation;

		/*
		 * By default, PG ignores the typmod of return type, so just pick th
		 * return type from the pg_type.  In [BABEL-1000], we've fixed this
		 * issue by storing the typemod of return type in pg_proc->probin
		 * field.  So, let's read the typmod from the same.
		 */
		Assert(func_oid != InvalidOid);
		atttypmod = probin_read_ret_typmod(func_oid, proc->pronargs, proc->prorettype);

		ReleaseSysCache((HeapTuple) retType);
	}

	if (proctup != NULL)
		ReleaseSysCache(proctup);

	if (is_proc)
		*is_proc = isStoredProcedure;
	if (typid)
		*typid = atttypid;
	if (typmod)
		*typmod = atttypmod;
	if (collation)
		*collation = attcollation;
}

void
PLTsqlStartTransaction(char *txnName)
{
	elog(DEBUG2, "TSQL TXN Start transaction %d", NestedTranCount);
	if (!IsTransactionBlockActive())
	{
		Assert(NestedTranCount == 0);
		BeginTransactionBlock();

		/*
		 * set transaction name in savepoint field. It is needed to
		 * distinguish rollback vs rollback to savepoint requests.
		 */
		if (txnName != NULL)
			SetTopTransactionName(txnName);
	}
	++NestedTranCount;

	if (*pltsql_protocol_plugin_ptr && (*pltsql_protocol_plugin_ptr)->set_at_at_stat_var)
		(*pltsql_protocol_plugin_ptr)->set_at_at_stat_var(TRANCOUNT_TYPE, NestedTranCount, 0);
}

void
PLTsqlCommitTransaction(QueryCompletion *qc, bool chain)
{
	elog(DEBUG2, "TSQL TXN Commit transaction %d", NestedTranCount);
	if (NestedTranCount <= 1)
	{
		RequireTransactionBlock(true, "COMMIT");
		if (!EndTransactionBlock(chain))
		{
			/* report unsuccessful commit in QueryCompletion */
			if (qc)
				qc->commandTag = CMDTAG_ROLLBACK;
		}
		NestedTranCount = 0;
	}
	else
	{
		--NestedTranCount;
	}

	if (*pltsql_protocol_plugin_ptr && (*pltsql_protocol_plugin_ptr)->set_at_at_stat_var)
		(*pltsql_protocol_plugin_ptr)->set_at_at_stat_var(TRANCOUNT_TYPE, NestedTranCount, 0);
}

void
PLTsqlRollbackTransaction(char *txnName, QueryCompletion *qc, bool chain)
{
	if (IsTopTransactionName(txnName))
	{
		elog(DEBUG2, "TSQL TXN Rollback transaction");
		RequireTransactionBlock(true, "ROLLBACK");
		/* Rollback request */
		UserAbortTransactionBlock(chain);
		NestedTranCount = 0;

		if (*pltsql_protocol_plugin_ptr && (*pltsql_protocol_plugin_ptr)->set_at_at_stat_var)
			(*pltsql_protocol_plugin_ptr)->set_at_at_stat_var(TRANCOUNT_TYPE, NestedTranCount, 0);
	}
	else
	{
		elog(DEBUG2, "TSQL TXN Rollback to savepoint %s", txnName);
		RequireTransactionBlock(true, "ROLLBACK TO SAVEPOINT");
		RollbackToSavepoint(txnName);
		RollbackAndReleaseSavepoint(txnName);
		if (qc)
			/* strncpy(completionTag, "ROLLBACK TO SAVEPOINT"); */
			/* PG 13 merge: double check this line */
			qc->commandTag = CMDTAG_SAVEPOINT;
	}
}

void
pltsql_start_txn(void)
{
	PLTsqlStartTransaction(NULL);
	CommitTransactionCommand();
}

void
pltsql_commit_txn(void)
{
	PLTsqlCommitTransaction(NULL, false);
	CommitTransactionCommand();
	StartTransactionCommand();
}

void
pltsql_rollback_txn(void)
{
	PLTsqlRollbackTransaction(NULL, NULL, false);
	CommitTransactionCommand();
	StartTransactionCommand();
}

void
pltsql_abort_any_transaction(void)
{
	NestedTranCount = 0;
	AbortOutOfAnyTransaction();
}

bool
pltsql_get_errdata(int *tsql_error_code, int *tsql_error_severity, int *tsql_error_state)
{
	if (exec_state_call_stack == NULL ||
		exec_state_call_stack->error_data.error_number < 50000)
		return false;

	if (tsql_error_code)
		*tsql_error_code = exec_state_call_stack->error_data.error_number;
	if (tsql_error_severity)
		*tsql_error_severity = exec_state_call_stack->error_data.error_severity;
	if (tsql_error_state)
		*tsql_error_state = exec_state_call_stack->error_data.error_state;
	return true;
}

bool
is_sysname_column(ColumnDef *coldef)
{
	return pg_strcasecmp(((String *) llast(coldef->typeName->names))->sval, "sysname") == 0;
}

bool
have_null_constr(List *constr_list)
{
	ListCell   *lc;
	bool		isnull = false;

	foreach(lc, constr_list)
	{
		Constraint *c = lfirst_node(Constraint, lc);

		if (c->contype == CONSTR_NULL)
		{
			isnull = true;
			break;
		}
	}
	return isnull;
}

Node *
parsetree_nth_stmt(List *parsetree, int n)
{
	return ((RawStmt *) list_nth(parsetree, n))->stmt;
}

/*
 * Functions to update parsed dummy statements with real values
 */
void
update_AlterTableStmt(Node *n, const char *tbl_schema, const char *newowner)
{
	AlterTableStmt *stmt = (AlterTableStmt *) n;
	ListCell   *lc;

	if (!IsA(stmt, AlterTableStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a AlterTableStmt")));

	if (tbl_schema)
		stmt->relation->schemaname = pstrdup(tbl_schema);

	if (!newowner)
		return;

	foreach(lc, stmt->cmds)
	{
		AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);

		switch (cmd->subtype)
		{
			case AT_ChangeOwner:
				{
					cmd->newowner->rolename = pstrdup(newowner);
					break;
				}
			default:
				break;
		}
	}
}

void
update_CreateRoleStmt(Node *n, const char *role, const char *member, const char *addto)
{
	CreateRoleStmt *stmt = (CreateRoleStmt *) n;
	ListCell   *option;

	if (!IsA(stmt, CreateRoleStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a CreateRoleStmt")));

	if (role)
		stmt->role = pstrdup(role);

	if (!member && !addto)
		return;

	foreach(option, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(option);

		if (member && defel->arg && strcmp(defel->defname, "rolemembers") == 0)
		{
			RoleSpec   *tmp = (RoleSpec *) llast((List *) defel->arg);

			tmp->rolename = pstrdup(member);
		}
		else if (addto && defel->arg && strcmp(defel->defname, "addroleto") == 0)
		{
			RoleSpec   *tmp = (RoleSpec *) llast((List *) defel->arg);

			tmp->rolename = pstrdup(addto);
		}
	}
}

void
update_AlterRoleStmt(Node *n, RoleSpec *role)
{
	AlterRoleStmt *stmt = (AlterRoleStmt *) n;

	if (!IsA(stmt, AlterRoleStmt))
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("query is not an AlterRoleStmt")));

	stmt->role = role;
}

void
update_CreateSchemaStmt(Node *n, const char *schemaname, const char *authrole)
{
	CreateSchemaStmt *stmt = (CreateSchemaStmt *) n;

	if (!IsA(stmt, CreateSchemaStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a CreateSchemaStmt")));

	if (schemaname)
		stmt->schemaname = pstrdup(schemaname);

	if (authrole)
		stmt->authrole->rolename = pstrdup(authrole);
}

void
update_DropOwnedStmt(Node *n, List *role_list)
{
	DropOwnedStmt *stmt = (DropOwnedStmt *) n;
	List	   *rolespec_list = NIL;
	ListCell   *elem;

	if (!IsA(stmt, DropOwnedStmt))
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("query is not a DropOwnedStmt")));

	foreach(elem, role_list)
	{
		char	   *name = (char *) lfirst(elem);
		rolespec_list = lappend(rolespec_list, make_rolespec_node(name));
	}
	stmt->roles = rolespec_list;
}

void
update_DropRoleStmt(Node *n, const char *role)
{
	DropRoleStmt *stmt = (DropRoleStmt *) n;

	if (!IsA(stmt, DropRoleStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a DropRoleStmt")));

	if (role && stmt->roles)
	{
		/*
		 * Delete the first element if it's is_role flag, in this way we won't
		 * need to rewrite the role names during internal call.
		 */
		RoleSpec   *tmp = (RoleSpec *) linitial(stmt->roles);

		if (strcmp(tmp->rolename, "is_role") == 0)
			stmt->roles = list_delete_cell(stmt->roles, list_head(stmt->roles));

		if (!stmt->roles)
			return;

		/* Update the statement with given role name */
		tmp = (RoleSpec *) llast(stmt->roles);
		tmp->rolename = pstrdup(role);
	}
}

void
update_DropStmt(Node *n, const char *object)
{
	DropStmt   *stmt = (DropStmt *) n;

	if (!IsA(stmt, DropStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a DropStmt")));

	if (object && stmt->objects)
		llast(stmt->objects) = makeString(pstrdup(object));
}

void
update_GrantRoleStmt(Node *n, List *privs, List *roles, const char *grantor)
{
	GrantRoleStmt *stmt = (GrantRoleStmt *) n;

	if (!IsA(stmt, GrantRoleStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a GrantRoleStmt")));

	stmt->granted_roles = privs;
	stmt->grantee_roles = roles;

	if (grantor && stmt->grantor)
	{
		stmt->grantor->rolename = pstrdup(grantor);
	}
}

void
update_GrantStmt(Node *n, const char *object, const char *obj_schema, const char *grantee, const char *priv)
{
	GrantStmt  *stmt = (GrantStmt *) n;

	if (!IsA(stmt, GrantStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a GrantStmt")));

	if (object && stmt->objects)
		llast(stmt->objects) = makeString(pstrdup(object));
	else if (obj_schema && stmt->objects)
	{
		RangeVar   *tmp = (RangeVar *) llast(stmt->objects);
		tmp->schemaname = pstrdup(obj_schema);
	}

	if (grantee && stmt->grantees)
	{
		RoleSpec   *tmp = (RoleSpec *) llast(stmt->grantees);
		if (strcmp(grantee, PUBLIC_ROLE_NAME) == 0)
		{
			tmp->roletype = ROLESPEC_PUBLIC;
		}
		tmp->rolename = pstrdup(grantee);
	}

	if (priv && stmt->privileges)
	{
		AccessPriv *tmp = (AccessPriv *) llast(stmt->privileges);
		tmp->priv_name = pstrdup(priv);
	}
}

void
update_AlterDefaultPrivilegesStmt(Node *n, const char *schema, const char *role1, const char *role2, const char *grantee, const char *priv)
{
	AlterDefaultPrivilegesStmt *stmt = (AlterDefaultPrivilegesStmt *) n;
	ListCell *lc;

	if (!IsA(stmt, AlterDefaultPrivilegesStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a AlterDefaultPrivilegesStmt")));

	if (grantee && stmt->action)
	{
		update_GrantStmt((Node *)(stmt->action), NULL, NULL, grantee, priv);
	}

	foreach(lc, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(lc);

		if (schema && defel->arg && strcmp(defel->defname, "schemas") == 0)
		{
			defel->arg = (Node *)list_make1(makeString((char *)schema));
		}

		else if (role1 && role2 && defel->arg && strcmp(defel->defname, "roles") == 0)
		{
			defel->arg = (Node *)list_make2(makeString((char *)role1), makeString((char *)role2));
		}
	}
}

void
update_RenameStmt(Node *n, const char *old_name, const char *new_name)
{
	RenameStmt *stmt = (RenameStmt *) n;

	if (!IsA(stmt, RenameStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a RenameStmt")));

	stmt->subname = pstrdup(old_name);
	stmt->newname = pstrdup(new_name);
}

void
update_ViewStmt(Node *n, const char *view_schema)
{
	ViewStmt   *stmt = (ViewStmt *) n;

	if (!IsA(stmt, ViewStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a ViewStmt")));

	if (view_schema)
		stmt->view->schemaname = pstrdup(view_schema);
}

/* sys.char, sys.varchar */
bool
is_tsql_varchar_or_char_datatype(Oid oid)
{
	return (*common_utility_plugin_ptr->is_tsql_bpchar_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_varchar_datatype) (oid);
}

/* sys.nchar, sys.nvarchar */
bool
is_tsql_nchar_or_nvarchar_datatype(Oid oid)
{
	return (*common_utility_plugin_ptr->is_tsql_nchar_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_nvarchar_datatype) (oid);
}

/* sys.binary, sys.varbinary */
bool 
is_tsql_binary_or_varbinary_datatype(Oid oid)
{
	return (*common_utility_plugin_ptr->is_tsql_sys_binary_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_sys_varbinary_datatype) (oid);
}

/* varchar(max), nvarchar(max), varbinary(max) */
bool
is_tsql_datatype_with_max_scale_expr_allowed(Oid oid)
{
	return	(*common_utility_plugin_ptr->is_tsql_varchar_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_nvarchar_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_sys_varbinary_datatype) (oid);
}

bool
is_tsql_text_ntext_or_image_datatype(Oid oid)
{
	return (*common_utility_plugin_ptr->is_tsql_text_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_ntext_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_image_datatype) (oid);
}

bool
is_xml_value_typearg_valid(Oid typeid)
{
	Oid			 base_typeid = InvalidOid;

	base_typeid = get_immediate_base_type_of_UDT_internal(typeid);
	if (OidIsValid(base_typeid))
		typeid = base_typeid;

	return (typeid == XMLOID
			|| (*common_utility_plugin_ptr->is_tsql_image_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_text_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_ntext_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_sqlvariant_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_geometry_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_geography_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_vector_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_sparsevec_datatype) (typeid)
			|| (*common_utility_plugin_ptr->is_tsql_halfvec_datatype) (typeid));
}

bool
 is_tsql_geometry_or_geography_datatype(Oid oid)
{
	return (*common_utility_plugin_ptr->is_tsql_geometry_datatype) (oid) ||
		(*common_utility_plugin_ptr->is_tsql_geography_datatype) (oid);
}

/*
 * Try to acquire a lock with no wait
 */
bool
TryLockLogicalDatabaseForSession(int16 dbid, LOCKMODE lockmode)
{
	LOCKTAG		tag;

	SET_LOCKTAG_INT16(tag, dbid);

	return LockAcquire(&tag, lockmode, true, true) != LOCKACQUIRE_NOT_AVAIL;
}

/*
 * Release the lock
 */
void
UnlockLogicalDatabaseForSession(int16 dbid, LOCKMODE lockmode, bool force)
{
	LOCKTAG		tag;

	SET_LOCKTAG_INT16(tag, dbid);

	if (!force && !LockHeldByMe(&tag, lockmode, false))
		return;

	LockRelease(&tag, lockmode, true);
}

/*
 * Converts a BpChar (TSQL CHAR(n)) type to cstring
 */
char *
bpchar_to_cstring(const BpChar *bpchar)
{
	const char *bp_data = VARDATA_ANY(bpchar);
	int			len = VARSIZE_ANY_EXHDR(bpchar);

	char	   *result = (char *) palloc(len + 1);

	memcpy(result, bp_data, len);
	result[		len] = '\0';

	return result;
}

/*
 * Converts a VarChar type to cstring
 */
char *
varchar_to_cstring(const VarChar *varchar)
{
	const char *vc_data = VARDATA_ANY(varchar);
	int			len = VARSIZE_ANY_EXHDR(varchar);

	char	   *result = (char *) palloc(len + 1);

	memcpy(result, vc_data, len);
	result[		len] = '\0';

	return result;
}

char *
get_pltsql_function_signature_internal(const char *funcname,
									   int nargs, const Oid *argtypes)
{
	StringInfoData argbuf;
	int			i;
	const char *prev_quote_ident = GetConfigOption("quote_all_identifiers", true, true);

	initStringInfo(&argbuf);

	PG_TRY();
	{
		/*
		 * Temporarily set quote_all_identifiers to TRUE to generate quoted
		 * string
		 */
		set_config_option("quote_all_identifiers", "true",
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);

		appendStringInfo(&argbuf, "%s(", funcname);
		for (i = 0; i < nargs; i++)
		{
			if (i)
				appendStringInfoString(&argbuf, ", ");
			appendStringInfoString(&argbuf, format_type_be_qualified(argtypes[i]));
		}
		appendStringInfoChar(&argbuf, ')');
	}
	PG_FINALLY();
	{
		set_config_option("quote_all_identifiers", prev_quote_ident,
						  GUC_CONTEXT_CONFIG,
						  PGC_S_SESSION, GUC_ACTION_SAVE, true, 0, false);
	}
	PG_END_TRY();
	return argbuf.data;			/* return palloc'd string buffer */
}

PG_FUNCTION_INFO_V1(get_pltsql_function_signature);

Datum
get_pltsql_function_signature(PG_FUNCTION_ARGS)
{
	Oid			funcoid = PG_GETARG_OID(0);
	HeapTuple	proctup;
	Form_pg_proc form_proctup;
	const char *func_signature;

	proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcoid));
	if (HeapTupleIsValid(proctup))
	{
		form_proctup = (Form_pg_proc) GETSTRUCT(proctup);
		func_signature = (char *) get_pltsql_function_signature_internal(NameStr(form_proctup->proname),
																		 form_proctup->pronargs,
																		 form_proctup->proargtypes.values);

		ReleaseSysCache(proctup);
		PG_RETURN_TEXT_P(cstring_to_text(func_signature));
	}
	PG_RETURN_NULL();
}

void
report_info_or_warning(int elevel, char *message)
{
	ereport(elevel, errmsg("%s", message));

	if (*pltsql_protocol_plugin_ptr && (*pltsql_protocol_plugin_ptr)->send_info)
		((*pltsql_protocol_plugin_ptr)->send_info) (0, 1, 0, message, 0);
}

void
init_and_check_common_utility(void)
{
	if (!common_utility_plugin_ptr)
	{
		common_utility_plugin **utility_plugin;

		utility_plugin = (common_utility_plugin **) find_rendezvous_variable("common_utility_plugin");
		common_utility_plugin_ptr = *utility_plugin;

		/* common_utility_plugin_ptr is still not initialised */
		if (!common_utility_plugin_ptr)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("Failed to find common utility plugin.")));
	}
}


/*
 * tsql_get_constraint_oid
 *	Given name and namespace of a constraint, look up the OID.
 *
 * Returns InvalidOid if there is no such constraint.
 */
Oid
tsql_get_constraint_oid(char *conname, Oid connamespace, Oid user_id)
{
	Relation	tgrel;
	ScanKeyData skey[2];
	SysScanDesc tgscan;
	HeapTuple	tuple;
	Oid result = InvalidOid;

	/* search in pg_constraint by name and namespace */
	tgrel = table_open(ConstraintRelationId, AccessShareLock);
	ScanKeyInit(&skey[0],
				Anum_pg_constraint_conname,
				BTEqualStrategyNumber, F_NAMEEQ,
				CStringGetDatum(conname));

	ScanKeyInit(&skey[1],
				Anum_pg_constraint_connamespace,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(connamespace));

	tgscan = systable_beginscan(tgrel, ConstraintNameNspIndexId,
								true, NULL, 2, skey);

	/* we are interested in the first row only */
	if (HeapTupleIsValid(tuple = systable_getnext(tgscan)))
	{
		Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tuple);

		if (OidIsValid(con->oid))
		{
			if (OidIsValid(con->conrelid))
			{
				if (pg_class_aclcheck(con->conrelid, user_id, ACL_SELECT) == ACLCHECK_OK)
					result = con->oid;
			}
			else
				result = con->oid;
		}
	}
	systable_endscan(tgscan);
	table_close(tgrel, AccessShareLock);
	return result;
}

/*
 * tsql_get_trigger_oid
 *	Given name and namespace of a trigger, look up the OID.
 *
 * Returns InvalidOid if there is no such trigger.
 */
Oid
tsql_get_trigger_oid(char *tgname, Oid tgnamespace, Oid user_id)
{
	Relation	tgrel;
	ScanKeyData key;
	SysScanDesc tgscan;
	HeapTuple	tuple;
	Oid result = InvalidOid;

	/* first search in pg_trigger by name */
	tgrel = table_open(TriggerRelationId, AccessShareLock);
	ScanKeyInit(&key,
				Anum_pg_trigger_tgname,
				BTEqualStrategyNumber, F_NAMEEQ,
				CStringGetDatum(tgname));

	tgscan = systable_beginscan(tgrel, TriggerRelidNameIndexId,
								true, NULL, 1, &key);

	while (HeapTupleIsValid(tuple = systable_getnext(tgscan)))
	{
		Form_pg_trigger pg_trigger = (Form_pg_trigger) GETSTRUCT(tuple);

		if (!OidIsValid(pg_trigger->tgrelid))
		{
			break;
		}
		/* then consider only trigger in specified namespace */
		if (get_rel_namespace(pg_trigger->tgrelid) == tgnamespace &&
			pg_class_aclcheck(pg_trigger->tgrelid, user_id, ACL_SELECT) == ACLCHECK_OK)
		{
			result = pg_trigger->oid;

			break;
		}
	}
	systable_endscan(tgscan);
	table_close(tgrel, AccessShareLock);
	return result;
}

/*
 * tsql_get_proc_oid
 *	Given name and namespace of a proc, look up the OID.
 *
 * Returns InvalidOid if there is no such proc.
 */
Oid
tsql_get_proc_oid(char *proname, Oid pronamespace, Oid user_id)
{
	HeapTuple	tuple;
	CatCList   *catlist;
	Oid result = InvalidOid;

	/* first search in pg_proc by name */
	catlist = SearchSysCacheList1(PROCNAMEARGSNSP, CStringGetDatum(proname));
	for (int i = 0; i < catlist->n_members; i++)
	{
		Form_pg_proc procform;

		tuple = &catlist->members[i]->tuple;
		procform = (Form_pg_proc) GETSTRUCT(tuple);
		/* then consider only procs in specified namespace */
		if (procform->pronamespace == pronamespace &&
			object_aclcheck(ProcedureRelationId, procform->oid, user_id, ACL_EXECUTE) == ACLCHECK_OK)
		{
			result = procform->oid;

			break;
		}
	}
	ReleaseSysCacheList(catlist);
	return result;
}

static int
babelfish_get_delimiter_pos(char *str)
{
	char	   *ptr;

	if (strlen(str) <= 2 && (strchr(str, '"') || strchr(str, '[') || strchr(str, ']')))
		return -1;
	else if (str[0] == '[')
	{
		ptr = strstr(str, "].");
		if (ptr == NULL)
			return -1;
		else
			return (int) (ptr - str) + 1;
	}
	else if (str[0] == '"')
	{
		ptr = strstr(&str[1], "\".");
		if (ptr == NULL)
			return -1;
		else
			return (int) (ptr - str) + 1;
	}
	else
	{
		ptr = strstr(str, ".");
		if (ptr == NULL)
			return -1;
		else
			return (int) (ptr - str);
	}

	return -1;
}

/*
 * Extract string from input of given length and remove delimited identifiers.
 */
static char *
remove_delimited_identifiers(char *str, int len)
{

	if (len >= 2 && ((str[0] == '[' && str[len - 1] == ']') || (str[0] == '"' && str[len - 1] == '"')))
	{
		if (len > 2)
			return pnstrdup(&str[1], len - 2);
		else
			return pstrdup("");
	}
	else
		return pnstrdup(str, len);
}

/*
 * Split multiple-part object-name into array of pointers, it also remove the delimited identifiers.
 */
char	  **
split_object_name(char *name)
{
	char	  **res = palloc(4 * sizeof(char *));
	char	   *temp[4];
	char	   *str;
	int			cur_pos,
				next_pos;
	int			count = 0;

	/* extract and remove the delimited identifiers from input into temp array */
	cur_pos = 0;
	next_pos = babelfish_get_delimiter_pos(name);
	while (next_pos != -1 && count < 3)
	{
		str = remove_delimited_identifiers(&name[cur_pos], next_pos);
		temp[count++] = str;
		cur_pos += next_pos + 1;
		next_pos = babelfish_get_delimiter_pos(&name[cur_pos]);
	}
	str = remove_delimited_identifiers(&name[cur_pos], strlen(&name[cur_pos]));
	temp[count++] = str;

	/* fill unspecified parts with empty strings */
	for (int i = 0; i < 4; i++)
	{
		if (i < 4 - count)
			res[i] = pstrdup("");
		else
			res[i] = temp[i - (4 - count)];
	}

	return res;
}

/*
 * Wrapper over split_object_name function above to expose it as a SQL function.
 */
Datum
split_identifier_internal(PG_FUNCTION_ARGS)
{
	FuncCallContext	*funcctx;
	char        	**split_parts = NULL;

	if (SRF_IS_FIRSTCALL())
	{
		int         	num_parts = 0;
		MemoryContext	oldcontext;

		funcctx = SRF_FIRSTCALL_INIT();
		oldcontext = MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
		if (!PG_ARGISNULL(0))
		{
			char	*input;
			char	**splited_object_name;
			int 	i, j = 0;

			input = text_to_cstring(PG_GETARG_TEXT_P(0));
			splited_object_name = split_object_name(input);

			for (i = 0; i < 4; i++)
			{
				if (strlen(splited_object_name[i]) > 0)
					num_parts++;
			}

			if (num_parts > 0)
			{
				split_parts = (char **) palloc(num_parts * sizeof(char *));

				for (i = 0; i < 4; i++)
				{
					if (i >= (4 - num_parts))
						split_parts[j++] = splited_object_name[i];
					else
						pfree(splited_object_name[i]);
				}
			}
			pfree(splited_object_name);
		}

		funcctx->max_calls = num_parts;
		funcctx->user_fctx = split_parts;
		MemoryContextSwitchTo(oldcontext);
	}

	funcctx = SRF_PERCALL_SETUP();
	split_parts = (char **) funcctx->user_fctx;

	if (funcctx->call_cntr < funcctx->max_calls)
	{
		VarChar *val = (*common_utility_plugin_ptr->tsql_varchar_input) (split_parts[funcctx->call_cntr],
																		 strlen(split_parts[funcctx->call_cntr]),
																		 -1);
		SRF_RETURN_NEXT(funcctx, PointerGetDatum(val));
	}
	else
		SRF_RETURN_DONE(funcctx);
}


/*
 * is_schema_from_db
 *		Given schema_oid and db_id, check if schema belongs to provided database id.
 */
bool
is_schema_from_db(Oid schema_oid, Oid db_id)
{
	Oid			db_id_from_schema;
	char	   *schema_name = get_namespace_name(schema_oid);

	if (!schema_name)
		return false;

	db_id_from_schema = get_dbid_from_physical_schema_name(schema_name, true);
	pfree(schema_name);
	return (db_id_from_schema == db_id);
}

/*
 * remove_trailing_spaces
 * 		Remove trailing spaces from a string
 */
void
remove_trailing_spaces(char *name)
{
	int			len = strlen(name);

	while (len > 0 && isspace((unsigned char) name[len - 1]))
		name[--len] = '\0';
}

/*
 * tsql_get_proc_nsp_oid
 * Given Oid of pg_proc entry return namespace_oid
 * Returns InvalidOid if Oid is not found
 */
Oid
tsql_get_proc_nsp_oid(Oid object_id)
{
	Oid			namespace_oid = InvalidOid;
	HeapTuple	tuple;
	bool		isnull;

	/* retrieve pronamespace in pg_proc by oid */
	tuple = SearchSysCache1(PROCOID, ObjectIdGetDatum(object_id));

	if (HeapTupleIsValid(tuple))
	{
		(void) SysCacheGetAttr(PROCOID, tuple,
							   Anum_pg_proc_pronamespace,
							   &isnull);
		if (!isnull)
		{
			Form_pg_proc proc = (Form_pg_proc) GETSTRUCT(tuple);

			namespace_oid = proc->pronamespace;
		}
		ReleaseSysCache(tuple);
	}
	return namespace_oid;
}

/*
 * tsql_get_constraint_nsp_oid
 * Given Oid of pg_constraint entry return namespace_oid
 * Returns InvalidOid if Oid is not found
 */
Oid
tsql_get_constraint_nsp_oid(Oid object_id, Oid user_id)
{

	Oid			namespace_oid = InvalidOid;
	HeapTuple	tuple;
	bool		isnull;

	/* retrieve connamespace in pg_constraint by oid */
	tuple = SearchSysCache1(CONSTROID, ObjectIdGetDatum(object_id));

	if (HeapTupleIsValid(tuple))
	{
		(void) SysCacheGetAttr(CONSTROID, tuple,
							   Anum_pg_constraint_connamespace,
							   &isnull);
		if (!isnull)
		{
			Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tuple);

			if (OidIsValid(con->oid))
			{
				/*
				 * user should have permission of table associated with
				 * constraint
				 */
				if (OidIsValid(con->conrelid))
				{
					if (pg_class_aclcheck(con->conrelid, user_id, ACL_SELECT | ACL_INSERT | ACL_UPDATE | ACL_DELETE | ACL_REFERENCES) == ACLCHECK_OK)
						namespace_oid = con->connamespace;
				}
			}
		}
		ReleaseSysCache(tuple);
	}
	return namespace_oid;
}

/*
 * tsql_get_trigger_rel_oid
 * Given Oid of pg_trigger entry return Oid of table
 * the trigger is on
 * Returns InvalidOid if Oid is not found
 */
Oid
tsql_get_trigger_rel_oid(Oid object_id)
{

	Relation	tgrel;
	ScanKeyData key[1];
	SysScanDesc tgscan;
	HeapTuple	tuple;
	Oid			tgrelid = InvalidOid;

	/* retrieve tgrelid in pg_trigger by oid */
	tgrel = table_open(TriggerRelationId, AccessShareLock);
	ScanKeyInit(&key[0],
				Anum_pg_trigger_oid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(object_id));

	tgscan = systable_beginscan(tgrel, TriggerOidIndexId,
								true, NULL, 1, key);

	if (HeapTupleIsValid(tuple = systable_getnext(tgscan)))
	{
		Form_pg_trigger trig = (Form_pg_trigger) GETSTRUCT(tuple);

		tgrelid = trig->tgrelid;
	}
	systable_endscan(tgscan);
	table_close(tgrel, AccessShareLock);
	return tgrelid;
}

/*
 * Helper function to execute a utility command using
 * ProcessUtility(). Caller should make sure their
 * inputs are sanitized to prevent unexpected behaviour.
 */
void
exec_utility_cmd_helper(char *query_str)
{
	List	   *parsetree_list;
	Node	   *stmt;
	PlannedStmt *wrapper;

	parsetree_list = raw_parser(query_str, RAW_PARSE_DEFAULT);

	if (list_length(parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(parsetree_list))));

	/* Update the dummy statement with real values */
	stmt = parsetree_nth_stmt(parsetree_list, 0);

	/* Run the built query */
	/* need to make a wrapper PlannedStmt */
	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = strlen(query_str);

	/* do this step */
	ProcessUtility(wrapper,
				   query_str,
				   false,
				   PROCESS_UTILITY_QUERY,
				   NULL,
				   NULL,
				   None_Receiver,
				   NULL);

	/* make sure later steps can see the object created here */
	CommandCounterIncrement();
}

/*
 * get_original_relname
 *
 * Look up the original (pre-truncation) relation name stored in the
 * bbf_original_rel_name reloption for the given relation OID.
 * If check_permission is true, verifies the caller has SELECT permission
 * on the relation before returning the name.
 * Returns a palloc'd copy of the original name, or NULL if not found.
 */
char *
get_original_relname(Oid relid, bool check_permission)
{
	HeapTuple	tuple;
	char	   *result = NULL;

	if (!OidIsValid(relid))
		return NULL;

	if (check_permission)
	{
		AclResult	aclresult;
		aclresult = pg_class_aclcheck(relid, GetUserId(), ACL_SELECT);
		if (aclresult != ACLCHECK_OK)
			return NULL;
	}

	tuple = SearchSysCache1(RELOID, ObjectIdGetDatum(relid));
	if (HeapTupleIsValid(tuple))
	{
		bool		isnull;
		Datum		opts;
		Form_pg_class classForm = (Form_pg_class) GETSTRUCT(tuple);

		/*
		 * Scan reloptions for the original name when the physical relname was
		 * likely truncated. Use >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD (not
		 * NAMEDATALEN-1) because multibyte truncation can back off to fewer
		 * than NAMEDATALEN-1 bytes.
		 *
		 * Indexes are an exception: their physical name is always mangled as
		 * index_name || table_name || md5(index_name) (see
		 * construct_unique_index_name), so the bbf_original_rel_name reloption
		 * is present even when the physical name is short. Always read it for
		 * index relations (BABEL-5052).
		 *
		 * Temp tables (physical relname begins with '#') are another
		 * exception: the scanner downcases and truncates the identifier, 
		 * so the physical relname can differ from what the user
		 * typed in case and/or length. The original name is preserved in the
		 * bbf_original_rel_name reloption. Always read it for temp tables 
		 */
		if (strlen(NameStr(classForm->relname)) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD ||
			classForm->relkind == RELKIND_INDEX ||
			classForm->relkind == RELKIND_PARTITIONED_INDEX ||
			NameStr(classForm->relname)[0] == '#')
		{
			opts = SysCacheGetAttr(RELOID, tuple, Anum_pg_class_reloptions, &isnull);
			if (!isnull)
			{
				ArrayType	   *arr = DatumGetArrayTypeP(opts);
				ArrayIterator	it = array_create_iterator(arr, 0, NULL);
				Datum			val;
				bool			vnull;
				const char	   *prefix = ATTOPTION_BBF_ORIGINAL_TABLE_NAME "=";
				int				prefix_len = strlen(prefix);

				while (array_iterate(it, &val, &vnull))
				{
					const char *s;
					int			len;

					if (vnull)
						continue;
					s = VARDATA_ANY(val);
					len = VARSIZE_ANY_EXHDR(val);
					if (len > prefix_len && memcmp(s, prefix, prefix_len) == 0)
					{
						result = pnstrdup(s + prefix_len, len - prefix_len);
						break;
					}
				}
				array_free_iterator(it);
			}
		}

		/* Fallback to relname if no bbf_original_rel_name found */
		if (!result)
			result = pstrdup(NameStr(classForm->relname));

		ReleaseSysCache(tuple);
	}
	return result;
}

/*
 * get_bbf_original_column_name
 *
 * Look up the original (pre-truncation, original-case) column name stored in
 * the bbf_original_name attoption for the given relation OID and attribute
 * number. Returns a palloc'd copy of the original name, or NULL if no such
 * option is present.
 *
 * The caller is expected to already hold a lock on the relation (which the
 * post-parse-analysis callers do, since the Var was resolved during parse
 * analysis and that pins the relation). A concurrent DROP/RENAME of the
 * attribute requires AccessExclusiveLock and therefore cannot commit while we
 * reference the column, so get_attoptions() cannot legitimately fail here; if
 * it ever did, that would indicate catalog corruption and the error is allowed
 * to propagate rather than being masked.
 */
char *
get_bbf_original_column_name(Oid relid, AttrNumber attnum)
{
	Datum		attopts;
	ArrayType  *arr;
	Datum	   *optiondatums;
	int			noptions;
	int			i;
	char	   *result = NULL;
	const char *prefix = ATTOPTION_BBF_ORIGINAL_NAME "=";
	int			prefix_len = strlen(prefix);

	if (!OidIsValid(relid) || attnum <= 0)
		return NULL;

	attopts = get_attoptions(relid, attnum);
	if (attopts == (Datum) 0)
		return NULL;

	arr = DatumGetArrayTypeP(attopts);
	deconstruct_array(arr, TEXTOID, -1, false, TYPALIGN_INT,
					  &optiondatums, NULL, &noptions);

	for (i = 0; i < noptions; i++)
	{
		char	   *optstr = TextDatumGetCString(optiondatums[i]);

		if (strncmp(optstr, prefix, prefix_len) == 0)
		{
			result = pstrdup(optstr + prefix_len);
			pfree(optstr);
			break;
		}
		pfree(optstr);
	}

	return result;
}

/*
 * get_inline_tvf_original_column_name
 *
 * Recover the full original name of the attnum-th output column of an inline
 * table-valued function (RETURNS TABLE AS RETURN (SELECT ...)). Such a function
 * returns RECORD with its output columns held as TABLE-mode OUT parameters in
 * pg_proc.proargnames. proargnames is a text[] (not NameData), so it preserves
 * the full (> NAMEDATALEN) name that BABEL-5975 stored at CREATE time; the
 * function's result TupleDesc attname would otherwise be truncated to 63 bytes.
 * Returns a palloc'd copy of the name for the attnum-th TABLE column, or NULL.
 */
char *
get_inline_tvf_original_column_name(Oid funcid, AttrNumber attnum)
{
	HeapTuple	proctup;
	Datum		proargnames;
	Datum		proargmodes;
	bool		namesnull;
	bool		modesnull;
	Datum	   *nameDatums;
	Datum	   *modeDatums;
	bool	   *nameNulls;
	int			nnames;
	int			nmodes;
	int			tablecol = 0;
	int			i;
	char	   *result = NULL;

	if (!OidIsValid(funcid) || attnum <= 0)
		return NULL;

	proctup = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(proctup))
		return NULL;

	proargnames = SysCacheGetAttr(PROCOID, proctup,
								  Anum_pg_proc_proargnames, &namesnull);
	proargmodes = SysCacheGetAttr(PROCOID, proctup,
								  Anum_pg_proc_proargmodes, &modesnull);

	/* Need both names and modes to locate the TABLE-mode output columns. */
	if (namesnull || modesnull)
	{
		ReleaseSysCache(proctup);
		return NULL;
	}

	deconstruct_array(DatumGetArrayTypeP(proargnames), TEXTOID, -1, false,
					  TYPALIGN_INT, &nameDatums, &nameNulls, &nnames);
	deconstruct_array(DatumGetArrayTypeP(proargmodes), CHAROID, 1, true,
					  TYPALIGN_CHAR, &modeDatums, NULL, &nmodes);

	if (nnames == nmodes)
	{
		for (i = 0; i < nmodes; i++)
		{
			if (DatumGetChar(modeDatums[i]) != PROARGMODE_TABLE)
				continue;
			tablecol++;
			if (tablecol == attnum)
			{
				/*
				 * A SQL-NULL name entry leaves the Datum as 0;
				 * TextDatumGetCString on it would dereference NULL. Treat a
				 * NULL name as "not found" rather than crashing.
				 */
				if (!nameNulls[i])
					result = TextDatumGetCString(nameDatums[i]);
				break;
			}
		}
	}

	ReleaseSysCache(proctup);
	return result;
}

/*
 * babelfish_restore_itvf_column_names
 *
 * Called from a dump (see dumpBBFItvfColumnNames() in pg_dump) right after an
 * inline table-valued function is recreated. CREATE FUNCTION dumps the output
 * columns as identifiers, so the restore clipped the long ones to NAMEDATALEN-1
 * bytes. Put back the full pg_proc.proargnames, dumped as a string literal.
 */
Datum
babelfish_restore_itvf_column_names(PG_FUNCTION_ARGS)
{
	Oid			funcid = PG_GETARG_OID(0);
	ArrayType  *names = PG_GETARG_ARRAYTYPE_P(1);
	Relation	rel;
	HeapTuple	proctup;
	HeapTuple	newtup;
	Datum		proargnames;
	Datum		proargmodes;
	bool		isnull;
	Datum	   *oldNames;
	Datum	   *newNames;
	Datum	   *modes;
	int			nold;
	int			nnew;
	int			nmodes;
	Datum		values[Natts_pg_proc] = {0};
	bool		nulls[Natts_pg_proc] = {0};
	bool		replaces[Natts_pg_proc] = {0};

	if (!babelfish_dump_restore)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s can only be called during dump and restore",
						"babelfish_restore_itvf_column_names")));

	if (!object_ownercheck(ProcedureRelationId, funcid, GetUserId()))
		aclcheck_error(ACLCHECK_NOT_OWNER, OBJECT_FUNCTION, get_func_name(funcid));

	rel = table_open(ProcedureRelationId, RowExclusiveLock);
	proctup = SearchSysCacheCopy1(PROCOID, ObjectIdGetDatum(funcid));
	if (!HeapTupleIsValid(proctup))
		elog(ERROR, "cache lookup failed for function %u", funcid);

	proargnames = SysCacheGetAttr(PROCOID, proctup, Anum_pg_proc_proargnames, &isnull);
	if (isnull)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("function \"%s\" has no argument names", get_func_name(funcid))));
	proargmodes = SysCacheGetAttr(PROCOID, proctup, Anum_pg_proc_proargmodes, &isnull);
	if (isnull)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("function \"%s\" has no argument modes", get_func_name(funcid))));

	if (array_contains_nulls(names))
		ereport(ERROR,
				(errcode(ERRCODE_NULL_VALUE_NOT_ALLOWED),
				 errmsg("argument names must not be NULL")));

	deconstruct_array(DatumGetArrayTypeP(proargnames), TEXTOID, -1, false, TYPALIGN_INT,
					  &oldNames, NULL, &nold);
	deconstruct_array(DatumGetArrayTypeP(proargmodes), CHAROID, 1, true, TYPALIGN_CHAR,
					  &modes, NULL, &nmodes);
	deconstruct_array(names, TEXTOID, -1, false, TYPALIGN_INT, &newNames, NULL, &nnew);
	if (nold != nnew || nold != nmodes)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("argument names do not match function \"%s\"", get_func_name(funcid))));

	/*
	 * Only the output column of a table function that the restore truncated
	 * can change: its name must be at least NAMEDATALEN bytes and truncate to
	 * the stored name. Every other name must be unchanged.
	 */
	for (int i = 0; i < nold; i++)
	{
		char	   *stored = TextDatumGetCString(oldNames[i]);
		char	   *full = TextDatumGetCString(newNames[i]);

		if (strcmp(stored, full) == 0)
			continue;

		if (DatumGetChar(modes[i]) != PROARGMODE_TABLE ||
			strlen(full) < NAMEDATALEN ||
			strcmp(stored, TextDatumGetCString(DirectFunctionCall1(pltsql_truncate_identifier_func,
																   newNames[i]))) != 0)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("argument name \"%s\" does not match \"%s\" of function \"%s\"",
							full, stored, get_func_name(funcid))));
	}

	values[Anum_pg_proc_proargnames - 1] =
		PointerGetDatum(construct_array(newNames, nnew, TEXTOID, -1, false, TYPALIGN_INT));
	replaces[Anum_pg_proc_proargnames - 1] = true;

	newtup = heap_modify_tuple(proctup, RelationGetDescr(rel), values, nulls, replaces);
	CatalogTupleUpdate(rel, &newtup->t_self, newtup);

	heap_freetuple(newtup);
	heap_freetuple(proctup);
	table_close(rel, RowExclusiveLock);

	PG_RETURN_VOID();
}

void
exec_add_original_index_name(char *idxname, char *schemaname, char *original_name)
{
	List	   *parsetree_list;
	Node	   *stmt;
	PlannedStmt *wrapper;
	AlterTableStmt *atstmt;
	AlterTableCmd *cmd_orig_name;
	char *query_str = "ALTER INDEX dummy SET (dummy=dummy)";

	parsetree_list = raw_parser(query_str, RAW_PARSE_DEFAULT);

	if (list_length(parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(parsetree_list))));

	/* Update the dummy statement with real values */
	stmt = parsetree_nth_stmt(parsetree_list, 0);
	atstmt = castNode(AlterTableStmt, stmt);
	atstmt->relation->relname = idxname;
	if (schemaname != NULL)
		atstmt->relation->schemaname = schemaname;
	cmd_orig_name = castNode(AlterTableCmd, linitial(atstmt->cmds));
	cmd_orig_name->def = (Node *) list_make1(makeDefElem(pstrdup(ATTOPTION_BBF_ORIGINAL_TABLE_NAME), (Node *) makeString(pstrdup(original_name)), -1));

	/* Run the built query */
	/* need to make a wrapper PlannedStmt */
	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = strlen(query_str);

	ProcessUtility(wrapper,
				   "(ALTER INDEX )",
				   false,
				   PROCESS_UTILITY_QUERY,
				   NULL,
				   NULL,
				   None_Receiver,
				   NULL);

	/* make sure later steps can see the object created here */
	CommandCounterIncrement();
}

Oid get_sys_varcharoid(void)
{
	Oid sys_oid;
	if (OidIsValid(sys_varcharoid))
	{
		return sys_varcharoid;
	}
	sys_oid = get_namespace_oid("sys", false);
	sys_varcharoid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid, CStringGetDatum("varchar"), ObjectIdGetDatum(sys_oid));
	if (!OidIsValid(sys_varcharoid))
	{
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("Oid corresponding to sys.varchar datatype could not be found.")));
	}
	return sys_varcharoid;
}

Oid get_sys_nvarcharoid(void)
{
	Oid sys_oid;
	if (OidIsValid(sys_nvarcharoid))
	{
		return sys_nvarcharoid;
	}
	sys_oid = get_namespace_oid("sys", false);
	sys_nvarcharoid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid, CStringGetDatum("nvarchar"), ObjectIdGetDatum(sys_oid));
	if (!OidIsValid(sys_nvarcharoid))
	{
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("Oid corresponding to sys.nvarchar datatype could not be found.")));
	}
	return sys_nvarcharoid;
}

Oid get_sysadmin_oid(void)
{
	if (!OidIsValid(sysadmin_oid))
		sysadmin_oid = get_role_oid("sysadmin", true);
	
	return sysadmin_oid;
}

/*
 *	Generates the schema name for fulltext index statements
 *	depending on whether it's master schema or not
 */
const char *
gen_schema_name_for_fulltext_index(const char *schema_name)
{
	char *dbname = get_cur_db_name();
	if (strlen(schema_name) == 0)
		return get_dbo_schema_name(dbname);
	else
		return get_physical_schema_name(dbname, schema_name);
}

/*
 * check_fulltext_exist
 * Check if the fulltext index exist for the given table and schema 
 * during execution of CONTAINS() statement
 */
bool
check_fulltext_exist(const char *schema_name, const char *table_name, const List *column_name_list)
{
	const char	*gen_schema_name = gen_schema_name_for_fulltext_index((char *)schema_name);
	char		*ft_index_name;
	Oid		schemaOid;
	Oid		relid;
	List 		*ft_column_name_list = NIL;
	ListCell	*ft_column_name, *column_name;

	schemaOid = LookupExplicitNamespace(gen_schema_name, true);

	/* Check if schema exists */
	if (!OidIsValid(schemaOid))
		ereport(ERROR,
			(errcode(ERRCODE_UNDEFINED_SCHEMA),
				errmsg("schema \"%s\" does not exist",
					schema_name)));	

	relid = get_relname_relid((const char *) table_name, schemaOid);


	/* Check if table exists */
	if (!OidIsValid(relid))
		ereport(ERROR,
			(errcode(ERRCODE_UNDEFINED_TABLE),
				errmsg("relation \"%s\" does not exist",
					table_name)));
	
	/* Check if column exists */
	foreach(column_name, column_name_list)
	{
		if(!check_column_list(relid, (char *)(column_name)->ptr_value))
		{
			ereport(ERROR,
				(errcode(ERRCODE_INVALID_OBJECT_DEFINITION),
					errmsg("column \"%s\" does not exist.",
						(char *)(column_name)->ptr_value)));
		}
	}

	ft_index_name = get_fulltext_index_name(relid, table_name);
	if(ft_index_name == NULL)
		return false;

	ft_column_name_list = get_fulltext_indexed_columns(relid, ft_index_name);
	/* A safety check to handle the case when the index definition changes from the current definition */
	if(ft_column_name_list == NIL)
	{
		pfree(ft_index_name);
		return false;
	}


	/* Check if column is fulltext indexed */
	foreach(column_name, column_name_list)
	{
		bool flag = false;
		char *col_name = (char *)(column_name)->ptr_value;
		foreach(ft_column_name, ft_column_name_list)
		{
			char *ft_col_name = (char *)(ft_column_name)->ptr_value;
			if(pg_strcasecmp(col_name, ft_col_name) == 0)
			{
				flag = true;
				break;
			}
		}
		if(!flag)
		{
			list_free(ft_column_name_list);
			ereport(ERROR,
				(errcode(ERRCODE_INVALID_COLUMN_REFERENCE),
					errmsg("Cannot use a CONTAINS or FREETEXT predicate on column \'%s\' because it is not full-text indexed.",
						col_name)));
		}
	}
	pfree(ft_index_name);
	list_free(ft_column_name_list);
	return true;
}

 
/* 
 * Check if the columns provided in the freetext predicate query exist or not
 * The check for the columns existence is handled during query execution from PG side, 
 * but we require to check it before checking if they are fulltext indexed or not
 */
bool check_column_list(Oid relid, char *column_name)
{
	Relation 	relation = RelationIdGetRelation(relid);
	TupleDesc	tupledesc = RelationGetDescr(relation);
	int		j;


	for (j = 0; j < tupledesc->natts; j++) 
	{
		Form_pg_attribute attr = TupleDescAttr(tupledesc, j);
		if (!attr->attisdropped) 
		{ 
			char *str = NameStr(attr->attname);
			if(pg_strcasecmp(column_name, str) == 0)
			{
				RelationClose(relation);
				return true;
			}
		}
	}
	RelationClose(relation);
	return false;
}
 
List
*get_fulltext_indexed_columns(Oid relid, char *ft_index_name)
{
 	Relation        relation  = RelationIdGetRelation(relid);
 	List            *indexoidlist = RelationGetIndexList(relation);
 	List 		*column_name = NIL;
 	ListCell	*cell;
 	char		*idx = NULL;
	char		*name = NULL;
	Oid		indexOid;
 	Datum 		result;
 
 	foreach(cell, indexoidlist)
 	{
 		indexOid = lfirst_oid(cell);
 		name = get_rel_name(indexOid);
 
 		if (strcmp(name, ft_index_name) == 0)
 		{
 			result = DirectFunctionCall1(pg_get_indexdef, ObjectIdGetDatum(indexOid));
 			if(DatumGetPointer(result) == NULL)
			{
				if(name != NULL)
					pfree(name);

				RelationClose(relation);
				list_free(indexoidlist);
				return NIL;
			}
 			idx = text_to_cstring(DatumGetTextP(result));
 			column_name = get_columns(idx);
 			break;
 		}
 	}

	if(idx != NULL)
		pfree(idx);
	if(name != NULL)
		pfree(name);

	RelationClose(relation);
	list_free(indexoidlist);

     	return column_name;
}
 
/* 
 * The columns over which GIN index is created the index definition is like:
 * CREATE INDEX ft_table_name ON table_name USING gin (to_tsvector('fts_contains_simple'::reconfig, column_name)), for babelfish version before 16.2
 * and
 * CREATE INDEX ft_table_name ON table_name USING gin (to_tsvector('fts_contains_simple'::reconfig, replace_special_chars_fts(column_name))), for babelfish version 16.2 onwards
 * These columns can be of any text based datatype, like: TEXT, CHAR, VARCHAR, VARBINARY, etc.
 */
List
*get_columns(char *index_stmt)
{
	
	char	   *indexdf = index_stmt;
	List		*column_name_list = NULL;
	size_t 		regconfig_len = strlen("regconfig, ");
	size_t 		replace_special_chars_fts_len = strlen("replace_special_chars_fts(");
	
	if(index_stmt == NULL)
	{
		return NULL;
	}

 	while ((indexdf = strstr(indexdf, "regconfig, ")) != NULL) 
 	{
 		StringInfoData 	bufStr;
		char 		*closing;
		char 		*column_name = NULL;
		char		*start_ptr;
 		indexdf += regconfig_len;
 		initStringInfo(&bufStr);
		
		/* 
		 * From  version 16.2 and onwards, the column names are processed for special characters before creating index,
		 * so they are passed as replace_special_chars_fts(column_name) in the index definition
		 * which is being checked before assigning the pointer to 'indexdf' 
		 * as it will return NULL for version before 16.2
		 */
		if((start_ptr = strstr(indexdf, "replace_special_chars_fts(")) != NULL)
		{
			indexdf = start_ptr;
			indexdf += replace_special_chars_fts_len;
		}
		/* 
		 * The columns that are not of TEXT data type are casted into TEXT data type so the index definition for non TEXT columns is:
		 * CREATE INDEX ft_table_name ON table_name USING gin (to_tsvector('fts_contains_simple'::reconfig, (column_name)::text)), for version before 16.2
		 * CREATE INDEX ft_table_name ON table_name USING gin (to_tsvector('fts_contains_simple'::reconfig, replace_special_chars_fts((column_name)::text))), for version 16.2 and onwards  
		 * so an extra '(' needs to be taken care of for these columns
		 * These columns can be of any text based datatype, like: CHAR, VARCHAR, VARBINARY, etc.
		 */
		if(indexdf[0] == '(')
		{
			indexdf++;
		}
 		/* Extract till the closing parenthesis */
		closing = strchr(indexdf, ')');
		*closing = '\0';

		column_name = pstrdup(indexdf);

		appendStringInfoString(&bufStr, (const char *)column_name);
 		column_name_list = lappend(column_name_list, bufStr.data);

		indexdf = closing + 1;
 	}
 	return column_name_list;
}

/*
 * replace_special_chars_fts_impl
 * Replace special characters in the input string with the unique hash
 */
char
*replace_special_chars_fts_impl(char *input_str) {
	size_t			input_len = strlen(input_str);
	char			*replacement = NULL;
	char            	*unique_hashes[5];
	const char		*special_chars[5] = {"~!&|@#$%^*+=\\;:<>?./", "`", "'", "_", "\n"};
	StringInfoData		output_str;
	
	for (int i = 0; i < 5; i++) {
		unique_hashes[i] = construct_unique_index_name("specialChars", psprintf("cat%d", i + 1));
	}
	
	initStringInfo(&output_str);

	for (size_t i = 0; i < input_len; i++) {
		replacement = NULL;

		for (int j = 0; j < 5; j++) {
			if (strchr(special_chars[j], input_str[i]) != NULL) {
				replacement = unique_hashes[j];
				break;
			}
		}
		if (replacement != NULL) {
			/* Check if the current special character is the only one in a sequence */
			bool is_single = true;
			size_t next_char_index = i + 1;

			if (next_char_index < input_len) {
				for (int k = 0; k < 5; k++) {
					const char *is_special_char = strchr(special_chars[k], input_str[next_char_index]);
					while ((next_char_index < input_len && isspace((unsigned char)input_str[next_char_index])) || (next_char_index < input_len && is_special_char != NULL)) {
						if (is_special_char != NULL) {
							is_single = false;
						}
						next_char_index++;
						is_special_char = next_char_index < input_len ? strchr(special_chars[k], input_str[next_char_index]) : NULL;
					}
				}
			}

			if (is_single) {
				/* Remove trailing whitespaces from output_str */
				while (output_str.len > 0 && isspace((unsigned char)output_str.data[output_str.len - 1])) {
					output_str.len--;
					output_str.data[output_str.len] = '\0';
				}

				/* Copy the replacement with removed spaces */
				if (strchr("`'_", input_str[i]) != NULL) {
					bool is_prev_space = (i > 0 && isspace((unsigned char)input_str[i - 1]));
					bool is_next_space = (i + 1 < input_len && isspace((unsigned char)input_str[i + 1]));
					if (is_prev_space && is_next_space) {
						appendStringInfo(&output_str, " %s ", replacement);
					} else if (is_prev_space) {
						appendStringInfo(&output_str, " %s", replacement);
					} else if (is_next_space) {
						appendStringInfo(&output_str, "%s ", replacement);
					} else {
						appendStringInfoString(&output_str, replacement);
					}
				} else {
					appendStringInfo(&output_str, " %s ", replacement);
				}
			} else {
				/* Append consecutive special characters group as they are */
				appendBinaryStringInfo(&output_str, &input_str[i], next_char_index - i);
			}

			/* Move the index to the end of the processed sequence */
			i = next_char_index - 1; 
		} else {
			appendStringInfoChar(&output_str, input_str[i]);
		}
	}

	/* Null-terminate the output string */
	appendStringInfoChar(&output_str, '\0');

	/* Free the allocated memory */
	for (int i = 0; i < 5; i++) {
		pfree(unique_hashes[i]);
	}

	return output_str.data;
}

/*
 * get_fulltext_index_name
 * Get the fulltext index name of a relation specified by OID
 */
char
*get_fulltext_index_name(Oid relid, const char *table_name)
{
    Relation        relation = RelationIdGetRelation(relid);
    List            *indexoidlist = RelationGetIndexList(relation);
	ListCell		*cell;
    char            *ft_index_name = NULL;
	char			*table_name_cpy = palloc(strlen(table_name) + 1);
    char            *temp_ft_index_name;

	strcpy(table_name_cpy, table_name);
	temp_ft_index_name = construct_unique_index_name("ft_index", table_name_cpy);
    foreach(cell, indexoidlist)
    {
        Oid indexOid = lfirst_oid(cell);
        ft_index_name = get_rel_name(indexOid);

        if (strcmp(ft_index_name, temp_ft_index_name) == 0)
            break;

        ft_index_name = NULL;
    }

    RelationClose(relation);
    list_free(indexoidlist);
	pfree(table_name_cpy);
    return ft_index_name;
}

/*
 * is_unique_index
 * Check if given index is unique index of a relation specified by OID
 */
bool
is_unique_index(Oid relid, const char *index_name)
{
    Relation        relation = RelationIdGetRelation(relid);
    List            *indexoidlist = RelationGetIndexList(relation);
	ListCell		*cell;
    bool            is_unique = false;
	int				unique_key_count = 0;

    foreach(cell, indexoidlist)
    {
        Oid indexOid = lfirst_oid(cell);
        char *name = get_rel_name(indexOid);

        if (strcmp(name, index_name) == 0)
        {
            HeapTuple       indexTuple = SearchSysCache1(INDEXRELID, ObjectIdGetDatum(indexOid));
            Form_pg_index   indexForm = (Form_pg_index) GETSTRUCT(indexTuple);

			/* Check if the key column is unique and is of single-key */
            if (indexForm->indisunique && indexForm->indrelid == relid && indexForm->indnkeyatts == 1)
            {
				/* Check if the key column is non-nullable */
                for (int i = 0; i < indexForm->indnatts; i++)
                {
					AttrNumber attnum = indexForm->indkey.values[i];
                    if (attnum != 0)
                    {
                        HeapTuple attTuple = SearchSysCache2(ATTNUM,
												ObjectIdGetDatum(relid),
                                                Int16GetDatum(attnum));
						if(HeapTupleIsValid(attTuple))
						{
							Form_pg_attribute attForm = (Form_pg_attribute) GETSTRUCT(attTuple);

							if (attForm->attnotnull)
							{
								unique_key_count++;
								if (unique_key_count > 1)
								{
									ReleaseSysCache(attTuple);
									break;
								}
							}
						}
                        ReleaseSysCache(attTuple);
                    }
                }

                if (unique_key_count == 1)
					is_unique = true;
			}

            ReleaseSysCache(indexTuple);
            break;
        }
    }

    RelationClose(relation);
    list_free(indexoidlist);
    return is_unique;
}

char
*gen_createfulltextindex_cmds(const char *table_name, const char *schema_name, const List *column_name, const char *index_name)
{
	StringInfoData query;

	initStringInfo(&query);

	if(list_length(column_name) > 32)
 	{
 		ereport(ERROR,
 			(errcode(ERRCODE_INVALID_OBJECT_DEFINITION),
 				errmsg("Full-text index creation with more than 32 columns is not currently supported in Babelfish.")));
 	}

	/*
	 * We prepare the following query to create a fulltext index.
	 *
	 * CREATE INDEX <index_name> ON <table_name> 
	 * USING gin(to_tsvector('fts_contains_simple', sys.replace_special_chars_fts(<column_name>)));
	 *
	 */
	appendStringInfo(&query, "CREATE INDEX \"%s\" ON ", index_name);
	if (schema_name == NULL || strlen(schema_name) == 0 || *schema_name == '\0')
		appendStringInfo(&query, "\"%s\"", table_name);
	else
		appendStringInfo(&query, "\"%s\".\"%s\"", schema_name, table_name);

	appendStringInfo(&query, "USING GIN(");
	for (int i = 0; i < list_length(column_name); i++)
	{
		char *col_name = (char *) list_nth(column_name, i);
		// Add column name
		appendStringInfo(&query, "to_tsvector('fts_contains_simple', sys.replace_special_chars_fts(\"%s\"))", col_name);
		if (i != list_length(column_name) - 1)
			appendStringInfo(&query, ", ");
	}
	appendStringInfo(&query, ")");

	return query.data;
}

char
*gen_dropfulltextindex_cmds(const char *index_name, const char *schema_name) 
{
	StringInfoData query;
	initStringInfo(&query);
	/*
	 * We prepare the following query to drop a fulltext index.
	 *
	 * DROP INDEX <index_name>
	 *
	 */
	appendStringInfo(&query, "DROP INDEX ");

	if (schema_name == NULL || strlen(schema_name) == 0 || *schema_name == '\0')
		appendStringInfo(&query, "\"%s\"", index_name);
	else
		appendStringInfo(&query, "\"%s\".\"%s\"", schema_name, index_name);
	return query.data;

}

/*
 * Helper function to execute ALTER ROLE command using
 * ProcessUtility(). Caller should make sure their
 * inputs are sanitized to prevent unexpected behaviour.
 */
void
exec_alter_role_cmd(char *query_str, RoleSpec *role)
{
	List	   *parsetree_list;
	Node	   *stmt;
	PlannedStmt *wrapper;

	parsetree_list = raw_parser(query_str, RAW_PARSE_DEFAULT);

	if (list_length(parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(parsetree_list))));

	/* Update the dummy statement with real values */
	stmt = parsetree_nth_stmt(parsetree_list, 0);

	/* Update dummy statement with real values */
	update_AlterRoleStmt(stmt, role);

	/* Run the built query */
	/* need to make a wrapper PlannedStmt */
	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = strlen(query_str);

	/* do this step */
	ProcessUtility(wrapper,
				   query_str,
				   false,
				   PROCESS_UTILITY_SUBCOMMAND,
				   NULL,
				   NULL,
				   None_Receiver,
				   NULL);

	/* make sure later steps can see the object created here */
	CommandCounterIncrement();
}

/*
 * Helper function to generate GRANT on SCHEMA subcommands.
 */
static List
*gen_grantschema_subcmds(const char *schema, const char *rolname, bool is_grant, bool with_grant_option, AclMode privilege)
{
	StringInfoData query;
	List	   *stmt_list;
	Node	   *stmt;
	int			expected_stmts = 2;
	int			i = 0;
	bool		owner_other_than_dbo = false;
	char 		*dbname = get_cur_db_name();
	const char	*dbo_role = get_dbo_role_name(dbname);
	const char	*db_owner_role = get_db_owner_name(dbname);
	const char	*schema_owner = GetUserNameFromId(get_owner_of_schema(schema), false);

	/*
	 * Don't need multiple ALTER DEFAULT PRIVILEGE statements, if:
	 * 1. If the schema owner is dbo
	 * 2. If the schema owner is db_owner (dbo_schema owner is a db_owner)
	 */
	if ((strcmp(dbo_role, schema_owner) != 0) && (strcmp(db_owner_role, schema_owner) != 0))
	{
		owner_other_than_dbo = true;
	}

	initStringInfo(&query);
	if (is_grant)
	{
		if (privilege == ACL_EXECUTE)
		{
			if (with_grant_option)
			{
				appendStringInfo(&query, "GRANT dummy ON ALL FUNCTIONS IN SCHEMA dummy TO dummy WITH GRANT OPTION; ");
				appendStringInfo(&query, "GRANT dummy ON ALL PROCEDURES IN SCHEMA dummy TO dummy WITH GRANT OPTION; ");
			}
			else
			{
				appendStringInfo(&query, "GRANT dummy ON ALL FUNCTIONS IN SCHEMA dummy TO dummy; ");
				appendStringInfo(&query, "GRANT dummy ON ALL PROCEDURES IN SCHEMA dummy TO dummy; ");
			}
		}
		else
		{
			if (with_grant_option)
				appendStringInfo(&query, "GRANT dummy ON ALL TABLES IN SCHEMA dummy TO dummy WITH GRANT OPTION; ");
			else
				appendStringInfo(&query, "GRANT dummy ON ALL TABLES IN SCHEMA dummy TO dummy; ");
			
			if (owner_other_than_dbo)
			{
				/* Grant ALTER DEFAULT PRIVILEGES on schema owner and dbo user. */
				appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES FOR ROLE dummy, dummy IN SCHEMA dummy GRANT dummy ON TABLES TO dummy; ");
			}
			else
				appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES IN SCHEMA dummy GRANT dummy ON TABLES TO dummy; ");
		}
	}
	else
	{
		if (privilege == ACL_EXECUTE)
		{
			appendStringInfo(&query, "REVOKE dummy ON ALL FUNCTIONS IN SCHEMA dummy FROM dummy; ");
			appendStringInfo(&query, "REVOKE dummy ON ALL PROCEDURES IN SCHEMA dummy FROM dummy; ");
		}
		else
		{
			appendStringInfo(&query, "REVOKE dummy ON ALL TABLES IN SCHEMA dummy FROM dummy; ");
			if (owner_other_than_dbo)
			{
				/* Grant ALTER DEFAULT PRIVILEGES on schema owner and dbo user. */
				appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES FOR ROLE dummy, dummy IN SCHEMA dummy REVOKE dummy ON TABLES FROM dummy; ");
			}
			else
				appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES IN SCHEMA dummy REVOKE dummy ON TABLES FROM dummy; ");
		}
	}
	stmt_list = raw_parser(query.data, RAW_PARSE_DEFAULT);
	if (list_length(stmt_list) != expected_stmts)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected %d statements, but got %d statements after parsing",
						expected_stmts, list_length(stmt_list))));
	/* Replace dummy elements in parsetree with real values */
	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantStmt(stmt, schema, NULL, rolname, privilege_to_string(privilege));

	stmt = parsetree_nth_stmt(stmt_list, i++);
	if (privilege == ACL_EXECUTE)
		update_GrantStmt(stmt, schema, NULL, rolname, privilege_to_string(privilege));
	else
	{
		if (owner_other_than_dbo)
		{
			update_AlterDefaultPrivilegesStmt(stmt, schema, dbo_role, schema_owner, rolname, privilege_to_string(privilege));
		}
		else
		{
			update_AlterDefaultPrivilegesStmt(stmt, schema, NULL, NULL, rolname, privilege_to_string(privilege));
		}
	}

	pfree(query.data);
	return stmt_list;
}

/*
 * Helper function to execute GRANT on SCHEMA subcommands using
 * ProcessUtility(). Caller should make sure their
 * inputs are sanitized to prevent unexpected behaviour.
 */
void
exec_grantschema_subcmds(const char *schema, const char *rolname, bool is_grant, bool with_grant_option, AclMode privilege)
{
	List		*parsetree_list;
	ListCell	*parsetree_item;
	const char *dbo_role;
	const char *dbname = get_cur_db_name();
	Oid 			save_userid;
	int 			save_sec_context;
	MigrationMode baseline_mode = is_user_database_singledb(dbname) ? SINGLE_DB : MULTI_DB;
	dbo_role = get_dbo_role_name_by_mode(dbname, baseline_mode);

	/* Need dbo user to execute the statements. */
	PG_TRY();
	{
		GetUserIdAndSecContext(&save_userid, &save_sec_context);
		SetUserIdAndSecContext(get_role_oid(dbo_role, true),
					save_sec_context | SECURITY_LOCAL_USERID_CHANGE);
		parsetree_list = gen_grantschema_subcmds(schema, rolname, is_grant, with_grant_option, privilege);
		/* Run all subcommands */
		foreach(parsetree_item, parsetree_list)
		{
			Node		*stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 0;

			/* do this step */
			ProcessUtility(wrapper,
						"(GRANT SCHEMA )",
						false,
						PROCESS_UTILITY_SUBCOMMAND,
						NULL,
						NULL,
						None_Receiver,
						NULL);
		}
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
	}
	PG_END_TRY();
}

AclMode
string_to_privilege(const char *privname)
{
	if (strcmp(privname, "insert") == 0)
		return ACL_INSERT;
	if (strcmp(privname, "select") == 0)
		return ACL_SELECT;
	if (strcmp(privname, "update") == 0)
		return ACL_UPDATE;
	if (strcmp(privname, "delete") == 0)
		return ACL_DELETE;
	if (strcmp(privname, "references") == 0)
		return ACL_REFERENCES;
	if (strcmp(privname, "execute") == 0)
		return ACL_EXECUTE;
	if (strcmp(privname, "truncate") == 0)
		return ACL_TRUNCATE;
	if (strcmp(privname, "maintain") == 0)
		return ACL_MAINTAIN;
	if (strcmp(privname, "trigger") == 0)
		return ACL_TRIGGER;
	if (strcmp(privname, "usage") == 0)
		return ACL_USAGE;
	else
		return 0;
}

const char *
privilege_to_string(AclMode privilege)
{
	switch (privilege)
	{
		case ACL_INSERT:
			return "insert";
		case ACL_SELECT:
			return "select";
		case ACL_UPDATE:
			return "update";
		case ACL_DELETE:
			return "delete";
		case ACL_REFERENCES:
			return "references";
		case ACL_EXECUTE:
			return "execute";
		default:
			elog(ERROR, "unrecognized privilege: %d", (int) privilege);
	}
	return NULL;
}

AccessPriv *
make_accesspriv_node(const char *priv_name)
{
	AccessPriv *n = makeNode(AccessPriv);

	Assert(priv_name != NULL || strlen(priv_name) != 0);

	n->priv_name = pstrdup(priv_name);
	n->cols = NIL;

	return n;
}

RoleSpec *
make_rolespec_node(const char *rolename)
{
	RoleSpec *n = makeNode(RoleSpec);

	Assert(rolename != NULL || strlen(rolename) != 0);

	n->roletype = ROLESPEC_CSTRING;
	n->location = -1;
	n->rolename = pstrdup(rolename);

	return n;
}

/* 
 * Returns the oid of schema owner.
 */
Oid
get_owner_of_schema(const char *schema)
{
	HeapTuple	tup;
	Form_pg_namespace nspform;
	Oid result;

	tup = SearchSysCache1(NAMESPACENAME, CStringGetDatum(schema));

	if (!HeapTupleIsValid(tup))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_SCHEMA),
				 errmsg("schema \"%s\" does not exist", schema)));

	nspform = (Form_pg_namespace) GETSTRUCT(tup);
	result = ((Oid) nspform->nspowner);
	ReleaseSysCache(tup);

	return result;
}

/*
 * exec_database_roles_subcmds:
 * Alter default privileges on all the objects in a schema to the db_datareader/db_datareader while creating a schema.
 */
void
exec_database_roles_subcmds(const char *schema)
{
	StringInfoData	query;
	char		*db_datareader;
	char		*db_datawriter;
	char		*db_ddladmin;
	char		*dbo_role;
	char		*db_owner;
	char		*schema_owner;
	const char	*dbname = get_current_pltsql_db_name();
	List		*stmt_list;
	int 		expected_stmts = 5;
	ListCell	*parsetree_item;
	Node		*stmts;
	int		i=0;
	Oid save_userid;
	int save_sec_context;

	db_datareader = get_db_datareader_name(dbname);
	db_datawriter = get_db_datawriter_name(dbname);
	db_ddladmin = get_db_ddladmin_role_name(dbname);
	dbo_role = get_dbo_role_name(dbname);
	db_owner = get_db_owner_name(dbname);

	GetUserIdAndSecContext(&save_userid, &save_sec_context);

	schema_owner = GetUserNameFromId(get_owner_of_schema(schema), false);

	initStringInfo(&query);

	/* Grant privileges to db_datareader */
	appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES FOR ROLE dummy, dummy IN SCHEMA dummy GRANT SELECT ON TABLES TO dummy; ");
	/* Grant privileges to db_datawriter */
	appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES FOR ROLE dummy, dummy IN SCHEMA dummy GRANT INSERT, UPDATE, DELETE ON TABLES TO dummy; ");
	appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES FOR ROLE dummy, dummy IN SCHEMA dummy GRANT UPDATE ON SEQUENCES TO dummy; ");
	/* Grant privileges to db_ddladmin */
	appendStringInfo(&query, "ALTER DEFAULT PRIVILEGES FOR ROLE dummy, dummy IN SCHEMA dummy GRANT TRUNCATE ON TABLES TO dummy; ");
	appendStringInfo(&query, "GRANT CREATE ON SCHEMA dummy TO dummy ; ");

	stmt_list = raw_parser(query.data, RAW_PARSE_DEFAULT);
	if (list_length(stmt_list) != expected_stmts)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected %d statements, but got %d statements after parsing",
						expected_stmts, list_length(stmt_list))));

	stmts = parsetree_nth_stmt(stmt_list, i++);
	update_AlterDefaultPrivilegesStmt(stmts, schema, schema_owner, dbo_role, db_datareader, NULL);

	stmts = parsetree_nth_stmt(stmt_list, i++);
	update_AlterDefaultPrivilegesStmt(stmts, schema, schema_owner, dbo_role, db_datawriter, NULL);
	stmts = parsetree_nth_stmt(stmt_list, i++);
	update_AlterDefaultPrivilegesStmt(stmts, schema, schema_owner, dbo_role, db_datawriter, NULL);

	stmts = parsetree_nth_stmt(stmt_list, i++);
	update_AlterDefaultPrivilegesStmt(stmts, schema, schema_owner, dbo_role, db_ddladmin, NULL);
	stmts = parsetree_nth_stmt(stmt_list, i++);
	update_GrantStmt(stmts, schema, NULL, db_ddladmin, NULL);

	PG_TRY();
	{
		SetUserIdAndSecContext(get_bbf_role_admin_oid(), save_sec_context | SECURITY_LOCAL_USERID_CHANGE);
		/* Run all subcommands */
		foreach(parsetree_item, stmt_list)
		{
			Node		*stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 0;

			/* do this step */
			ProcessUtility(wrapper,
						ALTER_DEFAULT_PRIVILEGES,
						false,
						PROCESS_UTILITY_SUBCOMMAND,
						NULL,
						NULL,
						None_Receiver,
						NULL);
		}
		CommandCounterIncrement();
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
		pfree(db_datareader);
		pfree(db_datawriter);
		pfree(db_ddladmin);
		pfree(dbo_role);
		pfree(db_owner);
	}
	PG_END_TRY();
	pfree(query.data);
}

void
throw_error_for_fixed_db_role(char *rolname, char *dbname)
{
	if (rolname != NULL &&
		IS_FIXED_DB_PRINCIPAL(get_authid_user_ext_original_name(rolname, dbname, false)))
	{
		ereport(ERROR, (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
			errmsg("Cannot grant, deny or revoke permissions to or from special roles.")));
	}
}

void
update_ReassignOwnedStmt(Node *n, const char* old_role, const char* new_role)
{
	ReassignOwnedStmt *stmt = (ReassignOwnedStmt *) n;
	RoleSpec   *old_rolespec = make_rolespec_node(old_role);
	RoleSpec   *new_rolespec = make_rolespec_node(new_role);

	if (!IsA(stmt, ReassignOwnedStmt))
		ereport(ERROR, (errcode(ERRCODE_SYNTAX_ERROR), errmsg("query is not a ReassignOwnedStmt")));

	stmt->roles = list_make1(old_rolespec);
	stmt->newrole = new_rolespec;
}

void
update_GrantRoleStmtByName(Node *n, const char *granted_role, const char *grantee_role)
{
	AccessPriv	*granted_rolespec = make_accesspriv_node(granted_role);
	RoleSpec	*grantee_rolespec = make_rolespec_node(grantee_role);

	update_GrantRoleStmt(n, list_make1(granted_rolespec), list_make1(grantee_rolespec), NULL);
}

/*
 * downcase_truncate_split_object_name:
 * Resolve the four part object name. Downcase and truncate identifier if needed.
 * Specify NULL for any of the server_name, db_name, schema_name, object_name if
 * we don't need to resolve them.
 */
void
downcase_truncate_split_object_name(char *four_part_object_name, char **server_name,
									char **db_name, char **schema_name, char **object_name)
{
	char **splited_object_name;
	char *temp_server_name;
	char *temp_db_name;
	char *temp_schema_name;
	char *temp_object_name;

	/* Resolve the four part name. */
	splited_object_name = split_object_name(four_part_object_name);
	temp_server_name = splited_object_name[0];
	temp_db_name = splited_object_name[1];
	temp_schema_name = splited_object_name[2];
	temp_object_name = splited_object_name[3];

	/* Downcase identifier if needed. */
	if (pltsql_case_insensitive_identifiers)
	{
		temp_server_name = downcase_identifier(temp_server_name, strlen(temp_server_name), false, false);
		temp_db_name = downcase_identifier(temp_db_name, strlen(temp_db_name), false, false);
		temp_schema_name = downcase_identifier(temp_schema_name, strlen(temp_schema_name), false, false);
		temp_object_name = downcase_identifier(temp_object_name, strlen(temp_object_name), false, false);
		for (int j = 0; j < 4; j++)
			pfree(splited_object_name[j]);
	}
	else
		pfree(splited_object_name[0]);

	pfree(splited_object_name);

	/* Truncate identifiers if needed. */
	truncate_tsql_identifier(temp_server_name);
	truncate_tsql_identifier(temp_db_name);
	truncate_tsql_identifier(temp_schema_name);
	truncate_tsql_identifier(temp_object_name);

	if (server_name != NULL)
		*server_name = temp_server_name;
	if (db_name != NULL)
		*db_name = temp_db_name;
	if (schema_name != NULL)
		*schema_name = temp_schema_name;
	if (object_name != NULL)
		*object_name = temp_object_name;
}

/*
 * Get owner OID for a relation
 */
Oid
get_rel_owner(Oid relid)
{
    HeapTuple   tuple;
    Oid         owner;

	Assert(OidIsValid(relid)); 

    /* Get relation tuple from pg_class */
    tuple = SearchSysCache1(RELOID, ObjectIdGetDatum(relid));
    if (!HeapTupleIsValid(tuple))
        elog(ERROR, "cache lookup failed for relation %u", relid);

    /* Get owner from tuple */
    owner = ((Form_pg_class) GETSTRUCT(tuple))->relowner;

    /* Release tuple */
    ReleaseSysCache(tuple);

    return owner;
}

/*
 * Get owner OID for a function
 */
Oid
get_func_owner(Oid funcid)
{
	HeapTuple	tp;

	Assert(OidIsValid(funcid));  

	tp = SearchSysCache1(PROCOID, ObjectIdGetDatum(funcid));
	if (HeapTupleIsValid(tp))
	{
		Form_pg_proc functup = (Form_pg_proc) GETSTRUCT(tp);
		Oid			result;

		result = functup->proowner;
		ReleaseSysCache(tp);
		return result;
	}
	else
		return InvalidOid;
}

/*
 * Retuns function oid which is cached at the start of every function/proc call
 * only if we are currently in function/proc execution
 */
Oid
get_current_func_oid(void)
{
	if (!pltsql_support_tsql_transactions())
		return InvalidOid;

	/*
	 * During an INSERT EXEC flush the inline handler pushes its own (anonymous
	 * batch) estate, so fall back to insert_exec_flush_estate (the procedure
	 * that issued the INSERT EXEC) to keep ownership chaining intact.
	 */
	if (insert_exec_flush_estate != NULL)
		return (insert_exec_flush_estate->func) ?
			insert_exec_flush_estate->func->fn_oid : InvalidOid;

	/*
	* Fetch the top procedure excution state from execution state call stack
	* and get the owner of that procedure. Top entry in stack will have
	* fn_oid and fn_owner value set.
	*/
	if (!exec_state_call_stack ||
		!exec_state_call_stack->estate ||
		!exec_state_call_stack->estate->func)
		return InvalidOid;

	return exec_state_call_stack->estate->func->fn_oid;
}

extern bool
is_valid_func_ownership_chain(void *expr, Oid objectOwnerId)
{
	Oid immediate_parent_func = InvalidOid;

	if (!pltsql_enable_ownership_chaining)
		return false;

	Assert(OidIsValid(objectOwnerId)); 

	if (IsA(expr, FuncExpr))
	{
		FuncExpr *fexpr = (FuncExpr *)expr;
		if (fexpr->insideView == PNODE_OUTSIDE_VIEW)
		{
			immediate_parent_func = get_current_func_oid();
		}
	}
	else if (IsA(expr, RTEPermissionInfo))
	{
		RTEPermissionInfo *perminfo = (RTEPermissionInfo *)expr;
		if (perminfo->insideView == PNODE_OUTSIDE_VIEW)
		{
			immediate_parent_func = get_current_func_oid();
		}
	}
	return (OidIsValid(immediate_parent_func) && (get_func_owner(immediate_parent_func) == objectOwnerId));
}

/*
 * restrict_alter_owner_stmt
 * Blocks ALTER OWNER statements from PG endpoint on TSQL objects.
 */
void
restrict_alter_owner_stmt(AlterOwnerStmt *stmt)
{
    Oid			schema_oid = InvalidOid;
    char		*schema_name = NULL;
    ObjectAddress	address;
    Relation		relation = NULL;
    Node			*object = stmt->object;

    /* Only handle specific object types */
    if (stmt->objectType != OBJECT_TYPE && stmt->objectType != OBJECT_SCHEMA &&
        stmt->objectType != OBJECT_FUNCTION && stmt->objectType != OBJECT_PROCEDURE)
        return;
    
    /* For OBJECT_TYPE, convert List to TypeName if needed */
    if (stmt->objectType == OBJECT_TYPE && IsA(stmt->object, List))
    {
        TypeName *typename = makeTypeNameFromNameList((List *) stmt->object);
        object = (Node *) typename;
    }
    
    /* Get object address to determine schema */
    address = get_object_address(stmt->objectType, object, &relation, AccessShareLock, false);
    
    if (stmt->objectType == OBJECT_SCHEMA)
    {
		/* For schema objects, the object itself is the schema */
        schema_oid = address.objectId;
    }
    else
    {
		/* For other objects, get their containing schema */
        schema_oid = get_object_namespace(&address);
    }

	if (!OidIsValid(schema_oid))
	{
		if (relation)
			RelationClose(relation);
		return;
	}
    
    schema_name = get_namespace_name(schema_oid);
    if (relation)
        RelationClose(relation);
    
    if (!schema_name)
        return;

    /* Check if it's a Babelfish schema */
    if (physical_schema_name_exists(schema_name))
    {
        pfree(schema_name);
        ereport(ERROR,
                (errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
                 errmsg("ALTER .. OWNER .. is blocked in PG dialect on TSQL objects. Please set babelfishpg_tsql.enable_alter_owner_from_pg to true to enable.")));
    }
}

/*
 * restrict_alter_table_stmt  
 * Blocks ALTER TABLE statements from PG dialect on TSQL objects.
 * Extracts schema name from the table relation and checks if it belongs to Babelfish.
 */
void
restrict_alter_table_stmt(AlterTableStmt *stmt)
{
    char *schema_name = NULL;
    Oid schema_oid = InvalidOid;
    ListCell *lcmd;

    /* Skip if this is ALTER VIEW - handled with babelfishpg_tsql.enable_create_alter_view_from_pg */
    if (stmt->objtype == OBJECT_VIEW)
        return;

    /* Extract schema from RangeVar */
    if (stmt->relation)
    {
        if (stmt->relation->schemaname)
            schema_name = stmt->relation->schemaname;
        else
        {
            schema_oid = RangeVarGetRelid(stmt->relation, AccessExclusiveLock, true);
            if (OidIsValid(schema_oid))
                schema_name = get_namespace_name(schema_oid);
        }
    }

    /* Check if any command is AT_ChangeOwner */
    foreach(lcmd, stmt->cmds)
    {
        AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lcmd);
        if (cmd->subtype != AT_ChangeOwner)
            continue;

        /* Check if it's a Babelfish schema */
        if (schema_name && physical_schema_name_exists(schema_name))
        {
            ereport(ERROR,
                    (errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
                     errmsg("ALTER .. OWNER .. is blocked in PG dialect on TSQL objects. Please set babelfishpg_tsql.enable_alter_owner_from_pg to true to enable.")));
        }
    }
}

/*
 * Blocks RENAME of TSQL functions/procedures, and the sys and
 * information_schema_tsql schemas from the PG endpoint.
 */
void
restrict_rename_stmt(RenameStmt *rename_stmt)
{
	switch (rename_stmt->renameType)
	{
		case OBJECT_ROUTINE:
		case OBJECT_FUNCTION:
		case OBJECT_PROCEDURE:
			{
				ObjectAddress	address;
				Relation		relation = NULL;
				Oid				schema_oid;
				char		   *schema_name;

				address = get_object_address(rename_stmt->renameType, rename_stmt->object,
											 &relation, AccessShareLock, false);
				schema_oid = get_object_namespace(&address);
				if (relation)
					RelationClose(relation);

				if (!OidIsValid(schema_oid))
					return;

				schema_name = get_namespace_name(schema_oid);
				if (!schema_name)
					return;

				/* Only objects in a Babelfish schema */
				if (physical_schema_name_exists(schema_name))
				{
					ereport(ERROR,
							(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							 errmsg("ALTER .. RENAME .. is blocked in PG dialect on TSQL object \"%s\".",
								NameListToString(((ObjectWithArgs *) rename_stmt->object)->objname))));
				}
				pfree(schema_name);
				break;
			}
		case OBJECT_SCHEMA:
			{
				/*
				 * User T-SQL schemas are already covered by
				 * check_extra_schema_restrictions(), system schemas are not
				 * tracked in babelfish_namespace_ext, so guard them by name.
				 */
				if (rename_stmt->subname &&
					(strncmp(rename_stmt->subname, SYS_SCHEMA_NAME, sizeof(SYS_SCHEMA_NAME)) == 0 ||
					 strncmp(rename_stmt->subname, INFORMATION_SCHEMA_TSQL_NAME, sizeof(INFORMATION_SCHEMA_TSQL_NAME)) == 0))
					ereport(ERROR,
							(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
							 errmsg("ALTER SCHEMA .. RENAME .. is blocked in PG dialect on Babelfish system schema \"%s\".", rename_stmt->subname)));
				break;
			}
		default:
			break;
	}
}

/*
 * RangeVarGetRelidExtended callback for restrict_alter_object_schema_stmt:
 * the ownership check of ALTER TABLE, so that only a user who may alter the
 * relation can lock it.
 */
static void
alter_object_schema_owner_callback(const RangeVar *rv, Oid relid, Oid oldrelid,
								   void *arg)
{
	Oid			nspid;

	nspid = get_rel_namespace(relid);
	if (!OidIsValid(nspid))
		return;					/* concurrently dropped */

	if (!object_ownercheck(RelationRelationId, relid, GetUserId()) &&
		!IS_BBF_DB_DDLADMIN(nspid))
		aclcheck_error(ACLCHECK_NOT_OWNER,
					   get_relkind_objtype(get_rel_relkind(relid)),
					   rv->relname);
}

/*
 * Blocks SET SCHEMA of TSQL tables, functions and procedures from the PG
 * endpoint.
 */
void
restrict_alter_object_schema_stmt(AlterObjectSchemaStmt *altschstmt)
{
	Oid			schema_oid;
	char	   *schema_name;
	char	   *object_name;

	if (altschstmt->objectType == OBJECT_TABLE)
	{
		Oid			relid;

		/*
		 * Take the lock ALTER TABLE takes, so that the relation checked here
		 * cannot be dropped or moved before it runs. A missing table is left
		 * for it to report.
		 */
		relid = RangeVarGetRelidExtended(altschstmt->relation, AccessExclusiveLock,
										 RVR_MISSING_OK,
										 alter_object_schema_owner_callback,
										 NULL);
		if (!OidIsValid(relid))
			return;

		schema_oid = get_rel_namespace(relid);
		object_name = altschstmt->relation->relname;
	}
	else if (altschstmt->objectType == OBJECT_PROCEDURE ||
			 altschstmt->objectType == OBJECT_FUNCTION ||
			 altschstmt->objectType == OBJECT_ROUTINE)
	{
		Relation	relation = NULL;
		ObjectAddress address;

		address = get_object_address(altschstmt->objectType, altschstmt->object,
									 &relation, AccessShareLock, false);

		schema_oid = get_object_namespace(&address);
		if (relation)
			RelationClose(relation);

		object_name = NameListToString(((ObjectWithArgs *) altschstmt->object)->objname);
	}
	else
		return;

	if (!OidIsValid(schema_oid))
		return;

	/* source schema */
	schema_name = get_namespace_name(schema_oid);
	if (!schema_name)
		return;

	/* Block moving objects FROM a Babelfish schema */
	if (physical_schema_name_exists(schema_name))
	{
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("ALTER .. SET SCHEMA .. is blocked in PG dialect on TSQL object \"%s\" from schema \"%s\".",
						object_name, schema_name)));
	}
	pfree(schema_name);

	/* destination schema */
	schema_name = altschstmt->newschema;
	if (!schema_name)
		return;

	/* Block moving objects TO a Babelfish schema as well */
	if (physical_schema_name_exists(schema_name))
	{
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("ALTER .. SET SCHEMA .. is blocked in PG dialect on object \"%s\" to TSQL schema \"%s\".",
						object_name, schema_name)));
	}
}


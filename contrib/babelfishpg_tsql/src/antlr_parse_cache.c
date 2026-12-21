/*-------------------------------------------------------------------------
 *
 * antlr_parse_cache.c
 *    ANTLR parse cache for stored routines. The parse tree, the datums and
 *    the settings they were parsed under are kept in babelfish_function_ext
 *    and restored on the next compile. The batch cache is in
 *    antlr_batch_parse_cache.c; both use the settings bytes from guc.c.
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include "access/heapam.h"
#include "access/htup_details.h"
#include "access/table.h"
#include "access/xact.h"
#include "catalog/indexing.h"
#include "catalog/pg_collation.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "common/hashfn.h"
#include "funcapi.h"
#include "miscadmin.h"
#include "utils/acl.h"
#include "utils/builtins.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/rel.h"
#include "utils/snapmgr.h"
#include "utils/syscache.h"

#include "antlr_batch_parse_cache.h"
#include "antlr_parse_cache.h"
#include "babelfish_version.h"
#include "catalog.h"
#include "guc.h"
#include "multidb.h"
#include "pltsql.h"
#include "session.h"
#include "pltsql_node/pltsql_serialize.h"

extern bool babelfish_dump_restore;

/*
 * True if the type (cacheid TYPEOID) or collation (COLLOID) with this OID
 * exists. Also sets its namespace in *nspid and its name in *name, for each
 * one that is not NULL, so a caller that only checks existence passes NULL
 * for both. The routine and batch parse caches use it to check cached
 * datums, each with its own rule.
 */
bool
lookup_type_or_collation(int cacheid, Oid oid, Oid *nspid, NameData *name)
{
	HeapTuple	tp;
	Oid			nsp;
	const char *nm;

	Assert(cacheid == TYPEOID || cacheid == COLLOID);
	tp = SearchSysCache1(cacheid, ObjectIdGetDatum(oid));
	if (!HeapTupleIsValid(tp))
		return false;
	if (cacheid == TYPEOID)
	{
		nsp = ((Form_pg_type) GETSTRUCT(tp))->typnamespace;
		nm = NameStr(((Form_pg_type) GETSTRUCT(tp))->typname);
	}
	else
	{
		nsp = ((Form_pg_collation) GETSTRUCT(tp))->collnamespace;
		nm = NameStr(((Form_pg_collation) GETSTRUCT(tp))->collname);
	}
	if (nspid != NULL)
		*nspid = nsp;
	if (name != NULL)
		namestrcpy(name, nm);
	ReleaseSysCache(tp);

	return true;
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
 * The session settings that change the parse, as the routine cache row keeps
 * them: the same bytes the batch cache stores, built behind a varlena header
 * so the buffer is the value and needs no copy.
 */
static bytea *
routine_antlr_parse_settings(void)
{
	StringInfoData buf;

	initStringInfo(&buf);
	appendStringInfoSpaces(&buf, VARHDRSZ);
	(void) pltsql_antlr_parse_settings_image(&buf);
	SET_VARSIZE(buf.data, buf.len);
	return (bytea *) buf.data;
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

	/* CREATE-time round-trip validation: deserialize and compare with original */
	if (pltsql_validate_antlr_parse_cache)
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
	 * The tree was parsed in this statement, so the current settings are the
	 * ones it was parsed under.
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
	 * Before the upgrade script adds the settings column, a tree written here
	 * could never be served, so skip it.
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
			case PLTSQL_DTYPE_REC:
				{
					PLtsql_type *dtype;
					Oid			compositeoid;

					if (d->dtype == PLTSQL_DTYPE_TBL)
					{
						dtype = ((PLtsql_tbl *) d)->datatype;
						compositeoid = ((PLtsql_tbl *) d)->tbltypeid;
					}
					else
					{
						dtype = ((PLtsql_rec *) d)->datatype;
						compositeoid = ((PLtsql_rec *) d)->rectypeid;
					}
					if (!cached_datum_type_is_current(dtype) ||
						(OidIsValid(compositeoid) &&
						 !lookup_type_or_collation(TYPEOID, compositeoid, NULL, NULL)))
						return false;
				}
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
 * Sets *out_keep_row when the row holds a tree that is still right for callers
 * with other settings, so the caller parses again but leaves the row alone.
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
	 * Check 2: a tree parsed under other session settings can skip an error or
	 * read a name differently, so the stored settings must equal this
	 * session's. A row without settings holds no tree, and the caller parses
	 * and writes it. On a mismatch the stored tree is still right for callers
	 * with its settings, so the caller keeps the row; rewriting it would make
	 * callers with different settings take turns rewriting one row.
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

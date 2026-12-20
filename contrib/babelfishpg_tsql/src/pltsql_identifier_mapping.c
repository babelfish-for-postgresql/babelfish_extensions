/*-------------------------------------------------------------------------
 *
 * pltsql_identifier_mapping.c
 *	  CRUD helpers for the sys.babelfish_identifier_mapping catalog.
 *
 * SQL Server allows identifiers up to 128 bytes (sysname) while PostgreSQL
 * truncates at NAMEDATALEN (63 bytes). When a T-SQL identifier exceeds the PG
 * limit its physical name is rewritten (truncated with a hash suffix) or
 * downcased, which would otherwise surface to users through the sys.* catalog
 * views and sp_rename. sys.babelfish_identifier_mapping maps the physical
 * (truncated/downcased) name back to the original name the user typed, for
 * constraints, sequences, user-defined types and procedure/function
 * parameters.
 *
 * These are the catalog CRUD helpers (insert / lookup / delete / update /
 * clean-up); the DDL-time "store" logic that extracts the original name from
 * the statement text lives with the ProcessUtility hooks in pl_handler.c.
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include "miscadmin.h"
#include "access/genam.h"
#include "access/heapam.h"
#include "access/htup_details.h"
#include "access/stratnum.h"
#include "access/table.h"
#include "catalog/dependency.h"
#include "catalog/indexing.h"
#include "catalog/namespace.h"
#include "catalog/objectaccess.h"
#include "catalog/objectaddress.h"
#include "catalog/pg_am.h"
#include "catalog/pg_attrdef.h"
#include "catalog/pg_attribute.h"
#include "catalog/pg_class.h"
#include "catalog/pg_constraint.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "commands/defrem.h"
#include "commands/extension.h"
#include "commands/tablecmds.h"
#include "mb/pg_wchar.h"
#include "nodes/makefuncs.h"
#include "nodes/parsenodes.h"
#include "parser/analyze.h"
#include "parser/scansup.h"
#include "tcop/dest.h"
#include "tcop/utility.h"
#include "utils/acl.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/formatting.h"
#include "utils/lsyscache.h"
#include "utils/rel.h"
#include "utils/syscache.h"

#include "catalog.h"
#include "multidb.h"
#include "pltsql.h"

extern bool babelfish_dump_restore;
extern int	sql_dialect;
extern void pltsql_post_expand_star(ParseState *pstate, ColumnRef *cref, List *l);

Oid
get_bbf_ident_mapping_oid(void)
{
	if (!OidIsValid(bbf_ident_mapping_oid))
		bbf_ident_mapping_oid = get_relname_relid(BBF_IDENT_MAPPING_TABLE_NAME,
												  get_namespace_oid("sys", false));
	return bbf_ident_mapping_oid;
}

Oid
get_bbf_ident_mapping_idx_oid(void)
{
	if (!OidIsValid(bbf_ident_mapping_idx_oid))
		bbf_ident_mapping_idx_oid = get_relname_relid(BBF_IDENT_MAPPING_IDX_NAME,
													  get_namespace_oid("sys", false));
	return bbf_ident_mapping_idx_oid;
}

static Oid
get_bbf_ident_mapping_name_idx_oid(void)
{
	if (!OidIsValid(bbf_ident_mapping_name_idx_oid))
		bbf_ident_mapping_name_idx_oid = get_relname_relid(BBF_IDENT_MAPPING_NAME_IDX_NAME,
														   get_namespace_oid("sys", false));
	return bbf_ident_mapping_name_idx_oid;
}

/*
 * bbf_ident_mapping_catalog_oid - Map a BbfIdentMappingObjType to the
 * pg_catalog_type OID stored in the mapping catalog. Centralizes the
 * object-class -> catalog-OID mapping so callers pass the logical object type
 * and never repeat the OID selection.
 */
static Oid
bbf_ident_mapping_catalog_oid(BbfIdentMappingObjType objtype)
{
	switch (objtype)
	{
		case BBF_IDENT_CONSTRAINT:
			return ConstraintRelationId;
		case BBF_IDENT_SEQUENCE:
			return RelationRelationId;
		case BBF_IDENT_TYPE:
			return TypeRelationId;
		case BBF_IDENT_PARAMETER:
			return ProcedureRelationId;
		case BBF_IDENT_DEFAULT:
			return AttrDefaultRelationId;
	}
	/* Should be unreachable; keep the compiler happy. */
	elog(ERROR, "unexpected babelfish_identifier_mapping object type: %d",
		 (int) objtype);
	return InvalidOid;
}

/*
 * Every scan of the mapping catalog matches the leading nkeys columns of its
 * primary key (schema, object type, parent, name), so the keys are built in
 * one place. Arguments past the last key are not read, and a missing parent
 * is an empty name. The keys point into names, which must outlive the scan.
 */
static void
init_bbf_ident_mapping_keys(ScanKey skey, NameData *names, int nkeys,
							const char *nspname,
							BbfIdentMappingObjType objtype,
							const char *parent_name,
							const char *truncated_name)
{
	namestrcpy(&names[0], nspname);
	ScanKeyInit(&skey[0], Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&names[0]));
	if (nkeys > 1)
		ScanKeyInit(&skey[1], Anum_bbf_ident_mapping_pg_catalog_type,
					BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(bbf_ident_mapping_catalog_oid(objtype)));
	if (nkeys > 2)
	{
		namestrcpy(&names[1], parent_name ? parent_name : "");
		ScanKeyInit(&skey[2], Anum_bbf_ident_mapping_parent_name,
					BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&names[1]));
	}
	if (nkeys > 3)
	{
		namestrcpy(&names[2], truncated_name);
		ScanKeyInit(&skey[3], Anum_bbf_ident_mapping_truncated_name,
					BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&names[2]));
	}
}

/*
 * Records the name to show for an object whose name was cut to fit, or for
 * the DEFAULT of a column.
 */
void
insert_bbf_ident_mapping(const char *truncated_name,
								const char *original_name,
								const char *nspname,
								BbfIdentMappingObjType objtype,
								const char *parent_name)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[4];
	NameData	names[3];
	HeapTuple	oldtup;
	HeapTuple	tuple;
	bool		same = false;
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	bool		replaces[BBF_IDENT_MAPPING_NUM_COLS];

	/*
	 * Most rows exist only for names cut to fit NAMEDATALEN, so a name equal
	 * to its key needs no row. A DEFAULT row keys on its column instead, and
	 * its name may equal the column's name.
	 */
	if (original_name == NULL ||
		(objtype != BBF_IDENT_DEFAULT &&
		 strcmp(original_name, truncated_name) == 0))
		return;

	/*
	 * parent_name must be the PHYSICAL name (<= NAMEDATALEN-1 bytes). It is
	 * written and looked up via namestrcpy, which silently truncates without a
	 * hash suffix, and the DROP cleanup path keys on the physical name. If a
	 * caller ever passes a parse-tree name >= NAMEDATALEN, the insert and
	 * delete keys would diverge and leave a stale row. Asserts are compiled
	 * out in release builds, so enforce this with a real check + error.
	 */
	if (parent_name && strlen(parent_name) >= NAMEDATALEN)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("parent name \"%s\" for babelfish_identifier_mapping exceeds the maximum identifier length",
						parent_name)));

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	/*
	 * A row with this key may exist already. If it holds the same name, the
	 * object is being stored again (CREATE OR REPLACE) and there is nothing
	 * to do. A different name was left by a drop made outside T-SQL, and the
	 * new object must not show it, so it is replaced.
	 */
	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);
	init_bbf_ident_mapping_keys(scanKey, names, 4, nspname, objtype,
								parent_name, truncated_name);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 4, scanKey);
	oldtup = systable_getnext(scan);
	if (HeapTupleIsValid(oldtup))
	{
		bool		isNull;
		Datum		stored = heap_getattr(oldtup,
										  Anum_bbf_ident_mapping_original_name,
										  RelationGetDescr(rel), &isNull);

		if (!isNull)
		{
			char	   *old_name = TextDatumGetCString(stored);

			same = strcmp(old_name, original_name) == 0;
			pfree(old_name);
		}
	}

	if (!same)
	{
		MemSet(nulls, false, sizeof(nulls));
		values[Anum_bbf_ident_mapping_original_name - 1] = CStringGetTextDatum(original_name);
		if (HeapTupleIsValid(oldtup))
		{
			MemSet(replaces, false, sizeof(replaces));
			replaces[Anum_bbf_ident_mapping_original_name - 1] = true;
			tuple = heap_modify_tuple(oldtup, RelationGetDescr(rel), values,
									  nulls, replaces);
			CatalogTupleUpdate(rel, &oldtup->t_self, tuple);
		}
		else
		{
			NameData	nspname_data;
			NameData	truncated_namedata;
			NameData	parent_namedata;

			namestrcpy(&nspname_data, nspname);
			namestrcpy(&truncated_namedata, truncated_name);
			namestrcpy(&parent_namedata, parent_name ? parent_name : "");
			values[Anum_bbf_ident_mapping_nspname - 1] = NameGetDatum(&nspname_data);
			values[Anum_bbf_ident_mapping_pg_catalog_type - 1] =
				ObjectIdGetDatum(bbf_ident_mapping_catalog_oid(objtype));
			values[Anum_bbf_ident_mapping_truncated_name - 1] = NameGetDatum(&truncated_namedata);
			values[Anum_bbf_ident_mapping_parent_name - 1] = NameGetDatum(&parent_namedata);
			tuple = heap_form_tuple(RelationGetDescr(rel), values, nulls);
			CatalogTupleInsert(rel, tuple);
		}
		heap_freetuple(tuple);
	}

	systable_endscan(scan);
	table_close(rel, RowExclusiveLock);

	if (!same)
		CommandCounterIncrement();
}

/*
 * lookup_bbf_ident_mapping - Look up the original name for a truncated identifier.
 * Returns a palloc'd string, or NULL if not found.
 */
char *
lookup_bbf_ident_mapping(const char *truncated_name,
								const char *nspname,
								BbfIdentMappingObjType objtype,
								const char *parent_name)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[4];
	HeapTuple	tuple;
	char	   *result = NULL;
	NameData	names[3];

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return NULL;

	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);

	/*
	 * All four key columns are known here, so scan the primary-key index for
	 * an exact match. This is only reached on DDL paths (CREATE/ALTER of
	 * constraints, parameters, sequences and types), never on the DML or query
	 * hot path, so a direct catalog lookup is preferable to a dedicated
	 * syscache.
	 */
	init_bbf_ident_mapping_keys(scanKey, names, 4, nspname, objtype,
								parent_name, truncated_name);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 4, scanKey);

	tuple = systable_getnext(scan);
	if (HeapTupleIsValid(tuple))
	{
		bool		isNull;
		Datum		datum;

		datum = heap_getattr(tuple, Anum_bbf_ident_mapping_original_name,
							 RelationGetDescr(rel), &isNull);
		if (!isNull)
			result = TextDatumGetCString(datum);
	}

	systable_endscan(scan);
	table_close(rel, AccessShareLock);

	return result;
}

/*
 * delete_bbf_ident_mapping - Delete babelfish_identifier_mapping entries.
 *
 * Overloaded on truncated_name:
 *   - truncated_name != NULL: delete the single row matching the full primary
 *     key (truncated_name, nspname, pg_catalog_type, parent_name), using the PK
 *     index. Used when dropping/renaming a specific mapped object.
 *   - truncated_name == NULL: delete every row matching
 *     (nspname, pg_catalog_type, parent_name). Used when dropping a parent
 *     object (e.g. all constraints of a table, all parameters of a routine).
 */
void
delete_bbf_ident_mapping(const char *truncated_name,
								const char *nspname,
								BbfIdentMappingObjType objtype,
								const char *parent_name)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[4];
	NameData	names[3];
	HeapTuple	tuple;
	int			nkeys = truncated_name ? 4 : 3;

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	/*
	 * One object and all objects of a parent both match a leading part of the
	 * primary key, so the index finds them without reading the whole catalog.
	 */
	init_bbf_ident_mapping_keys(scanKey, names, nkeys, nspname, objtype,
								parent_name, truncated_name);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, nkeys, scanKey);
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
		CatalogTupleDelete(rel, &tuple->t_self);
	systable_endscan(scan);

	table_close(rel, RowExclusiveLock);

	CommandCounterIncrement();
}

/*
 * delete_bbf_ident_mapping_for_drop - Single entry point for DROP-time
 * cleanup of babelfish_identifier_mapping. Given the T-SQL object type being
 * dropped, it selects both the mapped object class and the correct delete form
 * internally, so the DROP handler has one call site instead of a per-type
 * branch that each open-codes the enum and by-name/by-parent choice:
 *
 *   - TABLE:              delete every constraint row owned by the table
 *                         (by-parent, parent_name = physical table name).
 *   - SEQUENCE / TYPE:    delete the single row for the object itself
 *                         (by-name, truncated_name = physical object name).
 *   - PROCEDURE/FUNCTION: delete every parameter row owned by the routine
 *                         (by-parent, parent_name = physical routine name).
 *
 * Object types with no mapped identifiers (e.g. VIEW) are a no-op.
 */
void
delete_bbf_ident_mapping_for_drop(ObjectType removeType,
								  const char *schema_name,
								  const char *major_name)
{
	if (schema_name == NULL || major_name == NULL)
		return;

	switch (removeType)
	{
		case OBJECT_TABLE:
			/* All constraints and DEFAULT names of the table. */
			delete_bbf_ident_mapping(NULL, schema_name,
									 BBF_IDENT_CONSTRAINT, major_name);
			delete_bbf_ident_mapping(NULL, schema_name,
									 BBF_IDENT_DEFAULT, major_name);
			break;
		case OBJECT_SEQUENCE:
			/* The sequence itself. */
			delete_bbf_ident_mapping(major_name, schema_name,
									 BBF_IDENT_SEQUENCE, NULL);
			break;
		case OBJECT_TYPE:
			/* The type itself. */
			delete_bbf_ident_mapping(major_name, schema_name,
									 BBF_IDENT_TYPE, NULL);
			break;
		case OBJECT_PROCEDURE:
		case OBJECT_FUNCTION:
			/* All parameters of the routine, keyed on the routine as parent. */
			delete_bbf_ident_mapping(NULL, schema_name,
									 BBF_IDENT_PARAMETER, major_name);
			break;
		default:
			/* No mapped identifiers for other object types (e.g. VIEW). */
			break;
	}
}

/*
 * Rows key on the physical names of their parent and, for a DEFAULT, of its
 * column, so a rename must move them; otherwise a later drop misses them and a
 * new object of the old name shows a stale name. Renaming a parent moves all
 * of its rows, and renaming one keyed object moves only its own row.
 */
void
update_bbf_ident_mapping_key(const char *truncated_name,
							 const char *new_name,
							 const char *nspname,
							 BbfIdentMappingObjType objtype,
							 const char *parent_name)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[4];
	HeapTuple	tuple;
	NameData	names[3];
	NameData	new_name_data;
	int			nkeys = truncated_name ? 4 : 3;
	const char *old_key = truncated_name ? truncated_name : parent_name;
	int			attno = truncated_name ? Anum_bbf_ident_mapping_truncated_name :
		Anum_bbf_ident_mapping_parent_name;
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	bool		replaces[BBF_IDENT_MAPPING_NUM_COLS];

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	/* Nothing to do if the physical name did not change. */
	if (old_key && new_name && strcmp(old_key, new_name) == 0)
		return;

	namestrcpy(&new_name_data, new_name ? new_name : "");

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);
	init_bbf_ident_mapping_keys(scanKey, names, nkeys, nspname, objtype,
								parent_name, truncated_name);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, nkeys, scanKey);

	/* every row gets the same change, so it is built once */
	MemSet(values, 0, sizeof(values));
	MemSet(nulls, false, sizeof(nulls));
	MemSet(replaces, false, sizeof(replaces));

	values[attno - 1] = NameGetDatum(&new_name_data);
	replaces[attno - 1] = true;

	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		HeapTuple	newtuple;

		newtuple = heap_modify_tuple(tuple, RelationGetDescr(rel),
									 values, nulls, replaces);
		CatalogTupleUpdate(rel, &newtuple->t_self, newtuple);
		heap_freetuple(newtuple);
	}

	systable_endscan(scan);
	table_close(rel, RowExclusiveLock);

	CommandCounterIncrement();
}

/* Re-point every mapping row keyed on old_nspname to new_nspname. */
void
update_bbf_ident_mapping_nspname(const char *old_nspname,
								 const char *new_nspname)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[1];
	HeapTuple	tuple;
	NameData	names[1];
	NameData	new_nspname_data;
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	bool		replaces[BBF_IDENT_MAPPING_NUM_COLS];

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	if (old_nspname == NULL || new_nspname == NULL ||
		strcmp(old_nspname, new_nspname) == 0)
		return;

	namestrcpy(&new_nspname_data, new_nspname);

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);
	init_bbf_ident_mapping_keys(scanKey, names, 1, old_nspname,
								BBF_IDENT_CONSTRAINT, NULL, NULL);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 1, scanKey);

	/* Same single-column update for every row; build the arrays once. */
	MemSet(values, 0, sizeof(values));
	MemSet(nulls, false, sizeof(nulls));
	MemSet(replaces, false, sizeof(replaces));

	values[Anum_bbf_ident_mapping_nspname - 1] = NameGetDatum(&new_nspname_data);
	replaces[Anum_bbf_ident_mapping_nspname - 1] = true;

	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		HeapTuple	newtuple;

		newtuple = heap_modify_tuple(tuple, RelationGetDescr(rel),
									 values, nulls, replaces);
		CatalogTupleUpdate(rel, &newtuple->t_self, newtuple);
		heap_freetuple(newtuple);
	}

	systable_endscan(scan);
	table_close(rel, RowExclusiveLock);

	CommandCounterIncrement();
}

/*
 * clean_up_bbf_ident_mapping - Remove all entries for a given nspname.
 * Used during DROP SCHEMA / DROP DATABASE.
 */
void
clean_up_bbf_ident_mapping(const char *nspname)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[1];
	HeapTuple	tuple;
	NameData	names[1];

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);
	init_bbf_ident_mapping_keys(scanKey, names, 1, nspname,
								BBF_IDENT_CONSTRAINT, NULL, NULL);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 1, scanKey);

	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		CatalogTupleDelete(rel, &tuple->t_self);
	}

	systable_endscan(scan);
	table_close(rel, RowExclusiveLock);

	CommandCounterIncrement();
}

/*
 * clean_up_bbf_ident_mapping_for_db - Remove all identifier-mapping entries
 * belonging to a logical database being dropped.
 *
 * babelfish_identifier_mapping is keyed on the physical schema name (nspname),
 * not on dbid, so there is no single dbid-scoped delete. DROP DATABASE removes
 * most user schemas via "DROP OWNED BY <role> CASCADE" rather than an explicit
 * per-schema DROP SCHEMA, so the per-schema cleanup in the OBJECT_SCHEMA drop
 * handler never fires for them and their mapping rows (sequences, user types,
 * constraints, parameters) would leak.
 *
 * Enumerate every physical namespace of the database from
 * babelfish_namespace_ext (which still exists at this point in drop_bbf_db)
 * and clean the mapping for each. MUST be called BEFORE
 * drop_related_bbf_namespace_entries(dbid) deletes those namespace rows.
 */
void
clean_up_bbf_ident_mapping_for_db(int16 dbid)
{
	Relation	namespace_rel;
	TupleDesc	namespace_rel_descr;
	TableScanDesc tblscan;
	ScanKeyData key[1];
	HeapTuple	tuple;
	List	   *nspnames = NIL;
	ListCell   *lc;

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	namespace_rel = table_open(namespace_ext_oid, AccessShareLock);
	namespace_rel_descr = RelationGetDescr(namespace_rel);

	ScanKeyInit(&key[0],
				Anum_namespace_ext_dbid,
				BTEqualStrategyNumber, F_INT2EQ,
				Int16GetDatum(dbid));

	tblscan = table_beginscan_catalog(namespace_rel, 1, key);

	/*
	 * Collect the physical schema names first; clean_up_bbf_ident_mapping
	 * opens the mapping catalog for write, so avoid cleaning while this
	 * namespace scan is still open.
	 */
	while ((tuple = heap_getnext(tblscan, ForwardScanDirection)) != NULL)
	{
		bool		isNull;
		Datum		datum = heap_getattr(tuple, Anum_namespace_ext_namespace,
										 namespace_rel_descr, &isNull);

		if (!isNull)
			nspnames = lappend(nspnames,
							   pstrdup(NameStr(*DatumGetName(datum))));
	}

	table_endscan(tblscan);
	table_close(namespace_rel, AccessShareLock);

	foreach(lc, nspnames)
	{
		char	   *nspname = (char *) lfirst(lc);

		clean_up_bbf_ident_mapping(nspname);
		pfree(nspname);
	}
	list_free(nspnames);
}

/*
 * ------------------------------------------------------------------------
 * DDL-time helpers: extract the original identifier from the statement text
 * and store it in the mapping catalog. Invoked from the ProcessUtility hooks
 * in pl_handler.c.
 * ------------------------------------------------------------------------
 */

/*
 * Build an AlterTableCmd that sets a single reloption/attoption (name=value).
 * Centralizes the repeated command-construction pattern used when stashing
 * original (untruncated) identifiers.
 */
AlterTableCmd *
build_set_option_cmd(AlterTableType subtype, const char *optname, const char *optval)
{
	AlterTableCmd *cmd = makeNode(AlterTableCmd);

	cmd->subtype = subtype;
	cmd->def = (Node *) list_make1(makeDefElem(pstrdup(optname),
											   (Node *) makeString(pstrdup(optval)), -1));
	cmd->behavior = DROP_RESTRICT;
	cmd->missing_ok = false;
	return cmd;
}

/*
 * bbf_store_original_name_options
 *
 * Run internal ALTER TABLE ... SET (option) commands that store original
 * (untruncated / mixed-case) identifiers as reloptions/attoptions.
 *
 * Dispatched as a ProcessUtility subcommand (like the CREATE TABLE alist) so it
 * goes through the high-level AlterTable(), which sets up the event-trigger
 * command context. The low-level AlterTableInternal() skips that setup and
 * crashes when a DDL event trigger is active (BABEL-7192).
 *
 * Callers must release any reference on relid first; AlterTable() runs
 * CheckTableNotInUse().
 */
static void
bbf_store_original_name_options(Oid relid, List *cmds)
{
	AlterTableStmt *atstmt;
	PlannedStmt	   *wrapper;
	Relation		rel;
	char		   *relname;
	char		   *nspname;

	if (cmds == NIL)
		return;

	/* Resolve schema-qualified name for the RangeVar (relation not kept open). */
	rel = relation_open(relid, AccessShareLock);
	relname = pstrdup(RelationGetRelationName(rel));
	nspname = get_namespace_name(RelationGetNamespace(rel));
	relation_close(rel, AccessShareLock);

	atstmt = makeNode(AlterTableStmt);
	atstmt->relation = makeRangeVar(nspname, relname, -1);
	atstmt->cmds = cmds;
	atstmt->objtype = OBJECT_TABLE;
	atstmt->missing_ok = false;

	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = (Node *) atstmt;
	wrapper->stmt_location = -1;
	wrapper->stmt_len = 0;

	ProcessUtility(wrapper, "(internal bbf original-name option)", false,
				   PROCESS_UTILITY_SUBCOMMAND, NULL, NULL, None_Receiver, NULL);
}

/*
 * exec_bbf_original_name_stamp
 *
 * Run the reserved original-name option commands on relid as its owner. ALTER
 * TABLE ... SET needs ownership, and Babelfish makes the schema owner own new
 * objects (see pltsql_get_object_owner).
 *
 * This switches to the owner, so only the reserved original-name options are
 * accepted: bbf_original_rel_name as a reloption and bbf_original_name as an
 * attoption. Anything else is an internal error.
 */
void
exec_bbf_original_name_stamp(Oid relid, List *cmds)
{
	Oid			save_userid;
	int			save_sec_context;
	Oid			relowner;
	HeapTuple	tup;
	ListCell   *lc;

	if (cmds == NIL || !OidIsValid(relid))
		return;

	/* Validate every command before switching user. */
	foreach(lc, cmds)
	{
		AlterTableCmd *cmd = lfirst_node(AlterTableCmd, lc);
		const char *allowed;
		ListCell   *dc;

		if (cmd->subtype == AT_SetRelOptions)
			allowed = ATTOPTION_BBF_ORIGINAL_TABLE_NAME;
		else if (cmd->subtype == AT_SetOptions)
			allowed = ATTOPTION_BBF_ORIGINAL_NAME;
		else
			elog(ERROR, "unexpected subcommand type %d for original-name option",
				 (int) cmd->subtype);

		if (cmd->def == NULL)
			elog(ERROR, "missing original-name option");

		foreach(dc, castNode(List, cmd->def))
		{
			DefElem    *def = lfirst_node(DefElem, dc);

			if (def->defnamespace != NULL || strcmp(def->defname, allowed) != 0)
				elog(ERROR, "unexpected option \"%s\" for original-name option",
					 def->defname);
		}
	}

	tup = SearchSysCache1(RELOID, ObjectIdGetDatum(relid));
	if (!HeapTupleIsValid(tup))
		elog(ERROR, "cache lookup failed for relation %u", relid);
	relowner = ((Form_pg_class) GETSTRUCT(tup))->relowner;
	ReleaseSysCache(tup);

	GetUserIdAndSecContext(&save_userid, &save_sec_context);
	PG_TRY();
	{
		if (relowner != save_userid)
			SetUserIdAndSecContext(relowner,
								   save_sec_context |
								   SECURITY_LOCAL_USERID_CHANGE |
								   SECURITY_RESTRICTED_OPERATION);

		bbf_store_original_name_options(relid, cmds);
	}
	PG_FINALLY();
	{
		SetUserIdAndSecContext(save_userid, save_sec_context);
	}
	PG_END_TRY();
}

/*
 * Extract the original (untruncated) index name from the query source text.
 *
 * The grammar appends a TSQL_ORIGINAL_NAME_LOCATION option carrying the byte
 * offset of the identifier within queryString. This option is removed here so
 * that DefineIndex does not reject it as unrecognized. Returns a palloc'd
 * string, or NULL if the option is absent or invalid.
 */
char *
extract_index_original_name(IndexStmt *stmt, const char *queryString)
{
	ListCell   *opt_lc;
	char	   *original_name = NULL;

	/*
	 * Iterate all options and remove every tsql_original_name_location entry.
	 * The grammar appends exactly one such entry, distinguished by a DefElem
	 * location of -1 (see gram-tsql-rule.y); its Integer arg is the byte offset
	 * of the identifier in queryString. A user-supplied
	 * WITH (tsql_original_name_location = ...) arrives with location >= 0 - that
	 * is a tamper attempt on an internal-only option and is rejected, mirroring
	 * how the bbf_original_* reserved options are rejected. Any recognized
	 * (grammar) entry is stripped so DefineIndex does not see the internal
	 * option.
	 */
	foreach(opt_lc, stmt->options)
	{
		DefElem *defel = (DefElem *) lfirst(opt_lc);

		if (strcmp(defel->defname, TSQL_ORIGINAL_NAME_LOCATION) == 0)
		{
			/*
			 * Only the grammar-appended entry (location == -1) is trusted.
			 * A user-written option (location >= 0) must not be able to choose
			 * what gets stored as the internal original name.
			 */
			if (defel->location >= 0)
				ereport(ERROR,
						(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
						 errmsg("option \"%s\" is reserved for internal Babelfish use and cannot be set",
								TSQL_ORIGINAL_NAME_LOCATION)));

			if (!original_name && defel->arg && IsA(defel->arg, Integer))
			{
				int loc = intVal(defel->arg);

				if (loc >= 0 && queryString && (size_t) loc < strlen(queryString))
					original_name = extract_identifier(queryString + loc, NULL);
			}
			stmt->options = foreach_delete_current(stmt->options, opt_lc);
		}
	}
	return original_name;
}

/*
 * extract_and_strip_view_collist_loc
 *
 * The T-SQL CREATE [OR ALTER] VIEW grammar records the source-text location of
 * an explicit column list "(c1, c2, ...)" by appending an internal
 * bbf_view_collist_loc DefElem to ViewStmt->options. That option is only a
 * parse-time carrier and must not be persisted as a real reloption on the view.
 * Remove it from the options list here, BEFORE the view is created, so it never
 * lands in pg_class.reloptions (avoiding a follow-up AT_ResetRelOptions), and
 * return the recorded location for use in original-name storage.
 *
 * Returns the recorded location, or -1 if the option is absent/invalid.
 */
int
extract_and_strip_view_collist_loc(ViewStmt *stmt)
{
	int			collist_loc = -1;
	ListCell   *olc;

	if (stmt == NULL)
		return -1;

	foreach(olc, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(olc);

		if (defel->defname &&
			strcmp(defel->defname, BBF_VIEW_COLLIST_LOC_OPTION) == 0)
		{
			if (defel->arg && IsA(defel->arg, Integer))
				collist_loc = intVal(defel->arg);

			/* Delete the internal option so it is never stored on the view. */
			stmt->options = foreach_delete_current(stmt->options, olc);
			break;
		}
	}

	return collist_loc;
}

/*
 * Store original view/relation name in reloptions if it differs from the
 * internal (lowercased/truncated) name.
 */
void
store_view_original_name(ViewStmt *stmt, const char *queryString)
{
	char *original_name;

	if (stmt->view->location < 0 || !queryString || babelfish_dump_restore)
		return;

	/* Guard against a location beyond the query text before dereferencing. */
	if ((size_t) stmt->view->location >= strlen(queryString))
		return;

	original_name = extract_multipart_identifier_name(queryString + stmt->view->location);
	if (original_name &&
		(strcmp(stmt->view->relname, original_name) != 0))
	{
		Oid viewOid = RangeVarGetRelid(stmt->view, NoLock, true);

		if (OidIsValid(viewOid))
		{
			AlterTableCmd *cmd = build_set_option_cmd(AT_SetRelOptions,
													  ATTOPTION_BBF_ORIGINAL_TABLE_NAME,
													  original_name);
			exec_bbf_original_name_stamp(viewOid, list_make1(cmd));
			CommandCounterIncrement();
		}
	}

	if (original_name)
		pfree(original_name);
}

/*
 * Store original column names in pg_attribute.attoptions for view columns
 * that were truncated. Extracts full names from the query string.
 */

/*
 * Minimal parser setup callback for reparsing view queries.
 * Only sets p_post_expand_star_hook so that SELECT * expansion
 * populates resorigname from attoptions.
 */
static void
view_reparse_parser_setup(ParseState *pstate, void *arg)
{
	pstate->p_post_expand_star_hook = pltsql_post_expand_star;
}

/*
 * skip_collist_separators
 *
 * Advance past separators (commas, whitespace) and SQL comments (block and
 * line). Used between column identifiers in a source column list, and to
 * reach the constraint name after the CONSTRAINT keyword (valid SQL allows
 * whitespace/comments there; a comma never appears in that position so
 * skipping commas is a harmless no-op). Returns the pointer at the next
 * identifier, ')' or end of string.
 */
const char *
skip_collist_separators(const char *p)
{
	while (*p)
	{
		if (*p == ',' || scanner_isspace(*p))
			p++;
		else if (*p == '/' && *(p + 1) == '*')
		{
			/*
			 * T-SQL allows nested block comments, so track depth and only
			 * exit when the outermost comment is closed.
			 */
			int			depth = 1;

			p += 2;
			while (*p && depth > 0)
			{
				if (*p == '/' && *(p + 1) == '*')
				{
					depth++;
					p += 2;
				}
				else if (*p == '*' && *(p + 1) == '/')
				{
					depth--;
					p += 2;
				}
				else
					p++;
			}
		}
		else if (*p == '-' && *(p + 1) == '-')
		{
			while (*p && *p != '\n')
				p++;
		}
		else
			break;
	}
	return p;
}

/*
 * The parser downcases and cuts a long name, so the name as written is read
 * back from the statement text after the CONSTRAINT keyword at location.
 * Returns NULL when location does not point at that keyword.
 */
char *
constraint_original_name(const char *queryString, int location)
{
	if (queryString == NULL || location < 0 ||
		(size_t) location + CONSTRAINT_KEYWORD_LEN >= strlen(queryString) ||
		pg_strncasecmp(queryString + location, "CONSTRAINT",
					   CONSTRAINT_KEYWORD_LEN) != 0)
		return NULL;
	return extract_identifier(skip_collist_separators(queryString + location +
													  CONSTRAINT_KEYWORD_LEN),
							  NULL);
}

/*
 * store_table_constraint_original_names
 *
 * For a CREATE TABLE statement, scan the table- and column-level constraints
 * and store the original (untruncated) constraint names in
 * sys.babelfish_identifier_mapping. The original name is recovered from the
 * source query text at each Constraint's location (which points at the
 * CONSTRAINT keyword). No-op unless the table's physical namespace can be
 * resolved. This runs after the table has been created so the namespace
 * lookup succeeds.
 */
void
store_table_constraint_original_names(CreateStmt *create_stmt, RangeVar *rel,
									  const char *queryString)
{
	ListCell   *lc;
	const char *nspname;
	const char *phys_relname;
	Oid			relOid = RangeVarGetRelid(rel, NoLock, true);

	/*
	 * Always resolve the PHYSICAL namespace and relation name from the created
	 * table's OID. DROP TABLE cleanup keys the mapping on the physical relation
	 * name (RelationGetRelationName), so the constraint rows must be filed
	 * under the same physical parent name -- otherwise, for a table name >=
	 * NAMEDATALEN bytes (where the physical name is MD5-truncated and differs
	 * from the parse-tree name), the drop-time delete matches nothing and the
	 * row leaks. get_namespace_name / get_rel_name return palloc'd strings that
	 * we free before returning.
	 */
	if (!OidIsValid(relOid))
		return;

	nspname = get_namespace_name(get_rel_namespace(relOid));
	phys_relname = get_rel_name(relOid);

	if (!nspname || !phys_relname)
	{
		if (nspname)
			pfree((char *) nspname);
		if (phys_relname)
			pfree((char *) phys_relname);
		return;
	}

	foreach(lc, create_stmt->tableElts)
	{
		Node *elt = (Node *) lfirst(lc);

		if (IsA(elt, Constraint))
		{
			Constraint *con = (Constraint *) elt;

			if (con->conname)
			{
				char	   *original_name = constraint_original_name(queryString,
																	 con->location);

				/* Only store when the name is long enough to be truncated. */
				if (original_name && strlen(original_name) >= NAMEDATALEN)
				{
					insert_bbf_ident_mapping(con->conname,
											 original_name, nspname,
											 BBF_IDENT_CONSTRAINT, phys_relname);

					/* Also store the original name on the PK/UNIQUE constraint's backing index (sys.indexes). */
					if (con->contype == CONSTR_UNIQUE || con->contype == CONSTR_PRIMARY)
						exec_add_original_index_name(con->conname, (char *) nspname, original_name);
				}
				if (original_name)
					pfree(original_name);
			}
		}
		else if (IsA(elt, ColumnDef))
		{
			ColumnDef *coldef = (ColumnDef *) elt;
			ListCell *clc;

			foreach(clc, coldef->constraints)
			{
				Constraint *con = (Constraint *) lfirst(clc);

				/*
				 * PostgreSQL keeps no name for a default, so every named
				 * DEFAULT gets a row. The table exists by now, so a name its
				 * other constraints use is caught. Table types get none, as
				 * dropping the type would leave the row behind.
				 */
				if (IsA(con, Constraint) && con->contype == CONSTR_DEFAULT &&
					pltsql_enable_default_constraint_names)
				{
					if (con->conname && coldef->colname &&
						!create_stmt->tsql_tabletype)
					{
						char	   *original_name;

						original_name = constraint_original_name(queryString,
																 con->location);
						store_default_constraint_name(relOid, nspname,
													  phys_relname,
													  coldef->colname,
													  con->conname,
													  original_name);
						if (original_name)
							pfree(original_name);
					}
					continue;
				}

				if (IsA(con, Constraint) && con->conname)
				{
					char	   *original_name = constraint_original_name(queryString,
																		 con->location);

					/* Only store when the name is long enough to be truncated. */
					if (original_name && strlen(original_name) >= NAMEDATALEN)
					{
						insert_bbf_ident_mapping(con->conname,
												 original_name, nspname,
												 BBF_IDENT_CONSTRAINT, phys_relname);

						/* Also store the original name on the PK/UNIQUE constraint's backing index (sys.indexes). */
						if (con->contype == CONSTR_UNIQUE || con->contype == CONSTR_PRIMARY)
							exec_add_original_index_name(con->conname, (char *) nspname, original_name);
					}
					if (original_name)
						pfree(original_name);
				}
			}
		}
	}

	pfree((char *) nspname);
	pfree((char *) phys_relname);
}

/*
 * store_sequence_original_name
 *
 * Store the original (untruncated) name of a CREATE SEQUENCE in
 * sys.babelfish_identifier_mapping. The original name is recovered from the
 * source query text at the sequence's location. Runs after the sequence has
 * been created so its physical namespace can be resolved. No-op during
 * dump/restore or when the namespace cannot be resolved.
 */
void
store_sequence_original_name(CreateSeqStmt *seq_stmt, const char *queryString)
{
	char	   *original_name;

	if (seq_stmt->sequence->location < 0 || !queryString ||
		(size_t) seq_stmt->sequence->location >= strlen(queryString) ||
		babelfish_dump_restore)
		return;

	original_name = extract_multipart_identifier_name(queryString + seq_stmt->sequence->location);

	if (original_name)
	{
		Oid			seqOid = RangeVarGetRelid(seq_stmt->sequence, NoLock, true);
		char	   *nspname = NULL;

		/*
		 * Always key the mapping on the PHYSICAL namespace of the created
		 * sequence, resolved from its OID. The sys.objects / sys.all_objects
		 * sequence rows resolve the original name via the physical namespace
		 * (relnamespace::regnamespace::name), so keying on the logical
		 * schemaname from the parse tree (e.g. "dbo") when the user
		 * schema-qualifies the object would file the row under the wrong
		 * schema and the view lookup would miss, leaking the truncated name.
		 */
		if (OidIsValid(seqOid))
			nspname = get_namespace_name(get_rel_namespace(seqOid));

		if (nspname)
		{
			insert_bbf_ident_mapping(seq_stmt->sequence->relname,
									 original_name, nspname,
									 BBF_IDENT_SEQUENCE, NULL);
			pfree(nspname);
		}
		pfree(original_name);
	}
}

/*
 * store_view_explicit_column_names
 *
 * Handle CREATE VIEW v (c1, c2, ...) explicit column alias lists. The grammar
 * recorded the source location of the column list '(' (passed here as
 * collist_loc, already stripped from the statement's options). Walk the list
 * with extract_identifier and store bbf_original_name attoptions for columns
 * whose original differs from their (truncated/lowercased) physical attname.
 */
static List *
store_view_explicit_column_names(const char *queryString,
								 TupleDesc tupdesc, int collist_loc)
{
	const char *p;
	int			col = 0;
	List	   *cmds = NIL;

	if (collist_loc >= 0 && (size_t) collist_loc < strlen(queryString))
	{
		p = queryString + collist_loc;		/* points at '(' */
		if (*p == '(')
			p++;

		while (col < tupdesc->natts)
		{
			char	   *original_name;
			int			last_pos = 0;
			Form_pg_attribute attr;

			p = skip_collist_separators(p);
			if (*p == '\0' || *p == ')')
				break;

			original_name = extract_identifier(p, &last_pos);
			if (!original_name || last_pos <= 0)
				break;
			p += last_pos;

			attr = TupleDescAttr(tupdesc, col++);
			/*
			 * A freshly created/altered view has no dropped columns, so this
			 * branch is not expected to be hit; guard against it defensively.
			 */
			if (attr->attisdropped)
			{
				pfree(original_name);
				continue;
			}

			if (strcmp(NameStr(attr->attname), original_name) != 0)
			{
				AlterTableCmd *cmd = build_set_option_cmd(AT_SetOptions,
														  ATTOPTION_BBF_ORIGINAL_NAME,
														  original_name);
				cmd->name = pstrdup(NameStr(attr->attname));
				cmds = lappend(cmds, cmd);
			}
			pfree(original_name);
		}
	}

	/* Return the commands; caller dispatches after closing its relation ref. */
	return cmds;
}

void
store_view_column_original_names(ViewStmt *stmt, const char *queryString, int collist_loc)
{
	Oid			viewOid;
	Relation	rel;
	TupleDesc	tupdesc;
	Query	   *reparsed;
	RawStmt    *rawstmt;
	ListCell   *lc;
	List	   *cmds = NIL;
	int			attnum = 0;

	if (!queryString)
		return;

	viewOid = RangeVarGetRelid(stmt->view, NoLock, true);
	if (!OidIsValid(viewOid))
		return;

	rel = relation_open(viewOid, AccessShareLock);
	tupdesc = RelationGetDescr(rel);

	/*
	 * Case A: View has an explicit column alias list (CREATE VIEW v (c1, c2)
	 * AS ...). Handle it separately using the recorded column-list location.
	 */
	if (stmt->aliases != NIL)
	{
		List	   *explicit_cmds;

		/* Build commands while tupdesc is open, then close before dispatch. */
		explicit_cmds = store_view_explicit_column_names(queryString, tupdesc, collist_loc);
		relation_close(rel, AccessShareLock);
		if (explicit_cmds != NIL)
		{
			exec_bbf_original_name_stamp(viewOid, explicit_cmds);
			CommandCounterIncrement();
		}
		return;
	}

	/*
	 * Reparse the view's SELECT query with p_post_expand_star_hook set,
	 * so that all TargetEntries (including those from SELECT *) get
	 * resorigname populated from attoptions.
	 */
	rawstmt = makeNode(RawStmt);
	rawstmt->stmt = (Node *) copyObject(stmt->query);
	rawstmt->stmt_location = 0;
	rawstmt->stmt_len = strlen(queryString);

	reparsed = parse_analyze_withcb(rawstmt, queryString,
									(ParserSetupHook) view_reparse_parser_setup,
									NULL, NULL);

	if (!reparsed || reparsed->commandType != CMD_SELECT)
	{
		relation_close(rel, AccessShareLock);
		return;
	}

	foreach(lc, reparsed->targetList)
	{
		TargetEntry *tle = (TargetEntry *) lfirst(lc);
		Form_pg_attribute attr;

		if (tle->resjunk)
			continue;

		attnum++;
		if (attnum > tupdesc->natts)
			break;

		attr = TupleDescAttr(tupdesc, attnum - 1);

		if (tle->resorigname && strcmp(NameStr(attr->attname), tle->resorigname) != 0)
		{
			AlterTableCmd *cmd = build_set_option_cmd(AT_SetOptions,
													  ATTOPTION_BBF_ORIGINAL_NAME,
													  tle->resorigname);
			cmd->name = pstrdup(NameStr(attr->attname));
			cmds = lappend(cmds, cmd);
		}
	}

	relation_close(rel, AccessShareLock);

	if (cmds != NIL)
	{
		exec_bbf_original_name_stamp(viewOid, cmds);
		CommandCounterIncrement();
	}
}

/*
 * block_bbf_original_name_reloption
 *
 * The bbf_original_rel_name and bbf_original_name reloptions/attoptions are
 * reserved for Babelfish's internal storage of original (long/mixed-case)
 * identifiers. Block any attempt to set them from the PG dialect, on either
 * the CREATE paths (CREATE TABLE / VIEW / INDEX / SELECT INTO) or ALTER TABLE.
 * Called unconditionally (not gated by enable_create_alter_view_from_pg) so it
 * cannot be bypassed by enabling that GUC.
 */
static void
reject_reserved_bbf_original_name_options(List *options)
{
	ListCell   *lopt;

	foreach(lopt, options)
	{
		DefElem    *defel = (DefElem *) lfirst(lopt);

		/*
		 * Compare case-insensitively: a quoted option name (e.g.
		 * "BBF_ORIGINAL_REL_NAME") keeps its case in defname, but the
		 * underlying reloption handler matches it case-insensitively and
		 * would apply the value, so strcmp() would let it slip through.
		 */
		if (defel->defname &&
			(pg_strcasecmp(defel->defname, ATTOPTION_BBF_ORIGINAL_TABLE_NAME) == 0 ||
			 pg_strcasecmp(defel->defname, ATTOPTION_BBF_ORIGINAL_NAME) == 0 ||
			 pg_strcasecmp(defel->defname, ATTOPTION_BBF_TABLE_CREATE_DATE) == 0))
			ereport(ERROR,
					(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
					 errmsg("relation option \"%s\" is reserved for internal Babelfish use and cannot be set",
							defel->defname)));
	}
}

void
block_bbf_original_name_reloption(Node *parsetree)
{
	ListCell   *lc;

	/*
	 * Bypass the guard during dump/restore. The babelfishpg_tsql.dump_restore
	 * GUC is PGC_SUSET, so an ordinary authenticated user cannot set it to
	 * forge the stored original identifiers; no additional superuser() check
	 * is required.
	 */
	if (sql_dialect != SQL_DIALECT_PG || babelfish_dump_restore)
		return;

	switch (nodeTag(parsetree))
	{
		case T_AlterTableStmt:
			{
				AlterTableStmt *atstmt = (AlterTableStmt *) parsetree;

				foreach(lc, atstmt->cmds)
				{
					AlterTableCmd *cmd = (AlterTableCmd *) lfirst(lc);

					if (cmd->subtype == AT_SetRelOptions || cmd->subtype == AT_ResetRelOptions ||
						cmd->subtype == AT_ReplaceRelOptions ||
						cmd->subtype == AT_SetOptions || cmd->subtype == AT_ResetOptions)
						reject_reserved_bbf_original_name_options((List *) cmd->def);
				}
				break;
			}
		case T_CreateStmt:
			reject_reserved_bbf_original_name_options(((CreateStmt *) parsetree)->options);
			break;
		case T_ViewStmt:
			reject_reserved_bbf_original_name_options(((ViewStmt *) parsetree)->options);
			break;
		case T_IndexStmt:
			reject_reserved_bbf_original_name_options(((IndexStmt *) parsetree)->options);
			break;
		case T_CreateTableAsStmt:
			{
				CreateTableAsStmt *ctas = (CreateTableAsStmt *) parsetree;

				if (ctas->into != NULL)
					reject_reserved_bbf_original_name_options(ctas->into->options);
				break;
			}
		default:
			break;
	}
}


/*
 * Named DEFAULT constraints
 *
 * PostgreSQL defaults have no name, so the name of a T-SQL DEFAULT is kept in
 * a mapping row keyed by schema, table and column. It is stored downcased and,
 * when long, whole. Every change holds the table's lock, so the check that a
 * name is free cannot race with another session storing it.
 */

/*
 * A long name is stored whole but looked up by the cut name the parser gives,
 * so it is cut the same way before the two are compared.
 */
static char *
default_name_key(const char *name, size_t len)
{
	char	   *key = downcase_identifier(name, (int) len, false, false);

	truncate_tsql_identifier(key);
	return key;
}

/* A short stored name must equal the key; a long one must cut to it. */
static bool
default_name_matches(const char *name, size_t len, const char *key,
					 size_t keylen)
{
	bool		result;
	char	   *norm;

	if (len < NAMEDATALEN)
		return len == keylen && memcmp(name, key, keylen) == 0;

	norm = default_name_key(name, len);
	result = strcmp(norm, key) == 0;
	pfree(norm);
	return result;
}

/* T-SQL's error for a constraint name that another object of the table uses */
void
report_name_in_use(const char *name)
{
	ereport(ERROR,
			(errcode(ERRCODE_DUPLICATE_OBJECT),
			 errmsg("There is already an object named '%s' in the database.",
					name)));
}

/*
 * Finds the column whose DEFAULT has this name. Rows key on the column, so
 * all DEFAULT rows of the table are read; the caller's table lock keeps them
 * from changing meanwhile.
 */
char *
get_default_constraint_column(const char *nspname, const char *relname,
							  const char *key)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData skey[3];
	NameData	names[3];
	HeapTuple	tuple;
	size_t		keylen;
	char	   *result = NULL;

	if (key == NULL)
		return NULL;
	keylen = strlen(key);

	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	init_bbf_ident_mapping_keys(skey, names, 3, nspname, BBF_IDENT_DEFAULT,
								relname, NULL);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 3, skey);
	while (result == NULL && HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		bool		isnull;
		text	   *name = DatumGetTextPP(heap_getattr(tuple,
													   Anum_bbf_ident_mapping_original_name,
													   RelationGetDescr(rel),
													   &isnull));

		if (default_name_matches(VARDATA_ANY(name), VARSIZE_ANY_EXHDR(name),
								 key, keylen))
			result = pstrdup(NameStr(*DatumGetName(heap_getattr(tuple,
																Anum_bbf_ident_mapping_truncated_name,
																RelationGetDescr(rel),
																&isnull))));
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);

	return result;
}

/*
 * Records the name of a column's DEFAULT. The parser cuts a long name, so the
 * whole name is taken from the statement text when there is one.
 */
void
store_default_constraint_name(Oid relid, const char *nspname,
							  const char *relname, const char *attname,
							  const char *key, const char *original_name)
{
	char		relkind;
	const char *name = key;
	char	   *full = NULL;
	char	   *holder;

	if (babelfish_dump_restore || attname == NULL || key == NULL)
		return;

	/*
	 * Temp tables go away without a T-SQL drop and their schema is reused, so
	 * a row would outlive them. ALTER TABLE can give a view a default, but a
	 * view has no constraints to name.
	 */
	relkind = get_rel_relkind(relid);
	if (get_rel_persistence(relid) == RELPERSISTENCE_TEMP ||
		(relkind != RELKIND_RELATION && relkind != RELKIND_PARTITIONED_TABLE))
		return;

	/* a constraint or another column's DEFAULT may already have the name */
	holder = get_default_constraint_column(nspname, relname, key);
	if ((holder && strcmp(holder, attname) != 0) ||
		OidIsValid(get_relation_constraint_oid(relid, key, true)))
		report_name_in_use(key);
	if (holder)
		pfree(holder);

	if (original_name && strlen(original_name) >= NAMEDATALEN)
	{
		full = downcase_identifier(original_name, strlen(original_name),
								   false, false);
		/* the text is used only if it is the same name the parser read */
		if (default_name_matches(full, strlen(full), key, strlen(key)))
			name = full;
	}

	insert_bbf_ident_mapping(attname, name, nspname, BBF_IDENT_DEFAULT,
							 relname);
	if (full)
		pfree(full);
}

/*
 * Finds a DEFAULT by schema and the whole name the user wrote. The name index
 * compares names the way T-SQL does, through the collation of the stored name.
 * Several tables of the schema may use the name, so the first DEFAULT on a
 * table the user may read counts.
 */
Oid
get_default_constraint_oid(const char *name, Oid nspoid, Oid user_id)
{
	static Oid	name_eq_proc = InvalidOid;
	Relation	rel;
	Form_pg_attribute attr;
	SysScanDesc scan;
	ScanKeyData skey[3];
	HeapTuple	tuple;
	NameData	names[3];
	char	   *nspname;
	Oid			result = InvalidOid;

	if (name == NULL || !OidIsValid(nspoid) || !OidIsValid(get_bbf_ident_mapping_oid()))
		return InvalidOid;
	nspname = get_namespace_name(nspoid);
	if (nspname == NULL)
		return InvalidOid;

	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	attr = TupleDescAttr(RelationGetDescr(rel),
						 Anum_bbf_ident_mapping_original_name - 1);

	/* the stored name is a T-SQL string, so its type's own equality is used */
	if (!OidIsValid(name_eq_proc))
	{
		Oid			opclass = GetDefaultOpClass(attr->atttypid, BTREE_AM_OID);
		Oid			opcintype = get_opclass_input_type(opclass);

		name_eq_proc = get_opcode(get_opfamily_member(get_opclass_family(opclass),
													  opcintype, opcintype,
													  BTEqualStrategyNumber));
	}

	init_bbf_ident_mapping_keys(skey, names, 2, nspname, BBF_IDENT_DEFAULT,
								NULL, NULL);
	ScanKeyEntryInitialize(&skey[2], 0, Anum_bbf_ident_mapping_original_name,
						   BTEqualStrategyNumber, InvalidOid,
						   attr->attcollation, name_eq_proc,
						   CStringGetTextDatum(name));

	scan = systable_beginscan(rel, get_bbf_ident_mapping_name_idx_oid(), true,
							  NULL, 3, skey);
	while (!OidIsValid(result) &&
		   HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		bool		isnull;
		const char *att = NameStr(*DatumGetName(heap_getattr(tuple,
															 Anum_bbf_ident_mapping_truncated_name,
															 RelationGetDescr(rel),
															 &isnull)));
		const char *parent = NameStr(*DatumGetName(heap_getattr(tuple,
																Anum_bbf_ident_mapping_parent_name,
																RelationGetDescr(rel),
																&isnull)));
		Oid			relid;
		AttrNumber	attnum;

		relid = get_relname_relid(parent, nspoid);
		if (!OidIsValid(relid) ||
			(attnum = get_attnum(relid, att)) == InvalidAttrNumber ||
			pg_class_aclcheck(relid, user_id, ACL_SELECT) != ACLCHECK_OK)
			continue;
		result = GetAttrDefaultOid(relid, attnum);
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);
	pfree(nspname);

	return result;
}

/*
 * Finds the name of a DEFAULT from its OID through its column. The caller has
 * already checked that the user may see it.
 */
char *
get_default_constraint_name(Oid attrdef_oid)
{
	ObjectAddress col = GetAttrDefaultColumnAddress(attrdef_oid);
	Oid			relid = col.objectId;
	char	   *att;
	char	   *nspname;
	char	   *relname;
	char	   *result = NULL;

	if (!OidIsValid(relid) ||
		(att = get_attname(relid, col.objectSubId, true)) == NULL)
		return NULL;

	/* no lock is held, so the table may be gone by now */
	nspname = get_namespace_name(get_rel_namespace(relid));
	relname = get_rel_name(relid);
	if (nspname && relname)
		result = lookup_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT,
										  relname);
	if (nspname)
		pfree(nspname);
	if (relname)
		pfree(relname);
	pfree(att);
	return result;
}

/*
 * A table or column dropped from the PostgreSQL endpoint must lose its rows,
 * or a new object of the same name would show the old names. T-SQL drops
 * clean up in their own handlers, and internal drops remove nothing the user
 * made.
 */
void
delete_bbf_ident_mapping_on_drop(Oid relid, int subId, void *arg)
{
	int			dropflags = arg ? ((ObjectAccessDrop *) arg)->dropflags : 0;
	char		relkind;
	Oid			mapping;
	char	   *nspname;
	char	   *relname;
	char	   *att;

	if ((dropflags & PERFORM_DELETION_INTERNAL) || babelfish_dump_restore ||
		IsBinaryUpgrade)
		return;
	relkind = get_rel_relkind(relid);
	if ((relkind != RELKIND_RELATION && relkind != RELKIND_PARTITIONED_TABLE) ||
		get_rel_persistence(relid) == RELPERSISTENCE_TEMP)
		return;

	/* only tables in a schema of a Babelfish database have names */
	nspname = get_namespace_name(get_rel_namespace(relid));
	if (nspname == NULL ||
		!DbidIsValid(get_dbid_from_physical_schema_name(nspname, true)))
	{
		if (nspname)
			pfree(nspname);
		return;
	}

	/* DROP EXTENSION can drop the catalog before the objects it lists */
	mapping = get_bbf_ident_mapping_oid();
	if (!OidIsValid(mapping) || relid == mapping ||
		!SearchSysCacheExists1(RELOID, ObjectIdGetDatum(mapping)) ||
		!SearchSysCacheExists1(RELOID,
							   ObjectIdGetDatum(get_bbf_ident_mapping_idx_oid())))
	{
		pfree(nspname);
		return;
	}

	relname = get_rel_name(relid);
	if (subId == 0)
		delete_bbf_ident_mapping_for_drop(OBJECT_TABLE, nspname, relname);
	else if ((att = get_attname(relid, subId, true)) != NULL)
	{
		delete_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT, relname);
		pfree(att);
	}
	pfree(nspname);
	pfree(relname);
}

/*
 * Does sys.default_constraints show the defaults of relid? Only for a T-SQL
 * table (sys.tables): not a view, partition, temp table or table type.
 */
static bool
default_relation_shown(Oid relid)
{
	char		relkind = get_rel_relkind(relid);

	return (relkind == RELKIND_RELATION || relkind == RELKIND_PARTITIONED_TABLE) &&
		!get_rel_relispartition(relid) &&
		get_rel_persistence(relid) != RELPERSISTENCE_TEMP &&
		!is_table_type_relation(relid);
}

/* Does relid.attname currently carry a default? */
static bool
column_has_default(Oid relid, const char *attname)
{
	HeapTuple	atttup;
	bool		result = false;

	atttup = SearchSysCacheAttName(relid, attname);
	if (HeapTupleIsValid(atttup))
	{
		Form_pg_attribute att = (Form_pg_attribute) GETSTRUCT(atttup);

		result = att->atthasdef && !att->attisdropped &&
			att->attgenerated == '\0';
		ReleaseSysCache(atttup);
	}
	return result;
}

/*
 * The physical schema and table names that key the DEFAULT rows of relid,
 * palloc'd, or false for a relation whose DEFAULTs have no stored names (as
 * in store_default_constraint_name).
 */
static bool
default_mapping_keys(Oid relid, char **nspname, char **relname)
{
	char		relkind;

	*nspname = NULL;
	*relname = NULL;
	if (!OidIsValid(get_bbf_ident_mapping_oid()) ||
		!SearchSysCacheExists1(RELOID, ObjectIdGetDatum(relid)))
		return false;
	relkind = get_rel_relkind(relid);
	if (get_rel_persistence(relid) == RELPERSISTENCE_TEMP ||
		(relkind != RELKIND_RELATION && relkind != RELKIND_PARTITIONED_TABLE))
		return false;

	*nspname = get_namespace_name(get_rel_namespace(relid));
	*relname = get_rel_name(relid);
	if (*nspname == NULL || *relname == NULL)
	{
		if (*nspname)
			pfree(*nspname);
		if (*relname)
			pfree(*relname);
		*nspname = NULL;
		*relname = NULL;
		return false;
	}
	return true;
}

/* length of the MD5 hash pltsql_truncate_identifier appends */
#define TRUNCATED_NAME_HASH_LEN 32
/* shortest prefix it keeps: 31 bytes, cut back to a character boundary */
#define TRUNCATED_NAME_MIN_PREFIX_LEN \
	(NAMEDATALEN - TRUNCATED_NAME_HASH_LEN - 1 - (MAX_MULTIBYTE_CHAR_LEN - 1))

/*
 * Could key be the scanner form of a name of 64 bytes or more? Such a key
 * is cut the T-SQL way (28 to 31 bytes, then a 32-character MD5 hash).
 */
static bool
key_may_be_hashed_name(const char *key, size_t keylen)
{
	if (keylen < TRUNCATED_NAME_MIN_PREFIX_LEN + TRUNCATED_NAME_HASH_LEN ||
		keylen >= NAMEDATALEN)
		return false;
	for (size_t i = keylen - TRUNCATED_NAME_HASH_LEN; i < keylen; i++)
		if (!((key[i] >= '0' && key[i] <= '9') || (key[i] >= 'a' && key[i] <= 'f')))
			return false;
	return true;
}

/*
 * The name of a default with no stored name, as sys.default_constraints
 * shows it: 'DF_' || <table name as sys.tables shows it> || '_' ||
 * <pg_attrdef oid>, cut to 128 characters by the sys.sysname cast; palloc'd.
 */
static char *
system_default_name(Oid relid, Oid attrdef_oid)
{
	char	   *relname = get_rel_name(relid);
	char	   *tabname;
	char	   *name;
	int			len;

	if (relname == NULL)
		return NULL;

	/* sys.tables: lower(bbf_original_rel_name) for a long physical name */
	if (strlen(relname) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
	{
		char	   *orig = get_original_relname(relid, false);

		tabname = orig ? asc_tolower(orig, strlen(orig)) : pstrdup(relname);
		if (orig)
			pfree(orig);
	}
	else
		tabname = pstrdup(relname);

	name = psprintf("DF_%s_%u", tabname, attrdef_oid);
	len = strlen(name);
	if (pg_mbstrlen_with_len(name, len) > 128)
		name[pg_mbcharcliplen(name, len, 128)] = '\0';

	pfree(tabname);
	pfree(relname);
	return name;
}

/*
 * Does key name the default of relid.attnum, whose pg_attrdef oid is
 * attrdef_oid, by the name it has when no name is stored? Returns the
 * column name, or NULL.
 */
static char *
system_default_name_matches(Oid relid, Oid attrdef_oid, AttrNumber attnum,
							const char *key)
{
	char	   *sysname = system_default_name(relid, attrdef_oid);
	char	   *syskey;
	char	   *att = NULL;
	char	   *nspname;
	char	   *relname;

	if (sysname == NULL)
		return NULL;
	syskey = default_name_key(sysname, strlen(sysname));
	if (strcmp(syskey, key) == 0 &&
		(att = get_attname(relid, attnum, true)) != NULL)
	{
		char	   *stored = NULL;

		if (default_mapping_keys(relid, &nspname, &relname))
		{
			stored = lookup_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT,
											  relname);
			pfree(nspname);
			pfree(relname);
		}

		/* a default with a stored name answers only to that name */
		if (stored || !column_has_default(relid, att))
		{
			pfree(att);
			att = NULL;
		}
		if (stored)
			pfree(stored);
	}
	pfree(syskey);
	pfree(sysname);
	return att;
}

/*
 * Begin a scan of the DEFAULT rows of schema nspname. A DEFAULT name need
 * only be unique within its table, so every row of the schema is read and
 * each is checked with default_row_named. names must outlive the scan.
 */
static SysScanDesc
begin_default_name_scan(Relation rel, ScanKey skey, NameData *names,
						const char *nspname)
{
	init_bbf_ident_mapping_keys(skey, names, 2, nspname, BBF_IDENT_DEFAULT,
								NULL, NULL);
	return systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 2, skey);
}

/* Is the stored name of this DEFAULT row key (scanner form)? */
static bool
default_row_named(HeapTuple tuple, Relation rel, const char *key, size_t keylen)
{
	bool		isnull;
	Datum		datum = heap_getattr(tuple, Anum_bbf_ident_mapping_original_name,
									 RelationGetDescr(rel), &isnull);
	text	   *name;

	if (isnull)
		return false;
	name = DatumGetTextPP(datum);
	return default_name_matches(VARDATA_ANY(name), VARSIZE_ANY_EXHDR(name),
								key, keylen);
}

/* A name column of a DEFAULT row. */
static const char *
default_row_col(HeapTuple tuple, Relation rel, AttrNumber attno)
{
	bool		isnull;

	return NameStr(*DatumGetName(heap_getattr(tuple, attno,
											  RelationGetDescr(rel), &isnull)));
}

/* Count a match of find_default_constraints(). */
static void
count_default_match(int *found, Oid *relid, char **attname, List **matches,
					Oid match_relid, char *match_att)
{
	(*found)++;
	if (matches)
		*matches = lappend_oid(*matches, match_relid);
	*relid = match_relid;
	if (*attname)
		pfree(*attname);
	*attname = match_att;
}

/*
 * sp_rename of a DEFAULT: count the defaults of schema nspoid named key
 * (scanner form), by stored name or, for a default with no stored name, by
 * the name sys.default_constraints shows for it. The table and column of the
 * last one found are returned in *relid and *attname (palloc'd); if matches
 * is not NULL, the table of each one found is appended to *matches.
 */
int
find_default_constraints(Oid nspoid, const char *key, Oid *relid, char **attname,
						 List **matches)
{
	char	   *nspname;
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData skey[2];
	HeapTuple	tuple;
	NameData	names[3];
	size_t		keylen = strlen(key);
	int			found = 0;

	*relid = InvalidOid;
	*attname = NULL;
	if (!OidIsValid(nspoid) || !OidIsValid(get_bbf_ident_mapping_oid()) ||
		(nspname = get_namespace_name(nspoid)) == NULL)
		return 0;

	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	scan = begin_default_name_scan(rel, skey, names, nspname);
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		const char *att;
		const char *parent;
		Oid			parent_relid;

		if (!default_row_named(tuple, rel, key, keylen))
			continue;
		att = default_row_col(tuple, rel, Anum_bbf_ident_mapping_truncated_name);
		parent = default_row_col(tuple, rel, Anum_bbf_ident_mapping_parent_name);
		parent_relid = get_relname_relid(parent, nspoid);
		if (!OidIsValid(parent_relid) || !default_relation_shown(parent_relid) ||
			!column_has_default(parent_relid, att))
			continue;
		count_default_match(&found, relid, attname, matches, parent_relid, pstrdup(att));
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);

	/*
	 * A default with no stored name answers to its shown name
	 * 'DF_<table>_<oid>' (system_default_name). An uncut key ends with the
	 * pg_attrdef oid; a hashed key has lost it, so the defaults of tables of
	 * the schema whose name starts as the key does are tried.
	 */
	if (found == 0 && keylen >= 3 && strncmp(key, "df_", 3) == 0)
	{
		if (!key_may_be_hashed_name(key, keylen))
		{
			const char *p = strrchr(key, '_');
			char	   *end = NULL;
			unsigned long oid = 0;

			if (p != NULL && p[1] >= '0' && p[1] <= '9')
			{
				errno = 0;
				oid = strtoul(p + 1, &end, 10);
				if (errno != 0 || *end != '\0' || oid > PG_UINT32_MAX)
					p = NULL;
			}
			else
				p = NULL;
			if (p != NULL)
			{
				ObjectAddress col = GetAttrDefaultColumnAddress((Oid) oid);
				char	   *att;

				if (OidIsValid(col.objectId) &&
					get_rel_namespace(col.objectId) == nspoid &&
					default_relation_shown(col.objectId) &&
					(att = system_default_name_matches(col.objectId, (Oid) oid,
													   col.objectSubId, key)) != NULL)
					count_default_match(&found, relid, attname, matches,
										col.objectId, att);
			}
		}
		else
		{
			size_t		prefixlen = Min(keylen - TRUNCATED_NAME_HASH_LEN - 3, 24);
			Relation	adrel = table_open(AttrDefaultRelationId, AccessShareLock);

			scan = systable_beginscan(adrel, InvalidOid, false, NULL, 0, NULL);
			while (HeapTupleIsValid(tuple = systable_getnext(scan)))
			{
				Form_pg_attrdef ad = (Form_pg_attrdef) GETSTRUCT(tuple);
				HeapTuple	reltup;
				bool		candidate;
				char	   *att;

				reltup = SearchSysCache1(RELOID, ObjectIdGetDatum(ad->adrelid));
				if (!HeapTupleIsValid(reltup))
					continue;
				{
					Form_pg_class relform = (Form_pg_class) GETSTRUCT(reltup);

					candidate = relform->relnamespace == nspoid &&
						strlen(NameStr(relform->relname)) >= prefixlen &&
						pg_strncasecmp(NameStr(relform->relname), key + 3,
									   prefixlen) == 0;
				}
				ReleaseSysCache(reltup);
				if (candidate && default_relation_shown(ad->adrelid) &&
					(att = system_default_name_matches(ad->adrelid, ad->oid,
													   ad->adnum, key)) != NULL)
					count_default_match(&found, relid, attname, matches,
										ad->adrelid, att);
			}
			systable_endscan(scan);
			table_close(adrel, AccessShareLock);
		}
	}

	pfree(nspname);
	return found;
}

/*
 * Is key (scanner form) the stored name of a DEFAULT in schema nspoid? A
 * DEFAULT name need only be unique within its table, but sp_rename, as in
 * T-SQL, refuses a new name that any object of the schema has.
 */
bool
default_constraint_name_taken(Oid nspoid, const char *key)
{
	char	   *nspname;
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData skey[2];
	HeapTuple	tuple;
	NameData	names[3];
	size_t		keylen = strlen(key);
	bool		taken = false;

	if (!OidIsValid(nspoid) || !OidIsValid(get_bbf_ident_mapping_oid()) ||
		(nspname = get_namespace_name(nspoid)) == NULL)
		return false;

	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	scan = begin_default_name_scan(rel, skey, names, nspname);
	while (!taken && HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		Oid			parent_relid;

		if (!default_row_named(tuple, rel, key, keylen))
			continue;
		parent_relid = get_relname_relid(default_row_col(tuple, rel,
														 Anum_bbf_ident_mapping_parent_name),
										 nspoid);
		taken = OidIsValid(parent_relid) &&
			column_has_default(parent_relid,
							   default_row_col(tuple, rel,
											   Anum_bbf_ident_mapping_truncated_name));
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);
	pfree(nspname);
	return taken;
}

/*
 * sp_rename of a DEFAULT: store new_name as the name of the default of
 * relid.attname, as store_default_constraint_name() does for a named
 * DEFAULT: one row, holding the name downcased, whole when it is 64 bytes
 * or more. new_key is its scanner form. pg_attrdef has no name, so only the
 * mapping row changes.
 */
void
rename_default_constraint_name(Oid relid, const char *attname,
							   const char *new_key, const char *new_name)
{
	char	   *nspname;
	char	   *relname;
	char	   *name = (char *) new_key;

	if (!default_mapping_keys(relid, &nspname, &relname))
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("cannot store a DEFAULT name for relation %u", relid)));

	if (strlen(new_name) >= NAMEDATALEN)
	{
		char	   *full = downcase_identifier(new_name, strlen(new_name), false,
											   false);

		/* keep it only if it is the name the scanner cut to new_key */
		if (default_name_matches(full, strlen(full), new_key, strlen(new_key)))
			name = full;
		else
			pfree(full);
	}

	/* replaces the row of attname */
	insert_bbf_ident_mapping(attname, name, nspname, BBF_IDENT_DEFAULT, relname);
	CommandCounterIncrement();

	if (name != new_key)
		pfree(name);
	pfree(nspname);
	pfree(relname);
}

/*
 * Is the DEFAULT of relid.attname shown with a generated name, that is, has
 * it no stored name?
 */
bool
default_constraint_is_system_named(Oid relid, const char *attname)
{
	char	   *nspname;
	char	   *relname;
	char	   *stored;

	if (!default_mapping_keys(relid, &nspname, &relname))
		return false;
	stored = lookup_bbf_ident_mapping(attname, nspname, BBF_IDENT_DEFAULT, relname);
	pfree(nspname);
	pfree(relname);
	if (stored == NULL)
		return true;
	pfree(stored);
	return false;
}

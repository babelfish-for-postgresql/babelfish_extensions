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
#include "catalog/objectaddress.h"
#include "catalog/pg_attrdef.h"
#include "catalog/pg_attribute.h"
#include "catalog/pg_class.h"
#include "catalog/pg_constraint.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "commands/tablecmds.h"
#include "common/hashfn.h"
#include "mb/pg_wchar.h"
#include "nodes/makefuncs.h"
#include "nodes/parsenodes.h"
#include "parser/analyze.h"
#include "parser/scansup.h"
#include "storage/lmgr.h"
#include "tcop/dest.h"
#include "tcop/utility.h"
#include "utils/acl.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/formatting.h"
#include "utils/lsyscache.h"
#include "utils/rel.h"
#include "utils/snapmgr.h"
#include "utils/syscache.h"

#include "catalog.h"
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
 * insert_bbf_ident_mapping - Insert an entry mapping truncated name
 * to its original name. Only inserts if original name differs from the
 * physical (truncated/downcased) name.
 */
void
insert_bbf_ident_mapping(const char *truncated_name,
								const char *original_name,
								const char *nspname,
								BbfIdentMappingObjType objtype,
								const char *parent_name)
{
	Relation	rel;
	HeapTuple	tuple;
	Oid			pg_catalog_type = bbf_ident_mapping_catalog_oid(objtype);
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	NameData	truncated_namedata;
	NameData	nspname_data;
	NameData	parent_namedata;

	/*
	 * DEFAULT rows need the name lock, the schema-wide duplicate check and
	 * the replace logic of store_default_constraint_name.
	 */
	if (objtype == BBF_IDENT_DEFAULT)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg_internal("DEFAULT names must be stored with store_default_constraint_name")));

	/*
	 * This catalog only tracks identifiers that were physically truncated
	 * because they exceeded NAMEDATALEN; callers gate on the original name's
	 * length before calling. As a safety net, skip when original_name is NULL
	 * or already equal to the stored physical (truncated/downcased) name so we
	 * never insert a redundant self-mapping.
	 */
	if (original_name == NULL || strcmp(original_name, truncated_name) == 0)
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
	 * If a row for this key already exists, decide between a no-op and an
	 * overwrite based on its stored original name.
	 *
	 * The primary key is (truncated_name, nspname, pg_catalog_type,
	 * parent_name). Two situations reach this point:
	 *
	 *  1. The exact same object is being (re)stored -- e.g. CREATE OR REPLACE
	 *     of a function/type, or a utility hook that fires more than once for
	 *     the same statement. The existing original name matches the new one,
	 *     so we simply skip (re-inserting would raise a spurious duplicate-key
	 *     error that aborts otherwise-valid DDL).
	 *
	 *  2. A stale row was left behind by a drop that bypassed the T-SQL DROP
	 *     cleanup. This can only happen through interoperability paths (a drop
	 *     issued in the PG dialect, a cascaded drop, DROP OWNED BY / REASSIGN
	 *     OWNED, or DROP EXTENSION) -- a pure T-SQL workload always cleans the
	 *     row on DROP. The catalog is also SELECT-only to users, so no user can
	 *     inject such a row. In that rare case a new object whose physical name
	 *     collides with the orphan is being created with a DIFFERENT original
	 *     name; we must not keep displaying the old object's name, so overwrite
	 *     the row with the new original name instead of skipping.
	 *
	 * Distinguish the two by comparing the stored original name: identical =>
	 * skip; different => overwrite (delete the stale row, then insert below).
	 */
	{
		char *existing = lookup_bbf_ident_mapping(truncated_name, nspname,
												  objtype, parent_name);
		if (existing)
		{
			bool identical = (strcmp(existing, original_name) == 0);

			pfree(existing);
			if (identical)
				return;

			/*
			 * Stale row masking a new object's name: remove it so the insert
			 * below records the correct current original name.
			 */
			delete_bbf_ident_mapping(truncated_name, nspname, objtype,
									 parent_name);
		}
	}

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	MemSet(nulls, false, sizeof(nulls));

	namestrcpy(&nspname_data, nspname);
	namestrcpy(&truncated_namedata, truncated_name);
	namestrcpy(&parent_namedata, parent_name ? parent_name : "");

	values[Anum_bbf_ident_mapping_nspname - 1] = NameGetDatum(&nspname_data);
	values[Anum_bbf_ident_mapping_pg_catalog_type - 1] = ObjectIdGetDatum(pg_catalog_type);
	values[Anum_bbf_ident_mapping_truncated_name - 1] = NameGetDatum(&truncated_namedata);
	values[Anum_bbf_ident_mapping_original_name - 1] = CStringGetTextDatum(original_name);
	values[Anum_bbf_ident_mapping_parent_name - 1] = NameGetDatum(&parent_namedata);

	tuple = heap_form_tuple(RelationGetDescr(rel), values, nulls);
	CatalogTupleInsert(rel, tuple);

	heap_freetuple(tuple);
	table_close(rel, RowExclusiveLock);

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
	Oid			pg_catalog_type = bbf_ident_mapping_catalog_oid(objtype);
	NameData	truncated_namedata;
	NameData	nspname_data;
	NameData	parent_namedata;

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return NULL;

	namestrcpy(&truncated_namedata, truncated_name);
	namestrcpy(&nspname_data, nspname);
	namestrcpy(&parent_namedata, parent_name ? parent_name : "");

	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);

	/*
	 * All four key columns are known here, so scan the primary-key index for
	 * an exact match. This is only reached on DDL paths (CREATE/ALTER of
	 * constraints, parameters, sequences and types), never on the DML or query
	 * hot path, so a direct catalog lookup is preferable to a dedicated
	 * syscache.
	 */
	ScanKeyInit(&scanKey[0],
				Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&nspname_data));
	ScanKeyInit(&scanKey[1],
				Anum_bbf_ident_mapping_pg_catalog_type,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(pg_catalog_type));
	ScanKeyInit(&scanKey[2],
				Anum_bbf_ident_mapping_parent_name,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&parent_namedata));
	ScanKeyInit(&scanKey[3],
				Anum_bbf_ident_mapping_truncated_name,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&truncated_namedata));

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
	HeapTuple	tuple;
	NameData	truncated_namedata;
	NameData	nspname_data;
	NameData	parent_namedata;
	Oid			pg_catalog_type = bbf_ident_mapping_catalog_oid(objtype);
	bool		by_parent = (truncated_name == NULL);

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	namestrcpy(&nspname_data, nspname);
	namestrcpy(&parent_namedata, parent_name ? parent_name : "");

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	if (!by_parent)
	{
		SysScanDesc scan;
		ScanKeyData scanKey[4];

		/*
		 * All four key columns are known, so use the primary-key index for an
		 * exact match. Only reached on DDL paths (DROP/rename of the mapped
		 * object), so a direct catalog lookup is preferable to a syscache.
		 */
		namestrcpy(&truncated_namedata, truncated_name);
		ScanKeyInit(&scanKey[0],
					Anum_bbf_ident_mapping_nspname,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&nspname_data));
		ScanKeyInit(&scanKey[1],
					Anum_bbf_ident_mapping_pg_catalog_type,
					BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(pg_catalog_type));
		ScanKeyInit(&scanKey[2],
					Anum_bbf_ident_mapping_parent_name,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&parent_namedata));
		ScanKeyInit(&scanKey[3],
					Anum_bbf_ident_mapping_truncated_name,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&truncated_namedata));

		scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
								  NULL, 4, scanKey);

		tuple = systable_getnext(scan);
		if (HeapTupleIsValid(tuple))
			CatalogTupleDelete(rel, &tuple->t_self);

		systable_endscan(scan);
	}
	else
	{
		SysScanDesc scan;
		ScanKeyData scanKey[3];

		/*
		 * Key the scan on (nspname, pg_catalog_type, parent_name) so we don't
		 * walk the entire catalog on every DROP. These are the leading three
		 * columns of the primary key, so the PK index serves this prefix scan
		 * directly; truncated_identifier_name (the trailing PK column) is not
		 * known here and is simply left unconstrained.
		 */
		ScanKeyInit(&scanKey[0],
					Anum_bbf_ident_mapping_nspname,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&nspname_data));
		ScanKeyInit(&scanKey[1],
					Anum_bbf_ident_mapping_pg_catalog_type,
					BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(pg_catalog_type));
		ScanKeyInit(&scanKey[2],
					Anum_bbf_ident_mapping_parent_name,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&parent_namedata));

		scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
								  NULL, 3, scanKey);

		while (HeapTupleIsValid(tuple = systable_getnext(scan)))
			CatalogTupleDelete(rel, &tuple->t_self);

		systable_endscan(scan);
	}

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
			/* All constraints of the table, keyed on the table as parent. */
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
 * update_bbf_ident_mapping_parent - Re-point all entries matching
 * nspname + pg_catalog_type + old_parent_name to new_parent_name. Used when a
 * parent object is renamed (e.g. sp_rename on a table), so that constraint
 * mapping rows continue to match the parent's new physical name at DROP time.
 * Without this, a rename orphans the rows (their parent_name still holds the
 * old physical name) and DROP-time cleanup misses them, leaking a stale row
 * that could later resolve to the wrong original name.
 */
void
update_bbf_ident_mapping_parent(const char *nspname,
								BbfIdentMappingObjType objtype,
								const char *old_parent_name,
								const char *new_parent_name)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData scanKey[3];
	HeapTuple	tuple;
	NameData	nspname_data;
	NameData	old_parent_data;
	NameData	new_parent_data;
	Oid			pg_catalog_type = bbf_ident_mapping_catalog_oid(objtype);
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	bool		replaces[BBF_IDENT_MAPPING_NUM_COLS];

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	/* Nothing to do if the physical parent name did not change. */
	if (old_parent_name && new_parent_name &&
		strcmp(old_parent_name, new_parent_name) == 0)
		return;

	namestrcpy(&nspname_data, nspname);
	namestrcpy(&old_parent_data, old_parent_name ? old_parent_name : "");
	namestrcpy(&new_parent_data, new_parent_name ? new_parent_name : "");

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	ScanKeyInit(&scanKey[0],
				Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&nspname_data));
	ScanKeyInit(&scanKey[1],
				Anum_bbf_ident_mapping_pg_catalog_type,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(pg_catalog_type));
	ScanKeyInit(&scanKey[2],
				Anum_bbf_ident_mapping_parent_name,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&old_parent_data));

	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 3, scanKey);

	/*
	 * Every matching row gets the same single-column update (parent_name ->
	 * new_parent_data), so the values/nulls/replaces arrays are identical
	 * across iterations and can be set up once outside the loop.
	 */
	MemSet(values, 0, sizeof(values));
	MemSet(nulls, false, sizeof(nulls));
	MemSet(replaces, false, sizeof(replaces));

	values[Anum_bbf_ident_mapping_parent_name - 1] = NameGetDatum(&new_parent_data);
	replaces[Anum_bbf_ident_mapping_parent_name - 1] = true;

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
	NameData	old_nspname_data;
	NameData	new_nspname_data;
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	bool		replaces[BBF_IDENT_MAPPING_NUM_COLS];

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	if (old_nspname == NULL || new_nspname == NULL ||
		strcmp(old_nspname, new_nspname) == 0)
		return;

	namestrcpy(&old_nspname_data, old_nspname);
	namestrcpy(&new_nspname_data, new_nspname);

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	ScanKeyInit(&scanKey[0],
				Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&old_nspname_data));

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
	NameData	nspname_data;

	if (!OidIsValid(get_bbf_ident_mapping_oid()))
		return;

	namestrcpy(&nspname_data, nspname);

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	ScanKeyInit(&scanKey[0],
				Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&nspname_data));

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
	size_t		qlen;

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

	qlen = strlen(queryString);

	/* drop rows a PG-endpoint DROP TABLE of the same name left behind */
	forget_default_constraint_names(relOid);

	foreach(lc, create_stmt->tableElts)
	{
		Node *elt = (Node *) lfirst(lc);

		if (IsA(elt, Constraint))
		{
			Constraint *con = (Constraint *) elt;

			if (con->conname && !create_stmt->tsql_tabletype)
				check_constraint_name_not_default(relOid, con->conname);

			if (con->conname && con->location >= 0 &&
				(size_t) con->location + CONSTRAINT_KEYWORD_LEN < qlen &&
				pg_strncasecmp(queryString + con->location, "CONSTRAINT",
							   CONSTRAINT_KEYWORD_LEN) == 0)
			{
				const char *start = skip_collist_separators(queryString + con->location + CONSTRAINT_KEYWORD_LEN);
				char *original_name;

				original_name = extract_identifier(start, NULL);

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

				/* Table types are not tracked: DROP TYPE keeps no row clean. */
				if (IsA(con, Constraint) && con->contype == CONSTR_DEFAULT &&
					con->conname && coldef->colname &&
					!create_stmt->tsql_tabletype)
				{
					store_default_constraint_name(relOid, coldef->colname,
												  con->conname);

					/* a long name also keeps its original form below */
				}
				else if (IsA(con, Constraint) && con->conname &&
						 !create_stmt->tsql_tabletype &&
						 (con->contype == CONSTR_CHECK ||
						  con->contype == CONSTR_FOREIGN ||
						  con->contype == CONSTR_PRIMARY ||
						  con->contype == CONSTR_UNIQUE ||
						  con->contype == CONSTR_NOTNULL))
					check_constraint_name_not_default(relOid, con->conname);

				if (IsA(con, Constraint) && con->conname && con->location >= 0 &&
					(size_t) con->location + CONSTRAINT_KEYWORD_LEN < qlen &&
					pg_strncasecmp(queryString + con->location, "CONSTRAINT",
								   CONSTRAINT_KEYWORD_LEN) == 0)
				{
					const char *start = skip_collist_separators(queryString + con->location + CONSTRAINT_KEYWORD_LEN);
					char *original_name;

					original_name = extract_identifier(start, NULL);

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

	/* give every unnamed default the name it is shown with from now on */
	if (!create_stmt->tsql_tabletype)
		store_generated_default_names(relOid);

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
 * Named DEFAULT constraints. pg_attrdef has no name, so the name is kept in
 * babelfish_identifier_mapping (pg_catalog_type = pg_attrdef) keyed by the
 * physical schema, table and column, in the downcased/truncated form the
 * T-SQL scanner gives DROP CONSTRAINT <name>.
 */

/*
 * Whether this database has the mapping catalog. The hooks that keep DEFAULT
 * names also run for PostgreSQL-endpoint DDL, which can happen in a database
 * that has no sys schema; get_bbf_ident_mapping_oid would raise there.
 */
static bool
default_mapping_available(void)
{
	return OidIsValid(get_namespace_oid("sys", true)) &&
		OidIsValid(get_bbf_ident_mapping_oid());
}

/* Resolve the physical (namespace, relation) names of relid; palloc'd. */
static bool
default_mapping_keys(Oid relid, char **nspname, char **relname)
{
	*nspname = NULL;
	*relname = NULL;

	if (!OidIsValid(relid) || !default_mapping_available())
		return false;

	/*
	 * Temp tables go away without a T-SQL DROP and their schema is reused, so
	 * they are not tracked. Neither are views.
	 */
	if (get_rel_persistence(relid) == RELPERSISTENCE_TEMP)
		return false;
	if (get_rel_relkind(relid) != RELKIND_RELATION &&
		get_rel_relkind(relid) != RELKIND_PARTITIONED_TABLE)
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
 * A DEFAULT row holds either a name the user gave, stored in the downcased
 * and truncated form the T-SQL scanner gives DROP CONSTRAINT <name>, or a
 * name generated for an unnamed default, stored as sys.default_constraints
 * shows it: 'DF_<table>_<oid>', frozen when the default was created. User
 * names are always downcased, so only a generated name starts with an
 * upper-case "DF_"; sys.default_constraints relies on this for
 * is_system_named.
 */
#define GENERATED_DEFAULT_NAME_PREFIX "DF_"

static bool table_constraint_name_taken(Oid nspoid, const char *key);

static bool
default_name_is_generated(const char *name, size_t len)
{
	return len >= 3 && memcmp(name, GENERATED_DEFAULT_NAME_PREFIX, 3) == 0;
}

/* Compare a mapping row's original name with key (scanner form). */
static bool
mapping_name_equals(Datum datum, const char *key, size_t keylen)
{
	text	   *t = DatumGetTextPP(datum);
	const char *name = VARDATA_ANY(t);
	size_t		len = VARSIZE_ANY_EXHDR(t);
	bool		result;

	if (default_name_is_generated(name, len))
	{
		char	   *norm = downcase_truncate_identifier(name, (int) len, false);

		result = strcmp(norm, key) == 0;
		pfree(norm);
	}
	else
		result = len == keylen && memcmp(name, key, keylen) == 0;
	if ((Pointer) t != DatumGetPointer(datum))
		pfree(t);
	return result;
}

/*
 * The name sys.default_constraints shows for a default with no stored name,
 * and the name stored for an unnamed default when it is created:
 * 'DF_' || <table name as sys.tables shows it> || '_' || <pg_attrdef oid>,
 * cut to 128 characters by the sys.sysname cast. The upgrade script
 * backfills existing defaults with the same SQL expression; palloc'd.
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

	name = psprintf(GENERATED_DEFAULT_NAME_PREFIX "%s_%u", tabname,
					attrdef_oid);
	len = strlen(name);
	if (pg_mbstrlen_with_len(name, len) > 128)
		name[pg_mbcharcliplen(name, len, 128)] = '\0';

	pfree(tabname);
	pfree(relname);
	return name;
}

/*
 * A name column of a babelfish_identifier_mapping tuple. The columns are
 * NOT NULL, so a null means a damaged catalog.
 */
static const char *
mapping_name_col(HeapTuple tuple, Relation rel, AttrNumber attno)
{
	bool		isnull;
	Datum		d = heap_getattr(tuple, attno, RelationGetDescr(rel), &isnull);

	if (isnull)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg_internal("unexpected null in column %d of babelfish_identifier_mapping",
								 attno)));
	return NameStr(*DatumGetName(d));
}

/*
 * Is key the name of a DEFAULT in nspname, other than the one on
 * excl_relname.excl_attname? Rows whose default no longer exists (left by
 * PG-endpoint DDL) are ignored.
 */
static bool
default_name_in_use(const char *nspname, const char *key,
					const char *excl_relname, const char *excl_attname)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData skey[2];
	HeapTuple	tuple;
	NameData	nsp_data;
	Oid			nspoid = get_namespace_oid(nspname, true);
	size_t		keylen = strlen(key);
	bool		taken = false;

	namestrcpy(&nsp_data, nspname);
	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	ScanKeyInit(&skey[0], Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&nsp_data));
	ScanKeyInit(&skey[1], Anum_bbf_ident_mapping_pg_catalog_type,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(AttrDefaultRelationId));
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 2, skey);
	while (!taken && HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		bool		isnull;
		Datum		orig = heap_getattr(tuple,
										Anum_bbf_ident_mapping_original_name,
										RelationGetDescr(rel), &isnull);
		const char *att;
		const char *parent;
		Oid			parent_relid;

		if (isnull || !mapping_name_equals(orig, key, keylen))
			continue;
		att = mapping_name_col(tuple, rel,
							   Anum_bbf_ident_mapping_truncated_name);
		parent = mapping_name_col(tuple, rel,
								  Anum_bbf_ident_mapping_parent_name);
		if (excl_relname && excl_attname &&
			strcmp(parent, excl_relname) == 0 && strcmp(att, excl_attname) == 0)
			continue;
		parent_relid = OidIsValid(nspoid) ?
			get_relname_relid(parent, nspoid) : InvalidOid;
		if (OidIsValid(parent_relid) && column_has_default(parent_relid, att))
			taken = true;
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);

	return taken;
}

/*
 * Serialize name checks for key in nspoid until commit, so that two sessions
 * cannot both find a constraint name free and take it. The lock is on a hash
 * of the schema and name, so only DDL using the same name waits.
 *
 * Two different names can hash to the same lock. A collision only makes DDL
 * on unrelated names wait for each other (or, for transactions that each take
 * several names, report a deadlock, so one of them is retried); it never
 * decides whether a name is free. So every caller must re-read the catalog
 * after taking the lock (the snapshot is refreshed here for that) and must
 * not treat the lock alone as proof that the name is unused.
 */
void
lock_constraint_name(Oid nspoid, const char *key)
{
	uint32		h = hash_combine(murmurhash32((uint32) nspoid),
								 hash_bytes((const unsigned char *) key,
											strlen(key)));

	LockDatabaseObject(get_bbf_ident_mapping_oid(), (Oid) h, 0, ExclusiveLock);
	InvalidateCatalogSnapshot();
}

/* Msg 2714 */
static void
report_duplicate_constraint_name(const char *key)
{
	ereport(ERROR,
			(errcode(ERRCODE_DUPLICATE_OBJECT),
			 errmsg("There is already an object named '%s' in the database.",
					key)));
}

/*
 * Error out when key is already the name of a constraint or of another
 * DEFAULT in the schema; T-SQL constraint names are schema-scoped.
 */
static void
check_default_constraint_name_unused(Oid relid, const char *attname,
									 const char *nspname, const char *relname,
									 const char *key)
{
	bool		taken;

	lock_constraint_name(get_rel_namespace(relid), key);
	taken = table_constraint_name_taken(get_rel_namespace(relid), key);

	if (taken || default_name_in_use(nspname, key, relname, attname))
		report_duplicate_constraint_name(key);
}

/* Is key the name of a table constraint in nspoid? */
static bool
table_constraint_name_taken(Oid nspoid, const char *key)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData skey[2];
	HeapTuple	tuple;
	bool		taken = false;

	/* NOT NULL counts too: DROP CONSTRAINT would find it first */
	rel = table_open(ConstraintRelationId, AccessShareLock);
	ScanKeyInit(&skey[0], Anum_pg_constraint_conname, BTEqualStrategyNumber,
				F_NAMEEQ, CStringGetDatum(key));
	ScanKeyInit(&skey[1], Anum_pg_constraint_connamespace,
				BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(nspoid));
	scan = systable_beginscan(rel, ConstraintNameNspIndexId, true, NULL, 2,
							  skey);
	while (!taken && HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		Form_pg_constraint con = (Form_pg_constraint) GETSTRUCT(tuple);

		if (OidIsValid(con->conrelid) &&
			(con->contype == CONSTRAINT_CHECK ||
			 con->contype == CONSTRAINT_FOREIGN ||
			 con->contype == CONSTRAINT_PRIMARY ||
			 con->contype == CONSTRAINT_UNIQUE ||
			 con->contype == CONSTRAINT_NOTNULL))
			taken = true;
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);

	return taken;
}

/* Error out when a new constraint of relid takes a DEFAULT's name. */
void
check_constraint_name_not_default(Oid relid, const char *conname)
{
	char	   *nspname;
	char	   *relname;
	char	   *key;

	if (babelfish_dump_restore || conname == NULL)
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;
	key = downcase_truncate_identifier(conname, strlen(conname), false);
	lock_constraint_name(get_rel_namespace(relid), key);
	if (default_name_in_use(nspname, key, NULL, NULL))
		report_duplicate_constraint_name(key);
	pfree(key);
	pfree(nspname);
	pfree(relname);
}

/* Set the DEFAULT name of nspname.relname.attname, replacing any old one. */
static void
insert_default_constraint_row(const char *nspname, const char *relname,
							  const char *attname, const char *key)
{
	Relation	rel;
	HeapTuple	tuple;
	Datum		values[BBF_IDENT_MAPPING_NUM_COLS];
	bool		nulls[BBF_IDENT_MAPPING_NUM_COLS];
	NameData	att_data;
	NameData	nsp_data;
	NameData	parent_data;
	char	   *old_key;

	/*
	 * The keys are physical catalog names. namestrcpy() would cut a longer
	 * one silently, and the insert and delete keys would then differ.
	 */
	if (strlen(nspname) >= NAMEDATALEN || strlen(relname) >= NAMEDATALEN ||
		strlen(attname) >= NAMEDATALEN)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg_internal("babelfish_identifier_mapping key exceeds the maximum identifier length")));

	/* a replaced long name also has a long-name row */
	old_key = lookup_bbf_ident_mapping(attname, nspname, BBF_IDENT_DEFAULT,
									   relname);
	if (old_key)
	{
		if (strlen(old_key) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD &&
			strcmp(old_key, key) != 0)
			delete_bbf_ident_mapping(old_key, nspname, BBF_IDENT_CONSTRAINT,
									 relname);
		delete_bbf_ident_mapping(attname, nspname, BBF_IDENT_DEFAULT, relname);
		pfree(old_key);
	}

	rel = table_open(get_bbf_ident_mapping_oid(), RowExclusiveLock);

	MemSet(nulls, false, sizeof(nulls));
	namestrcpy(&nsp_data, nspname);
	namestrcpy(&att_data, attname);
	namestrcpy(&parent_data, relname);

	values[Anum_bbf_ident_mapping_nspname - 1] = NameGetDatum(&nsp_data);
	values[Anum_bbf_ident_mapping_pg_catalog_type - 1] =
		ObjectIdGetDatum(AttrDefaultRelationId);
	values[Anum_bbf_ident_mapping_truncated_name - 1] = NameGetDatum(&att_data);
	values[Anum_bbf_ident_mapping_original_name - 1] = CStringGetTextDatum(key);
	values[Anum_bbf_ident_mapping_parent_name - 1] = NameGetDatum(&parent_data);

	tuple = heap_form_tuple(RelationGetDescr(rel), values, nulls);
	CatalogTupleInsert(rel, tuple);
	heap_freetuple(tuple);
	table_close(rel, RowExclusiveLock);

	CommandCounterIncrement();
}

/* Record conname as the DEFAULT name of relid.attname. */
void
store_default_constraint_name(Oid relid, const char *attname,
							  const char *conname)
{
	char	   *nspname;
	char	   *relname;
	char	   *key;

	if (babelfish_dump_restore || attname == NULL || conname == NULL)
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;

	key = downcase_truncate_identifier(conname, strlen(conname), false);
	check_default_constraint_name_unused(relid, attname, nspname, relname, key);
	insert_default_constraint_row(nspname, relname, attname, key);

	pfree(key);
	pfree(nspname);
	pfree(relname);
}

/*
 * ALTER TABLE ADD CONSTRAINT <n> DEFAULT ... FOR and ADD <col> ...
 * CONSTRAINT <n> DEFAULT: keep the original form of a name too long for
 * NAMEDATALEN, as CREATE TABLE does, so that the views show it in full.
 * location is the Constraint's offset of the CONSTRAINT keyword.
 */
void
store_default_constraint_original_name(Oid relid, const char *conname,
									   int location, const char *queryString)
{
	char	   *nspname;
	char	   *relname;
	char	   *orig;
	size_t		qlen;

	if (babelfish_dump_restore || conname == NULL || queryString == NULL ||
		location < 0 || strlen(conname) < BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		return;
	qlen = strlen(queryString);
	if ((size_t) location + CONSTRAINT_KEYWORD_LEN >= qlen ||
		pg_strncasecmp(queryString + location, "CONSTRAINT",
					   CONSTRAINT_KEYWORD_LEN) != 0)
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;

	orig = extract_identifier(skip_collist_separators(queryString + location +
													  CONSTRAINT_KEYWORD_LEN),
							  NULL);
	if (orig && strlen(orig) >= NAMEDATALEN)
		insert_bbf_ident_mapping(conname, orig, nspname, BBF_IDENT_CONSTRAINT,
								 relname);
	if (orig)
		pfree(orig);
	pfree(nspname);
	pfree(relname);
}

/* Remove all DEFAULT name rows of relid. */
void
forget_default_constraint_names(Oid relid)
{
	char	   *nspname;
	char	   *relname;

	if (babelfish_dump_restore || !default_mapping_keys(relid, &nspname,
														&relname))
		return;
	delete_bbf_ident_mapping(NULL, nspname, BBF_IDENT_DEFAULT, relname);
	pfree(nspname);
	pfree(relname);
}

/*
 * Match key against the name sys.default_constraints shows for a default of
 * relid that has no stored name: one created from the PostgreSQL endpoint,
 * or restored from a dump taken before names were stored. Returns the
 * column name, or NULL.
 */
static char *
lookup_system_default_name(Oid relid, const char *key)
{
	char	   *nspname = NULL;
	char	   *relname = NULL;
	bool		tracked;
	Relation	adrel;
	ScanKeyData skey;
	SysScanDesc scan;
	HeapTuple	tup;
	char	   *result = NULL;

	if (pg_strncasecmp(key, "df_", 3) != 0)
		return NULL;

	tracked = default_mapping_keys(relid, &nspname, &relname);

	adrel = table_open(AttrDefaultRelationId, AccessShareLock);
	ScanKeyInit(&skey, Anum_pg_attrdef_adrelid, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(relid));
	scan = systable_beginscan(adrel, AttrDefaultIndexId, true, NULL, 1, &skey);
	while (result == NULL && HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		Form_pg_attrdef ad = (Form_pg_attrdef) GETSTRUCT(tup);
		char	   *sysname = system_default_name(relid, ad->oid);
		char	   *syskey;
		char	   *att;

		if (sysname == NULL)
			continue;
		syskey = downcase_truncate_identifier(sysname, strlen(sysname), false);
		if (strcmp(syskey, key) == 0 &&
			(att = get_attname(relid, ad->adnum, true)) != NULL)
		{
			char	   *stored = tracked ?
				lookup_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT,
										 relname) : NULL;

			/* a default with a stored name answers only to that name */
			if (stored == NULL && column_has_default(relid, att))
				result = att;
			else
				pfree(att);
			if (stored)
				pfree(stored);
		}
		pfree(syskey);
		pfree(sysname);
	}
	systable_endscan(scan);
	table_close(adrel, AccessShareLock);
	if (nspname)
		pfree(nspname);
	if (relname)
		pfree(relname);
	return result;
}

/*
 * Store a generated name for every default of relid that has no stored
 * name, so that it keeps the name it was created with. Called after T-SQL
 * CREATE TABLE and ALTER TABLE have run, when the pg_attrdef rows exist.
 */
void
store_generated_default_names(Oid relid)
{
	char	   *nspname;
	char	   *relname;
	Relation	adrel;
	ScanKeyData skey;
	SysScanDesc scan;
	HeapTuple	tup;
	List	   *attnames = NIL;
	List	   *names = NIL;
	ListCell   *lc1;
	ListCell   *lc2;

	if (babelfish_dump_restore || !OidIsValid(relid) ||
		get_rel_relispartition(relid))
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;

	adrel = table_open(AttrDefaultRelationId, AccessShareLock);
	ScanKeyInit(&skey, Anum_pg_attrdef_adrelid, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(relid));
	scan = systable_beginscan(adrel, AttrDefaultIndexId, true, NULL, 1, &skey);
	while (HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		Form_pg_attrdef ad = (Form_pg_attrdef) GETSTRUCT(tup);
		char	   *att = get_attname(relid, ad->adnum, true);
		char	   *stored;
		char	   *generated;

		if (att == NULL || !column_has_default(relid, att))
		{
			if (att)
				pfree(att);
			continue;
		}
		stored = lookup_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT,
										  relname);
		if (stored)
		{
			pfree(stored);
			pfree(att);
			continue;
		}
		generated = system_default_name(relid, ad->oid);
		if (generated == NULL)
		{
			pfree(att);
			continue;
		}
		attnames = lappend(attnames, att);
		names = lappend(names, generated);
	}
	systable_endscan(scan);
	table_close(adrel, AccessShareLock);

	forboth(lc1, attnames, lc2, names)
		insert_default_constraint_row(nspname, relname,
									  (char *) lfirst(lc1),
									  (char *) lfirst(lc2));
	list_free_deep(attnames);
	list_free_deep(names);
	pfree(nspname);
	pfree(relname);
}

/*
 * OBJECT_ID() of a DEFAULT constraint: the pg_attrdef oid of the default in
 * schema nspoid whose stored name is key (scanner form), or InvalidOid.
 */
Oid
lookup_default_constraint_oid(const char *key, Oid nspoid, Oid user_id)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData skey[2];
	HeapTuple	tuple;
	NameData	nsp_data;
	char	   *nspname;
	size_t		keylen;
	Oid			result = InvalidOid;

	if (key == NULL || !OidIsValid(nspoid) || !default_mapping_available())
		return InvalidOid;
	nspname = get_namespace_name(nspoid);
	if (nspname == NULL)
		return InvalidOid;
	keylen = strlen(key);

	namestrcpy(&nsp_data, nspname);
	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	ScanKeyInit(&skey[0], Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&nsp_data));
	ScanKeyInit(&skey[1], Anum_bbf_ident_mapping_pg_catalog_type,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(AttrDefaultRelationId));
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 2, skey);
	while (!OidIsValid(result) &&
		   HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		bool		isnull;
		Datum		orig = heap_getattr(tuple,
										Anum_bbf_ident_mapping_original_name,
										RelationGetDescr(rel), &isnull);
		const char *att;
		const char *parent;
		Oid			relid;
		AttrNumber	attnum;

		if (isnull || !mapping_name_equals(orig, key, keylen))
			continue;
		att = mapping_name_col(tuple, rel,
							   Anum_bbf_ident_mapping_truncated_name);
		parent = mapping_name_col(tuple, rel,
								  Anum_bbf_ident_mapping_parent_name);
		relid = get_relname_relid(parent, nspoid);
		if (!OidIsValid(relid) || !column_has_default(relid, att) ||
			pg_class_aclcheck(relid, user_id, ACL_SELECT) != ACLCHECK_OK)
			continue;
		attnum = get_attnum(relid, att);
		if (attnum != InvalidAttrNumber)
			result = GetAttrDefaultOid(relid, attnum);
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);
	pfree(nspname);
	return result;
}

/*
 * The name sys.default_constraints shows for the DEFAULT whose pg_attrdef
 * oid is attrdef_oid, with the same rules as the view; palloc'd, or NULL
 * when there is no such default. *nspoid is set to the table's schema.
 *
 * No permission check is done here: callers must first check that the user
 * may see the default (OBJECT_NAME and OBJECT_SCHEMA_NAME do so through
 * get_object_from_pg_attrdef).
 */
char *
default_constraint_name_by_oid(Oid attrdef_oid, Oid *nspoid)
{
	Relation	adrel;
	ScanKeyData skey;
	SysScanDesc scan;
	HeapTuple	tup;
	Oid			relid = InvalidOid;
	AttrNumber	attnum = InvalidAttrNumber;
	char	   *att;
	char	   *nspname;
	char	   *relname;
	char	   *result = NULL;

	adrel = table_open(AttrDefaultRelationId, AccessShareLock);
	ScanKeyInit(&skey, Anum_pg_attrdef_oid, BTEqualStrategyNumber,
				F_OIDEQ, ObjectIdGetDatum(attrdef_oid));
	scan = systable_beginscan(adrel, AttrDefaultOidIndexId, true, NULL, 1,
							  &skey);
	if (HeapTupleIsValid(tup = systable_getnext(scan)))
	{
		relid = ((Form_pg_attrdef) GETSTRUCT(tup))->adrelid;
		attnum = ((Form_pg_attrdef) GETSTRUCT(tup))->adnum;
	}
	systable_endscan(scan);
	table_close(adrel, AccessShareLock);

	if (!OidIsValid(relid) || (att = get_attname(relid, attnum, true)) == NULL)
		return NULL;
	*nspoid = get_rel_namespace(relid);

	if (default_mapping_keys(relid, &nspname, &relname))
	{
		result = lookup_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT,
										  relname);

		/* a long user name is kept whole in its pg_constraint row */
		if (result && strncmp(result, GENERATED_DEFAULT_NAME_PREFIX, 3) != 0 &&
			strlen(result) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		{
			char	   *orig;

			orig = lookup_bbf_ident_mapping(result, nspname,
											BBF_IDENT_CONSTRAINT, relname);

			if (orig)
			{
				pfree(result);
				result = asc_tolower(orig, strlen(orig));
				pfree(orig);
			}
		}
		pfree(nspname);
		pfree(relname);
	}
	pfree(att);
	return result ? result : system_default_name(relid, attrdef_oid);
}

/*
 * Find the column of relid whose DEFAULT is named conname, by stored name or
 * by system name. Returns the column name, or NULL.
 */
char *
lookup_default_constraint_column(Oid relid, const char *conname)
{
	char	   *nspname;
	char	   *relname;
	char	   *result = NULL;
	char	   *key;

	if (conname == NULL)
		return NULL;

	key = downcase_truncate_identifier(conname, strlen(conname), false);

	if (default_mapping_keys(relid, &nspname, &relname))
	{
		Relation	rel;
		SysScanDesc scan;
		ScanKeyData scanKey[3];
		HeapTuple	tuple;
		NameData	nsp_data;
		NameData	parent_data;
		size_t		keylen = strlen(key);

		namestrcpy(&nsp_data, nspname);
		namestrcpy(&parent_data, relname);

		rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
		ScanKeyInit(&scanKey[0], Anum_bbf_ident_mapping_nspname,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&nsp_data));
		ScanKeyInit(&scanKey[1], Anum_bbf_ident_mapping_pg_catalog_type,
					BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(AttrDefaultRelationId));
		ScanKeyInit(&scanKey[2], Anum_bbf_ident_mapping_parent_name,
					BTEqualStrategyNumber, F_NAMEEQ,
					NameGetDatum(&parent_data));
		scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
								  NULL, 3, scanKey);
		while (result == NULL &&
			   HeapTupleIsValid(tuple = systable_getnext(scan)))
		{
			bool		isnull;
			Datum		orig;
			const char *att;

			orig = heap_getattr(tuple, Anum_bbf_ident_mapping_original_name,
								RelationGetDescr(rel), &isnull);

			if (isnull || !mapping_name_equals(orig, key, keylen))
				continue;
			att = mapping_name_col(tuple, rel,
								   Anum_bbf_ident_mapping_truncated_name);
			if (column_has_default(relid, att))
				result = pstrdup(att);
		}
		systable_endscan(scan);
		table_close(rel, AccessShareLock);
		pfree(nspname);
		pfree(relname);
	}

	if (result == NULL)
		result = lookup_system_default_name(relid, key);

	pfree(key);
	return result;
}

/*
 * Forget the DEFAULT name of relid.attname, and the long-name row that
 * CREATE TABLE stores for a long name.
 */
void
delete_default_constraint_name(Oid relid, const char *attname)
{
	char	   *nspname;
	char	   *relname;
	char	   *conname;

	if (babelfish_dump_restore || attname == NULL)
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;
	conname = lookup_bbf_ident_mapping(attname, nspname, BBF_IDENT_DEFAULT,
									   relname);
	if (conname)
	{
		if (strlen(conname) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
			delete_bbf_ident_mapping(conname, nspname, BBF_IDENT_CONSTRAINT,
									 relname);
		delete_bbf_ident_mapping(attname, nspname, BBF_IDENT_DEFAULT, relname);
		pfree(conname);
	}
	pfree(nspname);
	pfree(relname);
}

/* Number of attributes of relid, dropped ones included; 0 if not found. */
static AttrNumber
rel_natts(Oid relid)
{
	HeapTuple	tp = SearchSysCache1(RELOID, ObjectIdGetDatum(relid));
	AttrNumber	result = 0;

	if (HeapTupleIsValid(tp))
	{
		result = ((Form_pg_class) GETSTRUCT(tp))->relnatts;
		ReleaseSysCache(tp);
	}
	return result;
}

/* Has the table nspname.relname any DEFAULT name row? */
static bool
table_has_default_rows(const char *nspname, const char *relname)
{
	Relation	rel;
	SysScanDesc scan;
	ScanKeyData key[3];
	NameData	nsp_data;
	NameData	rel_data;
	Oid			attrdef_type = bbf_ident_mapping_catalog_oid(BBF_IDENT_DEFAULT);
	bool		found;

	namestrcpy(&nsp_data, nspname);
	namestrcpy(&rel_data, relname);
	ScanKeyInit(&key[0], Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&nsp_data));
	ScanKeyInit(&key[1], Anum_bbf_ident_mapping_pg_catalog_type,
				BTEqualStrategyNumber, F_OIDEQ, ObjectIdGetDatum(attrdef_type));
	ScanKeyInit(&key[2], Anum_bbf_ident_mapping_parent_name,
				BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&rel_data));
	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 3, key);
	found = HeapTupleIsValid(systable_getnext(scan));
	systable_endscan(scan);
	table_close(rel, AccessShareLock);
	return found;
}

/*
 * Remove every DEFAULT name row of relid, with the long-name rows of its
 * DEFAULTs. The drop hook calls this for a dropped table.
 */
static void
forget_table_default_names(Oid relid)
{
	char	   *nspname;
	char	   *relname;
	AttrNumber	natts;
	AttrNumber	attnum;

	if (!default_mapping_keys(relid, &nspname, &relname))
		return;

	/*
	 * Usually the drops of the table's DEFAULTs, which come first, have
	 * removed the rows already; then one index probe is all this costs.
	 */
	if (!table_has_default_rows(nspname, relname))
	{
		pfree(nspname);
		pfree(relname);
		return;
	}
	natts = rel_natts(relid);
	for (attnum = 1; attnum <= natts; attnum++)
	{
		char	   *att = get_attname(relid, attnum, true);

		if (att)
		{
			delete_default_constraint_name(relid, att);
			pfree(att);
		}
	}
	/* rows of columns that are gone */
	delete_bbf_ident_mapping(NULL, nspname, BBF_IDENT_DEFAULT, relname);
	pfree(nspname);
	pfree(relname);
}

/*
 * May a DEFAULT moved into nspoid keep the name key? Not when a constraint
 * or another DEFAULT there has it. Locks the name, as the T-SQL checks do.
 */
static bool
default_name_free(Oid nspoid, const char *nspname, const char *key,
				  const char *relname, const char *attname)
{
	lock_constraint_name(nspoid, key);
	return !table_constraint_name_taken(nspoid, key) &&
		!default_name_in_use(nspname, key, relname, attname);
}

/*
 * Re-key the DEFAULT name rows of relid after ALTER TABLE ... SET SCHEMA
 * moved it from old_nspname. A user-given name that a constraint or DEFAULT
 * in the new schema already has is not kept, since constraint names are
 * schema-scoped; that default then shows its generated name.
 */
void
move_default_constraint_names(Oid relid, const char *old_nspname)
{
	char	   *nspname;
	char	   *relname;
	AttrNumber	natts;
	AttrNumber	attnum;

	if (babelfish_dump_restore || old_nspname == NULL)
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;
	if (strcmp(old_nspname, nspname) == 0)
	{
		pfree(nspname);
		pfree(relname);
		return;
	}

	/* rows under the new schema are stale and would collide */
	delete_bbf_ident_mapping(NULL, nspname, BBF_IDENT_DEFAULT, relname);

	natts = rel_natts(relid);
	for (attnum = 1; attnum <= natts; attnum++)
	{
		char	   *att = get_attname(relid, attnum, true);
		char	   *key;
		char	   *orig = NULL;

		if (att == NULL)
			continue;
		key = lookup_bbf_ident_mapping(att, old_nspname, BBF_IDENT_DEFAULT,
									   relname);
		if (key == NULL)
		{
			pfree(att);
			continue;
		}
		if (strlen(key) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
		{
			orig = lookup_bbf_ident_mapping(key, old_nspname,
											BBF_IDENT_CONSTRAINT, relname);
			delete_bbf_ident_mapping(key, old_nspname,
									 BBF_IDENT_CONSTRAINT, relname);
		}
		delete_bbf_ident_mapping(att, old_nspname, BBF_IDENT_DEFAULT, relname);

		if (column_has_default(relid, att) &&
			(default_name_is_generated(key, strlen(key)) ||
			 default_name_free(get_rel_namespace(relid), nspname, key,
							   relname, att)))
		{
			insert_default_constraint_row(nspname, relname, att, key);
			if (orig)
				insert_bbf_ident_mapping(key, orig, nspname,
										 BBF_IDENT_CONSTRAINT, relname);
		}
		if (orig)
			pfree(orig);
		pfree(key);
		pfree(att);
	}
	/* rows of columns that are gone */
	delete_bbf_ident_mapping(NULL, old_nspname, BBF_IDENT_DEFAULT, relname);
	pfree(nspname);
	pfree(relname);
}

/* Move a DEFAULT name to the renamed column (no uniqueness check). */
void
rename_default_constraint_column(Oid relid, const char *old_attname,
								 const char *new_attname)
{
	char	   *nspname;
	char	   *relname;
	char	   *conname;

	if (old_attname == NULL || new_attname == NULL ||
		strcmp(old_attname, new_attname) == 0)
		return;
	if (!default_mapping_keys(relid, &nspname, &relname))
		return;
	conname = lookup_bbf_ident_mapping(old_attname, nspname, BBF_IDENT_DEFAULT,
									   relname);
	if (conname)
	{
		delete_bbf_ident_mapping(old_attname, nspname, BBF_IDENT_DEFAULT,
								 relname);
		insert_default_constraint_row(nspname, relname, new_attname, conname);
		pfree(conname);
	}
	pfree(nspname);
	pfree(relname);
}

/*
 * Before the DEFAULT rows of relid are re-keyed from old_relname to
 * new_relname: move the long original names of its DEFAULTs too. Other
 * constraints' long names are left as they are.
 */
static void
move_long_default_names(Oid relid, const char *nspname,
						const char *old_relname, const char *new_relname)
{
	AttrNumber	natts = rel_natts(relid);
	AttrNumber	attnum;

	for (attnum = 1; attnum <= natts; attnum++)
	{
		char	   *att = get_attname(relid, attnum, true);
		char	   *key;
		char	   *orig = NULL;

		if (att == NULL)
			continue;
		key = lookup_bbf_ident_mapping(att, nspname, BBF_IDENT_DEFAULT,
									   old_relname);
		if (key && strlen(key) >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
			orig = lookup_bbf_ident_mapping(key, nspname,
											BBF_IDENT_CONSTRAINT, old_relname);
		if (orig)
		{
			delete_bbf_ident_mapping(key, nspname, BBF_IDENT_CONSTRAINT,
									 old_relname);
			delete_bbf_ident_mapping(key, nspname, BBF_IDENT_CONSTRAINT,
									 new_relname);
			insert_bbf_ident_mapping(key, orig, nspname,
									 BBF_IDENT_CONSTRAINT, new_relname);
			pfree(orig);
		}
		if (key)
			pfree(key);
		pfree(att);
	}
}

/*
 * Re-key the DEFAULT name rows of relid after a table rename (from
 * old_relname) or a column rename, from either endpoint.
 */
void
rename_default_constraint_names(RenameStmt *stmt, Oid relid,
								const char *old_relname)
{
	if (babelfish_dump_restore || !OidIsValid(relid))
		return;

	if (stmt->renameType == OBJECT_TABLE)
	{
		char	   *nspname;
		char	   *new_relname;

		if (old_relname == NULL || !default_mapping_keys(relid, &nspname,
														 &new_relname))
			return;
		if (strcmp(old_relname, new_relname) != 0)
		{
			/* rows under the new name are stale and would collide */
			delete_bbf_ident_mapping(NULL, nspname, BBF_IDENT_DEFAULT,
									 new_relname);
			move_long_default_names(relid, nspname, old_relname,
									new_relname);
			update_bbf_ident_mapping_parent(nspname, BBF_IDENT_DEFAULT,
											old_relname, new_relname);
		}
		pfree(nspname);
		pfree(new_relname);
	}
	else if (stmt->renameType == OBJECT_COLUMN)
		rename_default_constraint_column(relid, stmt->subname, stmt->newname);
}

/*
 * ------------------------------------------------------------------------
 * Keep the DEFAULT names in step with drops that do not go through the
 * T-SQL handlers: PostgreSQL-endpoint DDL and cascades.
 * ------------------------------------------------------------------------
 */

/* May the mapping catalog be written here, now? */
static bool
mapping_writable(Oid classId, Oid objectId)
{
	Oid			mapping;
	Oid			mapping_idx;

	if (babelfish_dump_restore || IsBinaryUpgrade ||
		!default_mapping_available())
		return false;
	mapping = get_bbf_ident_mapping_oid();
	mapping_idx = get_bbf_ident_mapping_idx_oid();

	/* DROP EXTENSION can drop the catalog before the objects it lists */
	return !(classId == RelationRelationId && objectId == mapping) &&
		SearchSysCacheExists1(RELOID, ObjectIdGetDatum(mapping)) &&
		SearchSysCacheExists1(RELOID, ObjectIdGetDatum(mapping_idx));
}

/*
 * object_access_hook, OAT_DROP: forget the DEFAULT names (and their long
 * original names) of a dropped table or DEFAULT, from either endpoint and
 * whatever the route (DROP TABLE, DROP OWNED BY, DROP SCHEMA/TYPE/FUNCTION/
 * EXTENSION ... CASCADE). The rows are keyed by name, which can still be
 * read here. An internal drop is skipped: SET DEFAULT and ALTER COLUMN ...
 * TYPE drop and re-create a default under the same name, and their ALTER
 * handlers keep the name.
 */
void
forget_dropped_default_names(Oid classId, Oid objectId, int subId,
							 int dropflags)
{
	/*
	 * Babelfish also fires this before a DROP TABLE runs; the drop itself
	 * fires it again, and the second call finds nothing left to remove.
	 */
	if ((dropflags & PERFORM_DELETION_INTERNAL) ||
		(classId != RelationRelationId && classId != AttrDefaultRelationId) ||
		(classId == RelationRelationId && subId != 0))
		return;
	if (!mapping_writable(classId, objectId))
		return;

	if (classId == AttrDefaultRelationId)
	{
		ObjectAddress col = GetAttrDefaultColumnAddress(objectId);
		char	   *att;

		if (!OidIsValid(col.objectId))
			return;
		att = get_attname(col.objectId, col.objectSubId, true);
		if (att)
		{
			delete_default_constraint_name(col.objectId, att);
			pfree(att);
		}
	}
	else
	{
		char		relkind = get_rel_relkind(objectId);

		/* temp tables keep no names */
		if ((relkind == RELKIND_RELATION ||
			 relkind == RELKIND_PARTITIONED_TABLE) &&
			!isAnyTempNamespace(get_rel_namespace(objectId)))
			forget_table_default_names(objectId);
	}
}

/* A PostgreSQL schema about to be renamed */
typedef struct RenamedSchema
{
	Oid			nspoid;
	char	   *old_nspname;
} RenamedSchema;

/*
 * Before a PostgreSQL-endpoint ALTER SCHEMA ... RENAME: note the schema.
 * Only a PostgreSQL schema can be renamed, and it holds DEFAULT names only
 * if a table was moved into it. NULL when there is nothing to keep in step.
 */
void *
note_schema_rename(Node *parsetree)
{
	RenameStmt *stmt;
	RenamedSchema *key;
	Oid			nspoid;

	if (babelfish_dump_restore || !default_mapping_available() ||
		!IsA(parsetree, RenameStmt))
		return NULL;
	stmt = (RenameStmt *) parsetree;
	if (stmt->renameType != OBJECT_SCHEMA)
		return NULL;
	nspoid = get_namespace_oid(stmt->subname, true);
	if (!OidIsValid(nspoid))
		return NULL;
	key = palloc(sizeof(RenamedSchema));
	key->nspoid = nspoid;
	key->old_nspname = pstrdup(stmt->subname);
	return key;
}

/* After the schema rename ran: re-key the DEFAULT name rows it holds. */
void
rekey_renamed_schema_names(void *before)
{
	RenamedSchema *key = (RenamedSchema *) before;
	char	   *nspname;

	if (key == NULL || !mapping_writable(InvalidOid, InvalidOid))
		return;
	nspname = get_namespace_name(key->nspoid);
	if (nspname && strcmp(nspname, key->old_nspname) != 0)
		update_bbf_ident_mapping_nspname(key->old_nspname, nspname);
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
	NameData	nsp_data;
	size_t		keylen = strlen(key);
	int			found = 0;

	*relid = InvalidOid;
	*attname = NULL;
	if (!OidIsValid(nspoid) || !OidIsValid(get_bbf_ident_mapping_oid()) ||
		(nspname = get_namespace_name(nspoid)) == NULL)
		return 0;

	namestrcpy(&nsp_data, nspname);
	rel = table_open(get_bbf_ident_mapping_oid(), AccessShareLock);
	ScanKeyInit(&skey[0], Anum_bbf_ident_mapping_nspname,
				BTEqualStrategyNumber, F_NAMEEQ, NameGetDatum(&nsp_data));
	ScanKeyInit(&skey[1], Anum_bbf_ident_mapping_pg_catalog_type,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(AttrDefaultRelationId));
	scan = systable_beginscan(rel, get_bbf_ident_mapping_idx_oid(), true,
							  NULL, 2, skey);
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		bool		isnull;
		Datum		orig = heap_getattr(tuple, Anum_bbf_ident_mapping_original_name,
										RelationGetDescr(rel), &isnull);
		const char *att;
		const char *parent;
		Oid			parent_relid;

		if (isnull || !mapping_name_equals(orig, key, keylen))
			continue;
		att = mapping_name_col(tuple, rel, Anum_bbf_ident_mapping_truncated_name);
		parent = mapping_name_col(tuple, rel, Anum_bbf_ident_mapping_parent_name);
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
	 * 'DF_<table>_<oid>'. A key not cut to NAMEDATALEN ends with the
	 * pg_attrdef oid, looked up directly. A cut key has lost it, so then
	 * pg_attrdef (no index on the schema) is scanned.
	 */
	if (found == 0 && pg_strncasecmp(key, "df_", 3) == 0)
	{
		const char *us = strrchr(key, '_');
		bool		cut = keylen >= NAMEDATALEN - 1;
		Relation	adrel = table_open(AttrDefaultRelationId, AccessShareLock);

		if (!cut && us != NULL && us[1] != '\0' && strspn(us + 1, "0123456789") == strlen(us + 1))
		{
			Oid			adoid = (Oid) strtoul(us + 1, NULL, 10);
			ScanKeyData okey;

			ScanKeyInit(&okey, Anum_pg_attrdef_oid, BTEqualStrategyNumber,
						F_OIDEQ, ObjectIdGetDatum(adoid));
			scan = systable_beginscan(adrel, AttrDefaultOidIndexId, true, NULL, 1, &okey);
			if (HeapTupleIsValid(tuple = systable_getnext(scan)))
			{
				Oid			adrelid = ((Form_pg_attrdef) GETSTRUCT(tuple))->adrelid;
				char	   *att;

				if (get_rel_namespace(adrelid) == nspoid && default_relation_shown(adrelid) &&
					(att = lookup_system_default_name(adrelid, key)) != NULL)
					count_default_match(&found, relid, attname, matches, adrelid, att);
			}
			systable_endscan(scan);
		}
		else if (cut)
		{
			Oid			last_relid = InvalidOid;
			Oid		   *tables = NULL;
			int			ntables = 0;
			int			maxtables = 0;

			/* collect the tables of the schema, then visit each once */
			scan = systable_beginscan(adrel, InvalidOid, false, NULL, 0, NULL);
			while (HeapTupleIsValid(tuple = systable_getnext(scan)))
			{
				Oid			adrelid = ((Form_pg_attrdef) GETSTRUCT(tuple))->adrelid;

				if (adrelid == last_relid)
					continue;
				last_relid = adrelid;
				if (get_rel_namespace(adrelid) != nspoid)
					continue;
				if (ntables == maxtables)
				{
					maxtables = maxtables == 0 ? 64 : maxtables * 2;
					tables = tables == NULL ? palloc(maxtables * sizeof(Oid)) :
						repalloc(tables, maxtables * sizeof(Oid));
				}
				tables[ntables++] = adrelid;
			}
			systable_endscan(scan);

			if (ntables > 0)
			{
				qsort(tables, ntables, sizeof(Oid), oid_cmp);
				for (int i = 0; i < ntables; i++)
				{
					char	   *att;

					if (i > 0 && tables[i] == tables[i - 1])
						continue;
					if (default_relation_shown(tables[i]) &&
						(att = lookup_system_default_name(tables[i], key)) != NULL)
						count_default_match(&found, relid, attname, matches, tables[i], att);
				}
				pfree(tables);
			}
		}
		table_close(adrel, AccessShareLock);
	}

	pfree(nspname);
	return found;
}

/*
 * Is key (scanner form) the stored name of a DEFAULT in schema nspoid, other
 * than the one on excl_relid.excl_attname?
 */
bool
default_constraint_name_taken(Oid nspoid, const char *key, Oid excl_relid,
							  const char *excl_attname)
{
	char	   *nspname;
	char	   *excl_relname = NULL;
	bool		taken;

	if (!OidIsValid(nspoid) || !OidIsValid(get_bbf_ident_mapping_oid()) ||
		(nspname = get_namespace_name(nspoid)) == NULL)
		return false;
	if (OidIsValid(excl_relid))
		excl_relname = get_rel_name(excl_relid);
	taken = default_name_in_use(nspname, key, excl_relname, excl_attname);
	if (excl_relname)
		pfree(excl_relname);
	pfree(nspname);
	return taken;
}

/*
 * sp_rename of a DEFAULT: store new_key (scanner form) as the name of the
 * default of relid.attname, and new_name whole when it does not fit
 * NAMEDATALEN. The name is user-given from now on (is_system_named = 0).
 * pg_attrdef has no name, so only the mapping rows change.
 */
void
rename_default_constraint_name(Oid relid, const char *attname,
							   const char *new_key, const char *new_name)
{
	char	   *nspname;
	char	   *relname;

	if (!default_mapping_keys(relid, &nspname, &relname))
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("cannot store a DEFAULT name for relation %u", relid)));

	/* replaces the row, and drops the old long-name row */
	insert_default_constraint_row(nspname, relname, attname, new_key);
	delete_bbf_ident_mapping(new_key, nspname, BBF_IDENT_CONSTRAINT, relname);
	if (strlen(new_name) >= NAMEDATALEN)
		insert_bbf_ident_mapping(new_key, new_name, nspname, BBF_IDENT_CONSTRAINT,
								 relname);
	CommandCounterIncrement();

	pfree(nspname);
	pfree(relname);
}

/*
 * Is the DEFAULT of relid.attname shown with a generated name (a stored
 * 'DF_' name, or no stored name)?
 */
bool
default_constraint_is_system_named(Oid relid, const char *attname)
{
	char	   *nspname;
	char	   *relname;
	char	   *stored;
	bool		result;

	if (!default_mapping_keys(relid, &nspname, &relname))
		return false;
	stored = lookup_bbf_ident_mapping(attname, nspname, BBF_IDENT_DEFAULT, relname);
	result = stored == NULL ||
		default_name_is_generated(stored, strlen(stored));
	if (stored)
		pfree(stored);
	pfree(nspname);
	pfree(relname);
	return result;
}

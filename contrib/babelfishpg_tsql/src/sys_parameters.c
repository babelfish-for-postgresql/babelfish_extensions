/*-------------------------------------------------------------------------
 *
 * sys_parameters.c
 *	  C implementation of the rows of sys.all_parameters and sys.parameters.
 *
 * sys.babelfish_get_parameters(user_objects_only sys.bit, object_id INT)
 * returns the 21 columns of sys.all_parameters (user_objects_only = 0) or
 * of sys.parameters (user_objects_only = 1), for every routine or, when
 * object_id is not NULL, for that routine only.  It must return exactly the rows
 * of the legacy SQL views (sql/sys_views.sql at commit 3ecbba689), so the
 * code follows the legacy SQL clause by clause; each function names the
 * clause it ports.
 *
 * Per call: one heap scan of pg_proc, or one index probe of
 * pg_proc_oid_index for an object_id.  For each routine that passes the
 * legacy WHERE clause (see routine_is_eligible()), the rows of its
 * arguments are appended to a materialized tuplestore.  Per-routine
 * allocations go to a memory context that is reset after each routine.
 *
 * IDENTIFICATION
 *	  contrib/babelfishpg_tsql/src/sys_parameters.c
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "access/genam.h"
#include "access/htup_details.h"
#include "access/table.h"
#include "catalog/namespace.h"
#include "catalog/pg_collation.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "fmgr.h"
#include "funcapi.h"
#include "miscadmin.h"
#include "parser/parse_coerce.h"
#include "utils/acl.h"
#include "utils/array.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/formatting.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/rel.h"
#include "utils/snapmgr.h"
#include "utils/syscache.h"
#include "utils/tuplestore.h"

#include "pltsql.h"
#include "sys_parameters.h"

PG_FUNCTION_INFO_V1(babelfish_get_parameters);

/*
 * The rows of sys.shipped_objects_not_in_sys (sql/sys_views.sql) whose type
 * is one sys.parameters excludes: P, FN, IF, TF or AF.  Keep in sync with
 * that view.
 *
 * Only the first branch of the view has such rows.  Its second branch
 * (schema names resolved through babelfish_namespace_ext.orig_name in every
 * database) holds only ('sysdatabases', 'dbo', 'V'), a view, which the
 * type filter of sys.parameters drops, so it is not mirrored here.
 */
typedef struct ShippedRoutine
{
	const char *nspname;		/* pg_namespace.nspname */
	const char *proname;		/* pg_proc.proname */
} ShippedRoutine;

static const ShippedRoutine shipped_routines[] = {
	{"master_dbo", "xp_qv"},	/* P */
	{"master_dbo", "xp_instance_regread"},	/* P */
	{"master_dbo", "sp_addlinkedserver"},	/* P */
	{"master_dbo", "sp_addlinkedsrvlogin"}, /* P */
	{"master_dbo", "sp_dropserver"},	/* P */
	{"master_dbo", "sp_droplinkedsrvlogin"},	/* P */
	{"master_dbo", "sp_testlinkedserver"},	/* P */
	{"master_dbo", "sp_enum_oledb_providers"},	/* P */
	{"msdb_dbo", "fn_syspolicy_is_automation_enabled"}, /* FN */
};

#define NUM_SHIPPED_ROUTINES ((int) lengthof(shipped_routines))

/* State shared by the routine loop of one babelfish_get_parameters() call */
typedef struct ParamScanState
{
	bool		user_objects_only;
	Oid			userid;			/* GetUserId() at the start of the call */
	Oid			sys_nspoid;		/* InvalidOid if there is no "sys" schema */
	/* namespace of each shipped_routines[] entry; InvalidOid if missing */
	Oid			shipped_nspoids[NUM_SHIPPED_ROUTINES];
	TsqlTypeCache *types;		/* sys.types rows and the sys.schemas set */
	Datum		probin_pattern; /* text '{%typmod_array%}' */
	TupleDesc	proc_desc;		/* tuple descriptor of pg_proc */
	ReturnSetInfo *rsinfo;		/* tuplestore and result descriptor */
	MemoryContext routine_cxt;	/* reset after each routine */
	Oid			cursor_oid;		/* 'sys.cursor'::regtype, or InvalidOid */
	Oid			helper_collid;	/* collation of sys.types.name */
	int32		sysname_typmod; /* typmod of the base type of sys.sysname */
	FmgrInfo	sysname_coerce; /* length coercion function of that base */
} ParamScanState;

/*
 * A one-dimensional array column of pg_proc, read for the SQL subscript
 * col[n].  "valid" is false when col[n] is NULL for every n: the column is
 * NULL, or the array does not have exactly one dimension (array_get_element()
 * returns NULL when the number of subscripts differs from the number of
 * dimensions, and an empty array has none).
 */
typedef struct ProcArrayColumn
{
	bool		valid;
	int			lbound;
	int			nelems;
	Datum	   *elems;
	bool	   *nulls;
} ProcArrayColumn;

/*
 * Legacy:
 *   p.pronamespace in (select schema_id from sys.schemas
 *                      union all
 *                      select oid from pg_namespace where nspname = 'sys')
 *
 * sys.schemas is pg_namespace joined to babelfish_namespace_ext on nspname,
 * restricted to dbid = sys.db_id().  The type cache reads that set with
 * get_effective_db_id(), the function behind sys.db_id(); when sys.db_id()
 * is NULL the set is empty and only "sys" qualifies, as in the view.
 */
static bool
routine_in_eligible_namespace(ParamScanState *state, Oid nspoid)
{
	if (OidIsValid(state->sys_nspoid) && nspoid == state->sys_nspoid)
		return true;
	return tsql_type_cache_is_db_schema(state->types, nspoid);
}

/*
 * Legacy: p.probin like '{%typmod_array%}'
 *
 * pg_proc.probin has collation "C", so the view resolves the operator to
 * pg_catalog.~~(text, text) (textlike) under the C collation.  Call the
 * same function with the same collation, so multibyte and case rules are
 * the engine's own.  A NULL probin makes LIKE return NULL, which the WHERE
 * clause treats as false.
 */
static bool
probin_has_typmod_array(ParamScanState *state, HeapTuple proctup)
{
	Datum		probin;
	bool		isnull;

	probin = heap_getattr(proctup, Anum_pg_proc_probin, state->proc_desc,
						  &isnull);
	if (isnull)
		return false;

	return DatumGetBool(DirectFunctionCall2Coll(textlike, C_COLLATION_OID,
												probin,
												state->probin_pattern));
}

/*
 * Legacy:
 *   pg_has_role(p.proowner, 'USAGE') OR has_function_privilege(p.oid, 'EXECUTE')
 *
 * pg_has_role(oid, text) is pg_has_role_id() in utils/adt/acl.c: with
 * 'USAGE' it reduces to has_privs_of_role(GetUserId(), roleoid), which
 * also returns true for superusers and never errors for an unknown role.
 *
 * has_function_privilege(oid, text) is has_function_privilege_id(): it
 * calls object_aclcheck_ext(ProcedureRelationId, oid, GetUserId(),
 * ACL_EXECUTE, &is_missing) and returns NULL when the function no longer
 * exists.  NULL OR false is NULL and false OR NULL is NULL, both of which
 * the WHERE clause drops, so a missing function counts as no privilege.
 */
static bool
routine_is_usable(ParamScanState *state, Form_pg_proc procform)
{
	bool		is_missing = false;
	AclResult	aclresult;

	if (has_privs_of_role(state->userid, procform->proowner))
		return true;

	aclresult = object_aclcheck_ext(ProcedureRelationId, procform->oid,
									state->userid, ACL_EXECUTE, &is_missing);
	return !is_missing && aclresult == ACLCHECK_OK;
}

/*
 * The WHERE clause of the pg_proc subquery of the legacy sys.all_parameters
 * view: namespace AND privilege AND probin.  None of the three checks can
 * raise an error, so evaluating them in a different order than the SQL
 * executor cannot add an error; the cheapest checks come first.
 */
static bool
routine_is_eligible(ParamScanState *state, HeapTuple proctup)
{
	Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(proctup);

	if (!routine_in_eligible_namespace(state, procform->pronamespace))
		return false;
	if (!probin_has_typmod_array(state, proctup))
		return false;
	return routine_is_usable(state, procform);
}

/*
 * sys.parameters only.  Legacy:
 *
 *   WHERE s.nspname <> 'sys'
 *     AND NOT EXISTS (SELECT 1 FROM sys.shipped_objects_not_in_sys AS nis
 *                     WHERE nis.schemaid = p.pronamespace
 *                       AND nis.name = p.proname
 *                       AND nis.type IN ('P', 'FN', 'IF', 'TF', 'AF'))
 *
 * s.nspname <> 'sys' is namene(name, name) under the C collation, so it is
 * true exactly for the namespaces other than the one get_namespace_oid()
 * finds for "sys".  nis.schemaid comes from the join
 * t.schema_name = ns.nspname, texteqname(text, name) under the C
 * collation: an exact byte match, as the syscache lookup behind
 * get_namespace_oid().  nis.name = p.proname is also texteqname under the C
 * collation, which is deterministic, so it is strcmp() on the stored name:
 * a routine whose name differs only in case is kept.
 */
static bool
is_excluded_user_mode(ParamScanState *state, Form_pg_proc procform)
{
	Oid			nspoid = procform->pronamespace;

	if (OidIsValid(state->sys_nspoid) && nspoid == state->sys_nspoid)
		return true;

	for (int i = 0; i < NUM_SHIPPED_ROUTINES; i++)
	{
		if (nspoid == state->shipped_nspoids[i] &&
			strcmp(NameStr(procform->proname), shipped_routines[i].proname) == 0)
			return true;
	}
	return false;
}



/* Columns of sys.babelfish_get_parameters(), in declaration order */
enum
{
	COL_OBJECT_ID = 0,
	COL_NAME,
	COL_PARAMETER_ID,
	COL_SYSTEM_TYPE_ID,
	COL_USER_TYPE_ID,
	COL_MAX_LENGTH,
	COL_PRECISION,
	COL_SCALE,
	COL_IS_OUTPUT,
	COL_IS_CURSOR_REF,
	COL_HAS_DEFAULT_VALUE,
	COL_IS_XML_DOCUMENT,
	COL_DEFAULT_VALUE,
	COL_XML_COLLECTION_ID,
	COL_IS_READONLY,
	COL_IS_NULLABLE,
	COL_ENCRYPTION_TYPE,
	COL_ENCRYPTION_TYPE_DESC,
	COL_ENCRYPTION_ALGORITHM_NAME,
	COL_COLUMN_ENCRYPTION_KEY_ID,
	COL_COLUMN_ENCRYPTION_KEY_DATABASE_NAME,
	NUM_PARAMETER_COLS
};

/* Read a pg_proc array column for subscripting; see ProcArrayColumn. */
static void
read_proc_array(ParamScanState *state, HeapTuple proctup, int attnum,
				Oid elemtype, int16 elmlen, bool elmbyval, char elmalign,
				ProcArrayColumn *col)
{
	Datum		datum;
	bool		isnull;
	ArrayType  *arr;

	memset(col, 0, sizeof(*col));

	datum = heap_getattr(proctup, attnum, state->proc_desc, &isnull);
	if (isnull)
		return;

	arr = DatumGetArrayTypeP(datum);
	if (ARR_NDIM(arr) != 1 || ARR_ELEMTYPE(arr) != elemtype)
		return;

	col->valid = true;
	col->lbound = ARR_LBOUND(arr)[0];
	deconstruct_array(arr, elemtype, elmlen, elmbyval, elmalign,
					  &col->elems, &col->nulls, &col->nelems);
}

/* col[n] with SQL subscript semantics; false when the result is NULL. */
static bool
proc_array_get(const ProcArrayColumn *col, int n, Datum *value)
{
	int64		idx;

	if (!col->valid)
		return false;
	idx = (int64) n - col->lbound;
	if (idx < 0 || idx >= col->nelems || col->nulls[idx])
		return false;
	*value = col->elems[idx];
	return true;
}

/*
 * Legacy argument list:
 *
 *   information_schema._pg_expandarray(
 *     COALESCE(p.proallargtypes,
 *              CASE WHEN p.prokind = 'f'
 *                   THEN CAST(p.proargtypes AS oid[]) || p.prorettype
 *                   ELSE CAST(p.proargtypes AS oid[]) END)) AS x
 *
 * _pg_expandarray() walks dimension 1 from array_lower to array_upper and
 * numbers the elements n = 1, 2, ... whatever the lower bound.  On an array
 * that does not have exactly one dimension it returns no element that can
 * match a pg_type row (none for an empty array, NULLs for a
 * multidimensional one), so such an array yields no rows.
 *
 * Returns the number of elements and sets *types and *type_nulls.  A NULL
 * element can never match t.oid, so it yields no row.
 */
static int
get_routine_arg_types(ParamScanState *state, HeapTuple proctup,
					  Oid **types, bool **type_nulls)
{
	Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(proctup);
	Datum		datum;
	bool		isnull;
	int			nargs;

	datum = heap_getattr(proctup, Anum_pg_proc_proallargtypes,
						 state->proc_desc, &isnull);
	if (!isnull)
	{
		ArrayType  *arr = DatumGetArrayTypeP(datum);
		Datum	   *elems;

		if (ARR_NDIM(arr) != 1 || ARR_ELEMTYPE(arr) != OIDOID)
			return 0;
		deconstruct_array(arr, OIDOID, sizeof(Oid), true, TYPALIGN_INT,
						  &elems, type_nulls, &nargs);
		*types = palloc(Max(nargs, 1) * sizeof(Oid));
		for (int i = 0; i < nargs; i++)
			(*types)[i] = DatumGetObjectId(elems[i]);
		return nargs;
	}

	/* proargtypes is an oidvector: one dimension, no NULL elements */
	nargs = procform->proargtypes.dim1;
	if (procform->prokind == PROKIND_FUNCTION)
		nargs++;
	*types = palloc(Max(nargs, 1) * sizeof(Oid));
	*type_nulls = palloc0(Max(nargs, 1) * sizeof(bool));
	memcpy(*types, procform->proargtypes.values,
		   procform->proargtypes.dim1 * sizeof(Oid));
	if (procform->prokind == PROKIND_FUNCTION)
		(*types)[nargs - 1] = procform->prorettype;
	return nargs;
}

/*
 * Legacy:
 *   COALESCE(pg_get_function_result(ss.p_oid), '') AS return_type
 *   ... WHERE return_type NOT LIKE 'TABLE(%' OR
 *             (return_type LIKE 'TABLE(%' AND ss.proargmodes[n] = 'i')
 *
 * True when return_type LIKE 'TABLE(%'.  print_function_rettype() starts
 * the result with "TABLE(" only when proretset is true; otherwise it is
 * format_type_be(prorettype), whose identifiers are quoted if they contain
 * "(" or upper case letters, so it never starts with "TABLE(".  Procedures
 * and routines dropped concurrently give NULL, so ''.  The LIKE runs under
 * the database default collation, which is deterministic, so it is a byte
 * comparison of the prefix.
 */
static bool
routine_returns_table(Form_pg_proc procform)
{
	LOCAL_FCINFO(fcinfo, 1);
	Datum		result;
	text	   *rettext;
	bool		is_table;

	if (!procform->proretset)
		return false;

	InitFunctionCallInfoData(*fcinfo, NULL, 1, InvalidOid, NULL, NULL);
	fcinfo->args[0].value = ObjectIdGetDatum(procform->oid);
	fcinfo->args[0].isnull = false;
	result = pg_get_function_result(fcinfo);
	if (fcinfo->isnull)
		return false;

	rettext = DatumGetTextPP(result);
	is_table = VARSIZE_ANY_EXHDR(rettext) >= 6 &&
		memcmp(VARDATA_ANY(rettext), "TABLE(", 6) == 0;
	return is_table;
}

/*
 * Legacy: ((p.pronamespace)::regnamespace)::name AS pronspname
 *
 * There is no cast from regnamespace to name, so this is an I/O coercion,
 * namein(regnamespaceout(pronamespace)).  regnamespaceout() applies
 * quote_identifier() to the schema name, and namein() clips the result to
 * NAMEDATALEN - 1 bytes on a character boundary.  For a schema whose name
 * needs quotes the legacy subquery therefore finds no mapping row; calling
 * the same two functions keeps that.
 */
static char *
routine_pronspname(Oid nspoid)
{
	Datum		nspname;

	nspname = DirectFunctionCall1(regnamespaceout, ObjectIdGetDatum(nspoid));
	nspname = DirectFunctionCall1(namein, nspname);
	return NameStr(*DatumGetName(nspname));
}

/*
 * The text the legacy view casts to sys.SYSNAME for the name column:
 *
 *   COALESCE(COALESCE(
 *     CASE WHEN octet_length(argname) >= 60 THEN
 *       (SELECT lower(bim.original_identifier_name::text COLLATE "C")
 *          FROM sys.babelfish_identifier_mapping bim
 *         WHERE bim.truncated_identifier_name = argname
 *           AND bim.nspname = pronspname
 *           AND bim.pg_catalog_type = 'pg_proc'::regclass::oid
 *           AND (proname IS NULL OR bim.parent_name = proname)
 *         LIMIT 1) END,
 *     argname::text), argname, '')
 *
 * with argname = proargnames[n].  proname is never NULL.  The three
 * comparisons are nameeqtext and nameeq under the C collation (the
 * collation of name columns and of proargnames), so exact byte matches; a
 * name column never equals a text of NAMEDATALEN bytes or more.  The
 * primary key index of the catalog is on exactly these four columns, so at
 * most one row matches and LIMIT 1 picks no row arbitrarily.  The index
 * scan of lookup_bbf_ident_mapping_snapshot() uses the same equality
 * (nameeq, oideq) and the query snapshot, like the legacy subquery.
 * original_identifier_name is NOT NULL; if it were NULL, lower() would give
 * NULL and the COALESCE argname, which is what a NULL result of the lookup
 * gives here.
 *
 * lower() under the C collation lowercases ASCII letters only
 * (str_tolower() takes the ctype_is_c path), in any database encoding.
 *
 * The view's owner reads the catalog (the view is not security_invoker),
 * and the catalog is also readable by PUBLIC, so the legacy subquery
 * raises no permission error; neither does the lookup, which checks no
 * privilege.
 *
 * *pronspname caches the schema name for the routine; it is computed on
 * the first long name only.
 */
static Datum
param_name_text(ParamScanState *state, Form_pg_proc procform,
				bool argname_isnull, Datum argname, char **pronspname)
{
	text	   *argtext;
	int			len;
	char	   *original;

	if (argname_isnull)
		return CStringGetTextDatum("");

	argtext = DatumGetTextPP(argname);
	len = VARSIZE_ANY_EXHDR(argtext);
	if (len < 60 || len >= NAMEDATALEN)
		return argname;

	if (*pronspname == NULL)
		*pronspname = routine_pronspname(procform->pronamespace);

	original = lookup_bbf_ident_mapping_snapshot(text_to_cstring(argtext),
												 *pronspname,
												 BBF_IDENT_PARAMETER,
												 NameStr(procform->proname),
												 GetActiveSnapshot());
	if (original == NULL)
		return argname;

	return CStringGetTextDatum(str_tolower(original, strlen(original),
										   C_COLLATION_OID));
}

/*
 * CAST(name_text AS sys.SYSNAME).  sys.sysname is a domain without
 * constraints over sys.varchar(128), so the cast is the length coercion
 * sys.varchar(sys.varchar, int, bool) with isExplicit = true, called by
 * the view with the C collation (the collation of proargnames).  That
 * function maps any collation that is not a Babelfish collation, C
 * included, to the encoding of the database or server collation, which is
 * what it also uses when called without an expression node, as here.
 *
 * The function returns its input unchanged when the number of characters
 * times the maximum character length of the encoding fits in 128 bytes.  A
 * character takes at most 4 bytes in any server-side encoding, so names of
 * at most 32 bytes skip the call.
 */
static Datum
coerce_to_sysname(ParamScanState *state, Datum name_text)
{
	text	   *t = DatumGetTextPP(name_text);

	if (VARSIZE_ANY_EXHDR(t) <= 32)
		return PointerGetDatum(t);

	return FunctionCall3Coll(&state->sysname_coerce, C_COLLATION_OID,
							 PointerGetDatum(t),
							 Int32GetDatum(state->sysname_typmod),
							 BoolGetDatum(true));
}

/*
 * Append the rows of the arguments of one eligible routine to the
 * tuplestore, following the legacy view (see the header comment of each
 * step).  Called in state->routine_cxt, which the caller resets.
 *
 * Errors are raised in the same cases as by the legacy plan, in which
 * the pg_proc subquery computes typmod_array for every eligible routine,
 * the hash join with pg_type and sys.types and the return_type filter
 * come next, and the typmod cast and the helpers are evaluated only for
 * the rows that pass them:
 *
 * - probin that is not valid JSON: error for every eligible routine, also
 *   one without arguments (ProjectSet evaluates the typmod_array column
 *   before the set-returning _pg_expandarray()).
 * - typmod entry that is not an integer: error only when the argument
 *   yields at least one row.
 *
 * excluded is true for a routine that sys.parameters drops (see
 * is_excluded_user_mode()).  The legacy sys.parameters applies its filters
 * above all of sys.all_parameters except the top projection: in its plan
 * the typmod cast is a lateral function scan below the join with
 * pg_namespace and the anti-join with sys.shipped_objects_not_in_sys,
 * while the name cast and the helpers are in the projection above them.
 * So for an excluded routine this function does all the work up to and
 * including the typmod cast, with the same errors as above, and then
 * appends no row.  Routines in "sys" have valid probin unless the catalog
 * was modified; the cost is a few dozen routines per call.
 */
static void
emit_routine_rows(ParamScanState *state, HeapTuple proctup, bool excluded)
{
	Form_pg_proc procform = (Form_pg_proc) GETSTRUCT(proctup);
	Datum		probin;
	bool		isnull;
	char	  **typmod_elems;
	int			typmod_len;
	Oid		   *argtypes = NULL;
	bool	   *argtype_nulls = NULL;
	int			nargs;
	ProcArrayColumn argnames;
	ProcArrayColumn argmodes;
	bool		returns_table;
	char	   *pronspname = NULL;	/* see param_name_text() */
	Datum		values[NUM_PARAMETER_COLS];
	bool		nulls[NUM_PARAMETER_COLS];

	/*
	 * json_extract_path(CAST(p.probin AS json), 'typmod_array') AS
	 * typmod_array.  probin is not NULL: routine_is_eligible() checked it.
	 */
	probin = heap_getattr(proctup, Anum_pg_proc_probin, state->proc_desc,
						  &isnull);
	Assert(!isnull);
	typmod_len = probin_read_typmod_array(TextDatumGetCString(probin),
										  &typmod_elems);

	nargs = get_routine_arg_types(state, proctup, &argtypes, &argtype_nulls);
	if (nargs == 0)
		return;

	read_proc_array(state, proctup, Anum_pg_proc_proargnames, TEXTOID,
					-1, false, TYPALIGN_INT, &argnames);
	read_proc_array(state, proctup, Anum_pg_proc_proargmodes, CHAROID,
					1, true, TYPALIGN_CHAR, &argmodes);
	returns_table = routine_returns_table(procform);

	/* Columns that are the same for every row */
	memset(nulls, false, sizeof(nulls));
	values[COL_OBJECT_ID] = Int32GetDatum((int32) procform->oid);
	values[COL_HAS_DEFAULT_VALUE] = BoolGetDatum(false);
	values[COL_IS_XML_DOCUMENT] = BoolGetDatum(false);
	nulls[COL_DEFAULT_VALUE] = true;
	values[COL_XML_COLLECTION_ID] = Int32GetDatum(0);
	values[COL_IS_NULLABLE] = BoolGetDatum(true);
	nulls[COL_ENCRYPTION_TYPE] = true;
	nulls[COL_ENCRYPTION_TYPE_DESC] = true;
	nulls[COL_ENCRYPTION_ALGORITHM_NAME] = true;
	nulls[COL_COLUMN_ENCRYPTION_KEY_ID] = true;
	nulls[COL_COLUMN_ENCRYPTION_KEY_DATABASE_NAME] = true;

	for (int n = 1; n <= nargs; n++)
	{
		Oid			argtype = argtypes[n - 1];
		bool		is_cursor;
		HeapTuple	typtup;
		int16		typlen;
		List	   *type_rows;
		Datum		mode_datum;
		bool		mode_isnull;
		char		mode = '\0';
		Datum		argname;
		bool		argname_isnull;
		bool		is_out_scalar;
		int32		typmod = 0;
		bool		typmod_isnull;
		ListCell   *lc;

		/* pg_type t ... ON t.oid = (ss.x).x */
		if (argtype_nulls[n - 1])
			continue;
		typtup = SearchSysCache1(TYPEOID, ObjectIdGetDatum(argtype));
		if (!HeapTupleIsValid(typtup))
			continue;
		typlen = ((Form_pg_type) GETSTRUCT(typtup))->typlen;
		ReleaseSysCache(typtup);

		/*
		 * INNER JOIN sys.types st ON st.user_type_id = CASE WHEN t.oid =
		 * 'sys.cursor'::regtype THEN 'pg_catalog.int4'::regtype ELSE t.oid
		 * END
		 */
		is_cursor = OidIsValid(state->cursor_oid) &&
			argtype == state->cursor_oid;
		type_rows = get_tsql_type_rows(state->types,
									   is_cursor ? INT4OID : argtype);
		if (type_rows == NIL)
			continue;

		/* the return_type filter: table functions keep only mode 'i' */
		mode_isnull = !proc_array_get(&argmodes, n, &mode_datum);
		if (!mode_isnull)
			mode = DatumGetChar(mode_datum);
		if (returns_table && (mode_isnull || mode != PROARGMODE_IN))
			continue;

		/* ss.prokind = 'f' AND ss.proargnames[(ss.x).n] IS NULL */
		argname_isnull = !proc_array_get(&argnames, n, &argname);
		is_out_scalar = procform->prokind == PROKIND_FUNCTION && argname_isnull;

		/* CAST(ss.typmod_array->>((ss.x).n - 1) AS INT) AS typmod */
		typmod_isnull = !probin_typmod_array_get(typmod_elems, typmod_len,
												 n - 1, &typmod);

		/* sys.parameters drops the routine; the rest is its projection */
		if (excluded)
			continue;

		values[COL_NAME] =
			coerce_to_sysname(state, param_name_text(state, procform,
													 argname_isnull,
													 argname, &pronspname));
		values[COL_PARAMETER_ID] = Int32GetDatum(is_out_scalar ? 0 : n);
		values[COL_IS_OUTPUT] =
			BoolGetDatum(is_out_scalar ||
						 (!mode_isnull &&
						  (mode == PROARGMODE_OUT ||
						   mode == PROARGMODE_INOUT ||
						   mode == PROARGMODE_TABLE)));
		values[COL_IS_CURSOR_REF] = BoolGetDatum(is_cursor);

		/* one row per matching sys.types row, duplicates included */
		foreach(lc, type_rows)
		{
			TsqlTypeInfo *st = (TsqlTypeInfo *) lfirst(lc);
			int16		max_length = 0;
			int16		precision = 0;
			int16		scale = 0;
			bool		max_length_null = false;
			bool		precision_null = false;
			bool		scale_null = false;

			values[COL_SYSTEM_TYPE_ID] = Int32GetDatum((int32) st->system_type_id);
			values[COL_USER_TYPE_ID] = Int32GetDatum((int32) st->user_type_id);

			if (st->is_table_type)
			{
				max_length = -1;
				precision = 0;
				scale = 0;
			}
			else if (st->is_user_defined)
			{
				max_length = st->max_length;
				max_length_null = st->max_length_null;
				precision = st->precision;
				precision_null = st->precision_null;
				scale = st->scale;
				scale_null = st->scale_null;
			}
			else
			{
				/* a CURSOR has the max_length of the int row */
				if (is_cursor)
				{
					max_length = st->max_length;
					max_length_null = st->max_length_null;
				}
				else
					max_length_null =
						!tsql_max_length_full(st->tsql_name, typlen, typmod,
											  typmod_isnull, true, true,
											  state->helper_collid,
											  &max_length);
				precision_null =
					!tsql_precision_full(st->tsql_name, typmod, typmod_isnull,
										 state->helper_collid, &precision);
				scale_null =
					!tsql_scale_full(st->tsql_name, typmod, typmod_isnull,
									 false, state->helper_collid, &scale);
			}

			values[COL_MAX_LENGTH] = Int16GetDatum(max_length);
			nulls[COL_MAX_LENGTH] = max_length_null;
			values[COL_PRECISION] = Int16GetDatum(precision);
			nulls[COL_PRECISION] = precision_null;
			values[COL_SCALE] = Int16GetDatum(scale);
			nulls[COL_SCALE] = scale_null;
			values[COL_IS_READONLY] = BoolGetDatum(st->is_table_type);

			tuplestore_putvalues(state->rsinfo->setResult,
								 state->rsinfo->setDesc, values, nulls);
		}
	}
}

/* Look up a type in schema "sys" by name; InvalidOid if it does not exist. */
static Oid
get_sys_type_oid(ParamScanState *state, const char *typname)
{
	if (!OidIsValid(state->sys_nspoid))
		return InvalidOid;
	return GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
						   CStringGetDatum(typname),
						   ObjectIdGetDatum(state->sys_nspoid));
}

/*
 * Resolve the types the row rules need: sys.cursor, and for the name
 * column the collation, base type typmod and length coercion function of
 * sys.sysname.
 */
static void
init_type_constants(ParamScanState *state)
{
	Oid			sysname_oid;
	Oid			sysname_base;
	Oid			coerce_funcid = InvalidOid;

	state->cursor_oid = get_sys_type_oid(state, "cursor");

	sysname_oid = get_sys_type_oid(state, "sysname");
	if (!OidIsValid(sysname_oid))
		elog(ERROR, "type sys.sysname does not exist");

	/* sys.types.name is sys.sysname: the helpers get its collation */
	state->helper_collid = get_typcollation(sysname_oid);

	state->sysname_typmod = -1;
	sysname_base = getBaseTypeAndTypmod(sysname_oid, &state->sysname_typmod);
	if (find_typmod_coercion_function(sysname_base, &coerce_funcid) !=
		COERCION_PATH_FUNC || state->sysname_typmod < 0)
		elog(ERROR, "no length coercion function for type sys.sysname");
	fmgr_info(coerce_funcid, &state->sysname_coerce);
}

/*
 * Set up the per-call state.  Allocates in CurrentMemoryContext;
 * end_param_scan() frees what is not freed with that context.
 */
static void
begin_param_scan(ParamScanState *state, ReturnSetInfo *rsinfo,
				 bool user_objects_only, Relation proc_rel)
{
	memset(state, 0, sizeof(*state));
	state->user_objects_only = user_objects_only;
	state->userid = GetUserId();
	state->sys_nspoid = get_namespace_oid("sys", true);
	for (int i = 0; i < NUM_SHIPPED_ROUTINES; i++)
		state->shipped_nspoids[i] = user_objects_only ?
			get_namespace_oid(shipped_routines[i].nspname, true) : InvalidOid;
	state->types = tsql_type_cache_create(CurrentMemoryContext);
	state->probin_pattern = CStringGetTextDatum("{%typmod_array%}");
	state->proc_desc = RelationGetDescr(proc_rel);
	state->rsinfo = rsinfo;
	state->routine_cxt = AllocSetContextCreate(CurrentMemoryContext,
											   "sys.parameters routine",
											   ALLOCSET_DEFAULT_SIZES);
	init_type_constants(state);
}

static void
end_param_scan(ParamScanState *state)
{
	MemoryContextDelete(state->routine_cxt);
	tsql_type_cache_destroy(state->types);
}

/*
 * Append the rows of one pg_proc tuple if the routine is eligible.  The
 * full scan and the object lookup both go through here, so they apply the
 * same checks and build the same rows.
 */
static void
process_routine(ParamScanState *state, HeapTuple proctup)
{
	MemoryContext oldcxt;

	CHECK_FOR_INTERRUPTS();

	oldcxt = MemoryContextSwitchTo(state->routine_cxt);

	if (routine_is_eligible(state, proctup))
		emit_routine_rows(state, proctup,
						  state->user_objects_only &&
						  is_excluded_user_mode(state,
												(Form_pg_proc) GETSTRUCT(proctup)));

	MemoryContextSwitchTo(oldcxt);
	MemoryContextReset(state->routine_cxt);
}

/*
 * sys.babelfish_get_parameters(user_objects_only sys.bit,
 *								object_id INT DEFAULT NULL)
 *
 * The SQL function is not STRICT: a NULL object_id (or a call with only
 * the first argument) means every routine, and a NULL user_objects_only
 * returns no rows, as the function did when it was STRICT.
 *
 * With a non-NULL object_id the result is the same multiset of rows as
 *
 *   SELECT * FROM sys.all_parameters WHERE object_id = X    (mode 0)
 *   SELECT * FROM sys.parameters     WHERE object_id = X    (mode 1)
 *
 * The object_id column is CAST(p.oid AS INT), and the oid-to-int4 cast
 * keeps the bit pattern, so OIDs of 2^31 and above appear as negative
 * values and the cast is a bijection.  (Oid) X is therefore the only
 * routine whose rows have object_id = X.
 *
 * The lookup fetches that row with an index scan of pg_proc_oid_index
 * under the query's snapshot, not with SearchSysCache1(PROCOID), which
 * reads with the catalog snapshot.  The two snapshots can differ:
 * under REPEATABLE READ or SERIALIZABLE the active snapshot is the
 * transaction snapshot while the catalog snapshot is refreshed whenever
 * catalog invalidations arrive, and inside a STABLE function or a cursor
 * the active snapshot can be older than the catalog snapshot in any
 * isolation level.  A routine created, dropped or altered (ALTER
 * FUNCTION, GRANT, sp_rename) by a transaction that committed between the
 * two would then be seen differently by the lookup and by the full scan
 * the view filters.  Using the active snapshot makes the lookup see
 * exactly the pg_proc row version the full scan sees, at the cost of one
 * index probe (the syscache would save that probe only on repeated
 * lookups of the same routine).  The checks after the fetch (privileges,
 * types, identifier mapping) are the same code in both paths, so they use
 * the same snapshots in both.
 *
 * Errors: the lookup raises the errors the full scan raises for that one
 * routine (see emit_routine_rows()), including those of a routine that
 * sys.parameters excludes.  Errors that the full scan would raise for
 * other routines (for example malformed probin JSON) are not raised, as
 * with the legacy views, whose plans push "object_id = X" into the scan
 * of pg_proc.
 */
Datum
babelfish_get_parameters(PG_FUNCTION_ARGS)
{
	ParamScanState state;
	Relation	rel;
	SysScanDesc scan;
	HeapTuple	proctup;
	bool		lookup;
	Oid			lookup_oid = InvalidOid;

	/*
	 * Raises FEATURE_NOT_SUPPORTED when the caller cannot accept a
	 * materialized set, with the messages babelfish_helpdb uses.
	 */
	InitMaterializedSRF(fcinfo, 0);

	/* user_objects_only NULL: no rows, the result of the former STRICT */
	if (PG_ARGISNULL(0))
		return (Datum) 0;

	lookup = PG_NARGS() >= 2 && !PG_ARGISNULL(1);
	if (lookup)
	{
		/* inverse of the CAST(p.oid AS INT) of the object_id column */
		lookup_oid = (Oid) PG_GETARG_INT32(1);

		/* no pg_proc row has OID 0 */
		if (!OidIsValid(lookup_oid))
			return (Datum) 0;
	}

	rel = table_open(ProcedureRelationId, AccessShareLock);
	/* sys.bit is passed as a bool */
	begin_param_scan(&state, (ReturnSetInfo *) fcinfo->resultinfo,
					 PG_GETARG_BOOL(0), rel);

	if (lookup)
	{
		ScanKeyData key;

		/*
		 * At most one row: OIDs are unique.  Use the query's snapshot; see
		 * the header comment.
		 */
		ScanKeyInit(&key, Anum_pg_proc_oid, BTEqualStrategyNumber, F_OIDEQ,
					ObjectIdGetDatum(lookup_oid));
		scan = systable_beginscan(rel, ProcedureOidIndexId, true,
								  GetActiveSnapshot(), 1, &key);
	}
	else
	{
		/*
		 * Heap scan without an index.  Use the query's snapshot, so the set
		 * of routines is the one the legacy view's scan of pg_proc sees.
		 */
		scan = systable_beginscan(rel, InvalidOid, false, GetActiveSnapshot(),
								  0, NULL);
	}

	while (HeapTupleIsValid(proctup = systable_getnext(scan)))
		process_routine(&state, proctup);

	systable_endscan(scan);
	end_param_scan(&state);
	table_close(rel, AccessShareLock);

	return (Datum) 0;
}

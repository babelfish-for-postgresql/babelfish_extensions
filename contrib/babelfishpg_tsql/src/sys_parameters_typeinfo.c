/*-------------------------------------------------------------------------
 *
 * sys_parameters_typeinfo.c
 *	  Type metadata used by the C implementation of sys.all_parameters and
 *	  sys.parameters.
 *
 * This file holds C ports of the PL/pgSQL helpers
 * sys.tsql_type_max_length_helper, sys.tsql_type_precision_helper and
 * sys.tsql_type_scale_helper defined in sql/sys_views.sql.  The ports must
 * return the same value, NULL or error as the PL/pgSQL code for every
 * input, so they follow it branch by branch.  The PL/pgSQL helpers stay in
 * place because sys.types, sys.columns and other views still call them.
 *
 * It also holds a C port of the row classification of the sys.types view
 * (TsqlTypeCache, get_tsql_type_rows()), which must return the same rows
 * as the view for every type.
 *
 * IDENTIFICATION
 *	  contrib/babelfishpg_tsql/src/sys_parameters_typeinfo.c
 *
 *-------------------------------------------------------------------------
 */

#include "postgres.h"

#include "access/genam.h"
#include "access/heapam.h"
#include "access/htup_details.h"
#include "access/stratnum.h"
#include "access/table.h"
#include "access/tableam.h"
#include "catalog/namespace.h"
#include "catalog/pg_class.h"
#include "catalog/pg_collation.h"
#include "catalog/pg_depend.h"
#include "catalog/pg_namespace.h"
#include "catalog/pg_type.h"
#include "common/int.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/hsearch.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/pg_locale.h"
#include "utils/rel.h"
#include "utils/syscache.h"
#include "utils/varlena.h"

#include "catalog.h"
#include "collation.h"
#include "pltsql.h"
#include "session.h"
#include "sys_parameters.h"

/*
 * Every type name the PL/pgSQL helpers compare against.  The enum order
 * matches helper_type_names[].
 */
typedef enum HelperTypeName
{
	HTN_NONE = -1,				/* equal to none of the names below */
	HTN_BIGINT = 0,
	HTN_BINARY,
	HTN_BIT,
	HTN_BPCHAR,
	HTN_CHAR,
	HTN_DATE,
	HTN_DATETIME,
	HTN_DATETIME2,
	HTN_DATETIMEOFFSET,
	HTN_DECIMAL,
	HTN_FLOAT,
	HTN_GEOGRAPHY,
	HTN_GEOMETRY,
	HTN_HALFVEC,
	HTN_IMAGE,
	HTN_INT,
	HTN_MONEY,
	HTN_NCHAR,
	HTN_NTEXT,
	HTN_NUMERIC,
	HTN_NVARCHAR,
	HTN_REAL,
	HTN_SMALLDATETIME,
	HTN_SMALLINT,
	HTN_SMALLMONEY,
	HTN_SPARSEVEC,
	HTN_SQL_VARIANT,
	HTN_SYSNAME,
	HTN_TEXT,
	HTN_TIME,
	HTN_TIMESTAMP,
	HTN_TINYINT,
	HTN_VARBINARY,
	HTN_VARCHAR,
	HTN_VECTOR,
	HTN_COUNT
} HelperTypeName;

static const char *const helper_type_names[HTN_COUNT] = {
	"bigint",
	"binary",
	"bit",
	"bpchar",
	"char",
	"date",
	"datetime",
	"datetime2",
	"datetimeoffset",
	"decimal",
	"float",
	"geography",
	"geometry",
	"halfvec",
	"image",
	"int",
	"money",
	"nchar",
	"ntext",
	"numeric",
	"nvarchar",
	"real",
	"smalldatetime",
	"smallint",
	"smallmoney",
	"sparsevec",
	"sql_variant",
	"sysname",
	"text",
	"time",
	"timestamp",
	"tinyint",
	"varbinary",
	"varchar",
	"vector"
};

/*
 * Small per-backend cache of name classifications under nondeterministic
 * collations, so that names that are not byte-identical to a helper type
 * name (for example "xml") cost one ICU comparison loop per backend instead
 * of one per call.  Names of TYPE_NAME_CACHE_MAXLEN bytes or more are not
 * cached.
 */
#define TYPE_NAME_CACHE_SIZE 64
#define TYPE_NAME_CACHE_MAXLEN 64

typedef struct TypeNameCacheEntry
{
	Oid			collid;			/* InvalidOid marks an empty slot */
	HelperTypeName result;
	char		name[TYPE_NAME_CACHE_MAXLEN];
} TypeNameCacheEntry;

static TypeNameCacheEntry type_name_cache[TYPE_NAME_CACHE_SIZE];
static int	type_name_cache_next = 0;

/*
 * Return the helper type name that "name" is equal to under collation
 * "collid", with the semantics of texteq(): byte comparison for a
 * deterministic collation, collation comparison otherwise.
 */
static HelperTypeName
classify_type_name(const char *name, Oid collid)
{
	size_t		len = strlen(name);
	HelperTypeName result = HTN_NONE;
	int			i;

	/* Identical strings are equal under every collation. */
	for (i = 0; i < HTN_COUNT; i++)
	{
		if (strlen(helper_type_names[i]) == len &&
			memcmp(helper_type_names[i], name, len) == 0)
			return (HelperTypeName) i;
	}

	if (pg_newlocale_from_collation(collid)->deterministic)
		return HTN_NONE;

	if (len < TYPE_NAME_CACHE_MAXLEN)
	{
		for (i = 0; i < TYPE_NAME_CACHE_SIZE; i++)
		{
			if (type_name_cache[i].collid == collid &&
				strcmp(type_name_cache[i].name, name) == 0)
				return type_name_cache[i].result;
		}
	}

	/*
	 * The helper type names are pairwise unequal under the case- and
	 * accent-insensitive collations Babelfish uses, so the first match is the
	 * only match and the PL/pgSQL WHEN order does not matter.
	 */
	for (i = 0; i < HTN_COUNT; i++)
	{
		const char *kw = helper_type_names[i];

		if (varstr_cmp(name, (int) len, kw, (int) strlen(kw), collid) == 0)
		{
			result = (HelperTypeName) i;
			break;
		}
	}

	if (len < TYPE_NAME_CACHE_MAXLEN)
	{
		TypeNameCacheEntry *entry = &type_name_cache[type_name_cache_next];

		entry->collid = collid;
		entry->result = result;
		strlcpy(entry->name, name, TYPE_NAME_CACHE_MAXLEN);
		type_name_cache_next = (type_name_cache_next + 1) % TYPE_NAME_CACHE_SIZE;
	}

	return result;
}

/*
 * Collation of the case variable in a PL/pgSQL simple CASE statement: the
 * function's input collation, or the default collation of text when the
 * input collation is not set (plpgsql_build_datatype()).
 */
static Oid
case_collation(Oid input_collid)
{
	return OidIsValid(input_collid) ? input_collid : DEFAULT_COLLATION_OID;
}

/* Collation of "v_type TEXT COLLATE sys.database_default". */
static Oid
database_default_collation(void)
{
	return tsql_get_database_or_server_collation_oid_internal(false);
}

/* Collation of sys.types.name, the argument the legacy view passes. */
static Oid
sysname_collation(void)
{
	Oid			sysname_oid;

	sysname_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
								  CStringGetDatum("sysname"),
								  ObjectIdGetDatum(get_namespace_oid("sys", false)));
	if (!OidIsValid(sysname_oid))
		elog(ERROR, "type sys.sysname does not exist");

	return get_typcollation(sysname_oid);
}

/* int4mi(), int4mul() and i4toi2() as called by the PL/pgSQL code. */
static int32
int4_sub_checked(int32 a, int32 b)
{
	int32		result;

	if (unlikely(pg_sub_s32_overflow(a, b, &result)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));
	return result;
}

static int32
int4_mul_checked(int32 a, int32 b)
{
	int32		result;

	if (unlikely(pg_mul_s32_overflow(a, b, &result)))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("integer out of range")));
	return result;
}

static int16
int4_to_int2_checked(int32 value)
{
	if (unlikely(value < PG_INT16_MIN || value > PG_INT16_MAX))
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("smallint out of range")));
	return (int16) value;
}

/*
 * Cast an INT result to the sys.tinyint return type: int4 to smallint, then
 * the domain's CHECK (VALUE >= 0 AND VALUE <= 255).  Out-of-range values go
 * through domain_check() so the error is the domain's own.
 */
static int16
int4_to_tinyint_checked(int32 value)
{
	int16		result = int4_to_int2_checked(value);

	if (unlikely(result < 0 || result > 255))
	{
		Oid			tinyint_oid;

		tinyint_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
									  CStringGetDatum("tinyint"),
									  ObjectIdGetDatum(get_namespace_oid("sys", false)));
		if (!OidIsValid(tinyint_oid))
			elog(ERROR, "type sys.tinyint does not exist");
		domain_check(Int16GetDatum(result), false, tinyint_oid, NULL, NULL);
	}
	return result;
}

/* PL/pgSQL CASE statement without ELSE and no matching WHEN. */
static pg_noreturn void
case_not_found(void)
{
	ereport(ERROR,
			(errcode(ERRCODE_CASE_NOT_FOUND),
			 errmsg("case not found"),
			 errhint("CASE statement is missing ELSE part.")));
}

/*
 * Port of sys.tsql_type_scale_helper(type TEXT, typemod INT,
 * return_null_for_rest bool) RETURNS sys.TINYINT.
 */
bool
tsql_scale_full(const char *tsql_name, int32 typmod, bool typmod_isnull,
				bool return_null_for_rest, Oid input_collid, int16 *out)
{
	HelperTypeName name;
	int32		scale = 0;
	bool		isnull = false;

	/* STRICT */
	if (tsql_name == NULL || typmod_isnull)
		return false;

	/* All comparisons are simple CASE statements on v_type. */
	name = classify_type_name(tsql_name, case_collation(input_collid));

	if (typmod == -1)
	{
		switch (name)
		{
			case HTN_DATE:
				scale = 0;
				break;
			case HTN_DATETIME:
				scale = 3;
				break;
			case HTN_SMALLDATETIME:
				scale = 0;
				break;
			case HTN_DATETIME2:
				scale = 6;
				break;
			case HTN_DATETIMEOFFSET:
				scale = 6;
				break;
			case HTN_DECIMAL:
			case HTN_NUMERIC:
				scale = 38;
				break;
			case HTN_MONEY:
			case HTN_SMALLMONEY:
				scale = 4;
				break;
			case HTN_TIME:
				scale = 6;
				break;
			case HTN_TINYINT:
				scale = 0;
				break;
			default:
				if (return_null_for_rest)
					isnull = true;
				else
					scale = 0;
				break;
		}
	}
	else
	{
		switch (name)
		{
			case HTN_DECIMAL:
			case HTN_NUMERIC:
				scale = int4_sub_checked(typmod, 4) & 65535;
				break;
			case HTN_MONEY:
			case HTN_SMALLMONEY:
				scale = 4;
				break;
			case HTN_SMALLDATETIME:
				scale = 0;
				break;
			case HTN_DATETIME2:
			case HTN_DATETIMEOFFSET:
			case HTN_TIME:
				/* CASE typemod WHEN 0 .. WHEN 7, no ELSE */
				if (typmod < 0 || typmod > 7)
					case_not_found();
				scale = typmod;
				break;
			default:
				if (return_null_for_rest)
					isnull = true;
				else
					scale = 0;
				break;
		}
	}

	if (isnull)
		return false;

	*out = int4_to_tinyint_checked(scale);
	return true;
}

/*
 * Port of sys.tsql_type_precision_helper(type TEXT, typemod INT)
 * RETURNS sys.TINYINT.
 */
bool
tsql_precision_full(const char *tsql_name, int32 typmod, bool typmod_isnull,
					Oid input_collid, int16 *out)
{
	/* CASE typemod WHEN 0 .. WHEN 7 results */
	static const int32 datetime2_precision[8] = {19, 21, 22, 23, 24, 25, 26, 27};
	static const int32 datetimeoffset_precision[8] = {26, 28, 29, 30, 31, 32, 33, 34};
	static const int32 time_precision[8] = {8, 10, 11, 12, 13, 14, 15, 16};
	HelperTypeName name;
	int32		precision;

	/* STRICT */
	if (tsql_name == NULL || typmod_isnull)
		return false;

	/* All comparisons are simple CASE statements on v_type. */
	name = classify_type_name(tsql_name, case_collation(input_collid));

	if (typmod == -1)
	{
		switch (name)
		{
			case HTN_BIGINT:
				precision = 19;
				break;
			case HTN_BIT:
				precision = 1;
				break;
			case HTN_DATE:
				precision = 10;
				break;
			case HTN_DATETIME:
				precision = 23;
				break;
			case HTN_DATETIME2:
				precision = 26;
				break;
			case HTN_DATETIMEOFFSET:
				precision = 33;
				break;
			case HTN_DECIMAL:
			case HTN_NUMERIC:
				precision = 38;
				break;
			case HTN_FLOAT:
				precision = 53;
				break;
			case HTN_INT:
				precision = 10;
				break;
			case HTN_MONEY:
				precision = 19;
				break;
			case HTN_REAL:
				precision = 24;
				break;
			case HTN_SMALLDATETIME:
				precision = 16;
				break;
			case HTN_SMALLINT:
				precision = 5;
				break;
			case HTN_SMALLMONEY:
				precision = 10;
				break;
			case HTN_TIME:
				precision = 15;
				break;
			case HTN_TINYINT:
				precision = 3;
				break;
			default:
				precision = 0;
				break;
		}
	}
	else
	{
		switch (name)
		{
			case HTN_NUMERIC:
			case HTN_DECIMAL:
				precision = (int4_sub_checked(typmod, 4) >> 16) & 65535;
				break;
			case HTN_MONEY:
				precision = 19;
				break;
			case HTN_SMALLMONEY:
				precision = 10;
				break;
			case HTN_SMALLDATETIME:
				precision = 16;
				break;
			case HTN_DATETIME2:
				if (typmod < 0 || typmod > 7)
					case_not_found();
				precision = datetime2_precision[typmod];
				break;
			case HTN_DATETIMEOFFSET:
				if (typmod < 0 || typmod > 7)
					case_not_found();
				precision = datetimeoffset_precision[typmod];
				break;
			case HTN_TIME:
				if (typmod < 0 || typmod > 7)
					case_not_found();
				precision = time_precision[typmod];
				break;
			default:
				precision = 0;
				break;
		}
	}

	*out = int4_to_tinyint_checked(precision);
	return true;
}

/*
 * Port of sys.tsql_type_max_length_helper(type TEXT, typelen INT,
 * typemod INT, for_sys_types boolean DEFAULT false,
 * used_typmod_array boolean DEFAULT false) RETURNS SMALLINT.
 *
 * The local variable max_length is SMALLINT, so every assignment of an INT
 * expression to it is checked against the smallint range.
 */
bool
tsql_max_length_full(const char *tsql_name, int32 typlen, int32 typmod,
					 bool typmod_isnull, bool for_sys_types,
					 bool used_typmod_array, Oid input_collid, int16 *out)
{
	Oid			eq_collid;
	Oid			cs_collid;
	HelperTypeName eq_name;		/* for v_type = ... and v_type IN (...) */
	HelperTypeName case_name;	/* for CASE v_type WHEN ... */
	int32		precision;

	/* STRICT */
	if (tsql_name == NULL || typmod_isnull)
		return false;

	eq_collid = database_default_collation();
	eq_name = classify_type_name(tsql_name, eq_collid);

	/* if using typmod_array from pg_proc.probin */
	if (used_typmod_array)
	{
		if (eq_name == HTN_SYSNAME)
		{
			*out = 256;
			return true;
		}
		else if (eq_name == HTN_CHAR || eq_name == HTN_BPCHAR ||
				 eq_name == HTN_VARCHAR || eq_name == HTN_BINARY ||
				 eq_name == HTN_VARBINARY || eq_name == HTN_NCHAR ||
				 eq_name == HTN_NVARCHAR)
		{
			if (typmod < 0)
				*out = -1;
			else if (eq_name == HTN_NCHAR || eq_name == HTN_NVARCHAR)
				*out = int4_to_int2_checked(int4_mul_checked(2, typmod));
			else
				*out = int4_to_int2_checked(typmod);
			return true;
		}
	}

	if (typlen != -1)
	{
		cs_collid = case_collation(input_collid);
		case_name = (cs_collid == eq_collid) ? eq_name :
			classify_type_name(tsql_name, cs_collid);

		switch (case_name)
		{
			case HTN_TINYINT:
				*out = 1;
				return true;
			case HTN_DATE:
				*out = 3;
				return true;
			case HTN_SMALLDATETIME:
			case HTN_SMALLMONEY:
				*out = 4;
				return true;
			case HTN_DATETIME2:
				if (typmod == -1)
					*out = 8;
				else if (typmod <= 2)
					*out = 6;
				else if (typmod <= 4)
					*out = 7;
				else if (typmod <= 7)
					*out = 8;
				else
					return false;
				return true;
			case HTN_DATETIMEOFFSET:
				if (typmod == -1)
					*out = 10;
				else if (typmod <= 2)
					*out = 8;
				else if (typmod <= 4)
					*out = 9;
				else if (typmod <= 7)
					*out = 10;
				else
					return false;
				return true;
			case HTN_TIME:
				if (typmod == -1)
					*out = 5;
				else if (typmod <= 2)
					*out = 3;
				else if (typmod <= 4)
					*out = 4;
				else if (typmod <= 7)
					*out = 5;
				else
					return false;
				return true;
			case HTN_TIMESTAMP:
				*out = 8;
				return true;
			case HTN_VECTOR:
			case HTN_HALFVEC:
			case HTN_SPARSEVEC:
				*out = -1;
				return true;
			default:
				*out = int4_to_int2_checked(typlen);
				return true;
		}
	}

	/* typlen = -1 from here on */
	if (typmod == -1)
	{
		switch (eq_name)
		{
			case HTN_IMAGE:
			case HTN_TEXT:
			case HTN_NTEXT:
				*out = 16;
				break;
			case HTN_SQL_VARIANT:
				*out = 8016;
				break;
			case HTN_VARBINARY:
			case HTN_VARCHAR:
			case HTN_NVARCHAR:
				*out = for_sys_types ? 8000 : -1;
				break;
			case HTN_BINARY:
			case HTN_CHAR:
			case HTN_BPCHAR:
			case HTN_NCHAR:
				*out = 8000;
				break;
			case HTN_DECIMAL:
			case HTN_NUMERIC:
				*out = 17;
				break;
			case HTN_GEOMETRY:
			case HTN_GEOGRAPHY:
				*out = -1;
				break;
			default:
				*out = (int16) typmod;	/* -1 */
				break;
		}
		return true;
	}

	switch (eq_name)
	{
		case HTN_CHAR:
		case HTN_BPCHAR:
		case HTN_VARCHAR:
		case HTN_BINARY:
		case HTN_VARBINARY:
			*out = int4_to_int2_checked(int4_sub_checked(typmod, 4));
			break;
		case HTN_NCHAR:
		case HTN_NVARCHAR:
		case HTN_SYSNAME:
			*out = int4_to_int2_checked(int4_mul_checked(int4_sub_checked(typmod, 4), 2));
			break;
		case HTN_NUMERIC:
		case HTN_DECIMAL:
			precision = (int4_sub_checked(typmod, 4) >> 16) & 65535;
			if (precision >= 1 && precision <= 9)
				*out = 5;
			else if (precision <= 19)
				*out = 9;
			else if (precision <= 28)
				*out = 13;
			else if (precision <= 38)
				*out = 17;
			else
				*out = int4_to_int2_checked(typlen);
			break;
		default:
			*out = int4_to_int2_checked(typmod);
			break;
	}
	return true;
}

/*
 * Forms used by sys.all_parameters: typmod is not NULL and the argument has
 * the collation of sys.types.name.
 */
bool
tsql_max_length(const char *tsql_name, int typlen, int typmod,
				bool for_sys_types, bool used_typmod_array, int16 *out)
{
	return tsql_max_length_full(tsql_name, typlen, typmod, false,
								for_sys_types, used_typmod_array,
								sysname_collation(), out);
}

bool
tsql_precision(const char *tsql_name, int typmod, int16 *out)
{
	return tsql_precision_full(tsql_name, typmod, false,
							   sysname_collation(), out);
}

bool
tsql_scale(const char *tsql_name, int typmod, bool return_null_for_rest,
		   int16 *out)
{
	return tsql_scale_full(tsql_name, typmod, false, return_null_for_rest,
						   sysname_collation(), out);
}

/*
 * Port of the sys.types view (sql/sys_views.sql).
 *
 * sys.types is the UNION ALL of two branches:
 *
 * System types: pg_type t joined to the distinct (pg_typname, tsql_typname)
 * pairs of sys.babelfish_typecode_list() on t.typname = pg_typname only,
 * keeping pairs whose tsql_typname is not NULL, types that are visible in
 * the search_path (pg_type_is_visible) and types in pg_catalog or sys.  A
 * type whose name has several pairs gets several rows.
 *
 * User-defined types: pg_type t in a schema of sys.schemas (the current
 * database), whose typname has no pair with a non-NULL tsql_typname, and
 * that is a domain or a table type.  t is left-joined to
 * sys.table_types_internal on typrelid, so a table type gets one row per
 * row of that view for its relation.
 *
 * The name comparison t.typname = pg_typname is name = text; the implicit C
 * collation of name wins over the default collation of text, so it compares
 * bytes.  The DISTINCT of the type_code_list CTE compares text under the
 * default collation, which is deterministic, so it also compares bytes.
 *
 * The helpers get a text argument with the default collation (the
 * tsql_typname column, or the result of sys.translate_pg_type_to_tsql()),
 * so their input collation is DEFAULT_COLLATION_OID.
 */

/* One row of the type_code_list CTE of sys.types. */
typedef struct TypecodeNamePair
{
	const char *pg_typname;
	const char *tsql_typname;	/* may be NULL */
} TypecodeNamePair;

struct TsqlTypeCache
{
	MemoryContext cxt;			/* holds everything below */
	HTAB	   *rows;			/* type OID -> TsqlTypeCacheEntry */
	HTAB	   *db_schemas;		/* set of namespace OIDs of sys.schemas */
	Oid			sys_nspoid;
	TypecodeNamePair *typecodes;
	int			ntypecodes;
};

typedef struct TsqlTypeCacheEntry
{
	Oid			type_oid;		/* hash key */
	List	   *rows;			/* List of TsqlTypeInfo * */
} TsqlTypeCacheEntry;

static bool
str_equal_or_both_null(const char *a, const char *b)
{
	if (a == NULL || b == NULL)
		return a == b;
	return strcmp(a, b) == 0;
}

/* The type_code_list CTE: SELECT DISTINCT pg_typname, tsql_typname. */
static void
load_typecode_list(TsqlTypeCache *cache)
{
	const char *pg_typname;
	const char *tsql_typname;
	int			n = 0;

	while ((*common_utility_plugin_ptr->get_typecode_names) (n, &pg_typname,
															 &tsql_typname))
		n++;

	cache->typecodes = palloc(Max(n, 1) * sizeof(TypecodeNamePair));
	cache->ntypecodes = 0;

	for (int i = 0; i < n; i++)
	{
		bool		duplicate = false;

		(*common_utility_plugin_ptr->get_typecode_names) (i, &pg_typname,
														  &tsql_typname);
		if (pg_typname == NULL)
			continue;			/* never equal to a typname */

		for (int j = 0; j < cache->ntypecodes; j++)
		{
			if (strcmp(cache->typecodes[j].pg_typname, pg_typname) == 0 &&
				str_equal_or_both_null(cache->typecodes[j].tsql_typname,
									   tsql_typname))
			{
				duplicate = true;
				break;
			}
		}
		if (duplicate)
			continue;

		cache->typecodes[cache->ntypecodes].pg_typname = pg_typname;
		cache->typecodes[cache->ntypecodes].tsql_typname = tsql_typname;
		cache->ntypecodes++;
	}
}

/*
 * sys.schemas: namespaces named in babelfish_namespace_ext with
 * dbid = sys.db_id() that exist in pg_namespace.
 */
static void
load_db_schemas(TsqlTypeCache *cache)
{
	HASHCTL		ctl;
	int16		dbid = get_effective_db_id();
	Relation	rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	ScanKeyData key;

	ctl.keysize = sizeof(Oid);
	ctl.entrysize = sizeof(Oid);
	ctl.hcxt = cache->cxt;
	cache->db_schemas = hash_create("sys.types schemas", 64, &ctl,
									HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);

	/* sys.db_id() is NULL, and so no row of the join matches */
	if (!DbidIsValid(dbid))
		return;

	rel = table_open(namespace_ext_oid, AccessShareLock);
	ScanKeyInit(&key, Anum_namespace_ext_dbid,
				BTEqualStrategyNumber, F_INT2EQ, Int16GetDatum(dbid));
	scan = table_beginscan_catalog(rel, 1, &key);
	while (HeapTupleIsValid(tuple = heap_getnext(scan, ForwardScanDirection)))
	{
		bool		isnull;
		Datum		name;
		Oid			nspoid;

		name = heap_getattr(tuple, Anum_namespace_ext_namespace,
							RelationGetDescr(rel), &isnull);
		if (isnull)
			continue;
		nspoid = get_namespace_oid(NameStr(*DatumGetName(name)), true);
		if (OidIsValid(nspoid))
			(void) hash_search(cache->db_schemas, &nspoid, HASH_ENTER, NULL);
	}
	table_endscan(scan);
	table_close(rel, AccessShareLock);
}

TsqlTypeCache *
tsql_type_cache_create(MemoryContext parent)
{
	MemoryContext cxt;
	MemoryContext oldcxt;
	TsqlTypeCache *cache;
	HASHCTL		ctl;

	cxt = AllocSetContextCreate(parent, "sys.types cache",
								ALLOCSET_DEFAULT_SIZES);
	oldcxt = MemoryContextSwitchTo(cxt);

	cache = palloc0(sizeof(TsqlTypeCache));
	cache->cxt = cxt;

	ctl.keysize = sizeof(Oid);
	ctl.entrysize = sizeof(TsqlTypeCacheEntry);
	ctl.hcxt = cxt;
	cache->rows = hash_create("sys.types rows", 256, &ctl,
							  HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);

	cache->sys_nspoid = get_namespace_oid("sys", true);
	load_typecode_list(cache);
	load_db_schemas(cache);

	MemoryContextSwitchTo(oldcxt);
	return cache;
}

void
tsql_type_cache_destroy(TsqlTypeCache *cache)
{
	MemoryContextDelete(cache->cxt);
}

/*
 * Is nspoid the schema_id of a row of sys.schemas, as read when the cache
 * was created?
 */
bool
tsql_type_cache_is_db_schema(TsqlTypeCache *cache, Oid nspoid)
{
	return hash_search(cache->db_schemas, &nspoid, HASH_FIND, NULL) != NULL;
}

/*
 * Number of rows of sys.table_types_internal with typrelid = relid, for
 * the composite type t with that typrelid in a schema of sys.schemas:
 * the pg_depend rows with objid = relid (of any classid) and deptype 'i',
 * provided the pg_class row of relid has relkind 'r'.  A relation has one
 * row type, so the pg_type side of the view's join is t itself.
 */
static int
count_table_type_rows(Oid relid)
{
	Relation	rel;
	ScanKeyData key;
	SysScanDesc scan;
	HeapTuple	tuple;
	int			count = 0;

	if (get_rel_relkind(relid) != RELKIND_RELATION)
		return 0;

	rel = table_open(DependRelationId, AccessShareLock);
	ScanKeyInit(&key, Anum_pg_depend_objid,
				BTEqualStrategyNumber, F_OIDEQ, ObjectIdGetDatum(relid));
	scan = systable_beginscan(rel, DependDependerIndexId, true, NULL, 1, &key);
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		if (((Form_pg_depend) GETSTRUCT(tuple))->deptype == DEPENDENCY_INTERNAL)
			count++;
	}
	systable_endscan(scan);
	table_close(rel, AccessShareLock);
	return count;
}

/* Fill the max_length, precision and scale columns from the helpers. */
static void
set_helper_columns(TsqlTypeInfo *row, const char *tsql_name, int16 typlen,
				   int32 typmod, bool for_sys_types)
{
	row->max_length_null = !tsql_max_length_full(tsql_name, typlen, typmod,
												 false, for_sys_types, false,
												 DEFAULT_COLLATION_OID,
												 &row->max_length);
	row->precision_null = !tsql_precision_full(tsql_name, typmod, false,
											   DEFAULT_COLLATION_OID,
											   &row->precision);
	row->scale_null = !tsql_scale_full(tsql_name, typmod, false, false,
									   DEFAULT_COLLATION_OID, &row->scale);
}

/* Build the sys.types rows of one pg_type tuple, in the cache context. */
static List *
build_type_rows(TsqlTypeCache *cache, Oid type_oid, Form_pg_type typ)
{
	List	   *rows = NIL;
	const char *typname = NameStr(typ->typname);
	bool		has_nonnull_match = false;
	bool		has_null_match = false;

	for (int i = 0; i < cache->ntypecodes; i++)
	{
		if (strcmp(cache->typecodes[i].pg_typname, typname) != 0)
			continue;
		if (cache->typecodes[i].tsql_typname != NULL)
			has_nonnull_match = true;
		else
			has_null_match = true;
	}

	/* System types */
	if (has_nonnull_match &&
		(typ->typnamespace == PG_CATALOG_NAMESPACE ||
		 typ->typnamespace == cache->sys_nspoid) &&
		TypeIsVisible(type_oid))
	{
		for (int i = 0; i < cache->ntypecodes; i++)
		{
			const char *tsql_name = cache->typecodes[i].tsql_typname;
			TsqlTypeInfo *row;

			if (tsql_name == NULL ||
				strcmp(cache->typecodes[i].pg_typname, typname) != 0)
				continue;

			row = palloc0(sizeof(TsqlTypeInfo));
			row->user_type_id = type_oid;
			row->system_type_id = type_oid;
			row->tsql_name = pstrdup(tsql_name);
			set_helper_columns(row, tsql_name, typ->typlen, typ->typtypmod,
							   true);
			row->is_user_defined = false;
			row->is_table_type = false;
			rows = lappend(rows, row);
		}
	}

	/*
	 * User-defined types.  The left join to type_code_list keeps the type
	 * when no pair matches, or through a matching pair whose tsql_typname is
	 * NULL (at most one such pair, after DISTINCT).
	 */
	if ((!has_nonnull_match || has_null_match) &&
		hash_search(cache->db_schemas, &typ->typnamespace, HASH_FIND, NULL) != NULL)
	{
		int			ntable_rows = 0;

		if (typ->typtype == TYPTYPE_COMPOSITE && OidIsValid(typ->typrelid))
			ntable_rows = count_table_type_rows(typ->typrelid);

		if (ntable_rows > 0)
		{
			for (int i = 0; i < ntable_rows; i++)
			{
				TsqlTypeInfo *row = palloc0(sizeof(TsqlTypeInfo));

				row->user_type_id = type_oid;
				row->system_type_id = typ->typbasetype;
				row->tsql_name = NULL;
				row->max_length = -1;
				row->precision = 0;
				row->scale = 0;
				row->is_user_defined = true;
				row->is_table_type = true;
				rows = lappend(rows, row);
			}
		}
		else if (typ->typtype == TYPTYPE_DOMAIN)
		{
			TsqlTypeInfo *row = palloc0(sizeof(TsqlTypeInfo));
			const char *base_name;

			/* sys.translate_pg_type_to_tsql(t.typbasetype) */
			base_name = (*common_utility_plugin_ptr->resolve_pg_type_to_tsql) (typ->typbasetype);

			row->user_type_id = type_oid;
			row->system_type_id = typ->typbasetype;
			row->tsql_name = NULL;
			set_helper_columns(row, base_name, typ->typlen, typ->typtypmod,
							   false);
			row->is_user_defined = true;
			row->is_table_type = false;
			rows = lappend(rows, row);
		}
	}

	return rows;
}

List *
get_tsql_type_rows(TsqlTypeCache *cache, Oid type_oid)
{
	TsqlTypeCacheEntry *entry;
	bool		found;
	HeapTuple	tuple;
	MemoryContext oldcxt;
	List	   *rows = NIL;

	entry = hash_search(cache->rows, &type_oid, HASH_FIND, &found);
	if (found)
		return entry->rows;

	oldcxt = MemoryContextSwitchTo(cache->cxt);

	tuple = SearchSysCache1(TYPEOID, ObjectIdGetDatum(type_oid));
	if (HeapTupleIsValid(tuple))
	{
		rows = build_type_rows(cache, type_oid,
							   (Form_pg_type) GETSTRUCT(tuple));
		ReleaseSysCache(tuple);
	}

	entry = hash_search(cache->rows, &type_oid, HASH_ENTER, &found);
	entry->rows = rows;

	MemoryContextSwitchTo(oldcxt);
	return rows;
}

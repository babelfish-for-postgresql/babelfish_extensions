/*-------------------------------------------------------------------------
 *
 * sys_parameters.h
 *	  Declarations shared by the C implementation of sys.all_parameters
 *	  and sys.parameters (sys_parameters.c, sys_parameters_typeinfo.c).
 *
 * IDENTIFICATION
 *	  contrib/babelfishpg_tsql/src/sys_parameters.h
 *
 *-------------------------------------------------------------------------
 */
#ifndef SYS_PARAMETERS_H
#define SYS_PARAMETERS_H

#include "postgres.h"

#include "nodes/pg_list.h"

/*
 * One row of sys.types, limited to the columns sys.all_parameters reads.
 *
 * tsql_name is sys.types.name for rows of the system-type branch.  It is
 * NULL for user-defined types (is_user_defined): sys.all_parameters never
 * reads the name of those rows, and computing it needs the long-name
 * lookups of sys.types.  A *_null flag set means the column is NULL.
 */
typedef struct TsqlTypeInfo
{
	Oid			user_type_id;
	Oid			system_type_id;
	char	   *tsql_name;
	int16		max_length;
	bool		max_length_null;
	int16		precision;
	bool		precision_null;
	int16		scale;
	bool		scale_null;
	bool		is_user_defined;
	bool		is_table_type;
} TsqlTypeInfo;

/*
 * Per-call cache of sys.types rows keyed by type OID.  Create it once per
 * query; it reads the current database's schemas and the visibility of
 * types (search_path) at the time each type is first looked up, as the
 * sys.types view does when it runs.
 */
typedef struct TsqlTypeCache TsqlTypeCache;

extern TsqlTypeCache *tsql_type_cache_create(MemoryContext parent);
extern void tsql_type_cache_destroy(TsqlTypeCache *cache);

/*
 * True when nspoid is the schema_id of a row of sys.schemas (a namespace
 * named in babelfish_namespace_ext with dbid = sys.db_id()), as read when
 * the cache was created.  Always false when sys.db_id() is NULL.
 */
extern bool tsql_type_cache_is_db_schema(TsqlTypeCache *cache, Oid nspoid);

/*
 * All rows of sys.types whose user_type_id is type_oid, as a List of
 * TsqlTypeInfo pointers (NIL when there is none).  Duplicate rows that
 * sys.types returns are kept.  The list and its elements belong to the
 * cache; callers must not modify or free them.
 */
extern List *get_tsql_type_rows(TsqlTypeCache *cache, Oid type_oid);

/*
 * C ports of the PL/pgSQL helpers sys.tsql_type_max_length_helper,
 * sys.tsql_type_precision_helper and sys.tsql_type_scale_helper
 * (sql/sys_views.sql).
 *
 * Each function returns false when the PL/pgSQL helper returns NULL, and
 * true with the value in *out otherwise.  The helpers are STRICT, so a NULL
 * tsql_name, or a NULL typmod in the *_full variants, gives a NULL result.
 * Errors raised by the PL/pgSQL helpers (integer and smallint overflow,
 * the sys.tinyint domain check, "case not found") are raised with the same
 * SQLSTATE and message.
 *
 * Type name comparisons follow the PL/pgSQL code: simple "CASE v_type WHEN"
 * statements compare with the collation of the call's text argument
 * (input_collid, the function's input collation), and "v_type = ..." and
 * "v_type IN (...)" compare with sys.database_default.
 *
 * The *_full variants take every SQL argument plus the call's input
 * collation.  The short variants match the calls made by the legacy
 * sys.all_parameters view: typmod is not NULL and the input collation is
 * that of sys.sysname (the type of sys.types.name).
 */
extern bool tsql_max_length_full(const char *tsql_name, int32 typlen,
								 int32 typmod, bool typmod_isnull,
								 bool for_sys_types, bool used_typmod_array,
								 Oid input_collid, int16 *out);
extern bool tsql_precision_full(const char *tsql_name, int32 typmod,
								bool typmod_isnull, Oid input_collid,
								int16 *out);
extern bool tsql_scale_full(const char *tsql_name, int32 typmod,
							bool typmod_isnull, bool return_null_for_rest,
							Oid input_collid, int16 *out);

extern bool tsql_max_length(const char *tsql_name, int typlen, int typmod,
							bool for_sys_types, bool used_typmod_array,
							int16 *out);
extern bool tsql_precision(const char *tsql_name, int typmod, int16 *out);
extern bool tsql_scale(const char *tsql_name, int typmod,
					   bool return_null_for_rest, int16 *out);

#endif							/* SYS_PARAMETERS_H */

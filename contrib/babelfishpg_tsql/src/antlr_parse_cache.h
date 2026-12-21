/*-------------------------------------------------------------------------
 *
 * antlr_parse_cache.h
 *    ANTLR parse cache for stored routines, kept in babelfish_function_ext.
 *
 *-------------------------------------------------------------------------
 */
#ifndef ANTLR_PARSE_CACHE_H
#define ANTLR_PARSE_CACHE_H

#include "postgres.h"
#include "access/htup.h"
#include "pltsql.h"

/*
 * Structure to hold cached parse result retrieved from catalog.
 * Contains both the parse tree and datums array.
 */
typedef struct PLtsql_cached_parse_result
{
	PLtsql_stmt_block *parse_tree;  /* Deserialized ANTLR parse tree */
	int ndatums;                     /* Number of datums */
	PLtsql_datum **datums;          /* Array of datums (variables, etc.) */
} PLtsql_cached_parse_result;

extern PLtsql_cached_parse_result *pltsql_restore_antlr_parse_cache_result(HeapTuple proctup,
																	bool *out_cache_enabled,
																	bool *out_keep_row);
extern bool is_antlr_parse_cache_enabled_for_routine(HeapTuple proctup, HeapTuple bbftup);
extern void pltsql_fill_antlr_parse_cache_columns(PLtsql_function *function,
												  Datum *new_record,
												  bool *new_record_nulls, 
												  bool *new_record_replaces);
extern void pltsql_update_func_antlr_parse_cache(HeapTuple proctup, PLtsql_function *function);
extern bool lookup_type_or_collation(int cacheid, Oid oid, Oid *nspid, NameData *name);

#endif							/* ANTLR_PARSE_CACHE_H */

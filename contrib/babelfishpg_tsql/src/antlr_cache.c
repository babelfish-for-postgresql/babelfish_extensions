/*-------------------------------------------------------------------------
 *
 * antlr_cache.c
 *    ANTLR parse caches for batch T-SQL queries and stored routines.
 *
 * The batch cache keeps entries in shared memory. Each entry stores the
 * query text, serialized tree, and serialized datums in fixed-size buffers.
 * Eviction is LRU: drop the oldest 10% (min 5). The routine cache keeps the
 * tree, the datums and the settings they were parsed under in
 * babelfish_function_ext. Both use the settings bytes from guc.c.
 *
 * The file is layered:
 *   1. Shared memory hash table management: find, enter, remove, evict,
 *      and entry-level helpers. Callers hold antlr_batch_parse_cache_state->lock.
 *   2. Cache get / put / flush: take the lock and use the layer-1 helpers.
 *   3. Parse cache: restore a cached tree and datums for
 *      pltsql_compile_inline(), or run ANTLR and store the result.
 *   4. Routine parse cache: read and write the babelfish_function_ext columns.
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
#include "portability/instr_time.h"
#include "storage/ipc.h"
#include "storage/lwlock.h"
#include "storage/shmem.h"
#include "utils/builtins.h"
#include "utils/acl.h"
#include "utils/lsyscache.h"
#include "utils/memutils.h"
#include "utils/rel.h"
#include "utils/resowner.h"
#include "utils/snapmgr.h"
#include "utils/syscache.h"
#include "utils/timestamp.h"

#include "pltsql.h"
#include "guc.h"
#include "session.h"
#include "antlr_cache.h"
#include "babelfish_version.h"
#include "catalog.h"
#include "hooks.h"
#include "multidb.h"
#include "pltsql_node/pltsql_serialize.h"

/* Defined in guc.c; not in guc.h for C/C++ linkage reasons (see guc.h) */
extern bool babelfish_dump_restore;

/* Defined in iterative_exec.c; reported by EXPLAIN */
extern instr_time antlr_parse_time;

PG_FUNCTION_INFO_V1(antlr_batch_parse_cache_stats);
PG_FUNCTION_INFO_V1(flush_antlr_batch_parse_cache);
PG_FUNCTION_INFO_V1(antlr_batch_parse_cache_entries);

/*****************************************
 *    EVICTION CONSTANTS
 *****************************************/
#define ANTLR_BATCH_PARSE_CACHE_DEALLOC_PERCENT		10	/* free this % of
														 * entries at once */
#define ANTLR_BATCH_PARSE_CACHE_MIN_VICTIMS			5	/* minimum entries to
														 * evict */

/*****************************************
 *    SHARED STATE (pointers into shmem)
 *****************************************/
static AntlrBatchParseCacheSharedState *antlr_batch_parse_cache_state = NULL;
static HTAB *antlr_batch_parse_cache_hash = NULL;

/*****************************************
 *    LOOKUP RESULT (local copies, safe after lock release)
 *****************************************/
typedef struct AntlrBatchParseCacheLookupResult
{
	char	   *parse_tree;
	int			parse_tree_len;
	char	   *parse_datums;	/* NULL if none */
	int			parse_datums_len;
} AntlrBatchParseCacheLookupResult;

/*****************************************
 *    PER-BATCH CONTEXT
 *****************************************/
typedef struct AntlrBatchParseCacheCtx
{
	const char *query_text;
	AntlrBatchParseCacheKey key;
	uint64		param_sig;
	uint64		settings_sig;	/* hash of the settings bytes */
	const char *settings;		/* session settings that change the parse */
	int			settings_len;
	int16		db_id;
	int			pre_cache_nDatums;	/* datums created before ANTLR */
} AntlrBatchParseCacheCtx;


/* ----------------------------------------------------------------
 * Shared Memory Startup
 *
 * Attach to the state and hash created by babelfishpg_tds. Idempotent.
 * ----------------------------------------------------------------
 */
void
antlr_batch_parse_cache_shmem_startup(void)
{
	bool		found_state;
	HASHCTL		info;
	AntlrBatchParseCacheSharedState *state;

	if (antlr_batch_parse_cache_hash != NULL)
		return;					/* Already attached */

	/*
	 * The shared memory exists only if babelfishpg_tds created it at startup.
	 * Do not call ShmemInitStruct() otherwise: in a backend it would allocate
	 * a new, uninitialized struct that later backends would attach to.
	 */
	{
		const char *enabled = GetConfigOption(ANTLR_BATCH_PARSE_CACHE_ENABLE_GUC, true, false);

		if (enabled == NULL || strcmp(enabled, "on") != 0)
			return;
	}

	LWLockAcquire(AddinShmemInitLock, LW_EXCLUSIVE);

	state = ShmemInitStruct(ANTLR_BATCH_PARSE_CACHE_SHMEM_STATE_NAME,
							sizeof(AntlrBatchParseCacheSharedState),
							&found_state);

	/* Not created by babelfishpg_tds: leave the cache disabled */
	if (!found_state)
	{
		LWLockRelease(AddinShmemInitLock);
		ereport(LOG,
				(errmsg("batch query parse cache is disabled because its shared memory was not initialized")));
		return;
	}

	memset(&info, 0, sizeof(info));
	info.keysize = sizeof(AntlrBatchParseCacheKey);
	/* Same entry size and capacity babelfishpg_tds used to create the hash */
	info.entrysize = state->entry_size;
	antlr_batch_parse_cache_hash = ShmemInitHash(ANTLR_BATCH_PARSE_CACHE_SHMEM_HASH_NAME,
												 state->num_slots,
												 state->num_slots,
												 &info,
												 HASH_ELEM | HASH_BLOBS);
	antlr_batch_parse_cache_state = state;

	LWLockRelease(AddinShmemInitLock);
}

/* 64-bit hash of a NUL-terminated string */
static uint64
antlr_batch_parse_cache_hash_cstring(const char *str)
{
	return DatumGetUInt64(hash_any_extended((const unsigned char *) str,
											strlen(str), 0));
}

/* ----------------------------------------------------------------
 * Parameter Signature
 *
 * Parameter count, names, types, and modes change the ANTLR output (dno
 * layout, assignment casts). Types are hashed by schema-qualified name,
 * not OID. Typmod is excluded: parameters are built with typmod -1, so it
 * never reaches ANTLR.
 * ----------------------------------------------------------------
 */
static uint64
compute_antlr_batch_parse_cache_param_sig(int numargs, const Oid *argtypes,
										  const char *argmodes,
										  char **argnames)
{
	uint64		sig = (uint64) numargs;
	int			i;

	for (i = 0; i < numargs; i++)
	{
		Oid			typoid = argtypes ? argtypes[i] : InvalidOid;

		if (OidIsValid(typoid))
		{
			char	   *typname = format_type_extended(typoid, -1,
													   FORMAT_TYPE_FORCE_QUALIFY |
													   FORMAT_TYPE_ALLOW_INVALID);

			sig = hash_combine64(sig, antlr_batch_parse_cache_hash_cstring(typname));
			pfree(typname);
		}
		else
			sig = hash_combine64(sig, 0);

		sig = hash_combine64(sig, (uint64) (unsigned char) (argmodes ? argmodes[i] : 'i'));

		if (argnames && argnames[i])
			sig = hash_combine64(sig, antlr_batch_parse_cache_hash_cstring(argnames[i]));
		else
			sig = hash_combine64(sig, 0);
	}

	return sig;
}

/*
 * Cache key: hash of query text, database, parameter signature and settings
 * hash. The entry also stores each of them and the settings bytes, so a key
 * collision is a miss, not another session's tree.
 */
static AntlrBatchParseCacheKey
compute_antlr_batch_parse_cache_key(const char *query_text, int16 db_id,
									uint64 param_sig, uint64 settings_sig)
{
	uint64		hash;

	hash = DatumGetUInt64(hash_any_extended((const unsigned char *) query_text,
											strlen(query_text),
											0));
	hash = hash_combine64(hash, (uint64) db_id);
	hash = hash_combine64(hash, param_sig);
	hash = hash_combine64(hash, settings_sig);
	return (AntlrBatchParseCacheKey) hash;
}


/* ================================================================
 * Layer 1: Shared memory hash table management
 *
 * Callers hold antlr_batch_parse_cache_state->lock (shared for find and touch,
 * exclusive for enter, remove, evict, and fill). None of these raise
 * an ERROR.
 * ================================================================
 */

/* True once attached to the shared memory created by babelfishpg_tds */
static inline bool
antlr_batch_parse_cache_attached(void)
{
	return antlr_batch_parse_cache_hash != NULL && antlr_batch_parse_cache_state != NULL;
}

/* Get: the entry for a key, or NULL */
static AntlrBatchParseCacheEntry *
antlr_batch_parse_cache_hash_find(AntlrBatchParseCacheKey key)
{
	return (AntlrBatchParseCacheEntry *) hash_search(antlr_batch_parse_cache_hash, &key,
													 HASH_FIND, NULL);
}

/* Insert: a new or existing entry for a key; NULL if the table is full */
static AntlrBatchParseCacheEntry *
antlr_batch_parse_cache_hash_enter(AntlrBatchParseCacheKey key, bool *found)
{
	/* HASH_ENTER_NULL: returns NULL instead of raising ERROR */
	return (AntlrBatchParseCacheEntry *) hash_search(antlr_batch_parse_cache_hash, &key,
													 HASH_ENTER_NULL, found);
}

/* Delete: one entry */
static void
antlr_batch_parse_cache_hash_remove(AntlrBatchParseCacheKey key)
{
	hash_search(antlr_batch_parse_cache_hash, &key, HASH_REMOVE, NULL);
}

/* Delete: every entry; returns the number removed */
static int64
antlr_batch_parse_cache_hash_remove_all(void)
{
	HASH_SEQ_STATUS scan;
	AntlrBatchParseCacheEntry *entry;
	int64		removed = 0;

	hash_seq_init(&scan, antlr_batch_parse_cache_hash);
	while ((entry = (AntlrBatchParseCacheEntry *) hash_seq_search(&scan)) != NULL)
	{
		antlr_batch_parse_cache_hash_remove(entry->key);
		removed++;
	}
	return removed;
}

/* Eviction order: oldest last_used_at first */
static int
antlr_batch_parse_cache_entry_cmp(const void *a, const void *b)
{
	TimestampTz ts_a = (*(AntlrBatchParseCacheEntry **) a)->last_used_at;
	TimestampTz ts_b = (*(AntlrBatchParseCacheEntry **) b)->last_used_at;

	if (ts_a < ts_b)
		return -1;
	if (ts_a > ts_b)
		return 1;
	return 0;
}

/*
 * Delete: the least recently used 10% (min 5). entries_arr must hold
 * num_slots pointers; it is allocated by the caller before taking the lock.
 */
static void
antlr_batch_parse_cache_hash_evict_lru(AntlrBatchParseCacheEntry **entries_arr)
{
	HASH_SEQ_STATUS scan;
	AntlrBatchParseCacheEntry *scan_entry;
	long		num_entries = 0;
	long		num_to_drop;
	long		i;

	hash_seq_init(&scan, antlr_batch_parse_cache_hash);
	while ((scan_entry = (AntlrBatchParseCacheEntry *) hash_seq_search(&scan)) != NULL)
	{
		if (num_entries < antlr_batch_parse_cache_state->num_slots)
			entries_arr[num_entries++] = scan_entry;
	}

	qsort(entries_arr, num_entries, sizeof(AntlrBatchParseCacheEntry *),
		  antlr_batch_parse_cache_entry_cmp);

	num_to_drop = Max(ANTLR_BATCH_PARSE_CACHE_MIN_VICTIMS, num_entries * ANTLR_BATCH_PARSE_CACHE_DEALLOC_PERCENT / 100);
	num_to_drop = Min(num_to_drop, num_entries);

	for (i = 0; i < num_to_drop; i++)
	{
		antlr_batch_parse_cache_hash_remove(entries_arr[i]->key);
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_evictions, 1);
	}
}

/* Parts of the entry's data area: text, tree, datums, then settings */
static inline char *
antlr_batch_parse_cache_entry_text(AntlrBatchParseCacheEntry *entry)
{
	return entry->data;
}

static inline char *
antlr_batch_parse_cache_entry_tree(AntlrBatchParseCacheEntry *entry)
{
	return entry->data + entry->query_text_len + 1;
}

static inline char *
antlr_batch_parse_cache_entry_datums(AntlrBatchParseCacheEntry *entry)
{
	return antlr_batch_parse_cache_entry_tree(entry) + entry->parse_tree_len + 1;
}

static inline char *
antlr_batch_parse_cache_entry_settings(AntlrBatchParseCacheEntry *entry)
{
	return antlr_batch_parse_cache_entry_datums(entry) + entry->parse_datums_len + 1;
}

/* True if the entry holds this query text, database, parameters and settings */
static bool
antlr_batch_parse_cache_entry_matches(AntlrBatchParseCacheEntry *entry,
									  const AntlrBatchParseCacheCtx *ctx, int query_len)
{
	return entry->query_text_len == query_len &&
		strncmp(antlr_batch_parse_cache_entry_text(entry), ctx->query_text, query_len) == 0 &&
		entry->param_sig == ctx->param_sig &&
		entry->settings_sig == ctx->settings_sig &&
		entry->db_id == ctx->db_id &&
		entry->settings_len == ctx->settings_len &&
		memcmp(antlr_batch_parse_cache_entry_settings(entry), ctx->settings,
			   ctx->settings_len) == 0;
}

/* Update: mark the entry as just used. Safe under a shared lock. */
static void
antlr_batch_parse_cache_entry_touch(AntlrBatchParseCacheEntry *entry, TimestampTz now)
{
	SpinLockAcquire(&entry->mutex);
	entry->last_used_at = now;
	SpinLockRelease(&entry->mutex);
}

/* Update: copy the data into the entry. Needs the exclusive lock. */
static void
antlr_batch_parse_cache_entry_fill(AntlrBatchParseCacheEntry *entry, bool found,
								   const char *query_text, int query_len,
								   const char *tree_str, int tree_len,
								   const char *datums_str, int datums_len,
								   const AntlrBatchParseCacheCtx *ctx)
{
	char	   *dst;

	/* Lengths first: the part accessors use them as offsets */
	entry->query_text_len = query_len;
	entry->parse_tree_len = tree_len;
	entry->parse_datums_len = datums_len;
	entry->settings_len = ctx->settings_len;

	dst = antlr_batch_parse_cache_entry_text(entry);
	memcpy(dst, query_text, query_len);
	dst[query_len] = '\0';

	dst = antlr_batch_parse_cache_entry_tree(entry);
	memcpy(dst, tree_str, tree_len);
	dst[tree_len] = '\0';

	dst = antlr_batch_parse_cache_entry_datums(entry);
	if (datums_len > 0)
		memcpy(dst, datums_str, datums_len);
	dst[datums_len] = '\0';

	memcpy(antlr_batch_parse_cache_entry_settings(entry), ctx->settings,
		   ctx->settings_len);

	strlcpy(entry->bbf_version, BABELFISH_VERSION_STR, sizeof(entry->bbf_version));
	entry->param_sig = ctx->param_sig;
	entry->settings_sig = ctx->settings_sig;
	entry->db_id = ctx->db_id;
	entry->pre_cache_nDatums = ctx->pre_cache_nDatums;
	entry->last_used_at = GetCurrentTimestamp();

	if (!found)
	{
		entry->created_at = entry->last_used_at;
		SpinLockInit(&entry->mutex);
	}
}

/* palloc'd copy of the entry's tree and datums */
static AntlrBatchParseCacheLookupResult *
antlr_batch_parse_cache_entry_copy(AntlrBatchParseCacheEntry *entry)
{
	AntlrBatchParseCacheLookupResult *result;

	result = (AntlrBatchParseCacheLookupResult *) palloc(sizeof(AntlrBatchParseCacheLookupResult));

	result->parse_tree_len = entry->parse_tree_len;
	result->parse_tree = palloc(entry->parse_tree_len + 1);
	memcpy(result->parse_tree, antlr_batch_parse_cache_entry_tree(entry), entry->parse_tree_len);
	result->parse_tree[entry->parse_tree_len] = '\0';

	result->parse_datums_len = entry->parse_datums_len;
	result->parse_datums = NULL;
	if (entry->parse_datums_len > 0)
	{
		result->parse_datums = palloc(entry->parse_datums_len + 1);
		memcpy(result->parse_datums, antlr_batch_parse_cache_entry_datums(entry),
			   entry->parse_datums_len);
		result->parse_datums[entry->parse_datums_len] = '\0';
	}

	return result;
}

static void
antlr_batch_parse_cache_free_result(AntlrBatchParseCacheLookupResult *result)
{
	if (result->parse_tree)
		pfree(result->parse_tree);
	if (result->parse_datums)
		pfree(result->parse_datums);
	pfree(result);
}

/*
 * True if text, tree and datums together fit a slot and the min/max size
 * GUCs. The settings bytes are stored too, but do not count towards the GUCs.
 */
static bool
antlr_batch_parse_cache_entry_size_ok(int query_len, int tree_len, int datums_len,
									  int settings_len)
{
	int64		total_data_len = (int64) query_len + tree_len + datums_len;
	int64		min_bytes = (int64) pltsql_antlr_batch_parse_cache_min_entry_size * 1024;
	int64		max_bytes = (int64) pltsql_antlr_batch_parse_cache_max_entry_size * 1024;

	/* One NUL terminator per text part */
	if (total_data_len + 3 + settings_len > antlr_batch_parse_cache_state->data_capacity)
	{
		elog(DEBUG1, "antlr_batch_parse_cache: entry does not fit in a slot (query=%d tree=%d datums=%d settings=%d, slot capacity %d bytes), skipping",
			 query_len, tree_len, datums_len, settings_len,
			 antlr_batch_parse_cache_state->data_capacity);
		return false;
	}

	if (total_data_len < min_bytes)
	{
		elog(DEBUG1, "antlr_batch_parse_cache: entry too small (" INT64_FORMAT " bytes, min " INT64_FORMAT " bytes), skipping",
			 total_data_len, min_bytes);
		return false;
	}

	if (max_bytes > 0 && total_data_len > max_bytes)
	{
		elog(DEBUG1, "antlr_batch_parse_cache: entry too large (" INT64_FORMAT " bytes, max " INT64_FORMAT " bytes), skipping",
			 total_data_len, max_bytes);
		return false;
	}

	return true;
}


/* ================================================================
 * Layer 2: Cache get / put / flush
 * ================================================================
 */

/*
 * Get: palloc'd copies of the entry, made under the shared lock, or NULL
 * on miss. Any mismatch in text, database, signatures, datum count, or
 * version is a miss and is counted here. A found entry is not counted as a
 * hit yet; read() counts it after the restore. Caller frees the result.
 */
static AntlrBatchParseCacheLookupResult *
antlr_batch_parse_cache_get(const AntlrBatchParseCacheCtx *ctx)
{
	AntlrBatchParseCacheEntry *entry;
	AntlrBatchParseCacheLookupResult *result;
	TimestampTz now;

	if (!antlr_batch_parse_cache_attached())
		return NULL;

	LWLockAcquire(antlr_batch_parse_cache_state->lock, LW_SHARED);

	entry = antlr_batch_parse_cache_hash_find(ctx->key);

	if (entry == NULL ||
		!antlr_batch_parse_cache_entry_matches(entry, ctx,
											   (int) strlen(ctx->query_text)) ||
		entry->pre_cache_nDatums != ctx->pre_cache_nDatums ||
		strcmp(entry->bbf_version, BABELFISH_VERSION_STR) != 0 ||
		entry->parse_tree_len <= 0)
	{
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_misses, 1);
		LWLockRelease(antlr_batch_parse_cache_state->lock);
		return NULL;
	}

	/* Copy under the lock so a concurrent eviction cannot overwrite it */
	result = antlr_batch_parse_cache_entry_copy(entry);

	/* Read the clock outside the spinlock */
	now = GetCurrentTimestamp();
	antlr_batch_parse_cache_entry_touch(entry, now);

	/* The hit is counted by the caller once the restore succeeds */
	LWLockRelease(antlr_batch_parse_cache_state->lock);

	return result;
}

/*
 * Put: insert or update the entry, evicting first if the cache is full.
 * Returns false if the entry was skipped.
 */
static bool
antlr_batch_parse_cache_put(const AntlrBatchParseCacheCtx *ctx, const char *tree_str,
							const char *datums_str)
{
	AntlrBatchParseCacheEntry *entry;
	AntlrBatchParseCacheEntry **entries_arr;
	bool		found;
	int			query_len;
	int			tree_len;
	int			datums_len;

	if (!antlr_batch_parse_cache_attached())
		return false;

	query_len = strlen(ctx->query_text);
	tree_len = strlen(tree_str);
	datums_len = datums_str ? strlen(datums_str) : 0;

	if (!antlr_batch_parse_cache_entry_size_ok(query_len, tree_len, datums_len,
											   ctx->settings_len))
		return false;

	/* Allocate before locking to keep the exclusive section short */
	entries_arr = (AntlrBatchParseCacheEntry **)
		palloc(sizeof(AntlrBatchParseCacheEntry *) * antlr_batch_parse_cache_state->num_slots);

	LWLockAcquire(antlr_batch_parse_cache_state->lock, LW_EXCLUSIVE);

	entry = antlr_batch_parse_cache_hash_find(ctx->key);
	found = (entry != NULL);

	/* Key already used by different text, database or signature */
	if (found &&
		!antlr_batch_parse_cache_entry_matches(entry, ctx, query_len))
	{
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_errors, 1);
		LWLockRelease(antlr_batch_parse_cache_state->lock);
		pfree(entries_arr);
		ereport(LOG,
				(errmsg("Hash collision in batch query parse cache"),
				 errdetail("Cache Key: %lu",
						   (unsigned long) ctx->key)));
		return false;
	}

	if (!found)
	{
		/* Full: all slots reserved at server start are in use */
		if (hash_get_num_entries(antlr_batch_parse_cache_hash) >=
			antlr_batch_parse_cache_state->num_slots)
			antlr_batch_parse_cache_hash_evict_lru(entries_arr);

		entry = antlr_batch_parse_cache_hash_enter(ctx->key, &found);
		if (entry == NULL)
		{
			pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_errors, 1);
			LWLockRelease(antlr_batch_parse_cache_state->lock);
			pfree(entries_arr);
			return false;
		}
	}

	antlr_batch_parse_cache_entry_fill(entry, found,
									   ctx->query_text, query_len,
									   tree_str, tree_len,
									   datums_str, datums_len, ctx);

	pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_writes, 1);

	LWLockRelease(antlr_batch_parse_cache_state->lock);
	pfree(entries_arr);
	return true;
}

/* Flush: remove every entry and reset the stats */
static int64
antlr_batch_parse_cache_flush(void)
{
	int64		flushed;

	if (!antlr_batch_parse_cache_attached())
		return 0;

	LWLockAcquire(antlr_batch_parse_cache_state->lock, LW_EXCLUSIVE);

	flushed = antlr_batch_parse_cache_hash_remove_all();

	pg_atomic_write_u64(&antlr_batch_parse_cache_state->stat_hits, 0);
	pg_atomic_write_u64(&antlr_batch_parse_cache_state->stat_misses, 0);
	pg_atomic_write_u64(&antlr_batch_parse_cache_state->stat_writes, 0);
	pg_atomic_write_u64(&antlr_batch_parse_cache_state->stat_evictions, 0);
	pg_atomic_write_u64(&antlr_batch_parse_cache_state->stat_errors, 0);

	LWLockRelease(antlr_batch_parse_cache_state->lock);

	return flushed;
}


/* ================================================================
 * Layer 3: Parse cache for pltsql_compile_inline()
 * ================================================================
 */

/*
 * antlr_batch_parse_cache_type_is_cacheable - true if the variable's type and collation
 * are built-in. A user-defined type or collation referenced by an unqualified
 * name could resolve to a different OID in another session, so a batch that
 * declares one must not be cached (the resolved OID is baked into the datum).
 */
static bool
antlr_batch_parse_cache_type_is_cacheable(PLtsql_type *dtype)
{
	Oid			nsp;

	if (dtype == NULL)
		return false;

	if (!lookup_type_or_collation(TYPEOID, dtype->typoid, &nsp, NULL) ||
		!is_namespace_sys_or_pg_catalog(nsp))
		return false;

	/* InvalidOid collation = none/default, which is safe */
	if (OidIsValid(dtype->collation) &&
		(!lookup_type_or_collation(COLLOID, dtype->collation, &nsp, NULL) ||
		 !is_namespace_sys_or_pg_catalog(nsp)))
		return false;

	return true;
}

/* True if a datum created by ANTLR can be shared with other sessions */
static bool
antlr_batch_parse_cache_datum_is_cacheable(PLtsql_datum *d)
{
	/* A NULL slot would shift dnos on restore */
	if (d == NULL)
		return false;

	switch (d->dtype)
	{
		case PLTSQL_DTYPE_VAR:
			return antlr_batch_parse_cache_type_is_cacheable(((PLtsql_var *) d)->datatype);

		case PLTSQL_DTYPE_ROW:

			/*
			 * A row (e.g. a SELECT-assignment target) carries no type OID of
			 * its own; it references its member datums by number, and those
			 * members are checked on their own.
			 */
			return true;

		default:

			/*
			 * Record or table variable may carry a user-defined composite or
			 * table-type OID; be conservative and do not cache.
			 */
			return false;
	}
}

/* Deserialize the cached tree; NULL on failure */
static PLtsql_stmt_block *
antlr_batch_parse_cache_restore_tree(const char *tree_str)
{
	PLtsql_stmt_block *tree = NULL;

	PG_TRY();
	{
		tree = (PLtsql_stmt_block *) pltsql_stringToNode(tree_str);
	}
	PG_CATCH();
	{
		FlushErrorState();
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_errors, 1);
		tree = NULL;
		elog(DEBUG1, "pltsql_antlr_batch_parse_cache: deserialization failed, falling through to ANTLR");
	}
	PG_END_TRY();

	return tree;
}

/*
 * Deserialize the cached datums and add them. The tree refers to datums by
 * dno, so every dno is checked before any is added. Returns false (and adds
 * nothing) on failure.
 */
static bool
antlr_batch_parse_cache_restore_datums(const char *datums_str)
{
	List	   *datum_list = NIL;
	ListCell   *lc;
	int			expected_dno = pltsql_nDatums;

	PG_TRY();
	{
		datum_list = (List *) pltsql_stringToNode(datums_str);
	}
	PG_CATCH();
	{
		FlushErrorState();
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_errors, 1);
		datum_list = NIL;
	}
	PG_END_TRY();

	if (datum_list == NIL)
	{
		elog(DEBUG1, "pltsql_antlr_batch_parse_cache: datum deserialization failed, falling through to ANTLR");
		return false;
	}

	foreach(lc, datum_list)
	{
		PLtsql_datum *d = (PLtsql_datum *) lfirst(lc);

		if (d == NULL || d->dno != expected_dno++)
		{
			list_free(datum_list);
			elog(DEBUG1, "pltsql_antlr_batch_parse_cache: cached datum numbering mismatch, falling through to ANTLR");
			return false;
		}
	}

	foreach(lc, datum_list)
		pltsql_adddatum((PLtsql_datum *) lfirst(lc));

	list_free(datum_list);
	return true;
}

/*
 * Validation mode (debug): re-parse and compare trees and datums. Rewind
 * the datum count so the fresh parse numbers datums the same way, then
 * restore the cached state.
 */
static void
antlr_batch_parse_cache_validate_hit(const AntlrBatchParseCacheCtx *ctx, const char *proc_source,
									 PLtsql_stmt_block *cached_tree)
{
	int			pre = ctx->pre_cache_nDatums;
	int			n_cached = pltsql_nDatums - pre;
	PLtsql_datum **saved = NULL;
	int			si;
	MemoryContext oldcxt = CurrentMemoryContext;
	ResourceOwner oldowner = CurrentResourceOwner;

	if (n_cached > 0)
	{
		saved = (PLtsql_datum **) palloc(sizeof(PLtsql_datum *) * n_cached);
		memcpy(saved, &pltsql_Datums[pre], sizeof(PLtsql_datum *) * n_cached);
	}
	pltsql_nDatums = pre;

	/*
	 * The fresh parse does catalog lookups, so run it in a subtransaction: on
	 * error, the rollback releases its locks and catalog references and the
	 * query continues with the cached tree.
	 */
	BeginInternalSubTransaction(NULL);
	MemoryContextSwitchTo(oldcxt);

	PG_TRY();
	{
		ANTLR_result fresh_result = antlr_parser_cpp(proc_source);

		if (fresh_result.success)
		{
			char	   *cached_str = pltsql_nodeToString(cached_tree);
			char	   *fresh_str = pltsql_nodeToString(pltsql_parse_result);
			bool		match = (strcmp(cached_str, fresh_str) == 0) &&
				(pltsql_nDatums - pre == n_cached);

			for (si = 0; match && si < n_cached; si++)
			{
				char	   *c = pltsql_nodeToString(saved[si]);
				char	   *f = pltsql_nodeToString(pltsql_Datums[pre + si]);

				match = (strcmp(c, f) == 0);
				pfree(c);
				pfree(f);
			}

			if (match)
				elog(LOG, "antlr_batch_parse_cache[VALIDATE]: PASS key=%lu",
					 (unsigned long) ctx->key);
			else
				elog(WARNING, "antlr_batch_parse_cache[VALIDATE]: FAIL key=%lu - cached tree differs from fresh ANTLR parse",
					 (unsigned long) ctx->key);

			pfree(cached_str);
			pfree(fresh_str);
		}
		else
			elog(WARNING, "antlr_batch_parse_cache[VALIDATE]: fresh ANTLR parse failed, cannot validate");

		ReleaseCurrentSubTransaction();
	}
	PG_CATCH();
	{
		MemoryContextSwitchTo(oldcxt);
		FlushErrorState();
		RollbackAndReleaseCurrentSubTransaction();
		elog(WARNING, "antlr_batch_parse_cache[VALIDATE]: error during validation, continuing with cached tree");
	}
	PG_END_TRY();
	MemoryContextSwitchTo(oldcxt);
	CurrentResourceOwner = oldowner;

	/* Put the cached tree and datums back */
	pltsql_parse_result = cached_tree;
	pltsql_nDatums = pre;
	for (si = 0; si < n_cached; si++)
		pltsql_adddatum(saved[si]);
	if (saved)
		pfree(saved);
}

/*
 * Cache read: on a hit, install the cached tree and datums and return true.
 * On a miss or any restore failure, return false with no state changed.
 * A hit is counted only when the restore succeeds; a found entry that cannot
 * be restored is counted as a miss, since the caller does a full ANTLR parse.
 */
static bool
antlr_batch_parse_cache_read(const AntlrBatchParseCacheCtx *ctx, const char *proc_source)
{
	AntlrBatchParseCacheLookupResult *cached;
	PLtsql_stmt_block *tree;
	instr_time	deser_start,
				deser_end;

	cached = antlr_batch_parse_cache_get(ctx);
	if (cached == NULL)
		return false;

	INSTR_TIME_SET_CURRENT(deser_start);

	tree = antlr_batch_parse_cache_restore_tree(cached->parse_tree);

	if (tree != NULL && cached->parse_datums != NULL &&
		!antlr_batch_parse_cache_restore_datums(cached->parse_datums))
		tree = NULL;

	antlr_batch_parse_cache_free_result(cached);

	/*
	 * Entry found but not usable: the caller falls back to a full ANTLR
	 * parse, so count a miss (restore errors are also counted as errors).
	 */
	if (tree == NULL)
	{
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_misses, 1);
		return false;
	}

	pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_hits, 1);
	pltsql_parse_result = tree;

	/* Record deserialization time for EXPLAIN reporting */
	INSTR_TIME_SET_CURRENT(deser_end);
	INSTR_TIME_SUBTRACT(deser_end, deser_start);
	antlr_parse_time = deser_end;

	elog(DEBUG1, "antlr_batch_parse_cache[HIT]: key=%lu (deser_time=%.3f ms)",
		 (unsigned long) ctx->key,
		 1000.0 * INSTR_TIME_GET_DOUBLE(deser_end));

	if (pltsql_validate_antlr_batch_parse_cache)
		antlr_batch_parse_cache_validate_hit(ctx, proc_source, tree);

	return true;
}

/*
 * Serialize the datums ANTLR created (dno >= pre_cache_nDatums). Sets
 * *cacheable to false if any of them must not be shared. Returns NULL if
 * there are none.
 */
static char *
antlr_batch_parse_cache_serialize_datums(int pre_cache_nDatums, bool *cacheable)
{
	List	   *datum_list = NIL;
	char	   *datums_str = NULL;
	int			di;

	*cacheable = true;

	for (di = pre_cache_nDatums; di < pltsql_nDatums; di++)
	{
		PLtsql_datum *d = pltsql_Datums[di];

		if (!antlr_batch_parse_cache_datum_is_cacheable(d))
		{
			*cacheable = false;
			break;
		}
		datum_list = lappend(datum_list, d);
	}

	if (*cacheable && datum_list != NIL)
		datums_str = pltsql_nodeToString(datum_list);
	list_free(datum_list);

	return datums_str;
}

/*
 * Cache write: store the result of a successful fresh ANTLR parse. Runs in
 * a subtransaction so that any error (catalog lookup, shared hash insert
 * under the LWLock) is rolled back, which releases the lock and catalog
 * references, and the query continues without caching.
 */
static void
antlr_batch_parse_cache_write(const AntlrBatchParseCacheCtx *ctx)
{
	MemoryContext oldcxt = CurrentMemoryContext;
	ResourceOwner oldowner = CurrentResourceOwner;

	BeginInternalSubTransaction(NULL);
	MemoryContextSwitchTo(oldcxt);

	PG_TRY();
	{
		char	   *tree_str = NULL;
		char	   *datums_str;
		bool		cacheable;

		datums_str = antlr_batch_parse_cache_serialize_datums(ctx->pre_cache_nDatums,
															  &cacheable);
		if (cacheable)
		{
			tree_str = pltsql_nodeToString(pltsql_parse_result);
			antlr_batch_parse_cache_put(ctx, tree_str, datums_str);
			elog(DEBUG1, "antlr_batch_parse_cache[WRITE]: key=%lu",
				 (unsigned long) ctx->key);
		}

		if (tree_str)
			pfree(tree_str);
		if (datums_str)
			pfree(datums_str);

		ReleaseCurrentSubTransaction();
	}
	PG_CATCH();
	{
		MemoryContextSwitchTo(oldcxt);
		FlushErrorState();
		RollbackAndReleaseCurrentSubTransaction();
		pg_atomic_add_fetch_u64(&antlr_batch_parse_cache_state->stat_errors, 1);
		elog(DEBUG1, "antlr_batch_parse_cache[FAIL]: write failed, continuing normally");
	}
	PG_END_TRY();
	MemoryContextSwitchTo(oldcxt);
	CurrentResourceOwner = oldowner;
}

/* Normal ANTLR parse; returns 0 on success, 1 on invalid input */
static int
antlr_batch_parse_cache_antlr_parse(const char *proc_source)
{
	ANTLR_result result = antlr_parser_cpp(proc_source);

	if (result.success)
		return 0;

	report_antlr_error(result);
	return 1;					/* invalid input */
}

/*
 * antlr_batch_parse_cache_enabled - true if this inline batch should go through the
 * cache: feature on, TDS connection, not dump/restore, PARSEONLY off, and an
 * sp_prepexec batch (CACHE_PLAN). PARSEONLY is not a GUC, so the settings
 * signature cannot see it; its parse result is an empty block.
 */
bool
antlr_batch_parse_cache_enabled(InlineCodeBlockArgs *args)
{
	return antlr_batch_parse_cache_attached() &&
		IS_TDS_CONN() &&
		!babelfish_dump_restore &&
		!pltsql_parseonly_enabled() &&
		args != NULL &&
		OPTION_ENABLED(args, CACHE_PLAN);
}

/*
 * Append to buf the settings a batch entry stores, and return their hash. A
 * batch is parsed with extra checks when check_function_bodies is on, so that
 * flag goes first. A stored routine is always compiled without those checks,
 * which is why the routine cache leaves it out.
 */
uint64
antlr_batch_parse_cache_settings(StringInfo buf)
{
	appendStringInfoChar(buf, (char) pltsql_check_syntax);
	return pltsql_antlr_parse_settings_image(buf);
}

/*
 * antlr_batch_parse_cache_get_or_parse - parse proc_source using the cache.
 *
 * On a hit, pltsql_parse_result and the datums come from the cache. On a
 * miss, run ANTLR and store the result. Returns the parse return code
 * (0 on success). Call only when antlr_batch_parse_cache_enabled(args) is true.
 */
int
antlr_batch_parse_cache_get_or_parse(const char *proc_source, InlineCodeBlockArgs *args)
{
	AntlrBatchParseCacheCtx ctx;
	StringInfoData settings;
	int			parse_rc;

	ctx.query_text = proc_source;
	ctx.pre_cache_nDatums = pltsql_nDatums;
	/* Parameter count, type names, modes and names */
	ctx.param_sig = compute_antlr_batch_parse_cache_param_sig(args->numargs,
															  args->argtypes,
															  args->argmodes,
															  args->argnames);
	initStringInfo(&settings);
	ctx.settings_sig = antlr_batch_parse_cache_settings(&settings);
	if (pltsql_antlr_batch_parse_cache_fixed_settings_sig)
		ctx.settings_sig = 0;
	ctx.settings = settings.data;
	ctx.settings_len = settings.len;
	ctx.db_id = get_cur_db_id();
	ctx.key = compute_antlr_batch_parse_cache_key(proc_source, ctx.db_id,
												  ctx.param_sig, ctx.settings_sig);

	if (antlr_batch_parse_cache_read(&ctx, proc_source))
	{
		pfree(settings.data);
		return 0;
	}

	parse_rc = antlr_batch_parse_cache_antlr_parse(proc_source);

	/*
	 * A batch that turns PARSEONLY on is parsed to an empty block, and a hit
	 * would not turn it on, so do not store it.
	 */
	if (parse_rc == 0 && !pltsql_parseonly_enabled())
		antlr_batch_parse_cache_write(&ctx);

	pfree(settings.data);
	return parse_rc;
}


/* ----------------------------------------------------------------
 * SQL-callable Functions
 * ----------------------------------------------------------------
 */

Datum
antlr_batch_parse_cache_stats(PG_FUNCTION_ARGS)
{
	TupleDesc	tupdesc;
	Datum		values[6];
	bool		nulls[6] = {false};
	HeapTuple	tuple;

	/* Only sysadmin can access cache functions */
	if (!has_privs_of_role(GetSessionUserId(), get_sysadmin_oid()))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Only sysadmin can access batch query parse cache functions.")));

	if (get_call_result_type(fcinfo, NULL, &tupdesc) != TYPEFUNC_COMPOSITE)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("function returning record called in context "
						"that cannot accept type record")));

	tupdesc = BlessTupleDesc(tupdesc);

	if (antlr_batch_parse_cache_attached())
	{
		values[0] = Int64GetDatum((int64) pg_atomic_read_u64(&antlr_batch_parse_cache_state->stat_hits));
		values[1] = Int64GetDatum((int64) pg_atomic_read_u64(&antlr_batch_parse_cache_state->stat_misses));
		values[2] = Int64GetDatum((int64) pg_atomic_read_u64(&antlr_batch_parse_cache_state->stat_writes));
		values[3] = Int64GetDatum((int64) pg_atomic_read_u64(&antlr_batch_parse_cache_state->stat_evictions));
		values[4] = Int64GetDatum((int64) pg_atomic_read_u64(&antlr_batch_parse_cache_state->stat_errors));
		values[5] = Int64GetDatum(hash_get_num_entries(antlr_batch_parse_cache_hash));
	}
	else
	{
		/* Shared memory not initialized */
		memset(values, 0, sizeof(values));
	}

	tuple = heap_form_tuple(tupdesc, values, nulls);
	PG_RETURN_DATUM(HeapTupleGetDatum(tuple));
}

Datum
flush_antlr_batch_parse_cache(PG_FUNCTION_ARGS)
{
	int64		flushed;

	/* Only sysadmin can access cache functions */
	if (!has_privs_of_role(GetSessionUserId(), get_sysadmin_oid()))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Only sysadmin can access batch query parse cache functions.")));

	flushed = antlr_batch_parse_cache_flush();
	PG_RETURN_BOOL(flushed > 0);
}

/* Return one row per cache entry */
Datum
antlr_batch_parse_cache_entries(PG_FUNCTION_ARGS)
{
	ReturnSetInfo *rsinfo = (ReturnSetInfo *) fcinfo->resultinfo;
	TupleDesc	tupdesc;
	Tuplestorestate *tupstore;
	MemoryContext per_query_ctx;
	MemoryContext oldcontext;
	HASH_SEQ_STATUS scan;
	AntlrBatchParseCacheEntry *entry;

	/* Only sysadmin can access cache functions */
	if (!has_privs_of_role(GetSessionUserId(), get_sysadmin_oid()))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Only sysadmin can access batch query parse cache functions.")));

#define ANTLR_BATCH_PARSE_CACHE_ENTRIES_COLS 7

	/* Check to see if caller supports us returning a tuplestore */
	if (rsinfo == NULL || !IsA(rsinfo, ReturnSetInfo))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("set-valued function called in context that cannot accept a set")));
	if (!(rsinfo->allowedModes & SFRM_Materialize))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("materialize mode required, but it is not allowed in this context")));

	/* Build tupdesc for result tuples */
	if (get_call_result_type(fcinfo, NULL, &tupdesc) != TYPEFUNC_COMPOSITE)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("return type must be a row type")));

	per_query_ctx = rsinfo->econtext->ecxt_per_query_memory;
	oldcontext = MemoryContextSwitchTo(per_query_ctx);

	tupstore = tuplestore_begin_heap(true, false, work_mem);
	rsinfo->returnMode = SFRM_Materialize;
	rsinfo->setResult = tupstore;
	rsinfo->setDesc = tupdesc;

	MemoryContextSwitchTo(oldcontext);

	/* If shared memory not initialized, return empty set */
	if (!antlr_batch_parse_cache_attached())
		return (Datum) 0;

	LWLockAcquire(antlr_batch_parse_cache_state->lock, LW_SHARED);

	hash_seq_init(&scan, antlr_batch_parse_cache_hash);
	while ((entry = (AntlrBatchParseCacheEntry *) hash_seq_search(&scan)) != NULL)
	{
		Datum		values[ANTLR_BATCH_PARSE_CACHE_ENTRIES_COLS];
		bool		nulls[ANTLR_BATCH_PARSE_CACHE_ENTRIES_COLS];

		memset(nulls, 0, sizeof(nulls));

		values[0] = UInt64GetDatum(entry->key);
		values[1] = TimestampTzGetDatum(entry->created_at);
		values[2] = TimestampTzGetDatum(entry->last_used_at);
		values[3] = Int32GetDatum(entry->query_text_len);
		values[4] = Int32GetDatum(entry->parse_tree_len);
		values[5] = Int32GetDatum(entry->parse_datums_len);
		values[6] = CStringGetTextDatum(entry->bbf_version);

		tuplestore_putvalues(tupstore, tupdesc, values, nulls);
	}

	LWLockRelease(antlr_batch_parse_cache_state->lock);

	return (Datum) 0;
}


/* ----------------------------------------------------------------
 * Routine parse cache
 * ----------------------------------------------------------------
 */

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
 * True if proctup is still the routine's latest pg_proc row. Call it after
 * reading the babelfish_function_ext row, so both see the same catalog state.
 */
static bool
routine_tuple_is_current(HeapTuple proctup)
{
	HeapTuple	cur;
	bool		same;

	cur = SearchSysCache1(PROCOID,
						  ObjectIdGetDatum(((Form_pg_proc) GETSTRUCT(proctup))->oid));
	if (!HeapTupleIsValid(cur))
		return false;
	same = HeapTupleHeaderGetRawXmin(cur->t_data) == HeapTupleHeaderGetRawXmin(proctup->t_data) &&
		ItemPointerEquals(&cur->t_self, &proctup->t_self);
	ReleaseSysCache(cur);

	return same;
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

	/*
	 * An ALTER that committed while this session parsed has stored the new
	 * body's row; a tree of the old body written over it would be served to
	 * every new session.
	 */
	if (!routine_tuple_is_current(proctup))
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
	 * An ALTER that committed after this compile read the routine stores a
	 * tree for the new body, which does not fit the old one being compiled.
	 * The row is right for the new body, so keep it.
	 */
	if (!routine_tuple_is_current(proctup))
	{
		*out_keep_row = true;
		goto cleanup;
	}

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

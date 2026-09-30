/*-------------------------------------------------------------------------
 *
 * applock.h
 *   Shared definitions for Babelfish application-lock shared memory.
 *
 * The global applock hash is defined here, rather than privately in
 * applock.c, because it is shared between two extensions: the preloaded
 * babelfishpg_tds creates the hash at shmem startup, and babelfishpg_tsql
 * (not preloaded) attaches to it on first use.  Both must agree on the hash
 * name, element count, and entry type for the reservation and the attach to
 * describe the same shared-memory area.
 *
 *-------------------------------------------------------------------------
 */
#ifndef BABELFISH_APPLOCK_H
#define BABELFISH_APPLOCK_H

#include "lib/ilist.h"

/* Hash name and size; must match on the babelfishpg_tds reserve and the
 * babelfishpg_tsql attach. */
#define APPLOCK_HASH_NAME	"BabelfishApplock"
#define APPLOCK_HASH_NELEMS 32

/*
 * Rendezvous-variable name used to hand the applock hash handle (HTAB *) from
 * the preloaded babelfishpg_tds (which creates it at startup) to
 * babelfishpg_tsql (which uses it).  Both must use the same string.
 */
#define APPLOCK_HASH_RENDEZVOUS "ApplockHashTable"

/* Max length of applock resource name string (including the ending '\0') */
#define APPLOCK_MAX_RESOURCE_LENGTH 256

/* Max length of other relevant applock argument strings (including the ending '\0') */
#define APPLOCK_MAX_LOCKMODE_LENGTH 33
#define APPLOCK_MAX_LOCKOWNER_LENGTH 33
#define APPLOCK_MAX_LOCKTIMEOUT_LENGTH 33
#define APPLOCK_MAX_DBPRINCIPAL_LENGTH 33

/*
 * Entry type of both the local and global applock hashes.  The size of this
 * struct determines the shared-memory reservation that babelfishpg_tds makes
 * at startup, so it must be visible to both extensions.
 */
typedef struct applockcacheent
{
	int64		key;			/* (hashed) key integer of the lock */
	char		resource[APPLOCK_MAX_RESOURCE_LENGTH + 1];	/* Resource name string
															 * of the lock */
	uint32_t	refcount;		/* Currently how many times this lock is being
								 * held. Note the count may be different
								 * locally/globally. */
	slist_head	mode_head;		/* lock mode list, keeping track of all lock
								 * modes currently being held with this lock
								 * resource . Only used in local cache. */
	bool		is_session;		/* If it's session lock or transaction lock */
} AppLockCacheEnt;

#endif							/* BABELFISH_APPLOCK_H */

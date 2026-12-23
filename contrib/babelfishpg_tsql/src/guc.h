#ifndef PLTSQL_GUC_H
#define PLTSQL_GUC_H

typedef enum MigrationMode
{
	SINGLE_DB, MULTI_DB
} MigrationMode;
typedef enum EscapeHatchOption
{
	EH_STRICT, EH_IGNORE, EH_NULL
}			EscapeHatchOption;

typedef enum IsolationOptions
{
	ISOLATION_OFF, PG_ISOLATION
} IsolationOptions;

extern bool pltsql_fmtonly;
extern bool pltsql_enable_create_alter_view_from_pg;
extern bool	pltsql_enable_alter_owner_from_pg;
extern bool	pltsql_enable_rename_from_pg;
extern bool pltsql_enable_antlr_parse_cache;
extern bool pltsql_validate_antlr_parse_cache;

/* Session-level routine antlr parse cache statistics */
extern int pltsql_antlr_parse_cache_stat_hits;
extern int pltsql_antlr_parse_cache_stat_misses;
extern int pltsql_antlr_parse_cache_stat_writes;
extern int pltsql_antlr_parse_cache_stat_evictions;
extern int pltsql_antlr_parse_cache_stat_errors;

extern bool pltsql_enable_linked_servers;
extern bool pltsql_enable_ownership_chaining;
extern bool pltsql_enable_default_constraint_names;
extern bool pltsql_allow_windows_login;
extern bool pltsql_allow_fulltext_parser;
extern int  pltsql_antlr_batch_parse_cache_min_entry_size;
extern int  pltsql_antlr_batch_parse_cache_max_entry_size;
extern bool pltsql_validate_antlr_batch_parse_cache;
extern bool pltsql_antlr_batch_parse_cache_fixed_settings_sig;
extern bool pltsql_enable_tsql_merge;
extern bool pltsql_weak_view_binding;
extern bool pltsql_no_browsetable;
extern char *pltsql_psql_logical_babelfish_db_name;
extern int  pltsql_isolation_level_repeatable_read;
extern int  pltsql_isolation_level_serializable;
extern int escape_hatch_identity_function;
extern int escape_hatch_insert_bulk_options;

/* Holds a DATEFORMAT value such as "mdy" and its terminating NUL */
#define DATEFORMAT_BUFSIZE 4

extern void define_custom_variables(void);
extern const char *pltsql_get_dateformat(void);
extern int	pltsql_use_date_orders_before_dateformat(void);
extern void pltsql_validate_set_config_function(char *name, char *value);

/*************************************
 * 				Getters
 ************************************/
extern MigrationMode get_migration_mode(void);

extern bool metadata_inconsistency_check_enabled(void);

/* The session settings that change the ANTLR output, and their hash */
struct StringInfoData;
extern uint64 pltsql_antlr_parse_settings_image(struct StringInfoData *buf);
extern const char *pltsql_antlr_parse_setting(const char *image, int len, int i, char **value);
extern int	pltsql_antlr_parse_settings_count(void);

/*
 * Defined in pl_handler.c for managing GUC stack
 */
int			pltsql_new_guc_nest_level(void);
void		pltsql_revert_guc(int nest_level);

extern int	pltsql_new_scope_identity_nest_level(void);
extern void pltsql_revert_last_scope_identity(int nest_level);
extern void pltsql_remove_current_query_env(void);

extern void assign_psql_logical_babelfish_db_name(const char *newval, void *extra);
#endif

/*-------------------------------------------------------------------------
 *
 * rolecmds.c
 *	  Commands for manipulating roles.
 *
 * contrib/babelfishpg_tsql/src/rolecmds.c
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"
#include "miscadmin.h"

#include <ctype.h>
#include "access/genam.h"
#include "access/heapam.h"
#include "access/htup_details.h"
#include "access/table.h"
#include "access/tableam.h"
#include "access/xact.h"
#include "catalog/binary_upgrade.h"
#include "catalog/catalog.h"
#include "catalog/pg_shdepend.h"
#include "catalog/dependency.h"
#include "catalog/heap.h"
#include "catalog/indexing.h"
#include "catalog/namespace.h"
#include "catalog/objectaccess.h"
#include "catalog/pg_auth_members.h"
#include "catalog/pg_authid.h"
#include "catalog/pg_database.h"
#include "catalog/pg_db_role_setting.h"
#include "catalog/pg_namespace.h"
#include "commands/comment.h"
#include "commands/dbcommands.h"
#include "commands/extension.h"
#include "commands/seclabel.h"
#include "commands/user.h"
#include "libpq/crypt.h"
#include "libpq/libpq-be.h"
#include "miscadmin.h"
#include "parser/parser.h"
#include "parser/scansup.h"
#include "storage/lmgr.h"
#include "storage/procarray.h"
#include "tcop/utility.h"
#include "utils/acl.h"
#include "utils/catcache.h"
#include "utils/builtins.h"
#include "utils/fmgroids.h"
#include "utils/formatting.h"
#include "utils/lsyscache.h"
#include "utils/syscache.h"
#include "utils/timestamp.h"

#include "catalog.h"
#include "multidb.h"
#include "rolecmds.h"
#include "session.h"
#include "pltsql.h"
#include "dbcmds.h"
#include "utils/guc.h"
#include "catalog/pg_default_acl.h"

#include <ctype.h>

static void drop_bbf_authid_login_ext(ObjectAccessType access,
									  Oid classId,
									  Oid roleid,
									  int subId,
									  void *arg);
static void drop_bbf_authid_user_ext(ObjectAccessType access,
									 Oid classId,
									 Oid roleid,
									 int subId,
									 void *arg);
static void drop_bbf_authid_user_ext_by_rolname(const char *rolname);
static void grant_guests_to_login(const char *login);
static bool login_is_excluded_from_guest(Oid roleid, const char *rolname);
static bool login_is_kept_on_guest_revoke(Oid roleid);
static void lock_guest_role_for_db(const char *db_name);
static void grant_guest_back_to_login(const char *login);
static bool has_user_in_db(const char *login, char **db_name);
static void validateNetBIOS(char *netbios);
static void validateFQDN(char *fqdn);
static void drop_db_owner_related_roles(Oid roleid, const char* rolname);

static Oid bbf_admin_oid = InvalidOid;
static Oid securityadmin_oid = InvalidOid;
static Oid dbcreator_oid = InvalidOid;

void
create_bbf_authid_login_ext(CreateRoleStmt *stmt)
{
	Relation	bbf_authid_login_ext_rel;
	TupleDesc	bbf_authid_login_ext_dsc;
	HeapTuple	tuple_login_ext;
	Datum		new_record_login_ext[BBF_AUTHID_LOGIN_EXT_NUM_COLS];
	bool		new_record_nulls_login_ext[BBF_AUTHID_LOGIN_EXT_NUM_COLS];
	Oid			roleid;
	ListCell   *option;
	char	   *default_database = NULL;
	char	   *orig_loginname = NULL;
	bool		from_windows = false;
	NameData    rolname_namedata;

	/* Extract options from the statement node tree */
	foreach(option, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(option);

		if (strcmp(defel->defname, "default_database") == 0)
		{
			if (defel->arg)
				default_database = strVal(defel->arg);
		}
		else if (strcmp(defel->defname, "original_login_name") == 0)
		{
			if (defel->arg)
			{
				orig_loginname = strVal(defel->arg);
			}
		}
		else if (strcmp(defel->defname, "from_windows") == 0)
		{
			from_windows = true;
		}
	}

	if (!orig_loginname)
		orig_loginname = stmt->role;

	if (!default_database)
		default_database = "master";
	else if (get_db_id(default_database) == InvalidDbid)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("The database '%s' does not exist. Supply a valid database name. To see available databases, use sys.databases.", default_database)));

	/* Fetch roleid */
	roleid = get_role_oid(stmt->role, false);

	/* Fetch the relation */
	bbf_authid_login_ext_rel = table_open(get_authid_login_ext_oid(),
										  RowExclusiveLock);
	bbf_authid_login_ext_dsc = RelationGetDescr(bbf_authid_login_ext_rel);

	/* Build a tuple to insert */
	MemSet(new_record_login_ext, 0, sizeof(new_record_login_ext));
	MemSet(new_record_nulls_login_ext, false, sizeof(new_record_nulls_login_ext));
	namestrcpy(&rolname_namedata, stmt->role);

	new_record_login_ext[LOGIN_EXT_ROLNAME] = NameGetDatum(&rolname_namedata);
	new_record_login_ext[LOGIN_EXT_IS_DISABLED] = Int32GetDatum(0);

	if (IS_BBF_FIXED_SERVER_ROLE(stmt->role))
		new_record_login_ext[LOGIN_EXT_TYPE] = CStringGetTextDatum("R");
	else if (IS_ROLENAME_BABELFISHROLEADMIN(stmt->role))
		new_record_login_ext[LOGIN_EXT_TYPE] = CStringGetTextDatum("Z");
	else if (from_windows)
		new_record_login_ext[LOGIN_EXT_TYPE] = CStringGetTextDatum("U");
	else
		new_record_login_ext[LOGIN_EXT_TYPE] = CStringGetTextDatum("S");

	new_record_login_ext[LOGIN_EXT_CREDENTIAL_ID] = Int32GetDatum(-1);	/* placeholder */
	new_record_login_ext[LOGIN_EXT_OWNING_PRINCIPAL_ID] = Int32GetDatum(-1);	/* placeholder */
	if (IS_BBF_FIXED_SERVER_ROLE(stmt->role))
		new_record_login_ext[LOGIN_EXT_IS_FIXED_ROLE] = Int32GetDatum(1);
	else
		new_record_login_ext[LOGIN_EXT_IS_FIXED_ROLE] = Int32GetDatum(0);
	new_record_login_ext[LOGIN_EXT_CREATE_DATE] = TimestampTzGetDatum(GetSQLCurrentTimestamp(-1));
	new_record_login_ext[LOGIN_EXT_MODIFY_DATE] = TimestampTzGetDatum(GetSQLCurrentTimestamp(-1));
	new_record_login_ext[LOGIN_EXT_DEFAULT_DATABASE_NAME] = CStringGetTextDatum(default_database);
	new_record_login_ext[LOGIN_EXT_DEFAULT_LANGUAGE_NAME] = CStringGetTextDatum("English"); /* placeholder */
	new_record_nulls_login_ext[LOGIN_EXT_PROPERTIES] = true;
	new_record_login_ext[LOGIN_EXT_ORIG_LOGINNAME] = CStringGetTextDatum(orig_loginname);

	tuple_login_ext = heap_form_tuple(bbf_authid_login_ext_dsc,
									  new_record_login_ext,
									  new_record_nulls_login_ext);

	/* Insert new record in the bbf_authid_login_ext table */
	CatalogTupleInsert(bbf_authid_login_ext_rel, tuple_login_ext);

	/* Close bbf_authid_login_ext, but keep lock till commit */
	table_close(bbf_authid_login_ext_rel, RowExclusiveLock);

	/* Advance cmd counter to make the insert visible */
	CommandCounterIncrement();

	/* Grant membership of guests */
	/* sa, bbf_role_admin and fixed server roles except sysadmin should not have membership in database guest roles */
	if (!login_is_excluded_from_guest(roleid, stmt->role))
		grant_guests_to_login(GetUserNameFromId(roleid, false));
}

void
alter_bbf_authid_login_ext(AlterRoleStmt *stmt)
{
	Relation	bbf_authid_login_ext_rel;
	TupleDesc	bbf_authid_login_ext_dsc;
	HeapTuple	new_tuple;
	HeapTuple	tuple;
	HeapTuple	auth_tuple;
	Datum		new_record_login_ext[BBF_AUTHID_LOGIN_EXT_NUM_COLS];
	bool		new_record_nulls_login_ext[BBF_AUTHID_LOGIN_EXT_NUM_COLS];
	bool		new_record_repl_login_ext[BBF_AUTHID_LOGIN_EXT_NUM_COLS];
	ScanKeyData scanKey;
	SysScanDesc scan;
	Form_pg_authid authform;
	ListCell   *option;
	char	   *default_database = NULL;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/* Extract options from the statement node tree */
	foreach(option, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(option);

		if (strcmp(defel->defname, "default_database") == 0)
		{
			if (defel->arg)
				default_database = strVal(defel->arg);
		}
	}

	if (default_database && get_db_id(default_database) == InvalidDbid)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("The database '%s' does not exist. Supply a valid database name. To see available databases, use sys.databases.", default_database)));

	/* Fetch pg_authid and roleid */
	auth_tuple = get_rolespec_tuple(stmt->role);
	authform = (Form_pg_authid) GETSTRUCT(auth_tuple);

	/* Fetch the relation */
	bbf_authid_login_ext_rel = table_open(get_authid_login_ext_oid(),
										  RowExclusiveLock);
	bbf_authid_login_ext_dsc = RelationGetDescr(bbf_authid_login_ext_rel);

	/* Advance the command counter to see the new record */
	CommandCounterIncrement();

	/* Search and obtain the tuple on the role name */
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_login_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				CStringGetDatum(stmt->role->rolename));

	scan = systable_beginscan(bbf_authid_login_ext_rel,
							  get_authid_login_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);

	if (!HeapTupleIsValid(tuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("tuple does not exist")));

	/* Build a tuple to insert */
	MemSet(new_record_login_ext, 0, sizeof(new_record_login_ext));
	MemSet(new_record_nulls_login_ext, false, sizeof(new_record_nulls_login_ext));
	MemSet(new_record_repl_login_ext, false, sizeof(new_record_repl_login_ext));

	/* flip to get is_disabled */
	new_record_login_ext[LOGIN_EXT_IS_DISABLED] = !authform->rolcanlogin;
	new_record_repl_login_ext[LOGIN_EXT_IS_DISABLED] = true;

	/* update modify_date */
	new_record_login_ext[LOGIN_EXT_MODIFY_DATE] = TimestampTzGetDatum(GetSQLCurrentTimestamp(-1));
	new_record_repl_login_ext[LOGIN_EXT_MODIFY_DATE] = true;

	/* update default_database */
	if (default_database)
	{
		new_record_login_ext[LOGIN_EXT_DEFAULT_DATABASE_NAME] = CStringGetTextDatum(default_database);
		new_record_repl_login_ext[LOGIN_EXT_DEFAULT_DATABASE_NAME] = true;
	}

	new_tuple = heap_modify_tuple(tuple,
								  bbf_authid_login_ext_dsc,
								  new_record_login_ext,
								  new_record_nulls_login_ext,
								  new_record_repl_login_ext);

	CatalogTupleUpdate(bbf_authid_login_ext_rel, &tuple->t_self, new_tuple);

	ReleaseSysCache(auth_tuple);
	systable_endscan(scan);
	heap_freetuple(new_tuple);

	/* Close bbf_authid_login_ext, but keep lock till commit */
	table_close(bbf_authid_login_ext_rel, RowExclusiveLock);
}

void
drop_bbf_roles(ObjectAccessType access,
			   Oid classId,
			   Oid roleid,
			   int subId,
			   void *arg)
{
	if (is_login(roleid))
		drop_bbf_authid_login_ext(access, classId, roleid, subId, arg);
	else if (get_db_principal_kind(roleid, get_current_pltsql_db_name()))
		drop_bbf_authid_user_ext(access, classId, roleid, subId, arg);
}

static void
drop_bbf_authid_login_ext(ObjectAccessType access,
						  Oid classId,
						  Oid roleid,
						  int subId,
						  void *arg)
{
	Relation	bbf_authid_login_ext_rel;
	Relation	bbf_authid_user_ext_rel;
	TupleDesc	bbf_authid_user_ext_dsc;
	HeapTuple	logintuple;
	HeapTuple	usertuple;
	HeapTuple	new_tuple;
	HeapTuple	authtuple;
	Datum		new_record_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	bool		new_record_nulls_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	bool		new_record_repl_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	ScanKeyData scanKey;
	SysScanDesc scan;
	TableScanDesc tblscan;
	NameData	rolname;
	NameData   *invalidated_login_name;

	authtuple = SearchSysCache1(AUTHOID, ObjectIdGetDatum(roleid));
	if (!HeapTupleIsValid(authtuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("role with OID %u does not exist", roleid)));
	rolname = ((Form_pg_authid) GETSTRUCT(authtuple))->rolname;

	/* Fetch the relation */
	bbf_authid_login_ext_rel = table_open(get_authid_login_ext_oid(),
										  RowExclusiveLock);

	/* Search and drop on the role */
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_login_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&rolname));

	scan = systable_beginscan(bbf_authid_login_ext_rel,
							  get_authid_login_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	logintuple = systable_getnext(scan);

	if (HeapTupleIsValid(logintuple))
		CatalogTupleDelete(bbf_authid_login_ext_rel,
						   &logintuple->t_self);

	systable_endscan(scan);
	table_close(bbf_authid_login_ext_rel, RowExclusiveLock);
	ReleaseSysCache(authtuple);

	/*
	 * Invalidate the corresponding entries in user_ext which are related to
	 * this login
	 */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 RowExclusiveLock);
	bbf_authid_user_ext_dsc = RelationGetDescr(bbf_authid_user_ext_rel);

	/* Search and obtain the tuple on the login name */
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_user_ext_login_name,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&rolname));

	tblscan = table_beginscan_catalog(bbf_authid_user_ext_rel, 1, &scanKey);

	MemSet(new_record_user_ext, 0, sizeof(new_record_user_ext));
	MemSet(new_record_nulls_user_ext, false, sizeof(new_record_nulls_user_ext));
	MemSet(new_record_repl_user_ext, false, sizeof(new_record_repl_user_ext));

	usertuple = heap_getnext(tblscan, ForwardScanDirection);

	while (HeapTupleIsValid(usertuple))
	{
		/*
		 * Insert empty string as login_name as an invalidation mark for this
		 * login
		 */
		invalidated_login_name = (NameData *) palloc0(NAMEDATALEN);
		snprintf(invalidated_login_name->data, NAMEDATALEN, "%s", "");
		new_record_user_ext[USER_EXT_LOGIN_NAME] = NameGetDatum(invalidated_login_name);
		new_record_repl_user_ext[USER_EXT_LOGIN_NAME] = true;

		new_tuple = heap_modify_tuple(usertuple,
									  bbf_authid_user_ext_dsc,
									  new_record_user_ext,
									  new_record_nulls_user_ext,
									  new_record_repl_user_ext);

		CatalogTupleUpdate(bbf_authid_user_ext_rel, &new_tuple->t_self, new_tuple);

		usertuple = heap_getnext(tblscan, ForwardScanDirection);

		heap_freetuple(new_tuple);
	}

	/* Advance the command counter to see the new record */
	CommandCounterIncrement();

	table_endscan(tblscan);
	table_close(bbf_authid_user_ext_rel, RowExclusiveLock);
}

static void
drop_bbf_authid_user_ext(ObjectAccessType access,
						 Oid classId,
						 Oid roleid,
						 int subId,
						 void *arg)
{
	Relation	bbf_authid_user_ext_rel;
	HeapTuple	tuple;
	HeapTuple	authtuple;
	ScanKeyData scanKey;
	SysScanDesc scan;
	NameData	rolname;

	authtuple = SearchSysCache1(AUTHOID, ObjectIdGetDatum(roleid));
	if (!HeapTupleIsValid(authtuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("role with OID %u does not exist", roleid)));
	rolname = ((Form_pg_authid) GETSTRUCT(authtuple))->rolname;

	/* Fetch the relation */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 RowExclusiveLock);

	/* Search and drop on the role */
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_user_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(&rolname));

	scan = systable_beginscan(bbf_authid_user_ext_rel,
							  get_authid_user_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);

	if (HeapTupleIsValid(tuple))
	{
		bool  is_null;

		Datum datum = heap_getattr(tuple,
								   Anum_bbf_authid_user_ext_login_name,
								   RelationGetDescr(bbf_authid_user_ext_rel),
								   &is_null);
		if (!is_null)
		{
			char *login = NameStr(*DatumGetName(datum));

			/* Grant guest user to login if it's mapped user is being dropped. */
			if (strlen(login) > 0)
			{
				grant_guest_back_to_login(login);
			}
		}
		CatalogTupleDelete(bbf_authid_user_ext_rel,
						   &tuple->t_self);
	}

	systable_endscan(scan);
	table_close(bbf_authid_user_ext_rel, RowExclusiveLock);
	ReleaseSysCache(authtuple);

	drop_db_owner_related_roles(roleid, NameStr(rolname));
}

static void
drop_bbf_authid_user_ext_by_rolname(const char *rolname)
{
	Relation	bbf_authid_user_ext_rel;
	HeapTuple	tuple;
	ScanKeyData scanKey;
	SysScanDesc scan;

	/* Fetch the relation */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 RowExclusiveLock);

	/* Search and drop on the role */
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_user_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				CStringGetDatum(rolname));

	scan = systable_beginscan(bbf_authid_user_ext_rel,
							  get_authid_user_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);

	if (HeapTupleIsValid(tuple))
		CatalogTupleDelete(bbf_authid_user_ext_rel,
						   &tuple->t_self);

	systable_endscan(scan);
	table_close(bbf_authid_user_ext_rel, RowExclusiveLock);
}

void
drop_related_bbf_users(List *db_users)
{
	ListCell   *elem;

	foreach(elem, db_users)
	{
		char	   *user_name = (char *) lfirst(elem);

		drop_bbf_authid_user_ext_by_rolname(user_name);
	}
}

/*
 * login_is_excluded_from_guest
 * Logins that never act as guest: invalid roles, sa, bbf_role_admin (which
 * administers the guest roles) and fixed server roles except sysadmin.
 */
static bool
login_is_excluded_from_guest(Oid roleid, const char *rolname)
{
	Oid			admin_oid;

	/*
	 * bbf_role_admin does not exist yet when pre-4.0 upgrade scripts run, so
	 * look it up with missing_ok.
	 */
	return !OidIsValid(roleid) ||
		role_is_sa(roleid) ||
		(OidIsValid(admin_oid = get_role_oid(BABELFISH_ROLEADMIN, true)) &&
		 roleid == admin_oid) ||
		(roleid != get_sysadmin_oid() && IS_BBF_FIXED_SERVER_ROLE(rolname));
}

/*
 * login_is_kept_on_guest_revoke
 * Logins whose guest membership a revoke leaves alone: invalid roles, sa and
 * bbf_role_admin (which administers the guest roles). Fixed server roles other
 * than these are not kept: releases before the fixed-role exclusion gave them
 * a guest row on DROP USER and ALTER USER ... WITH LOGIN, and that legacy row
 * must go where guest is disabled. They never get a row granted any more
 * (login_is_excluded_from_guest), so a revoke finds only legacy rows.
 * sysadmin is processed too: it does get a row on grant.
 */
static bool
login_is_kept_on_guest_revoke(Oid roleid)
{
	Oid			admin_oid;

	return !OidIsValid(roleid) ||
		role_is_sa(roleid) ||
		(OidIsValid(admin_oid = get_role_oid(BABELFISH_ROLEADMIN, true)) &&
		 roleid == admin_oid);
}

/*
 * lock_guest_role_for_db
 * Take the same lock AddRoleMems/DelRoleMems take on the guest role, before
 * deciding whether guest is enabled, so that membership changes serialize with
 * GRANT/REVOKE CONNECT on guest. Locking also processes invalidation messages,
 * so later reads see changes committed by other sessions.
 */
static void
lock_guest_role_for_db(const char *db_name)
{
	char	   *guest_role = get_guest_role_name(db_name);
	Oid			guest_oid = get_role_oid(guest_role, true);

	if (OidIsValid(guest_oid))
		LockSharedObject(AuthIdRelationId, guest_oid, 0, ShareUpdateExclusiveLock);
	pfree(guest_role);
}

/*
 * grant_guest_back_to_login
 * A login whose user in the current database is going away acts as guest there
 * again, if guest may connect. Logins that never act as guest (sa,
 * bbf_role_admin, fixed server roles except sysadmin) are skipped, so that no
 * membership row is created that a later revoke of the guest role would not
 * remove.
 */
static void
grant_guest_back_to_login(const char *login)
{
	const char *db_name = get_cur_db_name();

	if (login_is_excluded_from_guest(get_role_oid(login, true), login))
		return;

	/* Serialize with GRANT/REVOKE CONNECT on guest */
	lock_guest_role_for_db(db_name);
	if (guest_has_dbaccess(db_name))
	{
		char	   *guest_role = get_guest_role_name(db_name);

		grant_revoke_role_to_login(login, guest_role, NULL, true);
		pfree(guest_role);
	}
}

static void
grant_guests_to_login(const char *login)
{
	Relation	db_rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	bool		is_null;
	StringInfoData query;
	List	   *parsetree_list;
	List	   *guests = NIL;
	Node	   *stmt;
	PlannedStmt *wrapper;

	db_rel = table_open(sysdatabases_oid, AccessShareLock);
	scan = table_beginscan_catalog(db_rel, 0, NULL);
	tuple = heap_getnext(scan, ForwardScanDirection);

	while (HeapTupleIsValid(tuple))
	{
		Datum		db_name_datum = heap_getattr(tuple,
												 Anum_sysdatabases_name,
												 db_rel->rd_att,
												 &is_null);

		const char *db_name = TextDatumGetCString(db_name_datum);
		char	   *guest_name = NULL;

		/* A login acts as guest only where guest may connect */
		lock_guest_role_for_db(db_name);
		if (guest_has_dbaccess(db_name))
			guest_name = get_guest_role_name(db_name);

		if (guest_name)
		{
			guests = lappend(guests, make_accesspriv_node(guest_name));
			pfree(guest_name);
		}

		tuple = heap_getnext(scan, ForwardScanDirection);
	}
	table_endscan(scan);
	table_close(db_rel, AccessShareLock);

	/* Build dummy GRANT statement to grant membership in login to all guests */
	if (list_length(guests) == 0)
		return;

	initStringInfo(&query);
	appendStringInfo(&query, "GRANT dummy TO dummy; ");

	parsetree_list = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(parsetree_list))));

	/* Update the dummy statement with real values */
	stmt = parsetree_nth_stmt(parsetree_list, 0);
	update_GrantRoleStmt(stmt, guests, list_make1(make_rolespec_node(login)), NULL);

	/* Run the built query */
	/* need to make a wrapper PlannedStmt */
	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = 18;

	/* do this step */
	ProcessUtility(wrapper,
				   "(CREATE DATABASE )",
				   false,
				   PROCESS_UTILITY_SUBCOMMAND,
				   NULL,
				   NULL,
				   None_Receiver,
				   NULL);

	/* make sure later steps can see the object created here */
	CommandCounterIncrement();

	pfree(query.data);
}

/* 
 * Grant/revoke given role from the login.
 * If grantor is provided then only GRANT/REVOKE specific to it will be affected.
 * The 'is_grant' flag determines if the action is grant/revoke.
 */
void
grant_revoke_role_to_login(const char* login, const char *role_name, const char *grantor, bool is_grant)
{
	StringInfoData query;
	List	   *parsetree_list;
	List	   *rolelist = NIL;
	Node	   *stmt;
	PlannedStmt *wrapper;

	/*
	 * If login i.e old_owner/new_owner is master user 
	 * then skip grant/revoke dbo to login
	 * since it will always be the member of sysadmin.
	 */
	if (role_is_sa(get_role_oid(login, true)))
		return;
	
	initStringInfo(&query);

	rolelist = lappend(rolelist, make_accesspriv_node(role_name));

	if (is_grant)
	{
		/* Build dummy GRANT statement to grant membership to login  */
		appendStringInfo(&query, "GRANT dummy TO dummy");
	}
	else
	{
		/* Build dummy REVOKE statement to revoke membership from login */
		appendStringInfo(&query, "REVOKE dummy FROM dummy");
	}
	if (grantor)
		appendStringInfo(&query, " GRANTED BY dummy; ");
	else
		appendStringInfo(&query, "; ");

	parsetree_list = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(parsetree_list))));

	/* Update the dummy statement with real values */
	stmt = parsetree_nth_stmt(parsetree_list, 0);
	update_GrantRoleStmt(stmt, rolelist, list_make1(make_rolespec_node(login)), grantor);

	/* Run the built query */
	/* need to make a wrapper PlannedStmt */
	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = stmt;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = 23;

	/* do this step */
	ProcessUtility(wrapper,
				   "GRANT/REVOKE ROLE TO LOGIN",
				   false,
				   PROCESS_UTILITY_SUBCOMMAND,
				   NULL,
				   NULL,
				   None_Receiver,
				   NULL);

	/* make sure later steps can see the object created here */
	CommandCounterIncrement();

	pfree(query.data);
}

/*
 * revoke_guest_membership_for_logins
 * Remove every pg_auth_members row that makes one of login_oids a member of
 * guest_role_oid, whoever the grantor is, scanning the memberships of the
 * guest role once. A REVOKE only removes the row of one grantor, and the rows
 * that must go can be recorded under bbf_role_admin, the bootstrap superuser
 * (grants made before APG16 stored no grantor) or any other role. This works
 * on the catalog directly, like DelRoleMems, so it does not depend on the
 * current user being able to act as a grantor.
 *
 * Rows that depend on the removed ones go too, as REVOKE ... CASCADE would
 * remove them: a row whose grantor is one of the logins, and, repeatedly,
 * rows granted by a role (not a superuser) that loses its last ADMIN OPTION on
 * the guest role this way. A plain REVOKE (RESTRICT) would fail with
 * "dependent privileges exist" here, which an internal cleanup cannot
 * surface, and leaving the rows would leave a grantor that no longer holds
 * ADMIN. Rows of bbf_role_admin and rows of other members that do not depend
 * on the removed ones are left alone.
 *
 * If take_locks, each login is locked like DROP ROLE locks it, so that a
 * concurrent DROP LOGIN cannot delete a row under this scan, and the caller
 * must hold the lock on the guest role (lock_guest_role_for_db). Runtime
 * callers pass true. The upgrade helper passes false: it runs once, during
 * downtime, so it takes no locks. Either way a login whose role no longer
 * exists is skipped.
 */
static void
revoke_guest_membership_for_logins(List *login_oids, Oid guest_role_oid,
								   bool take_locks)
{
	Relation	authmem_rel;
	CatCList   *memlist;
	Oid		   *logins;
	int			nlogins = 0;
	int			i;
	ListCell   *lc;
	bool	   *del;
	Oid			admin_oid;
	bool		changed;

	if (!OidIsValid(guest_role_oid) || login_oids == NIL)
		return;

	logins = palloc(sizeof(Oid) * list_length(login_oids));
	foreach(lc, login_oids)
	{
		Oid			login_oid = lfirst_oid(lc);

		if (!OidIsValid(login_oid))
			continue;

		/* Same lock DROP ROLE takes, before reading the catalog */
		if (take_locks)
			LockSharedObject(AuthIdRelationId, login_oid, 0, ShareUpdateExclusiveLock);
		if (!SearchSysCacheExists1(AUTHOID, ObjectIdGetDatum(login_oid)))
			continue;
		logins[nlogins++] = login_oid;
	}

	if (nlogins == 0)
	{
		pfree(logins);
		return;
	}
	qsort(logins, nlogins, sizeof(Oid), oid_cmp);

	admin_oid = get_role_oid(BABELFISH_ROLEADMIN, true);

	authmem_rel = table_open(AuthMemRelationId, RowExclusiveLock);
	memlist = SearchSysCacheList1(AUTHMEMROLEMEM, ObjectIdGetDatum(guest_role_oid));
	del = palloc0(sizeof(bool) * (memlist->n_members + 1));

	/* Rows of the logins, and rows they granted onward */
	for (i = 0; i < memlist->n_members; i++)
	{
		Form_pg_auth_members form = (Form_pg_auth_members) GETSTRUCT(&memlist->members[i]->tuple);

		if (form->roleid != guest_role_oid)
			continue;
		if (bsearch(&form->member, logins, nlogins, sizeof(Oid), oid_cmp) != NULL)
			del[i] = true;
		else if (form->member != admin_oid &&
				 bsearch(&form->grantor, logins, nlogins, sizeof(Oid), oid_cmp) != NULL)
			del[i] = true;
	}

	/* Rows granted by a role that lost its last ADMIN OPTION */
	do
	{
		changed = false;

		for (i = 0; i < memlist->n_members; i++)
		{
			Form_pg_auth_members form = (Form_pg_auth_members) GETSTRUCT(&memlist->members[i]->tuple);
			int			k;
			bool		had_admin = false;
			bool		has_admin = false;

			if (del[i] || form->roleid != guest_role_oid ||
				form->member == admin_oid ||
				!OidIsValid(form->grantor) || superuser_arg(form->grantor))
				continue;

			/* Does the grantor still hold ADMIN, and did it before? */
			for (k = 0; k < memlist->n_members; k++)
			{
				Form_pg_auth_members g = (Form_pg_auth_members) GETSTRUCT(&memlist->members[k]->tuple);

				if (g->roleid != guest_role_oid || g->member != form->grantor ||
					!g->admin_option)
					continue;
				had_admin = true;
				if (!del[k])
					has_admin = true;
			}

			if (had_admin && !has_admin)
			{
				del[i] = true;
				changed = true;
			}
		}
	} while (changed);

	for (i = 0; i < memlist->n_members; i++)
	{
		HeapTuple	authmem_tuple = &memlist->members[i]->tuple;
		Form_pg_auth_members form = (Form_pg_auth_members) GETSTRUCT(authmem_tuple);

		if (!del[i])
			continue;

		deleteSharedDependencyRecordsFor(AuthMemRelationId, form->oid, 0);
		CatalogTupleDelete(authmem_rel, &authmem_tuple->t_self);
	}

	pfree(del);
	pfree(logins);
	ReleaseSysCacheList(memlist);
	table_close(authmem_rel, NoLock);
	CommandCounterIncrement();
}

/*
 * revoke_guest_membership_for_login
 * Single-login form of revoke_guest_membership_for_logins.
 */
static void
revoke_guest_membership_for_login(Oid login_oid, Oid guest_role_oid)
{
	if (!OidIsValid(login_oid))
		return;
	revoke_guest_membership_for_logins(list_make1_oid(login_oid), guest_role_oid, true);
}

/*
 * revoke_guest_membership_for_login_in_db
 * Lock the guest role of db_name, then remove login's membership in it,
 * whoever the grantor is. Does nothing if the login or the guest role does
 * not exist.
 */
static void
revoke_guest_membership_for_login_in_db(const char *login, const char *db_name)
{
	char	   *guest_role = get_guest_role_name(db_name);
	Oid			guest_role_oid = get_role_oid(guest_role, true);

	if (OidIsValid(guest_role_oid))
	{
		lock_guest_role_for_db(db_name);
		revoke_guest_membership_for_login(get_role_oid(login, true), guest_role_oid);
	}
	pfree(guest_role);
}

/*
 * apply_guest_membership_for_logins
 * Worker for set_guest_membership_for_logins and the upgrade helper.
 *
 * If revoke_only_if_disabled, nothing is changed unless guest is disabled in
 * db_name, and then the guest role is revoked.
 *
 * If take_locks, the guest role is locked before the guest-enabled state is
 * read, so the change serializes with GRANT/REVOKE CONNECT on guest, and the
 * logins are locked as in revoke_guest_membership_for_logins. Runtime callers
 * pass true. The upgrade helper passes false: it runs once, during downtime,
 * so it takes no locks.
 */
static void
apply_guest_membership_for_logins(const char *db_name, bool is_grant,
								  bool revoke_only_if_disabled, bool take_locks)
{
	Relation	login_rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	List	   *logins = NIL;
	ListCell   *lc;
	char	   *guest_role;
	Oid			guest_role_oid;
	Oid			save_userid;
	int			save_sec_context;

	/*
	 * Check the guest role in pg_authid, not through guest_role_exists_for_db:
	 * that uses a Babelfish syscache that is not usable yet when CREATE
	 * EXTENSION creates the built-in databases in the same session.
	 */
	guest_role = get_guest_role_name(db_name);
	guest_role_oid = get_role_oid(guest_role, true);
	if (!OidIsValid(guest_role_oid))
	{
		pfree(guest_role);
		return;
	}

	if (take_locks)
		lock_guest_role_for_db(db_name);

	if (revoke_only_if_disabled)
	{
		/* Decide after the lock, if one is taken */
		if (guest_has_dbaccess(db_name))
		{
			pfree(guest_role);
			return;
		}
		is_grant = false;
	}

	login_rel = table_open(get_authid_login_ext_oid(), AccessShareLock);
	scan = table_beginscan_catalog(login_rel, 0, NULL);

	while ((tuple = heap_getnext(scan, ForwardScanDirection)) != NULL)
	{
		bool		is_null;
		Datum		datum = heap_getattr(tuple, Anum_bbf_authid_login_ext_rolname,
										 RelationGetDescr(login_rel), &is_null);
		const char *login = NameStr(*DatumGetName(datum));
		Oid			roleid = get_role_oid(login, true);
		char	   *user;

		if (is_grant ? login_is_excluded_from_guest(roleid, login) :
			login_is_kept_on_guest_revoke(roleid))
			continue;

		/*
		 * A login with a user in db_name never acts as guest there, so it is
		 * not granted the guest role. A revoke still covers it: a stale row
		 * (any grantor) must go whether or not the login has a user now.
		 */
		if (is_grant)
		{
			user = get_authid_user_ext_physical_name(db_name, login);
			if (user != NULL)
			{
				pfree(user);
				continue;
			}
		}

		logins = lappend(logins, pstrdup(login));
	}

	table_endscan(scan);
	table_close(login_rel, AccessShareLock);

	if (!is_grant)
	{
		/* Remove the membership rows whoever granted them, in one scan */
		List	   *login_oids = NIL;

		foreach(lc, logins)
			login_oids = lappend_oid(login_oids,
									 get_role_oid((char *) lfirst(lc), true));
		revoke_guest_membership_for_logins(login_oids, guest_role_oid, take_locks);
		list_free(login_oids);
	}
	else
	{
		/*
		 * Run as bbf_role_admin, which administers the guest roles, like the
		 * other guest membership changes (BABEL-5389, BABEL-5890). A
		 * superuser (extension upgrade scripts) keeps its identity.
		 */
		GetUserIdAndSecContext(&save_userid, &save_sec_context);
		PG_TRY();
		{
			if (!superuser())
				SetUserIdAndSecContext(get_bbf_role_admin_oid(),
									   save_sec_context | SECURITY_LOCAL_USERID_CHANGE);

			foreach(lc, logins)
				grant_revoke_role_to_login((char *) lfirst(lc), guest_role, NULL, true);
		}
		PG_FINALLY();
		{
			SetUserIdAndSecContext(save_userid, save_sec_context);
		}
		PG_END_TRY();
	}

	list_free_deep(logins);
	pfree(guest_role);
}

/*
 * set_guest_membership_for_logins
 * A login acts as guest in a database only while guest may connect there.
 * When guest access to db_name is enabled (is_grant) or disabled, grant or
 * revoke db_name's guest role to or from every login that has no user in
 * db_name. Windows logins are treated like any other login.
 */
void
set_guest_membership_for_logins(const char *db_name, bool is_grant)
{
	apply_guest_membership_for_logins(db_name, is_grant, false, true);
}

/*
 * revoke_guest_membership_for_logins_if_disabled
 * Revoke db_name's guest role from every login that has no user in db_name,
 * but only if guest is still disabled once the guest role lock is held.
 * For a repeated REVOKE CONNECT on guest, which read guest as disabled before
 * the lock: a GRANT CONNECT that committed in the meantime must win.
 */
void
revoke_guest_membership_for_logins_if_disabled(const char *db_name)
{
	apply_guest_membership_for_logins(db_name, false, true, true);
}

static List *
gen_droplogin_subcmds(const char *login)
{
	StringInfoData query;
	List	   *res;
	Node	   *stmt;

	initStringInfo(&query);

	appendStringInfo(&query, "DROP LOGIN dummy; ");
	res = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(res) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected 1 statement but get %d statements after parsing",
						list_length(res))));

	stmt = parsetree_nth_stmt(res, 0);
	update_DropRoleStmt(stmt, login);

	return res;
}

Oid
get_bbf_role_admin_oid(void)
{
	if (!OidIsValid(bbf_admin_oid))
		bbf_admin_oid = get_role_oid(BABELFISH_ROLEADMIN, false);
	return bbf_admin_oid;
}


/* Returns OID of securityadmin server role */
Oid
get_securityadmin_oid(void)
{
	if (!OidIsValid(securityadmin_oid))
		securityadmin_oid = get_role_oid(BABELFISH_SECURITYADMIN, false);
	return securityadmin_oid;
}

/* Returns OID of dbcreator server role */
Oid
get_dbcreator_oid(void)
{
	if (!OidIsValid(dbcreator_oid))
		dbcreator_oid = get_role_oid(BABELFISH_DBCREATOR, false);
	return dbcreator_oid;
}

/*
 * Returns OID of SA of the current database.
 * We assume that SA is the DBA of the babelfish DB.
 */
Oid
get_sa_role_oid(void)
{
	HeapTuple	tuple;
	Oid			dba = InvalidOid;

	tuple = SearchSysCache1(DATABASEOID, ObjectIdGetDatum(MyDatabaseId));
	if (HeapTupleIsValid(tuple))
	{
		dba = ((Form_pg_database) GETSTRUCT(tuple))->datdba;
		ReleaseSysCache(tuple);
	}

	return dba;
}

/*
 * Check if the given role is SA of the current database.
 * We assume that SA is the DBA of the babelfish DB.
 */
bool
role_is_sa(Oid role)
{
	HeapTuple	tuple;
	Oid			dba;

	tuple = SearchSysCache1(DATABASEOID, ObjectIdGetDatum(MyDatabaseId));
	if (!HeapTupleIsValid(tuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_DATABASE),
				 errmsg("database with OID %u does not exist", MyDatabaseId)));
	dba = ((Form_pg_database) GETSTRUCT(tuple))->datdba;
	ReleaseSysCache(tuple);
	return role == dba;
}

bool
tsql_has_pgstat_permissions(Oid role)
{
	return role_is_sa(GetSessionUserId()) || has_privs_of_role(GetSessionUserId(), role);
}

bool
tsql_has_linked_srv_permissions(Oid role)
{
	/* Only sysadmin has permission to create/alter/delete linked servers */
	return role_is_sa(GetSessionUserId());
}

PG_FUNCTION_INFO_V1(initialize_logins);
Datum
initialize_logins(PG_FUNCTION_ARGS)
{
	char	   *login = text_to_cstring(PG_GETARG_TEXT_PP(0));
	CreateRoleStmt *stmt = makeNode(CreateRoleStmt);

	stmt->stmt_type = ROLESTMT_USER;
	stmt->role = login;

	create_bbf_authid_login_ext(stmt);
	PG_RETURN_INT32(0);
}

PG_FUNCTION_INFO_V1(user_name);
Datum
user_name(PG_FUNCTION_ARGS)
{
	Oid			id;
	Relation	bbf_authid_user_ext_rel;
	HeapTuple	tuple;
	ScanKeyData scanKey;
	SysScanDesc scan;
	char	   *physical_user;
	NameData   *physical_user_name;
	char	   *user;
	Datum		datum;
	bool		is_null;

	id = PG_ARGISNULL(0) ? InvalidOid : PG_GETARG_OID(0);

	if (id == InvalidOid)
		id = GetUserId();

	if(id == 1)
		PG_RETURN_TEXT_P(cstring_to_text("public")); 

	physical_user = GetUserNameFromId(id, true);
	if (!physical_user)
		PG_RETURN_NULL();

	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 AccessShareLock);

	/* Search and obtain the tuple on the role name */
	physical_user_name = (NameData *) palloc0(NAMEDATALEN);
	snprintf(physical_user_name->data, NAMEDATALEN, "%s", physical_user);
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_user_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(physical_user_name));

	scan = systable_beginscan(bbf_authid_user_ext_rel,
							  get_authid_user_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);
	if (!HeapTupleIsValid(tuple))
	{
		systable_endscan(scan);
		table_close(bbf_authid_user_ext_rel, AccessShareLock);
		PG_RETURN_NULL();
	}

	datum = heap_getattr(tuple,
						 Anum_bbf_authid_user_ext_orig_username,
						 RelationGetDescr(bbf_authid_user_ext_rel),
						 &is_null);
	user = pstrdup(TextDatumGetCString(datum));

	systable_endscan(scan);
	table_close(bbf_authid_user_ext_rel, AccessShareLock);

	PG_RETURN_TEXT_P(cstring_to_text(user));
}

PG_FUNCTION_INFO_V1(user_id);
Datum
user_id(PG_FUNCTION_ARGS)
{
	char	   *user_input;
	char	   *user_name;
	char	   *db_name;
	HeapTuple	auth_tuple;
	Form_pg_authid authform;
	Oid			ret;
	size_t  	len;
	int			i;

	user_input = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));
	db_name = get_cur_db_name();

	if (!db_name)
		PG_RETURN_NULL();

	if (!user_input)
		PG_RETURN_NULL();

	i = strlen(user_input);
	while (i > 0 && isspace((unsigned char) user_input[i - 1]))
		user_input[--i] = '\0';

	for (i = 0; user_input[i]; i++)
	{
		user_input[i] = tolower(user_input[i]);
	}
	if (strcmp(user_input, "public") == 0)
	{
		PG_RETURN_OID(1);
	}
        user_name = get_physical_user_name(db_name, user_input, false, true);

        if (!user_name)
            PG_RETURN_NULL();

	len = strlen(user_name);
	while (len > 0 && isspace(user_name[len-1]))
	user_name[--len] = '\0';

    if (pltsql_case_insensitive_identifiers)
    {
        /* Lowercase the entry, if needed */
        for (char *p = user_name; *p; ++p)
            *p = tolower(*p);
    }

    auth_tuple = SearchSysCache1(AUTHNAME, CStringGetDatum(user_name));
    pfree(user_name);

    if (!HeapTupleIsValid(auth_tuple))
	    PG_RETURN_NULL();
    authform = (Form_pg_authid) GETSTRUCT(auth_tuple);
    ret = authform->oid;

	ReleaseSysCache(auth_tuple);

	PG_RETURN_OID(ret);
}

PG_FUNCTION_INFO_V1(user_id_noarg);
Datum
user_id_noarg(PG_FUNCTION_ARGS)
{

    PG_RETURN_OID(GetUserId());
    
}


/*
 * get_original_login_name - returns original login name corresponding to
 * supplied login by looking into babelfish_authid_login_ext catalog.
 */
static char *
get_original_login_name(char *login)
{
	Relation	relation;
	ScanKeyData scanKey;
	SysScanDesc scan;
	HeapTuple	tuple;
	bool		isnull;
	Datum		datum;
	char 		*result = NULL;

	relation = table_open(get_authid_login_ext_oid(), AccessShareLock);

	ScanKeyInit(&scanKey,
				Anum_bbf_authid_login_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				CStringGetDatum(login));

	scan = systable_beginscan(relation,
							  get_authid_login_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);

	if (!HeapTupleIsValid(tuple))
	{
		systable_endscan(scan);
		table_close(relation, AccessShareLock);
		return NULL;
	}

	datum = heap_getattr(tuple, Anum_bbf_authid_login_ext_orig_loginname, RelationGetDescr(relation), &isnull);

	/* original login name should not be NULL. */
	Assert(!isnull);

	/*
 	* datum is a pointer to HeapTuple. On the other hand, HeapTuple
 	* is a pointer to a buffer page. We need to make a copy of that
 	* datum before closing the scan which releases the buffer.
 	*/
	result = TextDatumGetCString(datum);

	systable_endscan(scan);
	table_close(relation, AccessShareLock);

	return result;
}

/*
 * get_login_rolname_from_orig_loginname
 *
 * Inverse of get_original_login_name: given the original (untruncated) login
 * name as typed by the user, return the physical pg_authid role name stored
 * in babelfish_authid_login_ext. This is needed for long login names
 * (> NAMEDATALEN-1 bytes) whose physical role name is truncated with a hash
 * suffix and therefore cannot be found by a direct pg_authid lookup on the
 * full name. Instead of scanning the login-ext catalog, it reproduces the same
 * transformation CREATE LOGIN applies at storage time (UPN conversion for
 * Windows logins + TSQL substr(31)+md5 truncation), so the caller can resolve
 * the physical name with a keyed lookup. Returns a palloc'd string.
 */
static char *
get_login_rolname_from_orig_loginname(const char *orig_login)
{
	char	   *upn;
	char	   *physical;

	if (orig_login == NULL)
		return NULL;

	/*
	 * Reproduce the exact original-login-name -> physical-rolname
	 * transformation that CREATE LOGIN applies at storage time, so we can
	 * resolve the physical name directly instead of scanning the whole
	 * login-ext catalog:
	 *
	 *   1. Windows logins (domain\user) are converted to UPN form
	 *      (user@domain) via convertToUPN; it is a no-op for SQL logins (names
	 *      without a backslash), so it is safe to call unconditionally.
	 *   2. The result is truncated with truncate_tsql_identifier, which forces
	 *      the TSQL dialect and applies the same substr(31) + md5 truncation
	 *      the engine uses to derive the physical pg_authid role name for names
	 *      exceeding NAMEDATALEN-1 bytes. (Calling truncate_identifier directly
	 *      is not enough: its hook no-ops unless sql_dialect is TSQL, which is
	 *      not guaranteed in this execution context.)
	 *
	 * The caller uses the returned name for a keyed AUTHNAME syscache lookup.
	 */
	upn = convertToUPN((char *) orig_login);

	/*
	 * truncate_tsql_identifier mutates in place. convertToUPN returns a freshly
	 * palloc'd string for Windows logins but the original pointer for SQL
	 * logins, so always pstrdup to get a mutable, owned buffer (and to avoid
	 * mutating the caller's string).
	 */
	physical = pstrdup(upn);
	if (upn != orig_login)
		pfree(upn);

	truncate_tsql_identifier(physical);

	return physical;
}

PG_FUNCTION_INFO_V1(suser_name);
Datum
suser_name(PG_FUNCTION_ARGS)
{
	Oid			server_user_id;
	char	   *ret;
	char	   *orig_loginname;

	server_user_id = PG_ARGISNULL(0) ? InvalidOid : PG_GETARG_OID(0);

	if (server_user_id == InvalidOid)
		PG_RETURN_NULL();
	
	if (server_user_id == 0x02)
	{
		PG_RETURN_TEXT_P(cstring_to_text("public"));
	}

	ret = GetUserNameFromId(server_user_id, true);

	if (!ret)
		PG_RETURN_NULL();

	if (!is_login(server_user_id))
	{
		pfree(ret);
		PG_RETURN_NULL();
	}

	orig_loginname = get_original_login_name(ret);

	pfree(ret);
	if (!orig_loginname)
		PG_RETURN_NULL();

	PG_RETURN_TEXT_P(cstring_to_text(orig_loginname));
}

PG_FUNCTION_INFO_V1(suser_id);
Datum
suser_id(PG_FUNCTION_ARGS)
{
	char	   *login;
	HeapTuple	auth_tuple;
	Form_pg_authid authform;
	Oid			ret;

	login = PG_ARGISNULL(0) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(0));

	if (!login)
		ret = GetSessionUserId();
	else
	{
		/* Strip trailing whitespace to mimic SQL Server behaviour */
		int			i;

		i = strlen(login);
		while (i > 0 && isspace((unsigned char) login[i - 1]))
			login[--i] = '\0';

		/* Convert login to lower-case */
		for (i = 0; login[i]; i++)
		{
			login[i] = tolower(login[i]);
		}
		/* Check if login is 'public' */
		if (strcmp(login, "public") == 0)
		{
			PG_RETURN_OID(2);
		}
		/* Check if it is a role and get the oid */
		auth_tuple = SearchSysCache1(AUTHNAME, CStringGetDatum(login));
		if (!HeapTupleIsValid(auth_tuple))
		{
			/*
			 * The lookup by the (downcased) login name can miss when the
			 * login name exceeds the 63-byte NAME limit: its physical role
			 * name in pg_authid is truncated with a hash suffix, so the full
			 * name never matches directly. Fall back to resolving the
			 * physical role name from sys.babelfish_authid_login_ext, which
			 * stores the original (untruncated) login name in orig_loginname.
			 *
			 * Only a name longer than the NAME limit can be hash-truncated and
			 * thus legitimately miss the direct lookup. Gating the fallback on
			 * length avoids an unbounded sequential scan of the login-ext
			 * catalog for every miss on a short (non-existent) name, which an
			 * authenticated user could otherwise use as a cheap CPU amplifier.
			 */
			if (strlen(login) >= NAMEDATALEN)
			{
				char	   *physical_rolname = get_login_rolname_from_orig_loginname(login);

				if (physical_rolname)
				{
					auth_tuple = SearchSysCache1(AUTHNAME,
												 CStringGetDatum(physical_rolname));
					pfree(physical_rolname);
				}
			}

			if (!HeapTupleIsValid(auth_tuple))
				PG_RETURN_NULL();
		}

		authform = (Form_pg_authid) GETSTRUCT(auth_tuple);
		ret = authform->oid;

		ReleaseSysCache(auth_tuple);
	}

	if (!is_login(ret))
		PG_RETURN_NULL();

	PG_RETURN_OID(ret);
}

PG_FUNCTION_INFO_V1(drop_all_logins);
Datum
drop_all_logins(PG_FUNCTION_ARGS)
{
	Relation	bbf_authid_login_ext_rel;
	HeapTuple	tuple;
	SysScanDesc scan;
	char	   *rolname;
	List	   *rolname_list = NIL;
	const char *prev_current_user;
	List	   *parsetree_list;
	ListCell   *parsetree_item;
	int			saved_dialect = sql_dialect;

	/* Only allow superuser or SA to drop all logins. */
	if (!superuser() && !role_is_sa(GetUserId()))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("user %s not allowed to drop all logins in babelfish database %s",
						GetUserNameFromId(GetUserId(), true), get_database_name(MyDatabaseId))));

	/* Fetch the relation */
	bbf_authid_login_ext_rel = table_open(get_authid_login_ext_oid(),
										  RowExclusiveLock);
	scan = systable_beginscan(bbf_authid_login_ext_rel, 0, false, NULL, 0, NULL);

	/* Get all the login names beforehand. */
	while (HeapTupleIsValid(tuple = systable_getnext(scan)))
	{
		Form_authid_login_ext loginform = (Form_authid_login_ext) GETSTRUCT(tuple);

		rolname = NameStr(loginform->rolname);

		/*
		 * Remove SA from authid_login_ext now but do not add it to the list
		 * because we don't want to remove the corresponding PG role.
		 */
		if (role_is_sa(get_role_oid(rolname, false)) || IS_ROLENAME_BABELFISHROLEADMIN(rolname)
									|| IS_BBF_FIXED_SERVER_ROLE(rolname))
			CatalogTupleDelete(bbf_authid_login_ext_rel, &tuple->t_self);
		else
			rolname_list = lcons(rolname, rolname_list);
	}

	systable_endscan(scan);
	table_close(bbf_authid_login_ext_rel, RowExclusiveLock);

	/* Set current user to session user for dropping permissions */
	prev_current_user = GetUserNameFromId(GetUserId(), false);
	bbf_set_current_user("sysadmin");

	sql_dialect = SQL_DIALECT_TSQL;

	while (rolname_list != NIL)
	{
		char	   *rolname1 = linitial(rolname_list);

		rolname_list = list_delete_first(rolname_list);

		PG_TRY();
		{
			/* Advance cmd counter to make the delete visible */
			CommandCounterIncrement();

			parsetree_list = gen_droplogin_subcmds(rolname1);

			/* Run all subcommands */
			foreach(parsetree_item, parsetree_list)
			{
				Node	   *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
				PlannedStmt *wrapper;

				/* need to make a wrapper PlannedStmt */
				wrapper = makeNode(PlannedStmt);
				wrapper->commandType = CMD_UTILITY;
				wrapper->canSetTag = false;
				wrapper->utilityStmt = stmt;
				wrapper->stmt_location = 0;
				wrapper->stmt_len = 16;

				/* do this step */
				ProcessUtility(wrapper,
							   "(DROP LOGIN )",
							   false,
							   PROCESS_UTILITY_SUBCOMMAND,
							   NULL,
							   NULL,
							   None_Receiver,
							   NULL);

				/* make sure later steps can see the object created here */
				CommandCounterIncrement();
			}
		}
		PG_CATCH();
		{
			/* Clean up. Restore previous state. */
			bbf_set_current_user(prev_current_user);
			sql_dialect = saved_dialect;
			PG_RE_THROW();
		}
		PG_END_TRY();
	}
	/* Set current user back to previous user */
	bbf_set_current_user(prev_current_user);
	sql_dialect = saved_dialect;
	PG_RETURN_INT32(0);
}

static void
verify_login_for_bbf_authid_user_ext(RoleSpec *login)
{
	Relation    	bbf_authid_user_ext_rel;
	HeapTuple   	tuple_user_ext;
	ScanKeyData 	key[2];
	TableScanDesc	scan;
	const char  	*cur_db_owner;
	NameData    	*login_name;
	char        	*login_name_str = NULL;

	if (login == NULL || !is_login_name(login->rolename))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("The login '%s' does not exist.", login->rolename)));

	/* Fetch the relation */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 RowExclusiveLock);

	/* Check for login to user uniqueness in the database */
	login_name = (NameData *) palloc0(NAMEDATALEN);
	snprintf(login_name->data, NAMEDATALEN, "%s", login->rolename);
	ScanKeyInit(&key[0],
				Anum_bbf_authid_user_ext_login_name,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(login_name));
	ScanKeyInit(&key[1],
				Anum_bbf_authid_user_ext_database_name,
				BTEqualStrategyNumber, F_TEXTEQ,
				CStringGetTextDatum(get_cur_db_name()));

	scan = table_beginscan_catalog(bbf_authid_user_ext_rel, 2, key);
	tuple_user_ext = heap_getnext(scan, ForwardScanDirection);
	pfree(login_name);

	if (tuple_user_ext != NULL)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_ROLE_SPECIFICATION),
				 errmsg("Existing user already maps to login '%s' in current database.", login->rolename)));

	table_endscan(scan);
	table_close(bbf_authid_user_ext_rel, RowExclusiveLock);

	login_name_str = login->rolename;
	cur_db_owner = get_owner_of_db((const char *) get_cur_db_name());
	if (strcmp(login_name_str, cur_db_owner) == 0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_ROLE_SPECIFICATION),
				 errmsg("The login already has an account under a different user name.")));
}

void
add_to_bbf_authid_user_ext(const char *user_name,
						   const char *orig_user_name,
						   const char *db_name,
						   const char *schema_name,
						   const char *login_name,
						   bool is_role,
						   bool has_dbaccess,
						   bool from_windows)
{
	Relation	bbf_authid_user_ext_rel;
	TupleDesc	bbf_authid_user_ext_dsc;
	HeapTuple	tuple_user_ext;
	Datum		new_record_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	NameData 	user_name_namedata;
	NameData 	login_name_namedata;
	bool		new_record_nulls_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];

	if (!user_name || !orig_user_name)
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("User catalog requires user names.")));

	/* Fetch the relation */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 RowExclusiveLock);
	bbf_authid_user_ext_dsc = RelationGetDescr(bbf_authid_user_ext_rel);

	/* Build a tuple to insert */
	MemSet(new_record_user_ext, 0, sizeof(new_record_user_ext));
	MemSet(new_record_nulls_user_ext, false, sizeof(new_record_nulls_user_ext));
	namestrcpy(&user_name_namedata, user_name);

	new_record_user_ext[USER_EXT_ROLNAME] = NameGetDatum(&user_name_namedata);
	if (login_name)
	{
		namestrcpy(&login_name_namedata, login_name);
		new_record_user_ext[USER_EXT_LOGIN_NAME] = NameGetDatum(&login_name_namedata);
	}
	else
	{
		namestrcpy(&login_name_namedata, "");
		new_record_user_ext[USER_EXT_LOGIN_NAME] = NameGetDatum(&login_name_namedata);
	}
	if (is_role)
		new_record_user_ext[USER_EXT_TYPE] = CStringGetTextDatum("R");
	else if (from_windows)
		new_record_user_ext[USER_EXT_TYPE] = CStringGetTextDatum("U");
	else
		new_record_user_ext[USER_EXT_TYPE] = CStringGetTextDatum("S");
	new_record_user_ext[USER_EXT_OWNING_PRINCIPAL_ID] = Int32GetDatum(-1);	/* placeholder */
	if (strncmp(orig_user_name, DBO, 3) != 0 && IS_FIXED_DB_PRINCIPAL(orig_user_name))
		new_record_user_ext[USER_EXT_IS_FIXED_ROLE] = Int32GetDatum(1);
	else
		new_record_user_ext[USER_EXT_IS_FIXED_ROLE] = Int32GetDatum(0);
	new_record_user_ext[USER_EXT_AUTHENTICATION_TYPE] = Int32GetDatum(-1);	/* placeholder */
	new_record_user_ext[USER_EXT_DEFAULT_LANGUAGE_LCID] = Int32GetDatum(-1);	/* placeholder */
	new_record_user_ext[USER_EXT_ALLOW_ENCRYPTED_VALUE_MODIFICATIONS] = Int32GetDatum(-1);	/* placeholder */
	new_record_user_ext[USER_EXT_CREATE_DATE] = TimestampTzGetDatum(GetSQLCurrentTimestamp(-1));
	new_record_user_ext[USER_EXT_MODIFY_DATE] = TimestampTzGetDatum(GetSQLCurrentTimestamp(-1));
	new_record_user_ext[USER_EXT_ORIG_USERNAME] = CStringGetTextDatum(pstrdup(orig_user_name));
	if (db_name)
		new_record_user_ext[USER_EXT_DATABASE_NAME] = CStringGetTextDatum(pstrdup(db_name));
	else
		new_record_user_ext[USER_EXT_DATABASE_NAME] = CStringGetTextDatum(get_cur_db_name());
	if (schema_name)
		new_record_user_ext[USER_EXT_DEFAULT_SCHEMA_NAME] = CStringGetTextDatum(pstrdup(schema_name));
	else
		new_record_user_ext[USER_EXT_DEFAULT_SCHEMA_NAME] = CStringGetTextDatum("");
	new_record_user_ext[USER_EXT_DEFAULT_LANGUAGE_NAME] = CStringGetTextDatum("English");
	new_record_user_ext[USER_EXT_AUTHENTICATION_TYPE_DESC] = CStringGetTextDatum("");	/* placeholder */
	if (has_dbaccess)
		new_record_user_ext[USER_EXT_USER_CAN_CONNECT] = Int32GetDatum(1);
	else
		new_record_user_ext[USER_EXT_USER_CAN_CONNECT] = Int32GetDatum(0);

	tuple_user_ext = heap_form_tuple(bbf_authid_user_ext_dsc,
									 new_record_user_ext,
									 new_record_nulls_user_ext);

	/* Insert new record in the bbf_authid_user_ext table */
	CatalogTupleInsert(bbf_authid_user_ext_rel, tuple_user_ext);

	/* Close bbf_authid_user_ext, but keep lock till commit */
	table_close(bbf_authid_user_ext_rel, RowExclusiveLock);

	/* Advance cmd counter to make the insert visible */
	CommandCounterIncrement();
}

void
create_bbf_authid_user_ext(CreateRoleStmt *stmt, bool has_schema, bool has_login, bool from_windows)
{
	ListCell   *option;
	char	   *default_schema = NULL;
	char	   *original_user_name = NULL;
	RoleSpec   *login = NULL;
	char	   *login_name_str = NULL;

	/* Extract options from the statement node tree */
	foreach(option, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(option);

		if (has_login && strcmp(defel->defname, "default_schema") == 0)
		{
			if (defel->arg)
				default_schema = strVal(defel->arg);
		}
		else if (strcmp(defel->defname, "original_user_name") == 0)
		{
			if (defel->arg)
				original_user_name = strVal(defel->arg);
		}
		/* Extract login info if the stmt is CREATE USER */
		else if (has_login && strcmp(defel->defname, "rolemembers") == 0)
		{
			List	   *rolemembers = NIL;

			rolemembers = (List *) defel->arg;
			login = (RoleSpec *) linitial(rolemembers);
		}
	}

	if (has_schema && !default_schema)
		default_schema = "dbo";

	if (has_login)
	{
		char *db_name = get_cur_db_name();

		verify_login_for_bbf_authid_user_ext(login);
		login_name_str = login->rolename;
		/* Revoke guest user from login as login now has a mapped user in current database. */
		revoke_guest_membership_for_login_in_db(login_name_str, db_name);
		pfree(db_name);
	}

	/* Add to the catalog table. Adds current database name by default */
	add_to_bbf_authid_user_ext(stmt->role, original_user_name, NULL, default_schema, login_name_str, !has_login, true, from_windows);
}

PG_FUNCTION_INFO_V1(add_existing_users_to_catalog);
Datum
add_existing_users_to_catalog(PG_FUNCTION_ARGS)
{
	Relation	db_rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	bool		is_null;
	List	   *dbo_list = NIL;
	StringInfoData query;
	List	   *parsetree_list;
	Node	   *stmt;
	PlannedStmt *wrapper;
	const char *prev_current_user;
	int			saved_dialect = sql_dialect;

	/* We only allow this to be called from an extension's SQL script. */
	if (!creating_extension)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s can only be called from an SQL script executed by CREATE/ALTER EXTENSION",
						"add_existing_users_to_catalog()")));

	db_rel = table_open(sysdatabases_oid, AccessShareLock);
	scan = table_beginscan_catalog(db_rel, 0, NULL);
	tuple = heap_getnext(scan, ForwardScanDirection);

	while (HeapTupleIsValid(tuple))
	{
		Datum		db_name_datum;
		const char	*db_name;
		char 		*dbo_role;
		char 		*db_owner_role;
		char 		*guest;

		db_name_datum = heap_getattr(tuple,
									 Anum_sysdatabases_name,
									 db_rel->rd_att,
									 &is_null);

		db_name = TextDatumGetCString(db_name_datum);
		dbo_role = get_dbo_role_name(db_name);
		db_owner_role = get_db_owner_name(db_name);
		guest = get_guest_role_name(db_name);

		/* Add users to catalog ext */
		if (dbo_role)
		{
			dbo_list = lappend(dbo_list, make_rolespec_node(dbo_role));
			add_to_bbf_authid_user_ext(dbo_role, "dbo", db_name, "dbo", NULL, false, true, false);
			pfree(dbo_role);
		}
		if (db_owner_role)
		{
			add_to_bbf_authid_user_ext(db_owner_role, "db_owner", db_name, NULL, NULL, true, true, false);
			pfree(db_owner_role);
		}
		if (guest)
		{
			/*
			 * For master, tempdb and msdb databases, the guest user will be
			 * enabled by default
			 */
			if (strcmp(db_name, "master") == 0 || strcmp(db_name, "tempdb") == 0 || strcmp(db_name, "msdb") == 0)
				add_to_bbf_authid_user_ext(guest, "guest", db_name, NULL, NULL, false, true, false);
			else
				add_to_bbf_authid_user_ext(guest, "guest", db_name, NULL, NULL, false, false, false);
				
			pfree(guest);
		}

		tuple = heap_getnext(scan, ForwardScanDirection);
	}
	table_endscan(scan);
	table_close(db_rel, AccessShareLock);

	if (list_length(dbo_list) <= 0)
		PG_RETURN_INT32(0);

	/* Alter role to enable createrole to all dbo users */
	/* Set current user to sysadmin for alter permissions */
	prev_current_user = GetUserNameFromId(GetUserId(), false);
	bbf_set_current_user("sysadmin");

	sql_dialect = SQL_DIALECT_TSQL;

	while (dbo_list != NIL)
	{
		RoleSpec   *rolspec = (RoleSpec *) linitial(dbo_list);

		dbo_list = list_delete_first(dbo_list);

		PG_TRY();
		{
			initStringInfo(&query);
			appendStringInfo(&query, "ALTER ROLE dummy WITH createrole; ");

			parsetree_list = raw_parser(query.data, RAW_PARSE_DEFAULT);

			if (list_length(parsetree_list) != 1)
				ereport(ERROR,
						(errcode(ERRCODE_SYNTAX_ERROR),
						 errmsg("Expected 1 statement after parsing, but got %d statements",
								list_length(parsetree_list))));

			stmt = parsetree_nth_stmt(parsetree_list, 0);

			/* Update dummy statement with real values */
			update_AlterRoleStmt(stmt, rolspec);

			/* Make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 34;

			/* Run the built query */
			ProcessUtility(wrapper,
						   "(CREATE DATABASE )",
						   false,
						   PROCESS_UTILITY_SUBCOMMAND,
						   NULL,
						   NULL,
						   None_Receiver,
						   NULL);

			/* Make sure later steps can see the object created here */
			CommandCounterIncrement();

			pfree(query.data);
		}
		PG_CATCH();
		{
			/* Clean up. Restore previous state. */
			bbf_set_current_user(prev_current_user);
			sql_dialect = saved_dialect;
			PG_RE_THROW();
		}
		PG_END_TRY();
	}

	bbf_set_current_user(prev_current_user);
	sql_dialect = saved_dialect;
	PG_RETURN_INT32(0);
}

/*
 * revoke_guest_from_logins_where_disabled
 * Upgrade helper: a login acts as guest only where guest may connect. Revoke
 * the guest role from logins in every database where guest is disabled.
 * This runs once, during the upgrade downtime, so it takes no locks on the
 * guest roles or the logins.
 */
PG_FUNCTION_INFO_V1(revoke_guest_from_logins_where_disabled);
Datum
revoke_guest_from_logins_where_disabled(PG_FUNCTION_ARGS)
{
	Relation	db_rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	List	   *db_list = NIL;
	ListCell   *lc;

	/* We only allow this to be called from an extension's SQL script. */
	if (!creating_extension)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s can only be called from an SQL script executed by CREATE/ALTER EXTENSION",
						"revoke_guest_from_logins_where_disabled()")));

	db_rel = table_open(sysdatabases_oid, AccessShareLock);
	scan = table_beginscan_catalog(db_rel, 0, NULL);
	while ((tuple = heap_getnext(scan, ForwardScanDirection)) != NULL)
	{
		bool		is_null;
		Datum		db_name_datum = heap_getattr(tuple, Anum_sysdatabases_name,
												 db_rel->rd_att, &is_null);

		db_list = lappend(db_list, TextDatumGetCString(db_name_datum));
	}
	table_endscan(scan);
	table_close(db_rel, AccessShareLock);

	foreach(lc, db_list)
	{
		char	   *db_name = (char *) lfirst(lc);

		/* Revoke only if guest is disabled; no locks during the upgrade */
		apply_guest_membership_for_logins(db_name, false, true, false);
	}

	list_free_deep(db_list);
	PG_RETURN_INT32(0);
}

PG_FUNCTION_INFO_V1(revoke_guest_from_mapped_logins);
Datum
revoke_guest_from_mapped_logins(PG_FUNCTION_ARGS)
{
	Relation	bbf_authid_user_ext_rel;
	TableScanDesc scan;
	HeapTuple	tuple;
	bool		is_null;

	/* We only allow this to be called from an extension's SQL script. */
	if (!creating_extension)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s can only be called from an SQL script executed by CREATE/ALTER EXTENSION",
						"add_existing_users_to_catalog()")));

	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(), AccessShareLock);
	scan = table_beginscan_catalog(bbf_authid_user_ext_rel, 0, NULL);
	tuple = heap_getnext(scan, ForwardScanDirection);

	while (HeapTupleIsValid(tuple))
	{
		Datum datum = heap_getattr(tuple,
								   Anum_bbf_authid_user_ext_login_name,
								   RelationGetDescr(bbf_authid_user_ext_rel),
								   &is_null);
		if (!is_null)
		{
			char *login = NameStr(*DatumGetName(datum));

			/* Revoke guest user from login as login already has a mapped database user. */
			if (strlen(login) > 0)
			{
				Datum name = heap_getattr(tuple,
									Anum_bbf_authid_user_ext_database_name,
									RelationGetDescr(bbf_authid_user_ext_rel),
									&is_null);

				char *db_name = TextDatumGetCString(name);
				revoke_guest_membership_for_login_in_db(login, db_name);
				pfree(db_name);
			}
		}
		tuple = heap_getnext(scan, ForwardScanDirection);
	}

	table_endscan(scan);
	table_close(bbf_authid_user_ext_rel, AccessShareLock);
	PG_RETURN_INT32(0);
}

void
alter_bbf_authid_user_ext(AlterRoleStmt *stmt)
{
	Relation	bbf_authid_user_ext_rel;
	TupleDesc	bbf_authid_user_ext_dsc;
	HeapTuple	new_tuple;
	HeapTuple	tuple;
	Datum		new_record_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	bool		new_record_nulls_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	bool		new_record_repl_user_ext[BBF_AUTHID_USER_EXT_NUM_COLS];
	ScanKeyData scanKey;
	SysScanDesc scan;
	ListCell   *option;
	NameData   *user_name;
	NameData   login_name_str_namedata;
	NameData   physical_name_namedata;
	RoleSpec   *login = NULL;
	char	   *default_schema = NULL;
	char	   *new_user_name = NULL;
	char	   *physical_name = NULL;
	char	   *login_name_str = NULL;
	char	   *old_login_name = NULL;

	if (sql_dialect != SQL_DIALECT_TSQL)
		return;

	/* Extract options from the statement node tree */
	foreach(option, stmt->options)
	{
		DefElem    *defel = (DefElem *) lfirst(option);

		if (strcmp(defel->defname, "default_schema") == 0)
		{
			if (defel->arg)
				default_schema = strVal(defel->arg);
		}
		else if (strcmp(defel->defname, "rename") == 0)
		{
			if (defel->arg)
				new_user_name = strVal(defel->arg);
		}
		else if (strcmp(defel->defname, "rolemembers") == 0)
		{
			List	   *rolemembers = NIL;

			rolemembers = (List *) defel->arg;
			login = (RoleSpec *) linitial(rolemembers);
		}
	}

	if (login != NULL)
	{
		verify_login_for_bbf_authid_user_ext(login);
		login_name_str = login->rolename;

	}

	/* Fetch the relation */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 RowExclusiveLock);
	bbf_authid_user_ext_dsc = RelationGetDescr(bbf_authid_user_ext_rel);

	/* Search and obtain the tuple on the role name */
	user_name = (NameData *) palloc0(NAMEDATALEN);
	snprintf(user_name->data, NAMEDATALEN, "%s", stmt->role->rolename);
	ScanKeyInit(&scanKey,
				Anum_bbf_authid_user_ext_rolname,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(user_name));

	scan = systable_beginscan(bbf_authid_user_ext_rel,
							  get_authid_user_ext_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);

	if (!HeapTupleIsValid(tuple))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("tuple does not exist")));

	/* Build a tuple to insert */
	MemSet(new_record_user_ext, 0, sizeof(new_record_user_ext));
	MemSet(new_record_nulls_user_ext, false, sizeof(new_record_nulls_user_ext));
	MemSet(new_record_repl_user_ext, false, sizeof(new_record_repl_user_ext));

	/* update user name */
	if (new_user_name)
	{
		physical_name = get_physical_user_name(get_cur_db_name(), new_user_name, false, true);
		namestrcpy(&physical_name_namedata, physical_name);

		new_record_user_ext[USER_EXT_ROLNAME] = NameGetDatum(&physical_name_namedata);
		new_record_repl_user_ext[USER_EXT_ROLNAME] = true;
		new_record_user_ext[USER_EXT_ORIG_USERNAME] = CStringGetTextDatum(new_user_name);
		new_record_repl_user_ext[USER_EXT_ORIG_USERNAME] = true;

	}

	/* update modify_date */
	new_record_user_ext[USER_EXT_MODIFY_DATE] = TimestampTzGetDatum(GetSQLCurrentTimestamp(-1));
	new_record_repl_user_ext[USER_EXT_MODIFY_DATE] = true;

	/* update default_schema */
	if (default_schema)
	{
		if (strcmp(default_schema, "") == 0)
		{
			pfree(default_schema);
			default_schema = "dbo";
		}
		new_record_user_ext[USER_EXT_DEFAULT_SCHEMA_NAME] = CStringGetTextDatum(pstrdup(default_schema));
		new_record_repl_user_ext[USER_EXT_DEFAULT_SCHEMA_NAME] = true;
	}

	if (login_name_str)
	{
		bool is_null;
		Datum old_login = heap_getattr(tuple,
									   Anum_bbf_authid_user_ext_login_name,
									   bbf_authid_user_ext_dsc,
									   &is_null);
		/* Fetch the login name which was previously mapped to this user. */
		if (!is_null)
			old_login_name = pstrdup(NameStr(*DatumGetName(old_login)));

		namestrcpy(&login_name_str_namedata, login_name_str);
		new_record_user_ext[USER_EXT_LOGIN_NAME] = NameGetDatum(&login_name_str_namedata);
		new_record_repl_user_ext[USER_EXT_LOGIN_NAME] = true;
	}

	new_tuple = heap_modify_tuple(tuple,
								  bbf_authid_user_ext_dsc,
								  new_record_user_ext,
								  new_record_nulls_user_ext,
								  new_record_repl_user_ext);

	CatalogTupleUpdate(bbf_authid_user_ext_rel, &tuple->t_self, new_tuple);

	/* Advance the command counter to see the new record */
	CommandCounterIncrement();

	systable_endscan(scan);
	heap_freetuple(new_tuple);

	table_close(bbf_authid_user_ext_rel, RowExclusiveLock);

	if (login_name_str)
	{
		if (old_login_name && strlen(old_login_name) > 0)
		{
			/* First revoke this user from old login as the user is being mapped to a new login. */
			grant_revoke_role_to_login(old_login_name, stmt->role->rolename, NULL, false);
			grant_revoke_role_to_login(old_login_name, stmt->role->rolename, BABELFISH_ROLEADMIN, false);
			/*
			 * Now grant guest user to old login as it's mapped user is being
			 * removed, if guest is enabled in this database.
			 */
			grant_guest_back_to_login(old_login_name);
		}

		/* Revoke guest user from new login as login now has a mapped user in current database. */
		revoke_guest_membership_for_login_in_db(login_name_str, get_cur_db_name());
	}

	if (new_user_name)
	{
		StringInfoData	query;
		List		*parsetree_list;
		ListCell	*parsetree_item;
		Node		*n;
		int		expected_stmts = 1;

		Oid 	db_owner_id, old_username_id;
		char	*old_obj_rolname = NULL;
		char	*new_obj_rolname = NULL;
		bool	is_db_owner_member = false;

		initStringInfo(&query);
		appendStringInfo(&query, "ALTER ROLE dummy RENAME TO dummy; ");

		db_owner_id = get_role_oid(get_db_owner_name(get_cur_db_name()), false);
		old_username_id = get_role_oid(stmt->role->rolename, false);

		/*
		 * If user is member of db_owner role, we will also have to
		 * rename the associated internal object owning role as well
		 */
		if (is_member_of_role(old_username_id, db_owner_id))
		{
			old_obj_rolname = get_obj_role(stmt->role->rolename);
			new_obj_rolname = get_obj_role(physical_name);

			appendStringInfo(&query, "ALTER ROLE dummy RENAME TO dummy; ");

			is_db_owner_member = true;
			expected_stmts++;
		}

		parsetree_list = raw_parser(query.data, RAW_PARSE_DEFAULT);

		if (list_length(parsetree_list) != expected_stmts)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("Expected %d statement but got %d statements after parsing",
							expected_stmts, list_length(parsetree_list))));

		/* Update the dummy statement with real values */
		n = parsetree_nth_stmt(parsetree_list, 0);

		update_RenameStmt(n, stmt->role->rolename, physical_name);

		if (is_db_owner_member)
		{
			n = parsetree_nth_stmt(parsetree_list, 1);
			update_RenameStmt(n, old_obj_rolname, new_obj_rolname);
		}

		/* Run all subcommands */
		foreach(parsetree_item, parsetree_list)
		{
			Node		*stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
			PlannedStmt *wrapper;

			/* need to make a wrapper PlannedStmt */
			wrapper = makeNode(PlannedStmt);
			wrapper->commandType = CMD_UTILITY;
			wrapper->canSetTag = false;
			wrapper->utilityStmt = stmt;
			wrapper->stmt_location = 0;
			wrapper->stmt_len = 0;

			/* do this step */
			ProcessUtility(wrapper,
						"(ALTER ROLE )",
						false,
						PROCESS_UTILITY_SUBCOMMAND,
						NULL,
						NULL,
						None_Receiver,
						NULL);
		}

		pfree(query.data);
		pfree(physical_name);

		if (old_obj_rolname)
			pfree(old_obj_rolname);

		if (new_obj_rolname)
			pfree(new_obj_rolname);
	}
}

PG_FUNCTION_INFO_V1(drop_all_users);
Datum
drop_all_users(PG_FUNCTION_ARGS)
{
	/*
	 * This function has been deprecated since v2.1. However, we cannot remove
	 * this function entirely because, in PG13, sys.babel_drop_all_users()
	 * procedure refers it. Without this function, MVU from PG13 to PG14 will
	 * fail.
	 *
	 * Removing the procedure sys.babel_drop_all_users() during pg_dump cannot
	 * be an option because other user-defined procedures are able to refer
	 * this function as well.
	 */
	ereport(WARNING,
			(errcode(ERRCODE_WARNING_DEPRECATED_FEATURE),
			 errmsg("This function has been deprecated and will no longer drop all users.")));
	PG_RETURN_INT32(0);
}

PG_FUNCTION_INFO_V1(babelfish_set_role);
Datum
babelfish_set_role(PG_FUNCTION_ARGS)
{
	char	   *role = text_to_cstring(PG_GETARG_TEXT_PP(0));

	bbf_set_current_user(role);

	PG_RETURN_INT32(1);
}

bool
is_alter_server_stmt(GrantRoleStmt *stmt)
{
	/*
	 * is alter server role statement, if the granted role is
	 * server role
	 */

	if (list_length(stmt->granted_roles) == 1)
	{
		RoleSpec   *spec = (RoleSpec *) linitial(stmt->granted_roles);

		/* only supported server roles */
		if (IS_BBF_FIXED_SERVER_ROLE(spec->rolename))
			return true;
	}

	return false;
}

void
check_alter_server_stmt(GrantRoleStmt *stmt)
{
	Oid			grantee;
	char	   *grantee_name;
	const char *granted_name;
	RoleSpec   *spec;
	AccessPriv *granted;
	CatCList   *memlist;
	Oid			sysadmin;
	char	   *db_name;

	spec = (RoleSpec *) linitial(stmt->grantee_roles);
	sysadmin = get_role_oid("sysadmin", false);

	granted = (AccessPriv *) linitial(stmt->granted_roles);
	granted_name = granted->priv_name;

	/* grantee MUST be a login */
	grantee_name = convertToUPN(spec->rolename);

	/* If spec->rolename was in windows format then update it. */
	if (spec->rolename != grantee_name)
	{
		pfree(spec->rolename);
		spec->rolename = grantee_name;
	}

	grantee = get_role_oid(grantee_name, false);	/* missing not OK */

	if (!is_login(grantee))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s is not a login", grantee_name)));

	/* 
	 * check if it has sysadmin privileges or
	 * if server role is securityadmin and it has privileges of securityadmin or
	 * if server role is dbcreator and it has privileges of dbcreator
	 */
	if (!has_privs_of_role(GetSessionUserId(), sysadmin) && (!IS_ROLENAME_SECURITYADMIN(granted_name)
		|| !has_privs_of_role(GetSessionUserId(), get_securityadmin_oid())) && (!IS_ROLENAME_DBCREATOR(granted_name)
						|| !has_privs_of_role(GetSessionUserId(), get_dbcreator_oid())))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Current login %s does not have permission to alter server role",
						GetUserNameFromId(GetSessionUserId(), true))));

	/*
	 * sysadmin role is not granted if grantee login has a user in one of the
	 * databases, as Babelfish only supports one dbo currently
	 */
	if (stmt->is_grant && IS_ROLENAME_SYSADMIN(granted_name) && has_user_in_db(grantee_name, &db_name))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("'sysadmin' role cannot be granted to login: a user is already created in database '%s'", db_name)));

	/* Restrict adding fixed server roles as member*/
	if (IS_BBF_FIXED_SERVER_ROLE(grantee_name))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					errmsg("Cannot use the special principal '%s'", grantee_name)));

	/*
	 * could not drop the last member of sysadmin excluding bbf_role_admin,
	 * which always needs to be its member.
	 */
	memlist = SearchSysCacheList1(AUTHMEMROLEMEM,
								  ObjectIdGetDatum(sysadmin));

	if (memlist->n_members == 2)
	{
		HeapTuple	tup1 = &memlist->members[0]->tuple;
		HeapTuple	tup2 = &memlist->members[1]->tuple;
		Oid			member1 = ((Form_pg_auth_members) GETSTRUCT(tup1))->member;
		Oid			member2 = ((Form_pg_auth_members) GETSTRUCT(tup2))->member;

		/* swap member1 with the OID of the role other than bbf_role_admin */
		member1 = (member1 == get_bbf_role_admin_oid() ? member2 : member1);

		if (member1 == grantee)
		{
			ReleaseSysCacheList(memlist);
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("Could not drop last member of sysadmin")));
		}
	}
	ReleaseSysCacheList(memlist);
}

bool
is_alter_role_stmt(GrantRoleStmt *stmt)
{
	/*
	 * The statement is ALTER ROLE if 1. There is only one grantee role 2.
	 * There is only one granted role and it's an existing babelfish db role
	 */
	if (list_length(stmt->granted_roles) != 1 || list_length(stmt->grantee_roles) != 1)
		return false;
	else
	{
		RoleSpec   *spec = (RoleSpec *) linitial(stmt->granted_roles);
		Oid			granted = get_role_oid(spec->rolename, true);

		/* Check if the granted role is an existing database role */
		if (granted == InvalidOid || get_db_principal_kind(granted, get_current_pltsql_db_name()) != BBF_ROLE)
			return false;
	}

	return true;
}

void
check_alter_role_stmt(GrantRoleStmt *stmt)
{
	Oid			granted;
	Oid			grantee;
	Oid			db_owner;
	const char *granted_name;
	const char *grantee_name;
	const char *original_user_name;
	const char *db_name = get_current_pltsql_db_name();
	RoleSpec   *granted_spec;
	RoleSpec   *grantee_spec;

	/* The grantee must be a db user or a user-defined db role */
	grantee_spec = (RoleSpec *) linitial(stmt->grantee_roles);
	grantee_name = grantee_spec->rolename;
	grantee = get_role_oid(grantee_name, false);

	/* Disallow ALTER ROLE if the grantee is not a db principal */
	if (!get_db_principal_kind(grantee, db_name))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s is not a database user or a user-defined database role",
						grantee_name)));

	/* Need to have permission on the granted role */
	granted_spec = (RoleSpec *) linitial(stmt->granted_roles);
	granted_name = granted_spec->rolename;
	granted = get_role_oid(granted_name, false);

	original_user_name = get_authid_user_ext_original_name(granted_name, db_name, false);
	Assert(original_user_name);

	db_owner = get_db_owner_oid(db_name, false);

	/* only members of db_owner can alter drop members of fixed db roles */
	if (IS_FIXED_DB_PRINCIPAL(original_user_name) &&
	    !has_privs_of_role(GetUserId(), db_owner))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Cannot alter the role '%s', because it does not exist or you do not have permission.", original_user_name)));

	/*
	 * Members of db_owner role can ALTER ANY ROLE
	 */
	if (has_privs_of_role(GetUserId(), db_owner))
		return;

	/*
	 * Members of db_securityadmin role can ALTER ANY ROLE
	 */
	if (get_db_principal_kind(granted, db_name) == BBF_ROLE &&
		has_privs_of_role(GetUserId(), get_db_securityadmin_oid(db_name, false)))
	{
		return;
	}

	/*
	 * Disallow ALTER ROLE if
	 * 1. Current login doesn't have permission on the granted role
	 * OR
	 * 2. The current user is trying to add/drop itself from the granted role
	 */
	if (!has_privs_of_role(GetSessionUserId(), granted) ||
		grantee == GetUserId())
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Current login %s does not have permission to alter role %s",
						GetUserNameFromId(GetSessionUserId(), true), granted_name)));
}

/*
 * This function checks if the given role has any members.
 * Note that this will simply return true for InvalidOid.
 */
bool
is_empty_role(Oid roleid)
{
    CatCList   *memlist;
    char       *db_name = get_cur_db_name();
    Oid         db_owner_oid;
    int         i;

    if (roleid == InvalidOid || db_name == NULL || strcmp(db_name, "") == 0)
        return true;

    memlist = SearchSysCacheList1(AUTHMEMROLEMEM,
                                  ObjectIdGetDatum(roleid));

    if (memlist->n_members == 0)
    {
        ReleaseSysCacheList(memlist);
        return true;
    }

    db_owner_oid = get_role_oid(get_db_owner_name(db_name), true);

    for (i = 0; i < memlist->n_members; i++)
    {
        HeapTuple   tup = &memlist->members[i]->tuple;
        Oid         member = ((Form_pg_auth_members) GETSTRUCT(tup))->member;

        if (member != db_owner_oid && member != get_bbf_role_admin_oid())
        {
            ReleaseSysCacheList(memlist);
            return false;
        }
    }

    ReleaseSysCacheList(memlist);

    return true;
}

PG_FUNCTION_INFO_V1(role_id);
Datum
role_id(PG_FUNCTION_ARGS)
{
	char	   *user_input;
	char	   *role_name;
	Oid result;

	user_input = text_to_cstring(PG_GETARG_TEXT_PP(0));

	if (0 != strncmp(user_input, "db_owner", 8))
		PG_RETURN_NULL();		/* don't have other roles */

	if (!get_cur_db_name())
		PG_RETURN_NULL();

	role_name = get_physical_user_name(get_cur_db_name(), user_input, false, true);

	result = get_role_oid(role_name, true);
	pfree(role_name);

	if (result == InvalidOid)
		PG_RETURN_NULL();
	else
		PG_RETURN_INT32(result);
}

/*
 * Internal function for IS_ROLEMEMBER
 */
PG_FUNCTION_INFO_V1(is_rolemember);
Datum
is_rolemember(PG_FUNCTION_ARGS)
{
	Oid			role_oid;
	Oid			principal_oid;
	Oid			cur_user_oid = GetUserId();
	Oid			db_owner_oid;
	Oid			dbo_role_oid;
	char			*role;
	char			*dc_role;
	char			*dc_principal = NULL;
	char			*physical_role_name;
	char			*physical_principal_name;
	char			*cur_db_name = get_cur_db_name();
	char			*db_owner_name;
	char			*dbo_role_name;
	int			idx;

	if (PG_ARGISNULL(0))
		PG_RETURN_NULL();

	/* Do role name mapping */
	role = text_to_cstring(PG_GETARG_TEXT_P(0));
	idx = strlen(role);
	while (idx > 0 && isspace((unsigned char) role[idx - 1]))
		role[--idx] = '\0';
	dc_role = downcase_identifier(role, strlen(role), false, false);
	physical_role_name = get_physical_user_name(cur_db_name, dc_role, false, true);
	role_oid = get_role_oid(physical_role_name, true);
	pfree(physical_role_name);

	/* If principal name is NULL, take current user instead */
	if (PG_ARGISNULL(1))
		principal_oid = cur_user_oid;
	else
	{
		/* Do principal name mapping */
		char	   *principal = text_to_cstring(PG_GETARG_TEXT_P(1));

		idx = strlen(principal);
		while (idx > 0 && isspace((unsigned char) principal[idx - 1]))
			principal[--idx] = '\0';
		dc_principal = downcase_identifier(principal, strlen(principal), false, false);
		physical_principal_name = get_physical_user_name(cur_db_name, dc_principal, false, true);
		principal_oid = get_role_oid(physical_principal_name, true);
		pfree(physical_principal_name);
	}

	/* Return 1 if given role is PUBLIC */
	if (strcmp(dc_role, "public") == 0 &&
		(principal_oid != InvalidOid || strcmp(dc_principal, "public") == 0))
		PG_RETURN_INT32(1);

	/* Return NULL if given role or principal doesn't exist */
	if (role_oid == InvalidOid || principal_oid == InvalidOid)
		PG_RETURN_NULL();

	/* Return 1 if given role and principal are the same */
	if (role_oid == principal_oid)
		PG_RETURN_INT32(1);

	db_owner_name = get_db_owner_name(cur_db_name);
	db_owner_oid = get_role_oid(db_owner_name, false);

	/*
	 * Return NULL if given role is not a real role, or if current user
	 * doesn't directly/indirectly have privilges over the given role and
	 * principal. Note that if given principal is current user or current
	 * user is member of db_owner role, we'll always have permissions.
	 */
	if (get_db_principal_kind(role_oid, cur_db_name) != BBF_ROLE ||
		((principal_oid != cur_user_oid) &&
		 (!has_privs_of_role(cur_user_oid, role_oid) ||
		  !has_privs_of_role(cur_user_oid, principal_oid)) &&
		  !has_privs_of_role(cur_user_oid, db_owner_oid)))
		PG_RETURN_NULL();

	/*
	 * Recursively check if the given principal is a member of the role, not
	 * considering superuserness
	 */
	dbo_role_name = get_dbo_role_name(cur_db_name);
	dbo_role_oid = get_role_oid(dbo_role_name, false);
	
	pfree(cur_db_name);
	pfree(db_owner_name);
	pfree(dbo_role_name);

	/* Fixed db principals cannot be member of other roles except dbo which is member of all fixed roles */
	if ((principal_oid == db_owner_oid) || (principal_oid == dbo_role_oid && !IS_FIXED_DB_PRINCIPAL(role)))
		PG_RETURN_INT32(0);
	else if (is_member_of_role_nosuper(principal_oid, role_oid))
		PG_RETURN_INT32(1);
	else
		PG_RETURN_INT32(0);
}

/*
 * To check if there are any active backends with given login
 */
bool
is_active_login(Oid role_oid)
{
	if (CountUserBackends(role_oid) == 0)
		return false;			/* If there are no backends with given role */

	return true;
}

/*
 * To check if given role is owner of any database.
 * If login found to be owner of any database then return true else false.
 */
bool
is_database_owner(Oid role_oid)
{
	Relation		db_rel;
	TableScanDesc	scan;
	HeapTuple		tuple;
	bool			is_null;
	char			*role_name;
	bool			is_owner = false;

	/* get the role name from oid */
	role_name = GetUserNameFromId(role_oid, false);

	db_rel = table_open(sysdatabases_oid, AccessShareLock);
	scan = table_beginscan_catalog(db_rel, 0, NULL);

	while ((tuple = heap_getnext(scan, ForwardScanDirection)) != NULL)
	{
		Datum owner_datum = heap_getattr(tuple, Anum_sysdatabases_owner,
										 db_rel->rd_att, &is_null);

		if (!is_null && strcmp(role_name, DatumGetCString(owner_datum)) == 0)
		{
			is_owner = true;
			break;
		}
	}

	table_endscan(scan);
	table_close(db_rel, AccessShareLock);

	return is_owner;
}


/*
 * To check if given login is already a user in one of the databases
 */
static bool
has_user_in_db(const char *login, char **db_name)
{
	Relation	bbf_authid_user_ext_rel;
	HeapTuple	tuple_user_ext;
	ScanKeyData key[3];
	TableScanDesc scan;
	NameData   *login_name;
	bool		is_null;

	/* open the table to scane */
	bbf_authid_user_ext_rel = table_open(get_authid_user_ext_oid(),
										 AccessShareLock);

	/* change the target name to NameData for search */
	login_name = (NameData *) palloc0(NAMEDATALEN);
	snprintf(login_name->data, NAMEDATALEN, "%s", login);

	/* operate scanning */
	ScanKeyInit(&key[0],
				Anum_bbf_authid_user_ext_login_name,
				BTEqualStrategyNumber, F_NAMEEQ,
				NameGetDatum(login_name));
	scan = table_beginscan_catalog(bbf_authid_user_ext_rel, 1, key);

	/* match stored, if there is a match */
	tuple_user_ext = heap_getnext(scan, ForwardScanDirection);
	if (HeapTupleIsValid(tuple_user_ext))
	{

		Datum		name = heap_getattr(tuple_user_ext, Anum_bbf_authid_user_ext_database_name,
										RelationGetDescr(bbf_authid_user_ext_rel), &is_null);

		*db_name = pstrdup(TextDatumGetCString(name));

		table_endscan(scan);
		table_close(bbf_authid_user_ext_rel, AccessShareLock);
		return true;
	}
	table_endscan(scan);
	table_close(bbf_authid_user_ext_rel, AccessShareLock);

	return false;
}

/*
 * get_fully_qualified_domain_name - Returns fully qualified domain name corresponding to
 * supplied netbios_domain by looking into sys.babelfish_domain_mapping catalog.
 * For example, if ('babel', 'babel.internal') entry is present in sys.babelfish_domain_mapping catalog,
 * and user supplies babel then it would return babel.internal. If any entry could not be found
 * then it will return simply supplied netbios_domain.
 */
static char *
get_fully_qualified_domain_name(char *netbios_domain)
{
	/* TODO: Add test cases for this mapping */
	Relation	bbf_domain_mapping_rel;
	TupleDesc	dsc;
	ScanKeyData scanKey;
	SysScanDesc scan;
	HeapTuple	tuple;
	char	   *fq_domain_name;

	bbf_domain_mapping_rel = table_open(get_bbf_domain_mapping_oid(), AccessShareLock);

	dsc = RelationGetDescr(bbf_domain_mapping_rel);

	ScanKeyEntryInitialize(&scanKey,
						   0,
						   Anum_bbf_domain_mapping_netbios_domain_name,
						   BTEqualStrategyNumber,
						   InvalidOid,
						   tsql_get_database_or_server_collation_oid_internal(false),
						   F_TEXTEQ,
						   CStringGetTextDatum(netbios_domain));

	scan = systable_beginscan(bbf_domain_mapping_rel,
							  get_bbf_domain_mapping_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);
	if (HeapTupleIsValid(tuple))
	{
		char	   *tmp;
		bool		isnull = true;
		Datum		datum = heap_getattr(tuple, Anum_bbf_domain_mapping_fq_domain_name, dsc, &isnull);

		/*
		 * If tuple is found correpsonding to supplied netbios domain name
		 * then fully qualified domain should not be null. Throw an error if
		 * it is.
		 */
		if (isnull)
		{
			systable_endscan(scan);
			table_close(bbf_domain_mapping_rel, AccessShareLock);
			ereport(ERROR,
					(errcode(ERRCODE_UNDEFINED_OBJECT),
					 errmsg("Fully qualified domain name corresponding to supplied domain %s should not be NULL.",
							netbios_domain)));
		}

		tmp = TextDatumGetCString(datum);
		fq_domain_name = str_toupper(tmp, strlen(tmp), C_COLLATION_OID);
	}
	else
	{
		/*
		 * If we could not find fully qualified domain name then assume that
		 * user has supplied fully qualified domain name and use it.
		 */
		fq_domain_name = str_toupper(netbios_domain, strlen(netbios_domain), C_COLLATION_OID);
	}

	systable_endscan(scan);
	table_close(bbf_domain_mapping_rel, AccessShareLock);

	return fq_domain_name;
}

/*
 * convertToUPN - This function is called to convert
 * domain\user to user@DOMAIN.
 */
char *
convertToUPN(char *input)
{
	char	   *pos_slash = NULL;

	if ((pos_slash = strchr(input, '\\')) != NULL)
	{
		char	   *output = NULL;
		char	   *netbios_domain_name = pnstrdup(input, (pos_slash - input));

		/*
		 * This means that provided login name is in windows format so let's
		 * update role_name with UPN format.
		 */
		output = psprintf("%s@%s",
						  str_tolower(pos_slash + 1, strlen(pos_slash + 1), C_COLLATION_OID),
						  get_fully_qualified_domain_name(netbios_domain_name));
		pfree(netbios_domain_name);
		return output;
	}
	else
		return input;
}

/*
* Utility function to validate netbios name provided by user
*/

static void
validateNetBIOS(char *netbios)
{
	int			len = strlen(netbios);
	int			i = 0;

	if (len > NETBIOS_NAME_MAX_LEN || len < NETBIOS_NAME_MIN_LEN)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_NAME),
				 errmsg("The NetBIOS name '%s' has invalid length. NetBIOS name length should be between %d and %d.",
						netbios, NETBIOS_NAME_MIN_LEN, NETBIOS_NAME_MAX_LEN)));

	if (netbios[0] == '.')
		ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						errmsg("'%s' is not a valid NetBIOS name. It must not start with '.' .", netbios)));

	while (netbios[i] != '\0')
	{
		if (netbios[i] == '\\' || netbios[i] == '/' ||
			netbios[i] == ':' || netbios[i] == '|' ||
			netbios[i] == '*' || netbios[i] == '?' ||
			netbios[i] == '<' || netbios[i] == '>' ||
			netbios[i] == '"')
			ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							errmsg("'%s' is not a valid NetBIOS name because it contains invalid characters.", netbios)));

		i++;
	}
}

/*
* Utility function to validate FQDN provided by user
*/

static void
validateFQDN(char *fqdn)
{
	int			len = strlen(fqdn);
	int			i = 1;

	if (len > FQDN_NAME_MAX_LEN || len < FQDN_NAME_MIN_LEN)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_NAME),
				 errmsg("The FQDN '%s' has invalid length. FQDN length should be between %d and %d.",
						fqdn, FQDN_NAME_MIN_LEN, FQDN_NAME_MAX_LEN)));

	if (!((fqdn[0] >= 'a' && fqdn[0] <= 'z') || (fqdn[0] >= 'A' && fqdn[0] <= 'Z') || (fqdn[0] >= '0' && fqdn[0] <= '9')))
		ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						errmsg("'%s' is not a valid FQDN. It must start with alphabetical or numeric character.", fqdn)));

	if (fqdn[len - 1] == '-' || fqdn[len - 1] == '.')
		ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						errmsg("'%s' is not a valid FQDN. The last character must not be a minus sign or a period .", fqdn)));

	while (fqdn[i] != '\0')
	{
		if (!((fqdn[i] >= 'a' && fqdn[i] <= 'z') || (fqdn[i] >= 'A' && fqdn[i] <= 'Z') || (fqdn[i] >= '0' && fqdn[i] <= '9') ||
			  (fqdn[i] == '-' || fqdn[i] == '.')))
			ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
							errmsg("'%s' is not a valid FQDN because it contains invalid characters.", fqdn)));

		i++;
	}

}

PG_FUNCTION_INFO_V1(babelfish_add_domain_mapping_entry_internal);

/*
 * babelfish_add_domain_mapping_entry_internal - Procedure to create new
 * domain mapping entry.
 */
Datum
babelfish_add_domain_mapping_entry_internal(PG_FUNCTION_ARGS)
{
	Relation	bbf_domain_mapping_rel;
	HeapTuple	tuple;
	Datum	   *new_record;
	bool	   *new_record_nulls;
	MemoryContext ccxt = CurrentMemoryContext;

	if (!pltsql_allow_windows_login)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Windows login is not supported in babelfish")));

	if (PG_ARGISNULL(0) || PG_ARGISNULL(1))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("Arguments to babelfish_add_domain_mapping_entry should not be NULL")));

	if (!has_privs_of_role(GetSessionUserId(), get_role_oid("sysadmin", false)))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Current login %s does not have permission to add new domain mapping entry",
						GetUserNameFromId(GetSessionUserId(), true))));

	/*
	 * Validate the netbios and fqdn
	 */
	validateNetBIOS(TextDatumGetCString(PG_GETARG_DATUM(0)));
	validateFQDN(TextDatumGetCString(PG_GETARG_DATUM(1)));

	bbf_domain_mapping_rel = table_open(get_bbf_domain_mapping_oid(), RowExclusiveLock);

	/* Write catalog entry */
	new_record = palloc0(sizeof(Datum) * BBF_DOMAIN_MAPPING_NUM_COLS);
	new_record_nulls = palloc0(sizeof(bool) * BBF_DOMAIN_MAPPING_NUM_COLS);

	new_record[0] = PG_GETARG_DATUM(0);
	new_record[1] = PG_GETARG_DATUM(1);

	tuple = heap_form_tuple(RelationGetDescr(bbf_domain_mapping_rel),
							new_record, new_record_nulls);

	PG_TRY();
	{
		CatalogTupleInsert(bbf_domain_mapping_rel, tuple);

		table_close(bbf_domain_mapping_rel, RowExclusiveLock);
		heap_freetuple(tuple);
		pfree(new_record);
		pfree(new_record_nulls);
	}
	PG_CATCH();
	{
		MemoryContext ectx;
		ErrorData  *edata;

		ectx = MemoryContextSwitchTo(ccxt);
		table_close(bbf_domain_mapping_rel, RowExclusiveLock);
		heap_freetuple(tuple);
		pfree(new_record);
		pfree(new_record_nulls);
		edata = CopyErrorData();
		FlushErrorState();
		MemoryContextSwitchTo(ectx);

		ereport(ERROR,
				(errcode(edata->sqlerrcode),
				 errmsg("Domain mapping entry could not be added due to following reason: %s",
						edata->message)));
	}
	PG_END_TRY();

	return (Datum) 0;
}

PG_FUNCTION_INFO_V1(babelfish_remove_domain_mapping_entry_internal);

/*
 * babelfish_remove_domain_mapping_entry_internal - Procedure to drop existing
 * domain mapping entry.
 */
Datum
babelfish_remove_domain_mapping_entry_internal(PG_FUNCTION_ARGS)
{
	Relation	bbf_domain_mapping_rel;
	ScanKeyData scanKey;
	SysScanDesc scan;
	HeapTuple	tuple;

	if (!pltsql_allow_windows_login)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Windows login is not supported in babelfish")));

	if (PG_ARGISNULL(0))
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("Argument to babelfish_remove_domain_mapping_entry should not be NULL")));

	if (!has_privs_of_role(GetSessionUserId(), get_role_oid("sysadmin", false)))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Current login %s does not have permission to remove domain mapping entry",
						GetUserNameFromId(GetSessionUserId(), true))));

	bbf_domain_mapping_rel = table_open(get_bbf_domain_mapping_oid(), RowExclusiveLock);

	ScanKeyEntryInitialize(&scanKey, 0,
						   Anum_bbf_domain_mapping_netbios_domain_name,
						   BTEqualStrategyNumber, InvalidOid,
						   tsql_get_database_or_server_collation_oid_internal(false),
						   F_TEXTEQ, PG_GETARG_DATUM(0));

	scan = systable_beginscan(bbf_domain_mapping_rel,
							  get_bbf_domain_mapping_idx_oid(),
							  true, NULL, 1, &scanKey);

	tuple = systable_getnext(scan);
	if (HeapTupleIsValid(tuple))
	{
		/* Corresponding entry found for supplied netbios dns name, delete it. */
		CatalogTupleDelete(bbf_domain_mapping_rel, &tuple->t_self);
	}
	else
	{
		systable_endscan(scan);
		table_close(bbf_domain_mapping_rel, RowExclusiveLock);
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("Domain mapping entry corresponding to supplied argument: \"%s\" could not be found.",
						TextDatumGetCString(PG_GETARG_DATUM(0)))));
	}

	systable_endscan(scan);
	table_close(bbf_domain_mapping_rel, RowExclusiveLock);
	return (Datum) 0;
}

PG_FUNCTION_INFO_V1(babelfish_truncate_domain_mapping_table_internal);
/*
 * babelfish_remove_domain_mapping_entry_internal - Deletes all domain mapping entries
 */
Datum
babelfish_truncate_domain_mapping_table_internal(PG_FUNCTION_ARGS)
{
	Relation	bbf_domain_mapping_rel;

	if (!pltsql_allow_windows_login)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("Windows login is not supported in babelfish")));

	if (!has_privs_of_role(GetSessionUserId(), get_role_oid("sysadmin", false)))
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("Current login %s does not have permission to remove domain mapping entry",
						GetUserNameFromId(GetSessionUserId(), true))));

	bbf_domain_mapping_rel = table_open(get_bbf_domain_mapping_oid(), AccessExclusiveLock);

	/* Truncate the relation */
	heap_truncate_one_rel(bbf_domain_mapping_rel);

	table_close(bbf_domain_mapping_rel, AccessExclusiveLock);
	return (Datum) 0;
}

/*
* AD does not allow user to have some special characters,
* from babelfish side, we can not connect to AD directly
* so we do not know whether the user exists in AD or not.
* From TDS endpoint, if login is created with such special
* characters, then we will throw error or else the user will
* get confused because the login will get created but they
* won't be able to connect
*/
bool
windows_login_contains_invalid_chars(char *input)
{
	char	   *pos_slash = strchr(input, '\\');

	char	   *logon_name = pos_slash + 1;

	int			i = 0;

	while (logon_name[i] != '\0')
	{
		if (logon_name[i] == '\\' || logon_name[i] == '/' ||
			logon_name[i] == '[' || logon_name[i] == ']' ||
			logon_name[i] == ';' || logon_name[i] == ':' ||
			logon_name[i] == '|' || logon_name[i] == '=' ||
			logon_name[i] == ',' || logon_name[i] == '+' ||
			logon_name[i] == '*' || logon_name[i] == '?' ||
			logon_name[i] == '<' || logon_name[i] == '>' ||
			logon_name[i] == '@')
			return true;

		i++;
	}

	return false;
}

/*
 * Extract the domain name from the orig_loginname
 */
char*
get_windows_domain_name(char* input){
	char *pos_slash = strchr(input, '\\');
	int domain_len = pos_slash - input;
	char *domain_name = palloc(domain_len+1);
	strncpy(domain_name, input, domain_len);
	domain_name[domain_len] = '\0';
	return domain_name;
}

/*
 * Check whether the domain name is supported or not
 */
bool
windows_domain_is_not_supported(char* domain_name)
{
	if(strcasecmp(domain_name, "nt service") == 0) {
		return true;
	}
	return false;
}

/**
 * Domain name checks, doesnot allow characters like "<>&*|quotes spaces"
 * */
bool
windows_domain_contains_invalid_chars(char *input)
{
	char *pos_slash = strchr(input, '\\');
	int domain_len = pos_slash - input;
	int i = 0;
	if (input == NULL)
		return true;
	while (i < domain_len)
	{
		if (input[i] == ',' || input[i] == '~' || input[i] == ':' || input[i] == '!' ||
			input[i] == '@' || input[i] == '#' || input[i] == '$' || input[i] == '%' || 
			input[i] == '_' || input[i] == '^' || input[i] == '\"' || input[i] == '\'' ||
			input[i] == '(' || input[i] == ')' || input[i] == '{' || input[i] == '}' || 
			input[i] == '\\' || input[i] == '/'|| input[i] == '<' || input[i] == '>'||
			input[i] == ' ' || input[i] == '*'|| input[i] == '|' || input[i] == '&' )
			return true;
		i++;
	}
	return false;
}

/*
 * Check whether the logon_name has a valid length or not.
 */
bool
check_windows_logon_length(char *input)
{
	char	   *pos_slash = strchr(input, '\\');
	int			logon_name_len = strlen(pos_slash + 1);

	if (logon_name_len > LOGON_NAME_MIN_LEN && logon_name_len < LOGON_NAME_MAX_LEN)
		return true;
	else
		return false;
}

PG_FUNCTION_INFO_V1(remove_createrole_from_logins);
Datum
remove_createrole_from_logins(PG_FUNCTION_ARGS)
{
	Relation	rel;
	TableScanDesc scan;
	HeapTuple	tuple;

	/* We only allow this to be called from an extension's SQL script. */
	if (!creating_extension)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("%s can only be called from an SQL script executed by CREATE/ALTER EXTENSION",
						"remove_createrole_from_logins()")));

	rel = table_open(get_authid_login_ext_oid(), AccessShareLock);
	scan = table_beginscan_catalog(rel, 0, NULL);
	tuple = heap_getnext(scan, ForwardScanDirection);

	while (HeapTupleIsValid(tuple))
	{
		Form_authid_login_ext loginform;
		char *rolname;
		loginform = (Form_authid_login_ext) GETSTRUCT(tuple);
		rolname = pstrdup(NameStr(loginform->rolname));

		/*
		 * For each login (except sysadmin and the member of sysadmin), remove
		 * createrole and createdb privileges from the logins.
		 */
		if ((strcmp(rolname, "sysadmin") != 0) && !has_privs_of_role(get_role_oid(rolname, false), get_sysadmin_oid()))
		{
			StringInfoData query;

			initStringInfo(&query);

			appendStringInfo(&query, "ALTER ROLE dummy WITH nocreaterole nocreatedb; ");
			exec_alter_role_cmd(query.data, make_rolespec_node(rolname));
			pfree(query.data);
		}
		pfree(rolname);
		tuple = heap_getnext(scan, ForwardScanDirection);
	}
	table_endscan(scan);
	table_close(rel, AccessShareLock);
	PG_RETURN_INT32(0);
}

PG_FUNCTION_INFO_V1(bbf_is_member_of_role_nosuper);
Datum
bbf_is_member_of_role_nosuper(PG_FUNCTION_ARGS)
{
	Oid	member, role;
	bool	result;

	if (PG_ARGISNULL(0) || PG_ARGISNULL(1))
		PG_RETURN_NULL();

	member = PG_GETARG_OID(0);
	role = PG_GETARG_OID(1);

	result = is_member_of_role_nosuper(member, role);

	PG_RETURN_BOOL(result);
}

char*
get_obj_role(const char *rolname)
{
	StringInfoData rolname_obj;

	initStringInfo(&rolname_obj);

	appendStringInfoString(&rolname_obj, rolname);
	appendStringInfoString(&rolname_obj, "_bbfobj");

	truncate_tsql_identifier(rolname_obj.data);

	return rolname_obj.data;
}

/*
 * Helper function to generate "ALTER ROLE db_owner ADD MEMBER ..." subcommands.
 */
static List
*gen_alter_dbowner_add_subcmds(const char *rolname, const char* dbname)
{
	StringInfoData	query;
	List		*stmt_list = NIL;
	Node		*stmt;
	int		expected_stmts = 7;
	int		i = 0;
	int		schemas = 0;
	const char	*db_owner_role = get_db_owner_role_name(dbname);
	char		*rolname_obj = get_obj_role(rolname);
	HeapTuple	tuple;
	SysScanDesc	sscan;
	ScanKeyData	skey;
	Relation	rel;

	/* If role is already member of db_owner role, do nothing */
	if (has_privs_of_role(get_role_oid(rolname, false), get_db_owner_oid(dbname, false)))
		return stmt_list;

	initStringInfo(&query);

	truncate_tsql_identifier(rolname_obj);

	/* Throw relevant error if there will be a name clash */
	if (get_role_oid(rolname_obj, true) != InvalidOid)
		ereport(ERROR,
				(errcode(ERRCODE_DUPLICATE_OBJECT),
				 errmsg("Internal role \"%s\" could not be created because a "
						"role already exists with the same name", rolname_obj)));

	appendStringInfoString(&query, "CREATE ROLE dummy; ");
	appendStringInfoString(&query, "GRANT dummy TO dummy; ");

	/* We will first transfer ownership of all the schemas owned by user */
	rel = table_open(NamespaceRelationId, AccessShareLock);

	ScanKeyInit(&skey,
				Anum_pg_namespace_nspowner,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(get_role_oid(rolname, false)));

	sscan = systable_beginscan(rel, InvalidOid, false, NULL, 1, &skey);

	while (HeapTupleIsValid(tuple = systable_getnext(sscan)))
	{
		char		  *schema_name;
		Form_pg_namespace namespaceform;

		namespaceform = (Form_pg_namespace) GETSTRUCT(tuple);
		schema_name = pstrdup(NameStr(namespaceform->nspname));

		appendStringInfo(&query, "ALTER SCHEMA %s OWNER TO %s; ", schema_name, rolname_obj);

		schemas++;
	}

	systable_endscan(sscan);
	table_close(rel, AccessShareLock);

	/* Ownership of rest of the objects will be taken care of by REASSIGN OWNED */
	appendStringInfoString(&query, "REASSIGN OWNED BY dummy TO dummy; ");
	appendStringInfoString(&query, "GRANT dummy TO dummy; ");
	appendStringInfoString(&query, "REVOKE dummy FROM dummy; ");
	appendStringInfoString(&query, "GRANT dummy TO dummy; ");
	appendStringInfoString(&query, "GRANT dummy TO dummy; ");

	expected_stmts += schemas;

	stmt_list = raw_parser(query.data, RAW_PARSE_DEFAULT);
	if (list_length(stmt_list) != expected_stmts)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected %d statements, but got %d statements after parsing",
						expected_stmts, list_length(stmt_list))));

	/* Replace dummy elements in parsetree with real values */
	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_CreateRoleStmt(stmt, rolname_obj, NULL, NULL);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, rolname_obj, db_owner_role);

	i += schemas;

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_ReassignOwnedStmt(stmt, rolname, rolname_obj);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, rolname_obj, rolname);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, rolname, db_owner_role);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, db_owner_role, rolname);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, get_dbo_role_name(dbname), rolname);

	pfree(query.data);

	if (rolname_obj)
		pfree(rolname_obj);

	return stmt_list;
}

/*
 * Helper function to generate "ALTER ROLE db_owner DROP MEMBER ..." subcommands.
 */
static List
*gen_alter_dbowner_drop_subcmds(const char *rolname, const char* dbname)
{
	StringInfoData query;
	List		*stmt_list = NIL;
	Node		*stmt;
	int			expected_stmts = 7;
	int			i = 0;
	int			schemas = 0;
	const char	*db_owner_role = get_db_owner_role_name(dbname);
	char		*rolname_obj = get_obj_role(rolname);
	HeapTuple	tuple;
	SysScanDesc sscan;
	ScanKeyData skey;
	Relation	rel;

	/* If role is already not a member of db_owner role, do nothing */
	if (!has_privs_of_role(get_role_oid(rolname, false), get_db_owner_oid(dbname, false)))
		return stmt_list;

	initStringInfo(&query);

	appendStringInfoString(&query, "REVOKE dummy FROM dummy; ");
	appendStringInfoString(&query, "REVOKE dummy FROM dummy; ");
	appendStringInfoString(&query, "GRANT dummy TO dummy; ");
	appendStringInfoString(&query, "REVOKE dummy FROM dummy; ");

	/* We will first transfer ownership of all the schemas owned by user */
	rel = table_open(NamespaceRelationId, AccessShareLock);

	ScanKeyInit(&skey,
				Anum_pg_namespace_nspowner,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(get_role_oid(rolname_obj, false)));

	sscan = systable_beginscan(rel, InvalidOid, false,
							   NULL, 1, &skey);

	while (HeapTupleIsValid(tuple = systable_getnext(sscan)))
	{
		char		  *schema_name;
		Form_pg_namespace namespaceform;

		namespaceform = (Form_pg_namespace) GETSTRUCT(tuple);
		schema_name = pstrdup(NameStr(namespaceform->nspname));

		appendStringInfo(&query, "ALTER SCHEMA %s OWNER TO %s; ", schema_name, rolname);

		schemas++;
	}

	systable_endscan(sscan);
	table_close(rel, AccessShareLock);

	/* Ownership of rest of the objects will be taken care of by REASSIGN OWNED */
	appendStringInfoString(&query, "REASSIGN OWNED BY dummy TO dummy; ");
	appendStringInfoString(&query, "DROP OWNED BY dummy CASCADE; ");
	appendStringInfoString(&query, "DROP ROLE dummy; ");

	expected_stmts += schemas;

	stmt_list = raw_parser(query.data, RAW_PARSE_DEFAULT);
	if (list_length(stmt_list) != expected_stmts)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("Expected %d statements, but got %d statements after parsing",
						expected_stmts, list_length(stmt_list))));

	/* Replace dummy elements in parsetree with real values */
	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, get_dbo_role_name(dbname), rolname);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, db_owner_role, rolname);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, rolname, db_owner_role);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_GrantRoleStmtByName(stmt, rolname_obj, rolname);

	i += schemas;

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_ReassignOwnedStmt(stmt, rolname_obj, rolname);

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_DropOwnedStmt(stmt, list_make1(rolname_obj));

	stmt = parsetree_nth_stmt(stmt_list, i++);
	update_DropRoleStmt(stmt, rolname_obj);

	pfree(query.data);

	if (rolname_obj)
		pfree(rolname_obj);

	return stmt_list;
}

/*
 * Helper function to execute "ALTER ROLE db_owner ADD/DROP MEMBER ..."
 * subcommands using ProcessUtility(). Caller should make sure
 * their inputs are sanitized to prevent unexpected behaviour.
 */
void
exec_alter_dbowner_subcmds(GrantRoleStmt *stmt)
{
	List		*parsetree_list;
	ListCell	*parsetree_item;
	RoleSpec	*grantee = linitial(stmt->grantee_roles);

	const char *rolname = grantee->rolename;
	const char *dbname = get_cur_db_name();

	if (stmt->is_grant)
		parsetree_list = gen_alter_dbowner_add_subcmds(rolname, dbname);
	else
		parsetree_list = gen_alter_dbowner_drop_subcmds(rolname, dbname);

	/* Run all subcommands */
	foreach(parsetree_item, parsetree_list)
	{
		Node	    *stmt = ((RawStmt *) lfirst(parsetree_item))->stmt;
		PlannedStmt *wrapper;

		/* need to make a wrapper PlannedStmt */
		wrapper = makeNode(PlannedStmt);
		wrapper->commandType = CMD_UTILITY;
		wrapper->canSetTag = false;
		wrapper->utilityStmt = stmt;
		wrapper->stmt_location = 0;
		wrapper->stmt_len = 0;

		/* do this step */
		ProcessUtility(wrapper,
					INTERNAL_ALTER_ROLE,
					false,
					PROCESS_UTILITY_SUBCOMMAND,
					NULL,
					NULL,
					None_Receiver,
					NULL);

		CommandCounterIncrement();
	}
}

bool
is_grantee_role_db_owner(GrantRoleStmt *stmt)
{
	if ((list_length(stmt->grantee_roles) == 1) && (list_length(stmt->granted_roles) == 1))
	{
		AccessPriv *granted = linitial(stmt->granted_roles);

		if (strcmp(granted->priv_name, get_db_owner_role_name(get_cur_db_name())) == 0)
			return true;
	}

	return false;
}

void
change_object_owner_if_db_owner()
{
	Oid		dbo_id = InvalidOid;
	Oid		db_owner_id = InvalidOid;
	StringInfoData	query;
	char		*rolname = NULL;
	char 		*obj_rolname = NULL;
	char		*cur_db_name = NULL;
	Oid		role_oid = GetUserId();
	List		*parsetree_list;
	Node		*n;
	PlannedStmt 	*wrapper;

	/* TSQL specific behavior */
	if (sql_dialect != SQL_DIALECT_TSQL || !IS_TDS_CONN())
		return;

	cur_db_name = get_cur_db_name();
	dbo_id = get_dbo_oid(cur_db_name, true);
	db_owner_id = get_db_owner_oid(cur_db_name, true);

	/* Don't change object owner if database principal is dbo or db_owner */
	if (role_oid == dbo_id || dbo_id == InvalidOid ||
		role_oid == db_owner_id || db_owner_id == InvalidOid)
		return;

	rolname = GetUserNameFromId(role_oid, true);

	if (!rolname)
		return;

	if (!user_exists_for_db(cur_db_name, rolname))
		return;

	if (!is_member_of_role(role_oid, db_owner_id))
		return;

	obj_rolname = get_obj_role(rolname);

	initStringInfo(&query);
	appendStringInfoString(&query, "REASSIGN OWNED BY dummy TO dummy");

	parsetree_list = raw_parser(query.data, RAW_PARSE_DEFAULT);

	if (list_length(parsetree_list) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
					errmsg("Expected 1 statement but got %d statements after parsing",
						list_length(parsetree_list))));

	/* Update the dummy statement with real values */
	n = parsetree_nth_stmt(parsetree_list, 0);
	update_ReassignOwnedStmt(n, rolname, obj_rolname);

	wrapper = makeNode(PlannedStmt);
	wrapper->commandType = CMD_UTILITY;
	wrapper->canSetTag = false;
	wrapper->utilityStmt = n;
	wrapper->stmt_location = 0;
	wrapper->stmt_len = 0;

	/* do this step */
	ProcessUtility(wrapper,
					"(REASSIGN OWNED )",
					false,
					PROCESS_UTILITY_SUBCOMMAND,
					NULL,
					NULL,
					None_Receiver,
					NULL);

	CommandCounterIncrement();

	pfree(query.data);

	if (obj_rolname)
		pfree(obj_rolname);
}

PG_FUNCTION_INFO_V1(bbf_is_role_member);

/*
 * The bbf_is_role_memeber function will check if a user (u1) is member of a role (r1):
 * - If role is not a member of db_owner, we will check if u1 is member of r1 role
 * - If role is a member of db_owner, we will check if u1 is member of r1_bbfobj role
 */
Datum
bbf_is_role_member(PG_FUNCTION_ARGS)
{
	char	*username;
	char	*rolename;

	Oid	db_owner_id;
	Oid	username_id;
	Oid	rolename_id;

	char	*dbname = get_cur_db_name();

	username = NameStr(*PG_GETARG_NAME(0));
	rolename = NameStr(*PG_GETARG_NAME(1));

	db_owner_id = get_role_oid(get_db_owner_name(dbname), false);
	username_id = get_role_oid(username, false);
	rolename_id = get_role_oid(rolename, false);

	if (is_member_of_role(rolename_id, db_owner_id))
	{
		Oid	obj_rolname_id = get_role_oid(get_obj_role(rolename), false);

		PG_RETURN_BOOL(is_member_of_role(username_id, obj_rolname_id));
	}
	else
	{
		PG_RETURN_BOOL(is_member_of_role(username_id, rolename_id));
	}
}

/*
 * This helper function will first check if user is member of
 * db_owner role. If it is, then we will attempt drop the linked
 * "_bbfobj" role. If it is not, this function will do nothing.
 */
static void
drop_db_owner_related_roles(Oid roleid, const char* rolname)
{
	Oid	db_owner_id;
	char	*obj_rolname = NULL;

	db_owner_id = get_db_owner_oid(get_cur_db_name(), false);

	if (is_member_of_role(roleid, db_owner_id) && (roleid != InvalidOid))
	{
		StringInfoData	query;
		List		*parsetree_list;
		Node		*n;
		PlannedStmt	*wrapper;

		initStringInfo(&query);
		appendStringInfo(&query, "DROP ROLE dummy; ");

		obj_rolname = get_obj_role(rolname);

		parsetree_list = raw_parser(query.data, RAW_PARSE_DEFAULT);

		if (list_length(parsetree_list) != 1)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg("Expected 1 statement but got %d statements after parsing",
							list_length(parsetree_list))));

		/* Update the dummy statement with real values */
		n = parsetree_nth_stmt(parsetree_list, 0);
		update_DropRoleStmt(n, obj_rolname);

		wrapper = makeNode(PlannedStmt);
		wrapper->commandType = CMD_UTILITY;
		wrapper->canSetTag = false;
		wrapper->utilityStmt = n;
		wrapper->stmt_location = 0;
		wrapper->stmt_len = 0;

		/* do this step */
		ProcessUtility(wrapper,
					   "(DROP DATABASE )",
					   false,
					   PROCESS_UTILITY_SUBCOMMAND,
					   NULL,
					   NULL,
					   None_Receiver,
					   NULL);

		pfree(query.data);
		pfree(obj_rolname);
	}
}

/* 
 * Function bbf_shdep_drop_owned_dependent_acl() is being forked from pg function shdepDropOwned()
 * Check if the object is grantor of any permission, if yes then do not allow to drop the user.
 * If not grantor, revoke the permissions from an object present in Dependent ACL list within the same database.
 */
void
bbf_shdep_drop_owned_dependent_acl(Oid roleid, DropBehavior behavior)
{
	Relation			sdepRel;
	ScanKeyData 		key[2];
	SysScanDesc 		scan;
	HeapTuple			tuple;
	bool				user_is_grantor = false;

	sdepRel = table_open(SharedDependRelationId, RowExclusiveLock);

	/* Doesn't work for pinned objects */
	if (IsPinnedObject(AuthIdRelationId, roleid))
	{
		ObjectAddress obj;
		obj.classId = AuthIdRelationId;
		obj.objectId = roleid;
		obj.objectSubId = 0;
		ereport(ERROR,
				(errcode(ERRCODE_DEPENDENT_OBJECTS_STILL_EXIST),
				 errmsg("cannot drop objects owned by %s because they are "
						"required by the database system",
						getObjectDescription(&obj, false))));
	}

	ScanKeyInit(&key[0],
				Anum_pg_shdepend_refclassid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(AuthIdRelationId));

	ScanKeyInit(&key[1],
				Anum_pg_shdepend_refobjid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(roleid));

	scan = systable_beginscan(sdepRel, SharedDependReferenceIndexId, true,
							  NULL, 2, key);

	while ((tuple = systable_getnext(scan)) != NULL)
	{
		Form_pg_shdepend sdepForm = (Form_pg_shdepend) GETSTRUCT(tuple);
		/*
		 * We only operate on shared objects and objects in the current
		 * database
		 */
		if (sdepForm->dbid != MyDatabaseId &&
			sdepForm->dbid != InvalidOid)
			break;

		if (sdepForm->deptype != SHARED_DEPENDENCY_ACL)
			break;

		/*
			* Dependencies on role grants are recorded using
			* SHARED_DEPENDENCY_ACL, but unlike a regular ACL list
			* which stores all permissions for a particular object in
			* a single ACL array, there's a separate catalog row for
			* each grant - so removing the grant just means removing
			* the entire row.
			*/
		if (sdepForm->classid != AuthMemRelationId)
		{

			if (sdepForm->classid != DefaultAclRelationId)
			{
				HeapTuple		tup;
				bool			isNull;
				Datum			aclDatum;
				Acl				*old_acl = NULL;
				Oid relOid =	sdepForm->objid;
				int cacheid =	get_object_catcache_oid(sdepForm->classid);

				tup = SearchSysCache1(cacheid, ObjectIdGetDatum(relOid));
				if (!HeapTupleIsValid(tuple))
					elog(ERROR, "cache lookup failed for relation %u", relOid);

				aclDatum = SysCacheGetAttr(cacheid, tup, get_object_attnum_acl(sdepForm->classid),
										&isNull);
				if (!isNull)
				{
					/* 
						* Check if the current user is grantor for any permission in current object acl
						* If yes then do not allow to drop the user
						*/
					const AclItem *acldat;
					old_acl = DatumGetAclPCopy(aclDatum);
					acldat = ACL_DAT(old_acl);

					for (int i = 0; i < ACL_NUM(old_acl); i++)
					{
						const AclItem *ai = &acldat[i];

						/* no need to remove if grantor */
						if (ai->ai_grantor == roleid)
							user_is_grantor = true;
					}
				}

				ReleaseSysCache(tup);
				if (!old_acl)
					pfree(old_acl);
			}
			if (!user_is_grantor)
			{
				RemoveRoleFromObjectACL(roleid,
										sdepForm->classid,
										sdepForm->objid);
			}
		}
	}

	/* Update the catalog after deleting the user if user is not grantor. */
	if (!user_is_grantor)
		remove_user_entry_from_bbf_schema_perms(roleid);

	systable_endscan(scan);
	table_close(sdepRel, RowExclusiveLock);
}

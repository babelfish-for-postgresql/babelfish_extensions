/*-------------------------------------------------------------------------
 *
 * forxml.c
 *   For XML clause support for Babel
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include "executor/spi.h"
#include "fmgr.h"
#include "utils/guc.h"
#include "lib/stringinfo.h"
#include "miscadmin.h"
#include "parser/parser.h"
#include "utils/builtins.h"
#include "utils/datum.h"
#include "utils/xml.h"
#include "utils/lsyscache.h"
#include "utils/syscache.h"
#include "utils/typcache.h"
#include "catalog/pg_type.h"
#include "catalog/namespace.h"
#include "catalog/pg_collation.h"

#include "tsql_for.h"

/* State structure for FOR XML AUTO */
typedef struct forxml_auto_state
{
	/* Metadata cache - populated on first row */
	bool			metadata_cached;
	int				num_columns;
	int			   *nest_levels;		/* nest_levels[i] = level for column i */
	char		  **table_aliases;		/* table_aliases[i] = table name for column i */
	char		  **column_names;		/* column_names[i] = original col name */

	/* Output function cache - built once in the sfunc's AUTO setup block */
	FmgrInfo	   *out_finfo;			/* Cached output function info per column */
	Oid			   *base_types;			/* Base type OID per column (after domain flattening) */
	bool			out_funcs_cached;	/* Whether output functions have been cached */

	/*
	 * T-SQL datatype conversion cache - built once in the sfunc's AUTO setup.
	 * Caches the result of update_tsql_datatype_and_val's SPI_gettype +
	 * get_namespace_oid + GetSysCacheOid2 lookups per column.
	 * 0 = no conversion needed, 1 = datetime/smalldatetime/datetime2,
	 * 2 = datetimeoffset, 3 = binary/varbinary/image/timestamp/rowversion
	 */
	int			   *tsql_convert_type;	/* Per-column T-SQL conversion type */
	bool			tsql_types_cached;	/* Whether T-SQL type cache is populated */

	/*
	 * Equality-operator cache for sibling-group detection, built once in the
	 * sfunc's AUTO setup.  Grouping in FOR XML AUTO must follow T-SQL
	 * semantics, which uses the column's type+collation equality, not byte
	 * equality of the serialized form (e.g. two rows whose parent column
	 * differs only in letter case under a case-insensitive collation must be
	 * merged).  For types with no default btree equality (xml, json, etc.) we
	 * fall back to strcmp on the serialized form.
	 */
	FmgrInfo	   *eq_finfo;			/* Per-column equality FmgrInfo */
	Oid			   *eq_collation;		/* Collation to pass to eq operator */
	bool		   *has_eq_op;			/* Does the column's type have a usable eq op? */
	int16		   *type_typlen;		/* typlen of column's base type (for datumCopy) */
	bool		   *type_typbyval;		/* typbyval of column's base type (for datumCopy) */
	bool			eq_cache_init;		/* Whether equality cache has been populated */

	/* Previous row values, stored as Datums for type-aware comparison. */
	Datum		   *prev_datums;		/* datumCopy'd previous values */
	bool		   *prev_isnull;		/* Per-column null flag for prev row */
	char		  **prev_str_values;	/* Fallback serialized prev values, used for
										 * types without a default btree equality (e.g. xml, json) */

	/* State for XML generation */
	int				max_depth;			/* Maximum nesting depth seen */
	char		  **level_to_alias;		/* level_to_alias[level] = table alias for that level */
	int			   *open_element_levels; /* Track which levels have open elements */
	bool			first_row;			/* Is this the first row? */
	bool			has_root;			/* Is there a ROOT wrapper? */
	bool			binary_base64;		/* BINARY BASE64 option flag */
} forxml_auto_state;

/*
 * Wrapper struct for FOR XML aggregate state.
 * Holds both the XML output buffer and AUTO mode state.
 */
typedef struct forxml_state
{
	StringInfo			xml_output;		/* Accumulated XML output */
	forxml_auto_state  *auto_state;		/* AUTO mode state, NULL for other modes */
	bool				has_root;		/* True if ROOT clause was specified */

	bool				ns_has_xsi;		/* True if the declarations bind xsi */

	/* Column name cache for RAW and PATH - built on the first row */
	char			  **colnames;		/* colnames[i] = XML name for column i */
	int					ncolnames;		/* Number of entries in colnames */
	Oid					colnames_rowtype;	/* Rowtype the names were built from */
	int32				colnames_typmod;	/* Typmod of that rowtype */
} forxml_state;

static StringInfo for_xml_ffunc(PG_FUNCTION_ARGS);
static void tsql_row_to_xml_raw(StringInfo state, Datum record, const char *element_name, bool binary_base64, bool elements, bool xsinil, const char *ns_decls, const char *all_ns_decls, forxml_state *fstate, MemoryContext agg_context);
static void tsql_row_to_xml_path(StringInfo state, Datum record, const char *element_name, bool binary_base64, bool xsinil, const char *ns_decls, const char *all_ns_decls, forxml_state *fstate, MemoryContext agg_context);
static void tsql_row_to_xml_auto(StringInfo state, Datum record, bool elements, bool xsinil, forxml_auto_state *auto_state, const char *ns_decls, bool ns_has_xsi, MemoryContext agg_context);
static void update_tsql_datatype_and_val(HeapTuple tuple, TupleDesc tupdesc, Oid *datatype_oid, Datum *colval, bool binary_base64, int i);
static char *tsql_escape_xml(const char *str);

/* Helper functions for XML AUTO */
static void xml_auto_parse_metadata(forxml_auto_state *auto_state, const char *metadata_str, int num_cols);
static char* auto_column_to_xml_string(Datum colval, bool isnull, HeapTuple tuple, TupleDesc tupdesc, int col_idx, forxml_auto_state *auto_state);

/*
 * tsql_escape_xml
 *
 * T-SQL variant of XML escaping for attribute values. PostgreSQL's
 * escape_xml() (used internally by map_sql_value_to_xml_value and
 * cached_value_to_xml_string) handles &, <, >, \r but not ". T-SQL
 * escapes " as &quot; in FOR XML attribute-value output (RAW, AUTO,
 * PATH). This helper adds the " → &quot; substitution on top of the
 * already XML-escaped value to match T-SQL behavior without touching
 * the engine's escape_xml().
 *
 * Fast path returns the input unchanged. Callers must compare the
 * result with the input and only pfree when they differ.
 */
static char *
tsql_escape_xml(const char *str)
{
	StringInfoData buf;
	const char *p;

	/*
	 * Fast path: if no '"' is present, no substitution is needed.  The
	 * caller will copy the bytes via appendStringInfo, so returning the
	 * original pointer avoids a per-call palloc + byte-by-byte copy on
	 * what is the common case for most data.
	 */
	if (strchr(str, '"') == NULL)
		return (char *) str;

	initStringInfo(&buf);
	for (p = str; *p; p++)
	{
		if (*p == '"')
			appendStringInfoString(&buf, "&quot;");
		else
			appendStringInfoChar(&buf, *p);
	}
	return buf.data;
}

static int	find_first_changed_level(forxml_auto_state *auto_state, HeapTuple tuple, TupleDesc tupdesc, MemoryContext agg_context);
static void close_all_elements(StringInfo state, forxml_auto_state *auto_state);
static void output_row_xml(StringInfo state, forxml_auto_state *auto_state, HeapTuple tuple, TupleDesc tupdesc, bool elements, bool xsinil, const char *ns_decls, bool ns_has_xsi, MemoryContext agg_context);
static char *cached_value_to_xml_string(Datum value, int col_idx, forxml_auto_state *auto_state, Oid orig_type);
static void init_output_func_cache(forxml_auto_state *auto_state, TupleDesc tupdesc);
static void init_tsql_type_cache(forxml_auto_state *auto_state, TupleDesc tupdesc);
static void init_eq_op_cache(forxml_auto_state *auto_state, TupleDesc tupdesc);
static void auto_preformat_value(HeapTuple tuple, TupleDesc tupdesc, Oid *datatype_oid, Datum *colval, int col_idx, forxml_auto_state *auto_state);
static bool validate_attribute_centric_col_names_xml(const char *element_name, TupleDesc tupdesc);

PG_FUNCTION_INFO_V1(tsql_query_to_xml_sfunc);

/*
 * Returns true if ns_decls declares the given namespace prefix.
 *
 * ns_decls (built by build_xmlnamespace_context) has the form
 *   xmlns:p1="uri1" xmlns:p2="uri2"
 * A URI value may itself contain spaces, '=', or even the literal substring
 * "xmlns:xsi=", so a naive strstr() can false-match inside a URI. We instead
 * walk declaration by declaration, comparing only the declared prefix name and
 * skipping over the quoted URI value.  With ignore_case the prefix matches
 * regardless of ASCII case.
 */
static bool
ns_decls_has_prefix(const char *ns_decls, const char *prefix, bool ignore_case)
{
	const char *p;
	size_t		prefix_len;

	if (ns_decls == NULL || ns_decls[0] == '\0' || prefix == NULL)
		return false;
	prefix_len = strlen(prefix);

	for (p = ns_decls; *p != '\0';)
	{
		const char *open;
		const char *close;

		/* Skip spaces between declarations */
		while (*p == ' ')
			p++;
		if (*p == '\0')
			break;

		/* A prefixed declaration starts with "xmlns:<name>=" */
		if (strncmp(p, "xmlns:", 6) == 0)
		{
			const char *name = p + 6;
			const char *eq = strchr(name, '=');

			if (eq != NULL &&
				(size_t) (eq - name) == prefix_len &&
				(ignore_case ?
				 pg_strncasecmp(name, prefix, prefix_len) == 0 :
				 strncmp(name, prefix, prefix_len) == 0))
				return true;
		}

		/* Advance past this declaration's quoted URI value */
		open = strchr(p, '"');
		if (open == NULL)
			break;				/* malformed; stop scanning */
		close = strchr(open + 1, '"');
		if (close == NULL)
			break;				/* unterminated; stop scanning */
		p = close + 1;
	}
	return false;
}

/*
 * Check the prefix of a FOR XML AUTO table alias (or table name).  T-SQL
 * checks it like a column name, and only when a namespace other than 'xml' is
 * declared, which is when ns_decls is non-empty: an 'xml' alias with an empty
 * local part or a further colon raises 6850, and any other undeclared prefix
 * raises 6846.  Called from processAutoColumns at parse analysis, so the error
 * comes also for an empty result, and at EXEC for a procedure.  The alias has
 * already been lowercased by the parser while ns_decls keeps the declared
 * case, so the prefix is matched ignoring case: an alias '[A:t]' with 'A'
 * declared must not raise 6846.
 */
void
tsql_forxml_check_auto_table_alias(const char *alias, const char *ns_decls)
{
	const char *colon;
	const char *local;
	char	   *prefix;

	if (alias == NULL || ns_decls == NULL || ns_decls[0] == '\0')
		return;
	colon = strchr(alias, ':');
	if (colon == NULL || colon == alias)
		return;

	local = colon + 1;
	prefix = pnstrdup(alias, colon - alias);
	if (strcmp(prefix, "xml") == 0)
	{
		if (local[0] == '\0' || strchr(local, ':') != NULL)
			ereport(ERROR,
					(errcode(ERRCODE_SYNTAX_ERROR),
					 errmsg(" name '%s' contains an invalid XML identifier as "
							"required by FOR XML; ':'(0x003A) is the first "
							"character at fault.", alias)));
	}
	else if (!ns_decls_has_prefix(ns_decls, prefix, true))
		ereport(ERROR,
				(errcode(ERRCODE_SYNTAX_ERROR),
				 errmsg("XML name space prefix '%s' declaration is missing for "
						"FOR XML table name '%s'.", prefix, alias)));
	pfree(prefix);
}

/*
 * Returns true when ns_decls (a string built by build_xmlnamespace_context)
 * already includes a binding for the xsi prefix to the XMLSchema-instance URI.
 *
 * Used by row-tag emission paths to skip the per-row "xmlns:xsi=..." attribute
 * that XSINIL normally adds, when the same declaration was contributed by the
 * caller's WITH XMLNAMESPACES.
 */
static bool
ns_decls_has_xsi(const char *ns_decls)
{
	return ns_decls_has_prefix(ns_decls, "xsi", false);
}

/*
 * Append an element's opening tag along with the declarations that belong on it.
 *
 * Every mode builds this tag the same way - an optional lead, the name, the xsi
 * declaration, the namespace declarations, then whatever closes the tag - and
 * only the pieces differ, so the modes share this and decide the pieces
 * themselves.
 *
 * 'lead' precedes the tag and carries the '{' sentinel that marks a ROOT element
 * for the final function.  'tail' closes it, and is empty where attributes are
 * still to be appended.  'ns_decls' is emitted when non-NULL, so a caller that
 * declares namespaces on an outer element only passes NULL here for the inner
 * ones.  'emit_xsi' is the caller's decision as well; see
 * xsi_belongs_on_element().
 */
static void
append_xml_element_open(StringInfo state, const char *lead, const char *name,
						bool emit_xsi, const char *ns_decls, const char *tail)
{
	appendStringInfo(state, "%s<%s", lead, name);

	if (emit_xsi)
		appendStringInfoString(state, " " XML_XMLNS_XSI);

	if (ns_decls)
		appendStringInfo(state, " %s", ns_decls);

	appendStringInfoString(state, tail);
}

/*
 * Does the xsi declaration belong on the element about to be emitted?
 *
 * XSINIL needs xmlns:xsi on the element carrying the nil attributes, but not when
 * the caller's WITH XMLNAMESPACES already declared xsi, and not when an element
 * further out has emitted it - T-SQL declares it once.  'declared_outside' is how
 * the caller reports that: a ROOT element in RAW and PATH, an enclosing level in
 * AUTO.
 *
 * 'ns_has_xsi' is the cached ns_decls_has_xsi() result held in the aggregate state,
 * since the declarations do not change over the rows.
 */
static bool
xsi_belongs_on_element(bool xsinil, const char *ns_decls, bool ns_has_xsi, bool declared_outside)
{
	if (!xsinil || ns_has_xsi)
		return false;

	return (ns_decls != NULL || !declared_outside);
}

/*
 * Length of the _xHHHH_ escape at p, or 0 when p does not start one.  PG
 * writes the code point with at least 4 hex digits, so a character outside
 * the BMP gives 5 or 6.
 */
static int
xml_name_escape_len(const char *p)
{
	int			n = 0;

	if (p[0] != '_' || p[1] != 'x')
		return 0;
	while (n < 6 && isxdigit((unsigned char) p[2 + n]))
		n++;
	return (n >= 4 && p[2 + n] == '_') ? n + 3 : 0;
}

/*
 * Find the next _x003A_ escape at or after p, stepping over other escapes
 * whole, so that the '_x003A_' inside '_x005F_x003A_' (a literal '_x003A_'
 * in the alias) is not taken for an encoded colon.
 */
static const char *
next_encoded_colon(const char *p)
{
	while (*p)
	{
		int			len;

		if (strncmp(p, "_x003A_", 7) == 0)
			return p;
		len = xml_name_escape_len(p);
		p += len ? len : 1;
	}
	return NULL;
}

/*
 * Restore colons in a column name produced from a 'prefix:local' alias.
 *
 * Aliases of the form 'prefix:local' get colon-encoded by
 * map_sql_identifier_to_xml_name to 'prefix_x003A_local' because ':' is not a
 * NCName character.  T-SQL preserves the colon in the output regardless of
 * whether the prefix is bound by WITH XMLNAMESPACES, so we always restore it
 * (provided there is at least one character before the encoded colon).
 *
 * When the prefix matches one declared in ns_decls, or is 'xml', additional
 * _xNNNN_ escapes within the prefix are decoded too, so the 'xml' prefix
 * (encoded by PG as '_x0078_ml') comes back as 'xml'.  Undeclared prefixes
 * keep their raw encoded form, matching T-SQL which preserves whatever the
 * alias encoded to.
 *
 * In RAW and AUTO, when no namespace other than 'xml' is in scope, T-SQL puts
 * a further 'xml:' in front of a column name that starts with 'xml:'
 * ('xml:lang' comes out as 'xml:xml:lang'), but not in front of a RAW row name
 * or an AUTO table alias.  Babelfish does not add the further 'xml:':
 *  - for a valid local part ('xml:lang', 'xml:space'), the name as given is
 *    the namespace-well-formed one.  'xml:xml:lang' has a second colon, so an
 *    XML parser rejects it: T-SQL's CAST to xml raises 9456, although its own
 *    FOR XML ... TYPE returns that name without an error.
 *  - for 'xml:', 'xml::a' and 'xml:a:b', neither form is namespace-well-formed.
 *    The name is still written as given, so that one rule covers every 'xml'
 *    name and no further prefix is added to a name that is already invalid.
 *    With a namespace other than 'xml' in scope, T-SQL rejects these names
 *    with 6850, and Babelfish does so for SELECT list aliases.
 *
 * A literal '_x003A_' in the alias is escaped by PG as '_x005F_x003A_' and
 * stays so, as T-SQL writes it in RAW and AUTO.
 *
 * Returns the input pointer when no rewrite is needed (no '_x003A_' or empty
 * prefix portion); otherwise returns a freshly palloc'd string.
 */
static char *
restore_xml_prefix_colon(char *colname, const char *ns_decls)
{
	const size_t enc_len = 7;
	char       *first;
	StringInfoData decoded_prefix;
	StringInfoData result;
	const char *p;
	size_t      raw_prefix_len;
	bool        prefix_declared = false;
	const char *read;

	if (colname == NULL)
		return colname;

	first = (char *) next_encoded_colon(colname);
	if (first == NULL)
		return colname;

	/* Raw prefix is the substring before the first encoded colon. */
	raw_prefix_len = (size_t) (first - colname);
	if (raw_prefix_len == 0)
		return colname;

	/*
	 * Decode any _xNNNN_ escapes in the prefix to get its logical form.  We
	 * use this to check for a matching xmlns:<prefix>= declaration; the
	 * declarations always store the unescaped prefix name.
	 */
	initStringInfo(&decoded_prefix);
	p = colname;
	while (p < first)
	{
		if (p + 7 <= first &&
			p[0] == '_' && p[1] == 'x' &&
			isxdigit((unsigned char) p[2]) && isxdigit((unsigned char) p[3]) &&
			isxdigit((unsigned char) p[4]) && isxdigit((unsigned char) p[5]) &&
			p[6] == '_')
		{
			char hex[5];
			long code;

			memcpy(hex, p + 2, 4);
			hex[4] = '\0';
			code = strtol(hex, NULL, 16);
			/* Only decode ASCII range; anything wider isn't a valid prefix character. */
			if (code > 0 && code < 128)
				appendStringInfoChar(&decoded_prefix, (char) code);
			else
				appendBinaryStringInfo(&decoded_prefix, p, 7);
			p += 7;
		}
		else
		{
			appendStringInfoChar(&decoded_prefix, *p);
			p++;
		}
	}

	/* 'xml' is always bound, whether or not WITH XMLNAMESPACES declares it */
	if (strcmp(decoded_prefix.data, "xml") == 0)
		prefix_declared = true;
	else if (ns_decls != NULL && ns_decls[0] != '\0')
	{
		prefix_declared = ns_decls_has_prefix(ns_decls, decoded_prefix.data, false);
	}

	/*
	 * Build the output: emit either the decoded prefix (when declared) or
	 * the raw encoded prefix (when not), then ':', then the rest of the name
	 * with subsequent _x003A_ sequences turned back into ':'.
	 */
	initStringInfo(&result);
	if (prefix_declared)
		appendBinaryStringInfo(&result, decoded_prefix.data, decoded_prefix.len);
	else
		appendBinaryStringInfo(&result, colname, raw_prefix_len);
	pfree(decoded_prefix.data);

	appendStringInfoChar(&result, ':');
	read = first + enc_len;
	while (*read)
	{
		const char *next = next_encoded_colon(read);

		if (next == NULL)
		{
			appendStringInfoString(&result, read);
			break;
		}
		appendBinaryStringInfo(&result, read, next - read);
		appendStringInfoChar(&result, ':');
		read = next + enc_len;
	}

	return result.data;
}

/*
 * XML names for the columns of the rows being emitted.
 *
 * The names come from the tuple descriptor, so they are the same for every row,
 * while working them out costs an allocation per column that the aggregate
 * context then holds until the aggregate ends.  Build them once and hand the same
 * array back for the remaining rows, as AUTO mode already does with its own
 * metadata.  The descriptor is checked anyway, so a state reused against a
 * different rowtype rebuilds rather than returning the wrong names.
 */
static char **
forxml_column_names(forxml_state *fstate, TupleDesc tupdesc, const char *all_ns_decls, MemoryContext agg_context)
{
	MemoryContext oldcontext;
	char	  **names;

	if (fstate->colnames != NULL &&
		fstate->ncolnames == tupdesc->natts &&
		fstate->colnames_rowtype == tupdesc->tdtypeid &&
		fstate->colnames_typmod == tupdesc->tdtypmod)
		return fstate->colnames;

	/*
	 * This runs during row processing, in the per-input-tuple context the
	 * executor calls the sfunc in and resets after every row, but the array
	 * and its strings are handed back to every later row, so build them in
	 * agg_context.
	 */
	oldcontext = MemoryContextSwitchTo(agg_context);

	/*
	 * Build into a local and publish it only once the loop has completed, so
	 * a failure partway through cannot leave a half-filled array that the
	 * check above would accept on a later row.
	 */
	names = (char **) palloc0(tupdesc->natts * sizeof(char *));

	for (int i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		char	   *raw;

		if (att->attisdropped)
			continue;

		raw = map_sql_identifier_to_xml_name(NameStr(att->attname), true, false);
		names[i] = restore_xml_prefix_colon(raw, all_ns_decls);

		/* restore_xml_prefix_colon may return a new buffer; free the original */
		if (names[i] != raw)
			pfree(raw);
	}

	fstate->colnames = names;
	fstate->ncolnames = tupdesc->natts;
	fstate->colnames_rowtype = tupdesc->tdtypeid;
	fstate->colnames_typmod = tupdesc->tdtypmod;

	MemoryContextSwitchTo(oldcontext);

	return fstate->colnames;
}

Datum
tsql_query_to_xml_sfunc(PG_FUNCTION_ARGS)
{
	forxml_state *fstate;
	StringInfo	state;
	Datum		record = PG_GETARG_DATUM(1);
	int			mode = PG_GETARG_INT32(2);
	char	   *element_name = PG_ARGISNULL(3) ? "row" : text_to_cstring(PG_GETARG_TEXT_PP(3));
	bool		binary_base64 = PG_GETARG_BOOL(4);
	bool		elements = false;
	bool		xsinil = false;
	char	   *root_name;
	char	   *ns_decls = NULL;
	char	   *row_ns_decls;

	MemoryContext agg_context;
	MemoryContext old_context;

	/*
	* Backward compatibility: Check argument count.
	* Old  6-argument version (deprecated_in_5_6_0): state, rec, mode, element_name, binary_base64, root_name
	* 8-argument version  (5.6.0+):                  adds elements, xsinil
	* 9-argument version  (FOR XML AUTO):            adds auto_metadata
	* 10-argument version (WITH XMLNAMESPACES):      adds ns_decls
	*/
	if (PG_NARGS() > 10)
		ereport(ERROR,
				(errcode(ERRCODE_TOO_MANY_ARGUMENTS),
				 errmsg("too many arguments")));

	if (PG_NARGS() > 6)
	{
		elements = PG_GETARG_BOOL(6);
		xsinil = PG_GETARG_BOOL(7);
	}

	/* Read namespace declarations from arg 9 (set by ANTLR layer for WITH XMLNAMESPACES) */
	if (PG_NARGS() > 9 && !PG_ARGISNULL(9))
	{
		char *raw = text_to_cstring(PG_GETARG_TEXT_PP(9));
		if (raw[0] != '\0')
			ns_decls = raw;
	}

	if (!AggCheckCallContext(fcinfo, &agg_context))
		elog(ERROR, "aggregate function called in non-aggregate context");
	old_context = MemoryContextSwitchTo(agg_context);

	if (PG_ARGISNULL(0))
	{
		/* first time setup */
		fstate = (forxml_state *) palloc0(sizeof(forxml_state));
		fstate->xml_output = makeStringInfo();
		fstate->auto_state = NULL;
		state = fstate->xml_output;
		root_name = PG_ARGISNULL(5) ? NULL : text_to_cstring(PG_GETARG_TEXT_PP(5));
		fstate->has_root = (root_name != NULL && strlen(root_name) > 0);

		/*
		 * The declarations are the same for every row, so scan them for an xsi
		 * binding once here rather than on each row that emits a tag.
		 */
		fstate->ns_has_xsi = ns_decls_has_xsi(ns_decls);

		if (fstate->has_root)
		{
			/*
			 * We need to add an extra token to the beginning so that the
			 * finalfunc knows there is a root element. When namespaces are
			 * declared, emit them on the ROOT element.
			 */
			/* This is the outermost element, so nothing above has emitted xsi */
			append_xml_element_open(state, "{", root_name,
									xsi_belongs_on_element(xsinil, ns_decls,
														  fstate->ns_has_xsi, false),
									ns_decls, ">");
		}

		/* For AUTO mode, initialize auto_state with metadata from parameter */
		if (mode == TSQL_FORXML_AUTO)
		{
			char *auto_metadata;

			if (PG_NARGS() <= 8 || PG_ARGISNULL(8))
				ereport(ERROR,
						(errcode(ERRCODE_INTERNAL_ERROR),
						 errmsg("FOR XML AUTO requires metadata parameter (9th argument)")));

			auto_metadata = text_to_cstring(PG_GETARG_TEXT_PP(8));
			if (strlen(auto_metadata) > 0)
			{
				forxml_auto_state *auto_st = (forxml_auto_state *) palloc0(sizeof(forxml_auto_state));
				auto_st->first_row = true;
				auto_st->has_root = (root_name != NULL && strlen(root_name) > 0);
				auto_st->binary_base64 = binary_base64;
				fstate->auto_state = auto_st;

				/* Parse metadata now so it's ready for the first row */
				{
					HeapTupleHeader td = DatumGetHeapTupleHeader(record);
					Oid tupType = HeapTupleHeaderGetTypeId(td);
					int32 tupTypmod = HeapTupleHeaderGetTypMod(td);
					TupleDesc tupdesc = lookup_rowtype_tupdesc(tupType, tupTypmod);
					xml_auto_parse_metadata(auto_st, auto_metadata, tupdesc->natts);

					/*
					 * Build the per-column caches once, here in agg_context.
					 * Every row reads them, while the row work below runs in
					 * the executor's per-input-tuple context, which is reset
					 * after each row.  It matters most for the FmgrInfos:
					 * fmgr_info() records the current context as fn_mcxt,
					 * which is where a function later allocates anything it
					 * caches in fn_extra, so an FmgrInfo set up in the
					 * per-input-tuple context would hand out freed memory on
					 * a later row.
					 *
					 * Order matters: init_eq_op_cache() reads base_types[],
					 * which init_output_func_cache() fills in.
					 */
					init_output_func_cache(auto_st, tupdesc);
					init_tsql_type_cache(auto_st, tupdesc);
					init_eq_op_cache(auto_st, tupdesc);

					ReleaseTupleDesc(tupdesc);
				}

				/*
				 * Restore prefix colons in column and table aliases. Done once
				 * after metadata parsing so per-row emission stays cheap. The
				 * helper handles NULL ns_decls (no WITH XMLNAMESPACES) by
				 * restoring the colon for any prefixed alias, matching T-SQL.
				 *
				 * restore_xml_prefix_colon() returns the input pointer when no
				 * rewrite is needed and a freshly palloc'd buffer otherwise;
				 * use the safe idiom "free the original only when a new buffer
				 * was returned" to avoid leaks (see RAW/PATH row paths).
				 *
				 * table_aliases[] and level_to_alias[] share pointers: at
				 * parse-time level_to_alias[level] is set to the first
				 * table_aliases[i] whose nest_levels[i] == level (see
				 * xml_auto_parse_metadata). Free the table_aliases[] entries
				 * once and rebuild level_to_alias[] afterwards from the same
				 * source, so we don't free a shared pointer twice and don't
				 * restore the same string twice.
				 */
				for (int i = 0; i < auto_st->num_columns; i++)
				{
					if (auto_st->column_names[i])
					{
						char *raw = auto_st->column_names[i];

						auto_st->column_names[i] = restore_xml_prefix_colon(raw, ns_decls);
						if (auto_st->column_names[i] != raw)
							pfree(raw);
					}
					if (auto_st->table_aliases[i])
					{
						char *raw = auto_st->table_aliases[i];

						auto_st->table_aliases[i] = restore_xml_prefix_colon(raw, ns_decls);
						if (auto_st->table_aliases[i] != raw)
							pfree(raw);
					}
				}

				/*
				 * Rebuild level_to_alias[] to point at the (possibly new)
				 * table_aliases[] entries. This mirrors how it was originally
				 * populated in xml_auto_parse_metadata and preserves the
				 * "first table_aliases[i] for each level" invariant while
				 * avoiding both a second restoration pass and dangling
				 * pointers from the earlier aliasing.
				 */
				memset(auto_st->level_to_alias, 0,
					(auto_st->max_depth + 1) * sizeof(char *));
				for (int i = 0; i < auto_st->num_columns; i++)
				{
					int lvl = auto_st->nest_levels[i];

					if (lvl > 0 && auto_st->level_to_alias[lvl] == NULL)
						auto_st->level_to_alias[lvl] = auto_st->table_aliases[i];
				}
			}
		}
	}
	else
	{
		fstate = (forxml_state *) PG_GETARG_POINTER(0);
		state = fstate->xml_output;
	}

	/*
	 * If ROOT is present, namespace declarations were already emitted on
	 * the root element. Don't pass them to row functions for re-emission.
	 */
	row_ns_decls = fstate->has_root ? NULL : ns_decls;

	/*
	 * Serialize the row in the context the executor called the sfunc in. For
	 * an aggregate that is the per-input-tuple context, which the executor
	 * resets after every input row, so the short-lived strings the row
	 * functions allocate per column and do not free (the output function's
	 * result, the XML-escaped copy of it, T-SQL datetime reformatting) are
	 * reclaimed row by row.  The helpers that keep something for a later row
	 * are passed agg_context and allocate it there.
	 *
	 * fstate->xml_output is unaffected by the switch: appendStringInfo()
	 * enlarges the buffer with repalloc(), which allocates in the chunk's own
	 * context whatever the current context is, and both the StringInfo and
	 * its initial buffer were allocated in agg_context above.
	 */
	MemoryContextSwitchTo(old_context);

	switch (mode)
	{
		case TSQL_FORXML_RAW:	/* FOR XML RAW */
			tsql_row_to_xml_raw(state, record, element_name, binary_base64, elements, xsinil, row_ns_decls, ns_decls, fstate, agg_context);
			break;
		case TSQL_FORXML_AUTO:	/* FOR XML AUTO */
			{
				forxml_auto_state *auto_state = fstate->auto_state;

				if (auto_state == NULL)
					ereport(ERROR,
							(errcode(ERRCODE_INTERNAL_ERROR),
							 errmsg("FOR XML AUTO state not initialized")));

				tsql_row_to_xml_auto(state, record, elements, xsinil, auto_state, row_ns_decls, fstate->ns_has_xsi, agg_context);
			}
			break;
		case TSQL_FORXML_PATH:	/* FOR XML PATH */
			tsql_row_to_xml_path(state, record, element_name, binary_base64, xsinil, row_ns_decls, ns_decls, fstate, agg_context);
			break;
		case TSQL_FORXML_EXPLICIT:

			/*
			 * TODO: EXPLICIT mode is quite different from the other mode and
			 * is not supported yet.
			 */
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("EXPLICIT mode is not supported")));
			break;
		default:
			/* Invalid mode, should not happen, report internal error */
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("invalid FOR XML mode")));
	}

	PG_RETURN_POINTER(fstate);
}

PG_FUNCTION_INFO_V1(tsql_query_to_xml_ffunc);

Datum
tsql_query_to_xml_ffunc(PG_FUNCTION_ARGS)
{
	StringInfo	res = for_xml_ffunc(fcinfo);

	PG_RETURN_XML_P((xmltype *) cstring_to_text_with_len(res->data, res->len));
}

PG_FUNCTION_INFO_V1(tsql_query_to_xml_text_ffunc);

Datum
tsql_query_to_xml_text_ffunc(PG_FUNCTION_ARGS)
{
	StringInfo	res = for_xml_ffunc(fcinfo);

	/* return NULL if empty result (i.e. no rows) */
	if (res->len == 0)
		PG_RETURN_NULL();

	PG_RETURN_TEXT_P(cstring_to_text_with_len(res->data, res->len));
}

static StringInfo
for_xml_ffunc(PG_FUNCTION_ARGS)
{
	StringInfo	res = makeStringInfo();
	forxml_state *fstate;
	char	   *state;
	text	   *state_text;
	text	   *pattern_text;
	Datum		root_tag_datum;
	text	   *root_tag_text;
	char	   *root_tag;

	if (PG_ARGISNULL(0))
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
					errmsg("unexpected null state in FOR XML processing")));

	fstate = (forxml_state *) PG_GETARG_POINTER(0);

	/* Handle AUTO mode: close remaining open elements */
	if (fstate->auto_state != NULL)
	{
		close_all_elements(fstate->xml_output, fstate->auto_state);
	}

	state = fstate->xml_output->data;

	if (state[0] == '{')		/* '{' indicates that root was specified, so
								 * add the corresponding end tag */
	{
		/*
		 * Using PostgreSQL's textregexsubstr() to extract the root tag name.
		 * simpler than manual regex handling and leverages PostgreSQL's 
		 * cached regex compilation and proper memory management.
		 */
		state_text = cstring_to_text(state);
		pattern_text = cstring_to_text("<([^ />]+)[^>]*>");

		/* Extract the root tag name using textregexsubstr */
		root_tag_datum = DirectFunctionCall2Coll(textregexsubstr, 
											 C_COLLATION_OID,
											 PointerGetDatum(state_text),
											 PointerGetDatum(pattern_text));

		if (DatumGetPointer(root_tag_datum) == NULL)
		{
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("unexpected error parsing xml root tag")));
		}

		root_tag_text = DatumGetTextPP(root_tag_datum);
		root_tag = text_to_cstring(root_tag_text);

		/* Copy state content (skip the '{' marker) and add closing tag */
		appendStringInfoString(res, state + 1);
		appendStringInfo(res, "</%s>", root_tag);
	}
	else
	{
		appendStringInfoString(res, state);
	}
	return res;
}

/*
 * Map an SQL row to an XML element in RAW mode.
 */
static void
tsql_row_to_xml_raw(StringInfo state, Datum record, const char *element_name, bool binary_base64, bool elements, bool xsinil, const char *ns_decls, const char *all_ns_decls, forxml_state *fstate, MemoryContext agg_context)
{
	HeapTupleHeader td;
	Oid             tupType;
	int32           tupTypmod;
	TupleDesc       tupdesc;
	HeapTupleData   tmptup;
	HeapTuple       tuple;
	bool            allnull = true;
	bool            has_root = fstate->has_root;
	bool            ns_has_xsi = fstate->ns_has_xsi;
	char          **colnames;

	td = DatumGetHeapTupleHeader(record);

	/* Extract rowtype info and find a tupdesc */
	tupType = HeapTupleHeaderGetTypeId(td);
	tupTypmod = HeapTupleHeaderGetTypMod(td);
	tupdesc = lookup_rowtype_tupdesc(tupType, tupTypmod);

	/* Build a temporary HeapTuple control structure */
	tmptup.t_len = HeapTupleHeaderGetDatumLength(td);
	tmptup.t_data = td;
	tuple = &tmptup;

	/*
	 * Empty element name without ELEMENTS mode is not allowed — attribute-centric
	 * serialization requires a row tag name.
	 */
	if (element_name[0] == '\0' && !elements)
	{
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_XML_PROCESSING_INSTRUCTION),
				 errmsg("Row tag omission (empty row tag name) cannot be used "
						"with attribute-centric FOR XML serialization.")));
	}

	colnames = forxml_column_names(fstate, tupdesc, all_ns_decls, agg_context);

	/* Output opening tag (only when element_name is non-empty) */
	if (element_name[0] != '\0')
	{
		if (elements)
		{
			/*
			 * ELEMENTS mode: <row><col>value</col></row>.
			 * When XSINIL is set, xmlns:xsi normally goes on the row tag,
			 * but when ROOT is present we already emitted it there, so
			 * suppress the per-row declaration to match T-SQL behavior.
			 */
			append_xml_element_open(state, "", element_name,
									xsi_belongs_on_element(xsinil, ns_decls, ns_has_xsi, has_root),
									ns_decls, ">");
		}
		else
		{
			/*
			 * ATTRIBUTES mode: <row col="value"/>. Nil columns are left out
			 * rather than marked, so xsi is only needed here to keep company
			 * with declarations that are already going on this tag.
			 */
			append_xml_element_open(state, "", element_name,
									ns_decls && xsi_belongs_on_element(xsinil, ns_decls, ns_has_xsi, has_root),
									ns_decls, "");
		}
	}

	for (int i = 0; i < tupdesc->natts; i++)
	{
		char       *colname;
		Datum       colval;
		bool        isnull;
		Oid         datatype_oid;
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);

		if (att->attisdropped)
			continue;

		colname = colnames[i];
		colval = heap_getattr(tuple, i + 1, tupdesc, &isnull);
		datatype_oid = att->atttypid;

		update_tsql_datatype_and_val(tuple, tupdesc, &datatype_oid, &colval, binary_base64, i);

		if (elements)
		{
			/* ELEMENTS mode output */
			/*
			 * RAW('') emits no row tag, so each column element carries what
			 * the row tag would have: xmlns:xsi for XSINIL (unless the WITH
			 * XMLNAMESPACES clause binds xsi itself) and the full set of
			 * namespace declarations. T-SQL repeats them on every column
			 * element even under ROOT, which carries them as well, so the
			 * declarations used here are all_ns_decls, not ns_decls.
			 */
			bool		row_tag_omitted = (element_name[0] == '\0');

			if (!isnull)
			{
				allnull = false;
				if (row_tag_omitted)
				{
					append_xml_element_open(state, "", colname,
											xsinil && !ns_has_xsi,
											all_ns_decls, ">");
					appendStringInfo(state, "%s</%s>",
									 map_sql_value_to_xml_value(colval, datatype_oid, true),
									 colname);
				}
				else
					appendStringInfo(state, "<%s>%s</%s>",
									 colname,
									 map_sql_value_to_xml_value(colval, datatype_oid, true),
									 colname);
			}
			else if (xsinil)
			{
				allnull = false;
				if (row_tag_omitted)
					append_xml_element_open(state, "", colname, !ns_has_xsi,
											all_ns_decls, " " XML_XSI_NIL "/>");
				else
					appendStringInfo(state, "<%s " XML_XSI_NIL "/>", colname);
			}
			/* else: ABSENT - skip NULL columns (do nothing) */
		}
		else
		{
			/* ATTRIBUTES mode output */
			if (!isnull)
			{
				appendStringInfo(state, " %s=\"%s\"",
								 colname,
								 tsql_escape_xml(map_sql_value_to_xml_value(colval, datatype_oid, true)));
			}
		}
	}

	/* Output closing tag */
	if (elements)
	{
		if (element_name[0] == '\0')
		{
			/*
			 * Empty element name with ELEMENTS: no wrapper tag needed.
			 * Just output the child elements directly, same as PATH('').
			 */
		}
		else if (allnull)
		{
			/*
			 * If all column values are NULL, produce a self-closing element
			 * like TSQL does: <row/>. Replace the '>' in the already
			 * appended opening tag with '/' and append '>'.
			 */
			state->data[state->len - 1] = '/';
			appendStringInfoChar(state, '>');
		}
		else
		{
			appendStringInfo(state, "</%s>", element_name);
		}
	}
	else
		appendStringInfoString(state, "/>");

	ReleaseTupleDesc(tupdesc);
}

/*
 * validate_attribute_centric_col_names_xml
 *	Check if the tupdesc has attribute-centric columns and if present 
 *	check the following -
 *	1. all of them are present in the starting of attribute list before any non-attribute-centric column ,
 *	2. the element_name to be not NULL for tupdesc having attribute-centric columns.
 */
static bool
validate_attribute_centric_col_names_xml(const char *element_name, TupleDesc tupdesc)
{
	bool seen_non_att_centric = false;
	bool seen_att_centric = false;
	for (int i = 0; i < tupdesc->natts; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		if (NameStr(att->attname)[0] == '@')
		{
			seen_att_centric = true;
			if(seen_non_att_centric)
				ereport(ERROR,
					(errcode(ERRCODE_INVALID_XML_PROCESSING_INSTRUCTION),
					 errmsg("Attribute-centric column '%s' must not come after a non-attribute-centric sibling in XML hierarchy in FOR XML PATH.",
					  NameStr(att->attname))));
		}
		else
			seen_non_att_centric = true;
	}

	if(seen_att_centric && (element_name && strlen(element_name) == 0))
	{
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_XML_PROCESSING_INSTRUCTION),
				 errmsg("Row tag omission (empty row tag name) cannot be used " \
				 		"with attribute-centric FOR XML serialization.")));
	}

	return seen_att_centric;
}

/*
 * Map an SQL row to an XML element in PATH mode.
 */
static void
tsql_row_to_xml_path(StringInfo state, Datum record, const char *element_name, bool binary_base64, bool xsinil, const char *ns_decls, const char *all_ns_decls, forxml_state *fstate, MemoryContext agg_context)
{
	HeapTupleHeader td;
	Oid             tupType;
	int32           tupTypmod;
	TupleDesc       tupdesc;
	HeapTupleData   tmptup;
	HeapTuple       tuple;
	bool            allnull = true;
	bool            has_att_centric = false;
	bool            first = true;
	int             inital_state_len = state->len;
	bool            has_root = fstate->has_root;
	bool            ns_has_xsi = fstate->ns_has_xsi;
	char          **colnames;

	td = DatumGetHeapTupleHeader(record);

	/* Extract rowtype info and find a tupdesc */
	tupType = HeapTupleHeaderGetTypeId(td);
	tupTypmod = HeapTupleHeaderGetTypMod(td);
	tupdesc = lookup_rowtype_tupdesc(tupType, tupTypmod);

	/* Build a temporary HeapTuple control structure */
	tmptup.t_len = HeapTupleHeaderGetDatumLength(td);
	tmptup.t_data = td;
	tuple = &tmptup;

	has_att_centric = validate_attribute_centric_col_names_xml(element_name, tupdesc);

	colnames = forxml_column_names(fstate, tupdesc, all_ns_decls, agg_context);

	/*
	 * each tuple is either contained in a "row" tag, or standalone if the
	 * element_name is an empty string.
	 *
	 * When XSINIL is set, xmlns:xsi normally goes on the row tag,
	 * but when ROOT is present we already emitted it there, so suppress
	 * the per-row declaration to match T-SQL behavior.
	 */
	if (element_name && strlen(element_name) > 0)
	{
		/* if "''" is the input path, ignore it per TSQL behavior */
		append_xml_element_open(state, "", element_name,
								xsi_belongs_on_element(xsinil, ns_decls, ns_has_xsi, has_root),
								ns_decls, has_att_centric ? "" : ">");
	}

	/* process the tuple into tags */
	for (int i = 0; i < tupdesc->natts; i++)
	{
		char	   *colname;
		Datum		colval;
		bool		isnull;
		Oid			datatype_oid;
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);

		if (att->attisdropped)
			continue;

		colname = colnames[i];
		colval = heap_getattr(tuple, i + 1, tupdesc, &isnull);
		datatype_oid = att->atttypid;

		update_tsql_datatype_and_val(tuple, tupdesc, &datatype_oid, &colval, binary_base64, i);

		if (!isnull)
		{
			allnull = false;
			if(NameStr(att->attname)[0] == '@')
			{
				appendStringInfo(state, " %s=\"%s\"",
								 NameStr(att->attname)+1,
								 tsql_escape_xml(map_sql_value_to_xml_value(colval, datatype_oid, true)));
			}
			else
			{
				if (has_att_centric && first)
				{
					appendStringInfoChar(state, '>');
					first = false;
				}
				if(strncmp(NameStr(att->attname), "?column?", 8) == 0)
				{
					/* Dont include Default Colname that is assigned by PG */
					appendStringInfo(state, "%s",
									map_sql_value_to_xml_value(colval, datatype_oid, true));
				}
				else
				{
					bool		path_empty = (element_name && strlen(element_name) == 0);

					/*
					 * PATH('') emits no row tag, so whatever would have gone
					 * on it belongs on each column element instead: xmlns:xsi
					 * for XSINIL, and the WITH XMLNAMESPACES declarations.
					 * When ROOT is present it carries them already, which is
					 * why ns_decls arrives NULL in that case.
					 */
					if (path_empty && xsinil && ns_decls && !ns_has_xsi)
						appendStringInfo(state, "<%s " XML_XMLNS_XSI " %s>%s</%s>",
										 colname, ns_decls,
										 map_sql_value_to_xml_value(colval, datatype_oid, true),
										 colname);
					else if (path_empty && xsinil && ns_decls)
						appendStringInfo(state, "<%s %s>%s</%s>",
										 colname, ns_decls,
										 map_sql_value_to_xml_value(colval, datatype_oid, true),
										 colname);
					else if (path_empty && xsinil && !has_root)
						appendStringInfo(state, "<%s " XML_XMLNS_XSI ">%s</%s>",
										 colname,
										 map_sql_value_to_xml_value(colval, datatype_oid, true),
										 colname);
					else if (path_empty && ns_decls)
						appendStringInfo(state, "<%s %s>%s</%s>",
										 colname, ns_decls,
										 map_sql_value_to_xml_value(colval, datatype_oid, true),
										 colname);
					else
						appendStringInfo(state, "<%s>%s</%s>",
										 colname,
										 map_sql_value_to_xml_value(colval, datatype_oid, true),
										 colname);
				}
			}
		}
		else if (xsinil)
		{
			/*
			* XSINIL: Output NULL columns with xsi:nil="true".
			* Skip attribute-centric columns (prefixed with '@') as
			* xsi:nil is only valid on XML elements, not on attributes.
			*/
			if (NameStr(att->attname)[0] != '@')
			{
				allnull = false;

				if (has_att_centric && first)
				{
					appendStringInfoChar(state, '>');
					first = false;
				}

				if (strncmp(NameStr(att->attname), "?column?", 8) != 0)
				{
					bool		path_empty = (element_name && strlen(element_name) == 0);

					/*
					 * Same reasoning as the non-NULL case above: with no row
					 * tag, xmlns:xsi and the WITH XMLNAMESPACES declarations
					 * both belong on the column element.
					 */
					if (path_empty && ns_decls && !ns_has_xsi)
						appendStringInfo(state, "<%s " XML_XMLNS_XSI " %s " XML_XSI_NIL "/>",
										 colname, ns_decls);
					else if (path_empty && ns_decls)
						appendStringInfo(state, "<%s %s " XML_XSI_NIL "/>",
										 colname, ns_decls);
					else if (path_empty && !has_root)
						appendStringInfo(state, "<%s " XML_XMLNS_XSI " " XML_XSI_NIL "/>", colname);
					else
						appendStringInfo(state, "<%s " XML_XSI_NIL "/>", colname);
				}
			}
		}
	}

	if (element_name && strlen(element_name) > 0)
	{
		if (has_att_centric && first)
		{
			appendStringInfoString(state, "/>");
		}
		else
		{
			if (allnull)
			{
				/*
				 * At this point, state = <output from previous rows> + '<element_name>'
				 * 
				 * If all the column values are nulls, this element should be
				 * <element_name/>, modify the already appended <element_name> to
				 * <element_name/>.
				 */
				if (state->len > inital_state_len)	/* sanity check, should always be true */
				{
					state->data[state->len - 1] = '/';
					appendStringInfoString(state, ">");
				}
			}
			else
				appendStringInfo(state, "</%s>", element_name);
		}
	}
	ReleaseTupleDesc(tupdesc);
}

static void
update_tsql_datatype_and_val(HeapTuple tuple, TupleDesc tupdesc, Oid *datatype_oid, Datum *colval, bool binary_base64, int i)
{
	char	   *typename;
	Oid			nspoid,
				tsql_datatype_oid;

	/*
	 * Below is a workaround for is_tsql_x_datatype() which does not work as
	 * expected. We compare the datatype oid of the columns with the
	 * tsql_datatype_oid and then specially handle some TSQL-specific
	 * datatypes.
	 */
	typename = SPI_gettype(tupdesc, i + 1);
	nspoid = get_namespace_oid("sys", true);
	Assert(nspoid != InvalidOid);

	tsql_datatype_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid, CStringGetDatum(typename), ObjectIdGetDatum(nspoid));

	/*
	 * tsql_datatype_oid can be different from datatype_oid when there are
	 * datatypes in different namespaces but with the same name. Examples:
	 * bigint, int, etc.
	 */
	if (tsql_datatype_oid == *datatype_oid)
	{
		/* binary datatypes are not supported */
		if (binary_base64 &&
			(strcmp(typename, "binary") == 0 ||
			 strcmp(typename, "varbinary") == 0 ||
			 strcmp(typename, "image") == 0 ||
			 strcmp(typename, "timestamp") == 0 ||
			 strcmp(typename, "rowversion") == 0))
			ereport(ERROR,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("option binary base64 is not supported")));

		/*
		 * convert datetime, smalldatetime, and datetime2 to appropriate text
		 * values, as T-SQL has a different text conversion than postgres.
		 */
		else if (strcmp(typename, "datetime") == 0 ||
				 strcmp(typename, "smalldatetime") == 0 ||
				 strcmp(typename, "datetime2") == 0)
		{
			char	   *val = SPI_getvalue(tuple, tupdesc, i + 1);
			StringInfo	format_output = makeStringInfo();

			tsql_for_datetime_format(format_output, val);
			*colval = CStringGetDatum(format_output->data);

			*datatype_oid = CSTRINGOID;
		}

		/*
		 * datetimeoffset has two behaviors: if offset is 0, just return the
		 * datetime with 'Z' at the end otherwise, append the offset
		 */
		else if (strcmp(typename, "datetimeoffset") == 0)
		{
			char	   *val = SPI_getvalue(tuple, tupdesc, i + 1);
			StringInfo	format_output = makeStringInfo();

			tsql_for_datetimeoffset_format(format_output, val);
			*colval = CStringGetDatum(format_output->data);

			*datatype_oid = CSTRINGOID;
		}
	}
}

/*
 * Reverse the period escape applied to identifiers when the metadata string
 * was built (escape_period=true was used so '.' could not collide with the
 * metadata's '.' delimiter). Decodes "_x002E_" back to '.'. Leaves "_x005F_"
 * sequences intact so an embedded "_x002E_" that is part of the producer's
 * own escape encoding is not re-decoded.
 */
static char *
unescape_period(const char *str)
{
	StringInfoData buf;
	const char *p = str;
	const char *end = str + strlen(str);

	initStringInfo(&buf);
	while (*p)
	{
		if ((end - p) >= 7 && strncmp(p, "_x005F_", 7) == 0)
		{
			/* preserve as-is so the trailing "x..." is not re-interpreted */
			appendBinaryStringInfo(&buf, p, 7);
			p += 7;
		}
		else if ((end - p) >= 7 && strncmp(p, "_x002E_", 7) == 0)
		{
			appendStringInfoChar(&buf, '.');
			p += 7;
		}
		else
		{
			appendStringInfoChar(&buf, *p);
			p++;
		}
	}
	return buf.data;
}

/*
 * Parse metadata string for XML AUTO mode.
 * Format: "level.table.colname,level.table.colname,..."
 * e.g. "1.c.CustomerID,1.c.Name,2.o.OrderID,2.o.Amount"
 */
static void
xml_auto_parse_metadata(forxml_auto_state *auto_state, const char *metadata_str, int num_cols)
{
	char *str_copy;
	char *token;
	char *saveptr;
	int col_idx = 0;

	auto_state->num_columns = num_cols;
	auto_state->nest_levels = (int *) palloc0(num_cols * sizeof(int));
	auto_state->table_aliases = (char **) palloc0(num_cols * sizeof(char *));
	auto_state->column_names = (char **) palloc0(num_cols * sizeof(char *));

	/* Storage for per-column previous-row tracking (for sibling-group detection) */
	auto_state->prev_datums = (Datum *) palloc0(num_cols * sizeof(Datum));
	auto_state->prev_isnull = (bool *) palloc0(num_cols * sizeof(bool));
	auto_state->prev_str_values = (char **) palloc0(num_cols * sizeof(char *));

	auto_state->max_depth = 0;

	/* Output function cache arrays, filled by init_output_func_cache() */
	auto_state->out_finfo = (FmgrInfo *) palloc0(num_cols * sizeof(FmgrInfo));
	auto_state->base_types = (Oid *) palloc0(num_cols * sizeof(Oid));
	auto_state->out_funcs_cached = false;

	/* T-SQL type conversion cache, filled by init_tsql_type_cache() */
	auto_state->tsql_convert_type = (int *) palloc0(num_cols * sizeof(int));
	auto_state->tsql_types_cached = false;

	str_copy = pstrdup(metadata_str);

	/* Parse comma-separated entries (names are pre-escaped, no commas in them) */
	token = strtok_r(str_copy, ",", &saveptr);
	while (token != NULL)
	{
		char *col_metadata;
		char *dot1_loc_ptr;
		char *dot2_loc_ptr;
		char *endptr;
		char *table_alias;
		char *col_name;
		long level;

		if (col_idx >= num_cols)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO metadata has more entries than column count (%d)",
							num_cols)));

		/* Splitting the col_metadata ("level.table_alias.col_name") with dot as delimiter */
		col_metadata = pstrdup(token);
		dot1_loc_ptr = strchr(col_metadata, '.');
		dot2_loc_ptr = (dot1_loc_ptr != NULL) ? strchr(dot1_loc_ptr + 1, '.') : NULL;

		if (dot1_loc_ptr == NULL || dot2_loc_ptr == NULL)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO metadata entry has invalid format: \"%s\"", token)));

		*dot1_loc_ptr = '\0';
		*dot2_loc_ptr = '\0';
		table_alias = dot1_loc_ptr + 1;
		col_name = dot2_loc_ptr + 1;

		/* Reject empty alias or column name to avoid malformed XML output */
		if (strlen(table_alias) == 0 || strlen(col_name) == 0)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO metadata entry has empty alias or column name: \"%s\"", token)));

		level = strtol(col_metadata, &endptr, 10);
		if (endptr == col_metadata || *endptr != '\0')
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO metadata has non-numeric level: \"%s\"", col_metadata)));
		if (level < 1 || level > num_cols)
			ereport(ERROR,
					(errcode(ERRCODE_INTERNAL_ERROR),
					 errmsg("FOR XML AUTO metadata has invalid level %ld", level)));
		auto_state->nest_levels[col_idx] = (int) level;

		auto_state->table_aliases[col_idx] = unescape_period(table_alias);
		auto_state->column_names[col_idx] = unescape_period(col_name);

		if (auto_state->nest_levels[col_idx] > auto_state->max_depth)
			auto_state->max_depth = auto_state->nest_levels[col_idx];

		pfree(col_metadata);

		col_idx++;
		token = strtok_r(NULL, ",", &saveptr);
	}

	pfree(str_copy);

	if (col_idx != num_cols)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("FOR XML AUTO metadata entry count (%d) does not match column count (%d)",
						col_idx, num_cols)));

	/* Allocate array to track open elements at each level */
	auto_state->open_element_levels = (int *) palloc0((auto_state->max_depth + 1) * sizeof(int));

	/* Build level-to-alias lookup array for O(1) access */
	auto_state->level_to_alias = (char **) palloc0((auto_state->max_depth + 1) * sizeof(char *));
	for (int i = 0; i < num_cols; i++)
	{
		int lvl = auto_state->nest_levels[i];
		if (lvl > 0 && auto_state->level_to_alias[lvl] == NULL)
			auto_state->level_to_alias[lvl] = auto_state->table_aliases[i];
	}

	auto_state->metadata_cached = true;
}

/*
 * auto_column_to_xml_string - Unified value-to-XML-text conversion for AUTO mode.
 *
 * Given a column's Datum and null flag, produces the XML-ready text string.
 * Handles T-SQL datetime formatting, special XSD types, and the cached fast
 * path internally.  Returns a palloc'd string, or NULL if the column is null.
 *
 * tuple/tupdesc are needed for the datetime formatting sub-path (SPI_getvalue).
 */
static char*
auto_column_to_xml_string(Datum colval, bool isnull, HeapTuple tuple, TupleDesc tupdesc, int col_idx, forxml_auto_state *auto_state)
{
	Form_pg_attribute att = TupleDescAttr(tupdesc, col_idx);
	Oid datatype_oid = att->atttypid;

	if (isnull)
		return NULL;

	/* Pre-format special types (datetime, XSD types, binary error) */
	if (auto_state != NULL && auto_state->tsql_types_cached)
		auto_preformat_value(tuple, tupdesc, &datatype_oid, &colval, col_idx, auto_state);

	return cached_value_to_xml_string(colval, col_idx, auto_state, datatype_oid);
}

/*
 * Find the first nesting level where current row differs from previous row,
 * and update per-column previous-value state in the same pass.
 *
 * Comparison uses the column type's equality operator under the column's
 * collation so that grouping follows T-SQL semantics (e.g. two rows whose
 * parent column differs only in letter case under a case-insensitive
 * collation must be merged into one parent element).  For types without a
 * default btree equality (xml, json, ...) we fall back to strcmp on the
 * serialized form, which is what the engine was doing before.
 *
 * Returns the level number where change first occurs.
 * Returns max_depth+1 if nothing changed.
 * Returns 1 if this is the first row.
 */
static int
find_first_changed_level(forxml_auto_state *auto_state, HeapTuple tuple, TupleDesc tupdesc, MemoryContext agg_context)
{
	int i;
	int first_change = auto_state->max_depth + 1;

	if (auto_state->first_row)
		return 1;

	for (i = 0; i < auto_state->num_columns; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		int level = auto_state->nest_levels[i];
		Datum curr_datum;
		bool curr_isnull;
		bool changed = false;

		if (att->attisdropped || level == 0)
			continue;

		curr_datum = heap_getattr(tuple, i + 1, tupdesc, &curr_isnull);

		/* NULL handling: two NULLs are equal, exactly one NULL is different */
		if (curr_isnull && auto_state->prev_isnull[i])
		{
			changed = false;
		}
		else if (curr_isnull != auto_state->prev_isnull[i])
		{
			changed = true;
		}
		else if (auto_state->has_eq_op[i])
		{
			/*
			 * Type-aware equality via the column's eq operator under the
			 * column's collation.  Matches T-SQL grouping semantics.
			 */
			Datum eq;

			eq = FunctionCall2Coll(&auto_state->eq_finfo[i],
									auto_state->eq_collation[i],
									auto_state->prev_datums[i],
									curr_datum);
			changed = !DatumGetBool(eq);
		}
		else
		{
			/*
			 * Fallback for types with no default btree equality: compare
			 * the serialized XML-string form.
			 */
			char *curr_str = auto_column_to_xml_string(curr_datum, curr_isnull, tuple, tupdesc, i, auto_state);
			char *prev_str = auto_state->prev_str_values[i];

			if ((curr_str == NULL) != (prev_str == NULL) ||
				(curr_str != NULL && strcmp(curr_str, prev_str) != 0))
				changed = true;

			/*
			 * Update cached prev string.  curr_str was serialized in the
			 * per-input-tuple context, which the executor resets before the
			 * next row gets here, so keep the comparison copy in the
			 * aggregate context.
			 *
			 * Copy first, free the old value after, so prev_str_values[i] is
			 * never left dangling if the copy throws.
			 */
			if (curr_str != NULL)
				auto_state->prev_str_values[i] =
					MemoryContextStrdup(agg_context, curr_str);
			else
				auto_state->prev_str_values[i] = NULL;

			if (prev_str != NULL)
				pfree(prev_str);
		}

		if (changed && level < first_change)
			first_change = level;

		/*
		 * Update prev Datum for eq-op columns.  For pass-by-reference types
		 * we must datumCopy into the aggregate context, since the source
		 * tuple will be reclaimed before the next row, and so will the
		 * per-input-tuple context this runs in.  Hence the explicit switch
		 * below.  For pass-by-value types the Datum itself is the value.
		 *
		 * datumCopy first, free old after — keeps prev_datums[i] valid if
		 * the copy throws.
		 */
		if (auto_state->has_eq_op[i])
		{
			Datum new_datum = (Datum) 0;

			if (!curr_isnull)
			{
				MemoryContext oldcontext = MemoryContextSwitchTo(agg_context);

				new_datum = datumCopy(curr_datum,
									  auto_state->type_typbyval[i],
									  auto_state->type_typlen[i]);
				MemoryContextSwitchTo(oldcontext);
			}

			if (!auto_state->prev_isnull[i] &&
				!auto_state->type_typbyval[i])
				pfree(DatumGetPointer(auto_state->prev_datums[i]));

			auto_state->prev_datums[i] = new_datum;
		}

		auto_state->prev_isnull[i] = curr_isnull;
	}

	return first_change;
}

/*
 * Close all open XML AUTO elements at the end of the result.
 */
static void
close_all_elements(StringInfo state, forxml_auto_state *auto_state)
{
	int level;

	if (auto_state == NULL)
		return;

	for (level = auto_state->max_depth; level > 0; level--)
	{
		if (auto_state->open_element_levels[level] > 0)
		{
			char *alias = auto_state->level_to_alias[level];
			if (alias != NULL)
			{
				appendStringInfo(state, "</%s>", alias);
				auto_state->open_element_levels[level] = 0;
			}
		}
	}
}

/*
 * cached_value_to_xml_string
 *
 * Fast path for converting a column value to its XML string representation.
 * Requires that auto_preformat_value() has been called first to handle
 * special types.  After pre-formatting, this function only sees either
 * CSTRINGOID (already formatted) or normal types that just need their
 * output function + XML escaping.
 */
static char *
cached_value_to_xml_string(Datum value, int col_idx, forxml_auto_state *auto_state, Oid orig_type)
{
	/*
	 * CSTRINGOID means auto_preformat_value already converted the value
	 * to a formatted C string.  Just XML-escape it directly.
	 */
	if (orig_type == CSTRINGOID)
		return escape_xml(DatumGetCString(value));

	/* Normal types: use cached output function, then escape for XML */
	return escape_xml(OutputFunctionCall(&auto_state->out_finfo[col_idx], value));
}

/*
 * Initialize the output function cache for all columns.
 * Must be called once with a valid TupleDesc before using cached_value_to_xml_string.
 */
static void
init_output_func_cache(forxml_auto_state *auto_state, TupleDesc tupdesc)
{
	for (int i = 0; i < auto_state->num_columns; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		Oid base_type;
		Oid typeOut;
		bool isvarlena;

		if (att->attisdropped)
			continue;

		base_type = getBaseType(att->atttypid);
		auto_state->base_types[i] = base_type;

		getTypeOutputInfo(base_type, &typeOut, &isvarlena);
		fmgr_info(typeOut, &auto_state->out_finfo[i]);
	}
	auto_state->out_funcs_cached = true;
}

/*
 * Initialize the equality-operator cache for all columns.
 *
 * Used by find_first_changed_level to detect sibling-group boundaries in
 * FOR XML AUTO the same way T-SQL does: via the column type's equality
 * operator under the column's collation, not byte equality of the
 * serialized output.  For types without a default btree equality we mark
 * the column as eq-less and fall back to strcmp at compare time.
 */
static void
init_eq_op_cache(forxml_auto_state *auto_state, TupleDesc tupdesc)
{
	auto_state->eq_finfo = (FmgrInfo *) palloc0(auto_state->num_columns * sizeof(FmgrInfo));
	auto_state->eq_collation = (Oid *) palloc0(auto_state->num_columns * sizeof(Oid));
	auto_state->has_eq_op = (bool *) palloc0(auto_state->num_columns * sizeof(bool));
	auto_state->type_typlen = (int16 *) palloc0(auto_state->num_columns * sizeof(int16));
	auto_state->type_typbyval = (bool *) palloc0(auto_state->num_columns * sizeof(bool));

	for (int i = 0; i < auto_state->num_columns; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		Oid base_type;
		TypeCacheEntry *tce;

		if (att->attisdropped)
			continue;

		base_type = auto_state->base_types[i];
		if (base_type == InvalidOid)
			base_type = getBaseType(att->atttypid);

		/* Capture typlen/typbyval for later datumCopy of prev row value */
		get_typlenbyval(base_type,
						&auto_state->type_typlen[i],
						&auto_state->type_typbyval[i]);

		/* Look up the type's default equality operator and its FmgrInfo */
		tce = lookup_type_cache(base_type, TYPECACHE_EQ_OPR_FINFO);
		if (OidIsValid(tce->eq_opr_finfo.fn_oid))
		{
			fmgr_info(tce->eq_opr_finfo.fn_oid, &auto_state->eq_finfo[i]);
			auto_state->has_eq_op[i] = true;
			/*
			 * Use the column's declared collation for the comparison, so
			 * case-insensitive and accent-insensitive collations group as
			 * T-SQL does.
			 */
			auto_state->eq_collation[i] = att->attcollation;
		}
		else
		{
			auto_state->has_eq_op[i] = false;
		}
	}

	auto_state->eq_cache_init = true;
}


/*
 * Initialize the T-SQL datatype conversion cache for all columns.
 * Determines once per column whether it needs special T-SQL datetime formatting.
 *
 * Looks up the OIDs of the known T-SQL types once, then compares each
 * column's atttypid directly against those OIDs.  No per-column SPI_gettype
 * or strcmp needed.
 *
 * tsql_convert_type values: 0 = no conversion, 1 = datetime, 2 = datetimeoffset,
 * 3 = binary types (error when binary_base64 is set)
 */
static void
init_tsql_type_cache(forxml_auto_state *auto_state, TupleDesc tupdesc)
{
	Oid nspoid = get_namespace_oid("sys", true);
	Oid datetime_oid;
	Oid smalldatetime_oid;
	Oid datetime2_oid;
	Oid datetimeoffset_oid;
	Oid binary_oid;
	Oid varbinary_oid;
	Oid image_oid;
	Oid bbf_timestamp_oid;
	Oid rowversion_oid;

	if (!OidIsValid(nspoid))
	{
		/*
		 * sys schema is not present in this database, so there are no
		 * T-SQL types to match against.  Mark the cache as populated so
		 * we don't redo this lookup on every row, and return without
		 * touching tsql_convert_type[].  The array was palloc0'd, so
		 * every entry is already 0 ("no conversion"), which is the
		 * correct fallback — each column will go through the regular
		 * Postgres output function path.
		 */
		auto_state->tsql_types_cached = true;
		return;
	}

	/* Look up known T-SQL type OIDs once */
	datetime_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
								   CStringGetDatum("datetime"), ObjectIdGetDatum(nspoid));
	smalldatetime_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
										CStringGetDatum("smalldatetime"), ObjectIdGetDatum(nspoid));
	datetime2_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
									CStringGetDatum("datetime2"), ObjectIdGetDatum(nspoid));
	datetimeoffset_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
										 CStringGetDatum("datetimeoffset"), ObjectIdGetDatum(nspoid));
	binary_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
								 CStringGetDatum("binary"), ObjectIdGetDatum(nspoid));
	varbinary_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
									CStringGetDatum("varbinary"), ObjectIdGetDatum(nspoid));
	image_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
								CStringGetDatum("image"), ObjectIdGetDatum(nspoid));
	bbf_timestamp_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
										CStringGetDatum("timestamp"), ObjectIdGetDatum(nspoid));
	rowversion_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
									 CStringGetDatum("rowversion"), ObjectIdGetDatum(nspoid));

	for (int i = 0; i < auto_state->num_columns; i++)
	{
		Form_pg_attribute att = TupleDescAttr(tupdesc, i);
		Oid typid;

		if (att->attisdropped)
			continue;

		typid = att->atttypid;

		if (typid == datetime_oid || typid == smalldatetime_oid || typid == datetime2_oid)
			auto_state->tsql_convert_type[i] = 1;
		else if (typid == datetimeoffset_oid)
			auto_state->tsql_convert_type[i] = 2;
		else if (typid == binary_oid || typid == varbinary_oid || typid == image_oid ||
				 typid == bbf_timestamp_oid || typid == rowversion_oid)
			auto_state->tsql_convert_type[i] = 3;
	}
	auto_state->tsql_types_cached = true;
}

/*
 * auto_preformat_value - Pre-format column values that need special handling.
 *
 * Handles all types that can't go through the simple OutputFunctionCall path:
 * - T-SQL datetime types: format with T-SQL rules (T separator, offset)
 * - T-SQL binary types with BINARY BASE64: error (not supported)
 * - XSD special types (bool, date, timestamp, bytea, xml, arrays): format
 *   via map_sql_value_to_xml_value which handles their XML Schema rules
 *
 * When a value is pre-formatted, colval is set to the formatted C string
 * and datatype_oid is set to CSTRINGOID so the serialization step knows
 * to just escape_xml it directly.
 */
static void
auto_preformat_value(HeapTuple tuple, TupleDesc tupdesc,
					 Oid *datatype_oid, Datum *colval,
					 int col_idx, forxml_auto_state *auto_state)
{
	int convert_type = auto_state->tsql_convert_type[col_idx];
	Oid base_type;

	/* T-SQL datetime / smalldatetime / datetime2 */
	if (convert_type == 1)
	{
		char *val = SPI_getvalue(tuple, tupdesc, col_idx + 1);
		StringInfo format_output;

		if (val == NULL)
			return;

		format_output = makeStringInfo();
		tsql_for_datetime_format(format_output, val);
		*colval = CStringGetDatum(format_output->data);
		*datatype_oid = CSTRINGOID;
		return;
	}

	/* T-SQL datetimeoffset */
	if (convert_type == 2)
	{
		char *val = SPI_getvalue(tuple, tupdesc, col_idx + 1);
		StringInfo format_output;

		if (val == NULL)
			return;

		format_output = makeStringInfo();
		tsql_for_datetimeoffset_format(format_output, val);
		*colval = CStringGetDatum(format_output->data);
		*datatype_oid = CSTRINGOID;
		return;
	}

	/* T-SQL binary types with BINARY BASE64 directive */
	if (convert_type == 3 && auto_state->binary_base64)
	{
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("option binary base64 is not supported")));
	}

	/*
	 * XSD special types: bool, date, timestamp, timestamptz, bytea, xml,
	 * and array domains need formatting that the simple OutputFunctionCall
	 * path can't provide.  Use map_sql_value_to_xml_value and mark as
	 * pre-formatted.
	 */
	base_type = auto_state->base_types[col_idx];
	switch (base_type)
	{
		case BOOLOID:
		case DATEOID:
		case TIMESTAMPOID:
		case TIMESTAMPTZOID:
		case BYTEAOID:
		case XMLOID:
			*colval = CStringGetDatum(map_sql_value_to_xml_value(*colval, *datatype_oid, true));
			*datatype_oid = CSTRINGOID;
			return;
		default:
			break;
	}

	if (type_is_array_domain(*datatype_oid))
	{
		*colval = CStringGetDatum(map_sql_value_to_xml_value(*colval, *datatype_oid, true));
		*datatype_oid = CSTRINGOID;
		return;
	}

	/* Normal types: no pre-formatting needed, fast path handles them */
}

/*
 * Output XML for current row in AUTO mode.
 *
 * Algorithm:
 * 1. Find the first level where values changed from previous row
 * 2. Close open elements from deepest back to the changed level
 * 3. For each level from changed level to max_depth:
 *    a. Open element tag with table alias
 *    b. Add all column attributes for that level
 *    c. If this is the deepest level with columns in this row, self-close
 *    d. Otherwise close the opening tag with ">" to allow children
 * 4. Store current values for next row comparison
 */
static void
output_row_xml(StringInfo state, forxml_auto_state *auto_state, HeapTuple tuple, TupleDesc tupdesc, bool elements, bool xsinil, const char *ns_decls, bool ns_has_xsi, MemoryContext agg_context)
{
	int first_changed_level;
	int deepest_level_in_row = auto_state->max_depth;

	/*
	 * The output-function, T-SQL type and equality caches are built once in
	 * the sfunc's AUTO setup block, in the aggregate context (see
	 * tsql_query_to_xml_sfunc).  This function runs in the executor's
	 * per-input-tuple context, which is reset after every row, so they must
	 * not be built here.
	 */
	Assert(auto_state->out_funcs_cached);
	Assert(auto_state->tsql_types_cached);
	Assert(auto_state->eq_cache_init);

	/* Find where this row differs from previous */
	first_changed_level = find_first_changed_level(auto_state, tuple, tupdesc, agg_context);

	/*
	 * If no visible column changed (all values identical to previous row),
	 * we still need to emit the deepest-level element again. The expected
	 * behavior is one leaf element per input row regardless of duplicate values.
	 */
	if (!auto_state->first_row && first_changed_level > deepest_level_in_row)
		first_changed_level = deepest_level_in_row;

	/* Close elements that have changed */
	if (!auto_state->first_row && first_changed_level <= auto_state->max_depth)
	{
		for (int level = auto_state->max_depth; level >= first_changed_level; level--)
		{
			if (auto_state->open_element_levels[level] > 0)
			{
				for (int j = 0; j < auto_state->num_columns; j++)
				{
					if (auto_state->nest_levels[j] == level && auto_state->table_aliases[j] != NULL)
					{
						appendStringInfo(state, "</%s>", auto_state->table_aliases[j]);
						auto_state->open_element_levels[level] = 0;
						break;
					}
				}
			}
		}
	}

	/*
	 * Always emit all levels down to deepest_level_in_row, even if all
	 * columns at a level are NULL.  The expected behavior is to emit empty
	 * self-closing elements for all-NULL levels (e.g. LEFT JOIN with no
	 * matching rows still produces <o><i/></o> rather than skipping those
	 * levels).
	 */

	/* Output elements for each level from first_changed_level to deepest */
	for (int level = first_changed_level; level <= deepest_level_in_row; level++)
	{
		char *table_alias = auto_state->level_to_alias[level];
		bool outermost;
		const char *tag_ns;
		bool emit_xsi;

		if (table_alias == NULL)
			continue;

		/*
		 * AUTO nests an element per level, and the declarations belong on the
		 * outermost one only: a ROOT element carries them when there is one,
		 * and a nested level inherits them from the level above.
		 */
		outermost = (!auto_state->has_root && level == 1);
		tag_ns = outermost ? ns_decls : NULL;
		emit_xsi = xsi_belongs_on_element(xsinil, tag_ns, ns_has_xsi, !outermost);

		/* As in RAW, attribute-centric output needs xsi only beside declarations */
		if (!elements)
			emit_xsi = emit_xsi && tag_ns != NULL;

		/* Open element tag */
		append_xml_element_open(state, "", table_alias, emit_xsi, tag_ns,
								elements ? ">" : "");

		/* Add all columns for this level */
		for (int i = 0; i < auto_state->num_columns; i++)
		{
			Datum colval;
			bool isnull;
			Form_pg_attribute att;

			if (auto_state->nest_levels[i] != level)
				continue;

			att = TupleDescAttr(tupdesc, i);
			if (att->attisdropped)
				continue;

			colval = heap_getattr(tuple, i + 1, tupdesc, &isnull);

			if (elements)
			{
				/* ELEMENTS mode: <colname>value</colname> */
				if (!isnull)
				{
					char *val_str = auto_column_to_xml_string(colval, isnull, tuple, tupdesc, i, auto_state);
					appendStringInfo(state, "<%s>%s</%s>",
									auto_state->column_names[i],
									val_str,
									auto_state->column_names[i]);
					/* Sanity check */
					if (val_str != NULL)
						pfree(val_str);
				}
				else if (xsinil)
				{
					appendStringInfo(state, "<%s " XML_XSI_NIL "/>",
									auto_state->column_names[i]);
				}
				/* else: ABSENT mode - skip NULL columns */
			}
			else
			{
				/* ATTRIBUTES mode: col="value" */
				if (!isnull)
				{
					char *val_str = auto_column_to_xml_string(colval, isnull, tuple, tupdesc, i, auto_state);
					char *escaped = tsql_escape_xml(val_str);
					appendStringInfo(state, " %s=\"%s\"",
									auto_state->column_names[i],
									escaped);
					/* tsql_escape_xml may return val_str unchanged on the fast path */
					if (escaped != val_str)
						pfree(escaped);
					/* Sanity check */
					if (val_str != NULL)
						pfree(val_str);
				}
			}
		}

		/* Close or self-close the element tag */
		if (elements)
		{
			/* In ELEMENTS mode, tag is already closed with ">", leave open for children or close */
			if (level == deepest_level_in_row)
				appendStringInfo(state, "</%s>", table_alias);
			/* else: leave open for child elements */
		}
		else
		{
			/* In ATTRIBUTES mode, close the opening tag */
			if (level == deepest_level_in_row)
				appendStringInfoString(state, "/>");
			else
				appendStringInfoString(state, ">");
		}

		/*
		 * Mark this level as open.  The deepest level in this row is actually
		 * closed in the same step (</alias> in ELEMENTS mode, /> in
		 * ATTRIBUTES mode) and gets reset to 0 immediately after this loop;
		 * we set it uniformly here for loop simplicity.
		 */
		auto_state->open_element_levels[level] = 1;
	}

	/* prev state already updated in find_first_changed_level */

	/* On first row, capture prev state since find_first_changed_level skipped it */
	if (auto_state->first_row)
	{
		for (int i = 0; i < auto_state->num_columns; i++)
		{
			Form_pg_attribute att = TupleDescAttr(tupdesc, i);
			Datum curr_datum;
			bool curr_isnull;

			if (att->attisdropped || auto_state->nest_levels[i] == 0)
				continue;

			curr_datum = heap_getattr(tuple, i + 1, tupdesc, &curr_isnull);

			/*
			 * Both branches cache a value for the next row to compare
			 * against, so both allocate it in the aggregate context: this
			 * runs in the per-input-tuple context, which is reset after every
			 * row.  Same reasoning as the equivalent updates in
			 * find_first_changed_level().
			 */
			if (auto_state->has_eq_op[i])
			{
				if (curr_isnull)
					auto_state->prev_datums[i] = (Datum) 0;
				else
				{
					MemoryContext oldcontext = MemoryContextSwitchTo(agg_context);

					auto_state->prev_datums[i] = datumCopy(curr_datum,
														   auto_state->type_typbyval[i],
														   auto_state->type_typlen[i]);
					MemoryContextSwitchTo(oldcontext);
				}
			}
			else
			{
				/* Fallback path: cache serialized form for strcmp */
				char	   *curr_str = auto_column_to_xml_string(curr_datum, curr_isnull, tuple, tupdesc, i, auto_state);

				if (curr_str != NULL)
					auto_state->prev_str_values[i] =
						MemoryContextStrdup(agg_context, curr_str);
				else
					auto_state->prev_str_values[i] = NULL;
			}

			auto_state->prev_isnull[i] = curr_isnull;
		}
	}

	/* The deepest output level was self-closed, so mark it as not open */
	if (deepest_level_in_row > 0)
		auto_state->open_element_levels[deepest_level_in_row] = 0;

	auto_state->first_row = false;
}

/*
 * Map an SQL row to XML in AUTO mode.
 */
static void
tsql_row_to_xml_auto(StringInfo state, Datum record, bool elements, bool xsinil, forxml_auto_state *auto_state, const char *ns_decls, bool ns_has_xsi, MemoryContext agg_context)
{
	HeapTupleHeader td;
	Oid tupType;
	int32 tupTypmod;
	TupleDesc tupdesc;
	HeapTupleData tmptup;
	HeapTuple tuple;

	td = DatumGetHeapTupleHeader(record);

	tupType = HeapTupleHeaderGetTypeId(td);
	tupTypmod = HeapTupleHeaderGetTypMod(td);
	tupdesc = lookup_rowtype_tupdesc(tupType, tupTypmod);

	tmptup.t_len = HeapTupleHeaderGetDatumLength(td);
	tmptup.t_data = td;
	tuple = &tmptup;

	/* First row: parse metadata if not already done */
	if (!auto_state->metadata_cached)
	{
		/* Metadata should have been parsed in sfunc init; if not, error */
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("FOR XML AUTO metadata not initialized")));
	}

	/* Generate hierarchical XML output */
	output_row_xml(state, auto_state, tuple, tupdesc, elements, xsinil, ns_decls, ns_has_xsi, agg_context);

	ReleaseTupleDesc(tupdesc);
}

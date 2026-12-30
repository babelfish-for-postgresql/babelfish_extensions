#include <algorithm>
#include <functional>
#include <iostream>
#include <set>
#include <strstream>
#include <string>
#include <string_view>
#include <unordered_map>

#pragma GCC diagnostic ignored "-Wattributes"

#include "antlr4-runtime.h" // antlr4-cpp-runtime
#include "tree/ParseTreeWalker.h" // antlr4-cpp-runtime
#include "tree/ParseTreeProperty.h" // antlr4-cpp-runtime
#include "support/Utf8.h"

#include "../antlr/antlr4cpp_generated_src/TSqlLexer/TSqlLexer.h"
#include "../antlr/antlr4cpp_generated_src/TSqlParser/TSqlParser.h"
#include "../antlr/antlr4cpp_generated_src/TSqlParser/TSqlParserBaseListener.h"
#include "tsqlIface.hpp"

#define LOOP_JOIN_HINT 0
#define HASH_JOIN_HINT 1
#define MERGE_JOIN_HINT 2
#define LOOP_QUERY_HINT 3
#define HASH_QUERY_HINT 4
#define MERGE_QUERY_HINT 5
#define JOIN_HINTS_INFO_VECTOR_SIZE 6

#define RAISE_ERROR_PARAMS_LIMIT 20
#define PUBLIC_ROLE_NAME "public"


#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wregister"
extern "C" {
#if 0
#include "tsqlNodes.h"
#else
#include "pltsql.h"
#include "pltsql-2.h"
#include "pltsql_node/pltsql_nodetags.h"	/* PLtsql NodeTag values — generated 
											 * by gen_pltsql_node_support.pl */
#include "pl_explain.h"
#include "session.h"
#include "multidb.h"

#include "catalog/namespace.h"
#include "catalog/pg_proc.h"
#include "parser/scansup.h"
#include "utils/builtins.h"
#include "miscadmin.h"

#include "guc.h"

#endif

#ifdef LOG // maybe already defined in elog.h, which is conflicted with grammar token LOG
#undef LOG
#endif
}
#pragma GCC diagnostic pop

using namespace std;
using namespace antlr4;
using namespace tree;

extern "C"
{
	ANTLR_result antlr_parser_cpp(const char *sourceText);

	void report_antlr_error(ANTLR_result result);

	extern PLtsql_type *parse_datatype(const char *string, int location);
	extern bool is_tsql_text_ntext_or_image_datatype(Oid oid);

	extern int CurrentLineNumber;

	extern int pltsql_curr_compile_body_position;
	extern int pltsql_curr_compile_body_lineno;

	extern bool pltsql_dump_antlr_query_graph;
	extern bool pltsql_enable_antlr_detailed_log;
	extern bool pltsql_enable_sll_parse_mode;

	extern bool pltsql_enable_tsql_information_schema;

	extern bool babelfish_dump_restore;

	extern char *column_names_to_be_delimited[];
	extern char *pg_reserved_keywords_to_be_delimited[];

	extern size_t get_num_column_names_to_be_delimited();
	extern size_t get_num_pg_reserved_keywords_to_be_delimited();
	extern char * construct_unique_index_name(char *index_name, char *relation_name);
	extern bool enable_hint_mapping;
	extern bool check_fulltext_exist(const char *schema_name, const char *table_name, const List *column_name);

	extern int escape_hatch_showplan_all;

	/* To store the time spent in ANTLR parsing for the current batch */
	extern instr_time antlr_parse_time;

	extern bool is_classic_catalog(const char *name);
}

static void toDotRecursive(ParseTree *t, const std::vector<std::string> &ruleNames, const std::string &sourceText);
class tsqlBuilder;
class PLtsql_expr_query_mutator;
class tsqlSelectStatementMutator;

// helper template function to get certain token from given context.
// use template here because there is no mid-level base class for similar contexts.
template <class T>
using GetTokenFunc = std::function <antlr4::tree::TerminalNode * (T)>;
template <class T>
using GetCtxFunc = std::function <ParserRuleContext * (T)>;

void handleBatchLevelStatement(TSqlParser::Batch_level_statementContext *ctx, tsqlSelectStatementMutator *ssm, const char *originalQuery);
bool handleITVFBody(TSqlParser::Func_body_return_select_bodyContext *body);

PLtsql_stmt_block *makeEmptyBlockStmt(int lineno);

PLtsql_stmt *makeCfl(TSqlParser::Cfl_statementContext *ctx, tsqlBuilder &builder);
PLtsql_stmt *makeSQL(ParserRuleContext *ctx);
std::vector<PLtsql_stmt *> makeAnother(TSqlParser::Another_statementContext *ctx, tsqlBuilder &builder);
PLtsql_stmt *makeExecBodyBatch(TSqlParser::Execute_body_batchContext *ctx);
PLtsql_stmt *makeExecuteStatement(TSqlParser::Execute_statementContext *ctx);
PLtsql_stmt *makeExecuteProcedure(ParserRuleContext *ctx, std::string call_type);
PLtsql_stmt *makeInsertBulkStatement(TSqlParser::Dml_statementContext *ctx);
PLtsql_stmt *makeDbccCheckidentStatement(TSqlParser::Dbcc_statementContext *ctx);
PLtsql_stmt *makeSetExplainModeStatement(TSqlParser::Set_statementContext *ctx, bool is_explain_only);
PLtsql_expr *makeTsqlExpr(const std::string &fragment, bool addSelect);
PLtsql_expr *makeTsqlExpr(ParserRuleContext *ctx, bool addSelect);
PLtsql_stmt	*makeCreateFulltextIndexStmt(TSqlParser::Create_fulltext_indexContext *ctx);
PLtsql_stmt	*makeCreatePartitionFunction(TSqlParser::Create_partition_functionContext *ctx);
PLtsql_stmt	*makeDropPartitionFunction(TSqlParser::Drop_partition_functionContext *ctx);
PLtsql_stmt	*makeCreatePartitionScheme(TSqlParser::Create_partition_schemeContext *ctx);
PLtsql_stmt	*makeDropPartitionScheme(TSqlParser::Drop_partition_schemeContext *ctx);
PLtsql_stmt	*makeDropFulltextIndexStmt(TSqlParser::Drop_fulltext_indexContext *ctx);
std::tuple<std::string, std::string, std::string> getDatabaseSchemaAndTableName(TSqlParser::Table_nameContext* tctx);
void * makeBlockStmt(ParserRuleContext *ctx, tsqlBuilder &builder);
void replaceTokenStringFromQuery(PLtsql_expr* expr, TerminalNode* tokenNode, const char* repl, ParserRuleContext *baseCtx);
void replaceCtxStringFromQuery(PLtsql_expr* expr, ParserRuleContext *ctx, const char *repl, ParserRuleContext *baseCtx);
void removeTokenStringFromQuery(PLtsql_expr* expr, TerminalNode* tokenNode, ParserRuleContext *baseCtx);
void removeCtxStringFromQuery(PLtsql_expr* expr, ParserRuleContext *ctx, ParserRuleContext *baseCtx);
void extractQueryHintsFromOptionClause(TSqlParser::Option_clauseContext *octx);
void extractTableHints(TSqlParser::With_table_hintsContext *tctx, std::string table_name);
std::string extractTableName(TSqlParser::Ddl_objectContext *ctx, TSqlParser::Table_source_itemContext *tctx);
std::string extractSchemaName(TSqlParser::Ddl_objectContext *ctx, TSqlParser::Table_source_itemContext *tctx);
void extractTableHint(TSqlParser::Table_hintContext *table_hint, std::string table_name);
void extractJoinHint(TSqlParser::Join_hintContext *join_hint, std::string table_name1, std::string table_names);
void extractJoinHintFromOption(TSqlParser::OptionContext *option);
std::string extractIndexValues(std::vector<TSqlParser::Index_valueContext *> index_valuesCtx, std::string table_name);

static void *makeBatch(TSqlParser::Tsql_fileContext *ctx, tsqlBuilder &builder);

static void process_execsql_destination(TSqlParser::Dml_statementContext *ctx, PLtsql_stmt_execsql *stmt);
static void process_execsql_remove_unsupported_tokens(TSqlParser::Dml_statementContext *ctx, PLtsql_expr_query_mutator *exprMutator);
static void post_process_merge_statement(TSqlParser::Merge_statementContext *mctx, PLtsql_expr *sqlstmt, PLtsql_expr_query_mutator *exprMutator);
static bool post_process_create_table(TSqlParser::Create_tableContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx);
static bool post_process_alter_table(TSqlParser::Alter_tableContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx);
static bool post_process_create_index(TSqlParser::Create_indexContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx);
static bool post_process_create_spatial_index(TSqlParser::Create_spatial_indexContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx);
static bool post_process_create_database(TSqlParser::Create_databaseContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx);
static bool post_process_create_type(TSqlParser::Create_typeContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx);
static void post_process_table_source(TSqlParser::Table_source_itemContext *ctx, PLtsql_expr *expr, ParserRuleContext *baseCtx, List *column_name = NULL, bool is_freetext_predicate = false);
static void post_process_declare_cursor_statement(PLtsql_stmt_decl_cursor *stmt, TSqlParser::Declare_cursorContext *ctx, tsqlBuilder &builder);
static void post_process_declare_table_statement(PLtsql_stmt_decl_table *stmt, TSqlParser::Table_type_definitionContext *ctx);
static bool check_freetext_predicate(TSqlParser::Search_conditionContext *ctx, List **column_name);
static PLtsql_var *lookup_cursor_variable(const char *varname);
static PLtsql_var *build_cursor_variable(const char *curname, int lineno);
static int read_extended_cursor_option(TSqlParser::Declare_cursor_optionsContext *ctx, int current_cursor_option);
static PLtsql_stmt *makeDeclTableStmt(PLtsql_variable *var, PLtsql_type *type, int lineno);
static void *makeReturnQueryStmt(TSqlParser::Select_statement_standaloneContext *ctx, bool itvf);
static PLtsql_stmt *makeSpStatement(const std::string& sp_name, TSqlParser::Execute_statement_argContext *sp_args, int lineno, int return_code_dno);
static void makeSpParams(TSqlParser::Execute_statement_argContext *ctx, std::vector<tsql_exec_param *> &params);
static tsql_exec_param *makeSpParam(TSqlParser::Execute_statement_arg_namedContext *ctx);
static tsql_exec_param *makeSpParam(TSqlParser::Execute_statement_arg_unnamedContext *ctx);
static int getVarno(tree::TerminalNode *localID);
static int check_assignable(tree::TerminalNode *localID);
static void check_dup_declare(const char *name);
static bool is_sp_proc(const std::string& func_proc_name);
static bool string_matches(const char *str, const char *pattern);
static void check_param_type(tsql_exec_param *param, bool is_output, Oid typoid, const char *param_str);
static PLtsql_expr *getNthParamExpr(std::vector<tsql_exec_param *> &params, size_t n);
static const char* rewrite_assign_operator(tree::TerminalNode *aop);
TSqlParser::Query_specificationContext *get_query_specification(TSqlParser::Select_statementContext *sctx);
static bool is_top_level_query_specification(TSqlParser::Query_specificationContext *ctx);
static bool is_quotation_needed_for_column_alias(TSqlParser::Column_aliasContext *ctx);
static bool is_compiling_create_function();
static void process_query_specification(TSqlParser::Query_specificationContext *qctx, PLtsql_expr_query_mutator *mutator, bool process_local_id_assignment);
static void process_select_statement(TSqlParser::Select_statementContext *selectCtx, PLtsql_expr_query_mutator *mutator);
static void validate_forxml_clause(TSqlParser::Select_statementContext *selectCtx);
static void process_select_statement_standalone(TSqlParser::Select_statement_standaloneContext *standaloneCtx, PLtsql_expr_query_mutator *mutator, tsqlBuilder &builder);
template <class T> static std::string rewrite_object_name_with_omitted_db_and_schema_name(T ctx, GetCtxFunc<T> getDatabase, GetCtxFunc<T> getSchema, GetCtxFunc<T> getObject);
template <class T> static std::string rewrite_information_schema_to_information_schema_tsql(T ctx, GetCtxFunc<T> getSchema);
template <class T> static std::string rewrite_column_name_with_omitted_schema_name(T ctx, GetCtxFunc<T> getSchema, GetCtxFunc<T> getTableName);
template <class T> static void rewrite_geospatial_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t geospatial_start_index);
template <class T> static void rewrite_geospatial_col_ref_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t geospatial_start_index);
template <class T> static void rewrite_geospatial_func_ref_no_arg_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t geospatial_start_index);
template <class T> static void rewrite_dot_func_ref_args_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t start_index, size_t arg_list_start_index, size_t arg_list_stop_index);
template <class T> static void rewrite_function_call_dot_func_ref_args(T ctx);
template <class T> static void rewrite_function_call_geospatial_func_ref_no_arg(T ctx);
template <class T> static bool is_in_spatial_predicate_context(T ctx);
template <class T> static bool is_spatial_predicate_eq_one(T ctx);
template <class T> static bool extract_distance_predicate_info(T ctx, std::string &comp_operator, std::string &comp_value, bool &dist_on_lhs_out);
static bool operand_is_spatial_method(antlr4::ParserRuleContext *operand, antlr4::ParserRuleContext *ctx);
static int handleLocalIdQuoted(const size_t entry_first, const std::string entry_second, const size_t lower_bound, const size_t upper_bound, const int local_index_offset,
							   const std::vector<std::pair<int, int>> arg_offset_list, std::vector<size_t> &keysToRemove, std::string &expr);
static void handleRewrittenDotContext(const std::string str, const size_t lower_bound, const size_t upper_bound, const size_t lower_bound_2, const bool exec_block_never, const bool exec_block_always,
									  std::map<size_t, pair<std::string, std::string>> &rewritten_query_fragment, std::vector<std::pair<int, int>> &arg_offset_list,
									  std::vector<size_t> &keysToRemove, std::string &expr, int &index, int &offset1, int &offset2);
static void handleGeospatialFunctionsInFunctionCall(TSqlParser::Function_callContext *ctx);
static void handleXMLFunctionsInFunctionCall(TSqlParser::Function_callContext *ctx);
static void handleClrUdtFuncCall(TSqlParser::Clr_udt_func_callContext *ctx);
static void handleFullColumnNameCtx(TSqlParser::Full_column_nameContext *ctx);
template<class T> static void handleGeospatialContextLocalId(T ctx, const std::string ctx_str, TSqlParser::Method_callContext *method, const size_t geospatial_start_index, int &offset1, std::string &expr);
static bool does_object_name_need_delimiter(TSqlParser::IdContext *id);
static std::string delimit_identifier(TSqlParser::IdContext *id);
static bool does_msg_exceeds_params_limit(const std::string& msg);
static std::string getIDName(TerminalNode *dq, TerminalNode *sb, TerminalNode *id);
static ANTLR_result antlr_parse_query(const char *sourceText, bool useSSLParsing);
std::string rewriteDoubleQuotedString(const std::string strDoubleQuoted);
std::string escapeDoubleQuotes(const std::string strWithDoubleQuote);
static bool in_execute_body_batch = false;
static bool in_execute_body_batch_parameter = false;
static const std::string fragment_SELECT_prefix = "SELECT "; // fragment prefix for expressions
static const std::string fragment_EXEC_prefix   = "EXEC ";   // fragment prefix for execute_body_batch
static const std::string fragment_CAST_prefix   = "CAST(";   // fragment prefix for XML functions
static PLtsql_stmt *makeChangeDbOwnerStatement(TSqlParser::Alter_authorizationContext *ctx);
static PLtsql_stmt *makeAlterDatabaseStatement(TSqlParser::Alter_databaseContext *ctx);
static void handleFloatWithoutExponent(TSqlParser::ConstantContext *ctx); 
static void handleTableConstraintWithoutComma(TSqlParser::Column_def_table_constraintsContext *ctx);
static void handleBitNotOperator(TSqlParser::Unary_op_exprContext *ctx);
static void handleBitOperators(TSqlParser::Plus_minus_bit_exprContext *ctx);
static void handleModuloOperator(TSqlParser::Mult_div_percent_exprContext *ctx);
static void handleAtAtVarInPredicate(TSqlParser::PredicateContext *ctx);
static void handleOrderByOffsetFetch(TSqlParser::Order_by_clauseContext *ctx);
static void rewrite_string_agg_query(TSqlParser::STRING_AGGContext *ctx);
static bool setSysSchema = false;
static void rewrite_function_trim_to_sys_trim(TSqlParser::TRIMContext *ctx);
static bool isAtAtUserVarName(const std::string name);
static bool isDelimitedAtAtUserVarName(const std::string name);
static void handleLocal_id(TSqlParser::Local_idContext *ctx, bool inSqlObject);
static std::string delimitIfAtAtUserVarName(const std::string name);
static void CheckDeclareAtAtGlobalVarName(const std::string name, int lineNr);
static antlr4::tree::TerminalNode *getTokenFromFunctionOption(TSqlParser::Function_optionContext* o);
static void validateXMLNodeFunctionArg(TSqlParser::Xml_nodes_methodContext *ctx);	

/*
 * Structure / Utility function for general purpose of query string modification
 *
 * The difficulty of query string modification is that, upper-level general grammar (i.e. dml_clause, ddl_clause, ...)
 * actually creates PLtsql_stmt but logic of query modification is available in low-level fine-grained grammar (i.e. full_object_name, select_list, ...)
 * We can't modify the query string in enter/exit function of low-level grammar because it may append query string in middle of query
 * so it may lead to inconsistency between query string and token index information obtained from ANTLR parser.
 * (i.e. if we rewrite "SELECT 'a'=1 from T" to "SELECT 1 as 'a' FROM T", T appears poisition 22 after rewriting but ANTLR token still keeps position 19)
 *
 * To resolve this issue, each low-level grammar just register rewritten-query-fragement to a map (rewritten_query_fragment)
 * and all the rewriting will be done by upper-level grammar rule at once by using PLtsql_expr_query_mutator
 *
 * Here is general code snippet (but different patterns in specific query statement like itvf, batch-level statement)
 *
 * void enterUpperLevelGrammar() { // DML, DDL, ...
 *   ...
 *   clear_rewritten_query_fragment(); // clean-up before collecting rewriting information
 * }
 *
 * void exitLowLevelGrammar() { // fine-grained grammar needs actual rewirting
 *   ...
 *   // register rewritten query
 *   rewritten_query_fragment.emplace(std::make_pair(original_string_position, std::make_pair(original_string, rewritten_string));
 * }
 *
 * void exitUpperLevelGrammar() {
 *   ...
 *   PLtsql_expr* expr = ...; acutal payload query string for PLtsql_stmt;
 *   PLtsql_expr_query_mutator mutator(expr, ctx);
 *
 *   add_rewritten_query_fragment_to_mutator(&mutator); // move information of rewritten_query_fragment to mutator.
 *
 *   mutator.run(); // expr->query will be rewitten here
 *   clear_rewritten_query_fragment();
 * }
 */

// general-purpose map to store query fragement which needs to be rewritten
// intentionally use std::map to access positions by sorted order.
// global object is enough because no nesting is expected.
static std::map<size_t, pair<std::string, std::string>> rewritten_query_fragment;

// Keeping positions of local_ids to quote them.
// local_id can be rewritten in different ways in some cases (itvf), don't use rewritten_query_fragment.
// TODO: incorporate local_id_positions with rewritten_query_fragment
static std::map<size_t, std::string> local_id_positions;

/*
 * WITH XMLNAMESPACES context for the current statement.
 *
 * All fields form a single logical unit: they are populated together by
 * enterAnother_statement / enterWith_expression, cleared together at statement
 * boundaries (clear()), and saved/restored together across a nested statement
 * rewrite cycle (see enterAnother_statement). Keeping them in one struct means
 * a new field cannot be accidentally left out of a clear or a save/restore,
 * which is what would otherwise let namespace state leak between statements.
 */
struct XmlNamespaceContext
{
	/*
	 * For XML data type methods (.query()/.value()/.exist()/.nodes()):
	 * namespace array literal appended to the rewritten method call.
	 */
	std::string array_literal;
	/*
	 * For FOR XML output (RAW/PATH/AUTO): 'xmlns:p="u"' string emitted on the
	 * row/root element. Leaves out 'xml', so it can be empty.
	 */
	std::string decls_for_forxml;
	/*
	 * For FOR XML column-alias validation: declared prefix names (excludes
	 * DEFAULT).
	 */
	std::set<std::string> declared_prefixes;
	/*
	 * The URI bound to the 'xsi' prefix in the current WITH XMLNAMESPACES, if
	 * declared; empty otherwise. Captured at declaration time so the
	 * xsi/XSINIL conflict check does not have to re-parse the array literal.
	 */
	std::string xsi_declared_uri;
	/* A namespace other than 'xml' (a prefix or DEFAULT) is declared */
	bool non_xml_namespace_declared = false;

	void clear()
	{
		array_literal.clear();
		decls_for_forxml.clear();
		declared_prefixes.clear();
		xsi_declared_uri.clear();
		non_xml_namespace_declared = false;
	}
};
static XmlNamespaceContext xmlnamespace_ctx;

/*
 * Contexts that xml_method_namespace_array built, by the clause's parse tree
 * node, so each clause is built once however many XML methods it covers.
 * Cleared with the other rewrite state, which every parse does first, so no
 * key outlives the tree it points into.
 */
static std::map<const antlr4::tree::ParseTree *, XmlNamespaceContext>
			xmlnamespace_ctx_by_clause;

// For user-defined variables like @@var or @var# in the RETURN clause of an ITVF
static std::map<size_t, std::string> local_id_positions_atatuservar;

// should be called before visiting subclause to make PLtsql_stmt.
static void clear_rewritten_query_fragment();

// add information of rewritten_query_fragment information to mutator
static void add_rewritten_query_fragment_to_mutator(PLtsql_expr_query_mutator *mutator);

static std::unordered_map<std::string, std::string> alias_to_table_mapping;
static std::unordered_map<std::string, std::string> table_to_alias_mapping;
static std::vector<std::string> query_hints;
static std::vector<bool> join_hints_info(JOIN_HINTS_INFO_VECTOR_SIZE, false);
static bool isJoinHintInOptionClause = false;
static std::string table_names;
static int num_of_tables = 0;
static std::string leading_hint;

static void add_query_hints(PLtsql_expr_query_mutator *mutator, int contextOffset);
static void clear_query_hints();
static void clear_tables_info();

static std::string validate_and_stringify_hints();
static int find_hint_offset(const char * queryTxt);

static bool pltsql_parseonly = false;
bool has_identity_function = false;

static void
breakHere()
{

}

std::string
getFullText(ParserRuleContext *context, misc::Interval range)
{
	if (context == nullptr)
		return" ";

	return context->start->getInputStream()->getText(range);
}

std::string
getFullText(ParserRuleContext *context)
{
	if (context == nullptr)
		return "";
  
	if (context->start == nullptr || context->stop == nullptr || context->start->getStartIndex() < 0 || context->stop->getStopIndex() < 0)
		return context->getText();

	return getFullText(context, misc::Interval(context->start->getStartIndex(), context->stop->getStopIndex()));
}

template <class T>
std::string
getFullText(std::vector<T*> const &contexts)
{
	auto beg = contexts[0];
	auto end = contexts[contexts.size() - 1];

	misc::Interval textRange(beg->start->getStartIndex(), end->stop->getStopIndex());

	return getFullText(contexts[0], textRange);
}

std::string
getFullText(TerminalNode *node)
{
	return node->getText();
}

std::string
getFullText(Token* token)
{
	return token->getText();
}

std::string
stripQuoteFromId(TSqlParser::IdContext *ctx)
{
	if (ctx->DOUBLE_QUOTE_ID())
	{
		std::string val = getFullText(ctx->DOUBLE_QUOTE_ID());
		Assert(val.length() >= 2);
		return val.substr(1, val.length()-2);
	}
	else if (ctx->SQUARE_BRACKET_ID())
	{
		std::string val = getFullText(ctx->SQUARE_BRACKET_ID());
		Assert(val.length() >= 2);
		return val.substr(1, val.length()-2);
	}
	return getFullText(ctx);
}

std::string
stripQuoteFromId(std::string s)
{
	if (!s.empty() && s.front() == '[')
	{
		Assert(s.back() == ']');
		return s.substr(1,s.length()-2);
	}
	else if (!s.empty() && s.front() == '"')
	{
		Assert(s.back() == '"');
		return s.substr(1,s.length()-2);
	}
	return s;
}

/*
 * extract_ddl_object_names - Extract table name, schema, and database
 * from a ddl_object parse context. Names are downcased and truncated to match
 * PostgreSQL identifier handling.
 * Output pointers are set to NULL if the corresponding name is not present.
 * Returns true if a table name was found, false otherwise.
 */
static bool
extract_ddl_object_names(TSqlParser::Ddl_objectContext *ddl_object,
						 char **table_name,
						 char **schema_name,
						 char **db_name)
{
	*table_name = NULL;
	*schema_name = NULL;
	*db_name = NULL;

	if (!ddl_object)
		return false;

	if (ddl_object->local_id())
	{
		std::string tbl = ::getFullText(ddl_object->local_id());
		if (!tbl.empty())
			*table_name = downcase_truncate_identifier(tbl.c_str(), tbl.length(), true);
		return (*table_name != NULL);
	}
	else if (ddl_object->full_object_name())
	{
		if (ddl_object->full_object_name()->object_name)
		{
			std::string tbl = stripQuoteFromId(ddl_object->full_object_name()->object_name);
			if (!tbl.empty())
				*table_name = downcase_truncate_identifier(tbl.c_str(), tbl.length(), true);
		}
		if (ddl_object->full_object_name()->schema)
		{
			std::string sch = stripQuoteFromId(ddl_object->full_object_name()->schema);
			if (!sch.empty())
				*schema_name = downcase_truncate_identifier(sch.c_str(), sch.length(), true);
		}
		if (ddl_object->full_object_name()->database)
		{
			std::string db = stripQuoteFromId(ddl_object->full_object_name()->database);
			if (!db.empty())
				*db_name = downcase_truncate_identifier(db.c_str(), db.length(), true);
		}
		return (*table_name != NULL);
	}

	return false;
}

static int
get_curr_compile_body_lineno_adjustment()
{
	if (!pltsql_curr_compile || pltsql_curr_compile->fn_oid == InvalidOid) /* not in a func/proc body */
		return 0;
	if (pltsql_curr_compile_body_lineno == 0) /* not set */
		return 0;
	return pltsql_curr_compile_body_lineno - 1; /* minus 1 for correct adjustment */
}

int getLineNo(ParserRuleContext *ctx)
{
	if (!ctx)
		return 0;

	/*
	 * in T-SQL, line number is relative to batch start of CREATE FUNCTION/PROCEDURE/...
	 * if we're running in CREATE FUNCTION/PROCEDURE/..., add a offset lineno.
	 */
	int lineno_offset = get_curr_compile_body_lineno_adjustment();
	Token *startToken = ctx->getStart();
	if (!startToken)
		return 0;
	return startToken->getLine() + lineno_offset;
}

int getLineNo(TerminalNode* node)
{
	if (!node)
		return 0;

	/*
	 * in T-SQL, line number is relative to batch start of CREATE FUNCTION/PROCEDURE/...
	 * if we're running in CREATE FUNCTION/PROCEDURE/..., add a offset lineno.
	 */
	int lineno_offset = get_curr_compile_body_lineno_adjustment();
	Token *symbol = node->getSymbol();
	if (!symbol)
		return 0;
	return symbol->getLine() + lineno_offset;
}

static int
get_curr_compile_body_position_adjustment()
{
	if (!pltsql_curr_compile || pltsql_curr_compile->fn_oid == InvalidOid) /* not in a func/proc body */
		return 0;
	if (pltsql_curr_compile_body_position == 0) /* not set */
		return 0;
	return pltsql_curr_compile_body_position - 1; /* minus 1 for correct adjustment */
}

int getPosition(ParserRuleContext *ctx)
{
	if (!ctx)
		return 0;

	/* if we're running in CREATE FUNCTION/PROCEDURE/..., add a offset position. */
	int position_offset = get_curr_compile_body_position_adjustment();
	Token *startToken = ctx->getStart();
	if (!startToken)
		return 0;
	return startToken->getStartIndex() + position_offset;
}

int getPosition(TerminalNode* node)
{
	if (!node)
		return 0;

	/* if we're running in CREATE FUNCTION/PROCEDURE/..., add a offset position. */
	int position_offset = get_curr_compile_body_position_adjustment();
	Token *symbol = node->getSymbol();
	if (!symbol)
		return 0;
	return symbol->getStartIndex() + position_offset;
}

std::pair<int,int> getLineAndPos(ParserRuleContext *ctx)
{
	return std::make_pair(getLineNo(ctx), getPosition(ctx));
}

std::pair<int,int> getLineAndPos(TerminalNode *node)
{
	return std::make_pair(getLineNo(node), getPosition(node));
}

static ParseTreeProperty<PLtsql_stmt *> fragments;

// Keeps track of location of expressions being rewritten into a fragment 'SELECT <expr>'
static std::map<ParseTree *,  std::pair<int, std::pair<int, int>>> selectFragmentOffsets;

// Record the offsets for a 'SELECT <expr>' fragment
void
recordSelectFragmentOffsets(ParseTree *ctx, int ixStart, int ixEnd, int ixShift)
{
	Assert(ctx);
	selectFragmentOffsets.emplace(std::make_pair(ctx, std::make_pair(ixStart, std::make_pair(ixEnd, ixShift))));
}

void 
recordSelectFragmentOffsets(ParseTree *ctx, ParserRuleContext *expr)
{
	Assert(ctx);
	Assert(expr);
	recordSelectFragmentOffsets(ctx, expr->getStart()->getStartIndex(), expr->getStop()->getStopIndex(), 0);
}

void
attachPLtsql_fragment(ParseTree *node, PLtsql_stmt *fragment)
{
	if (fragment)
	{
		if (pltsql_enable_antlr_detailed_log)
		{
			const char *tsqlDesc = pltsql_stmt_typename(fragment);
			std::cout << "    attachPLtsql_fragment(" << (void *) node << ", " << fragment << "[" << tsqlDesc << "])" << std::endl;
		}
		fragments.put(node, fragment);
	}
	else
	{
		if (pltsql_enable_antlr_detailed_log)
			std::cout << "    attachPLtsql_fragment(" << (void *) node << ", " << fragment << "<NULL>)" << std::endl;
	}
}

PLtsql_stmt *
getPLtsql_fragment(ParseTree *node)
{
	if (pltsql_enable_antlr_detailed_log)
		std::cout << "getPLtsql_fragment(" << (void *) node << ") returns " << fragments.get(node) << std::endl;
	return fragments.get(node);
}

static List *rootInitializers = NIL;

FormattedMessage
format_errmsg(const char *fmt, const char *arg0)
{
	FormattedMessage fm;
	fm.fmt = fmt;

	MemoryContext oldContext = MemoryContextSwitchTo(CurTransactionContext);
	fm.args.push_back(pstrdup(arg0));
	MemoryContextSwitchTo(oldContext);

	return fm;
}

FormattedMessage
format_errmsg(const char *fmt, int64_t arg0)
{
	FormattedMessage fm;
	fm.fmt = fmt;
	fm.args.push_back(reinterpret_cast<void*>(arg0));
	return fm;
}

template <typename... Types>
FormattedMessage
format_errmsg(const char *fmt, const char *arg1, Types... args)
{
	FormattedMessage fm = format_errmsg(fmt, args...);
	fm.args.insert(fm.args.begin(), pstrdup(arg1)); // push_front
	return fm;
}

template <typename... Types>
FormattedMessage
format_errmsg(const char *fmt, int64_t arg1, Types... args)
{
	FormattedMessage fm = format_errmsg(fmt, args...);
	fm.args.insert(fm.args.begin(), reinterpret_cast<void*>(arg1)); // push_front
	return fm;
}

// currently, format_errmsg with more than 1 args is not used in this file but tsqlUnsupportedHandler uses it.
// use explicit instantiation here to make compiler forcefully create that template functions.
template
FormattedMessage
format_errmsg(const char *fmt, const char *arg1, const char *arg2);

inline std::u32string utf8_to_utf32(const char* s)
{
	return antlrcpp::Utf8::lenientDecode(std::string_view(s, strlen(s)));
}

class MyInputStream : public ANTLRInputStream
{
public:
    MyInputStream(const char *src)
	: ANTLRInputStream((string)src)
    {

    }
    
		void setText(size_t pos, const char *newText)
		{
			std::u32string	newText32 = utf8_to_utf32(newText);

			_data.replace(pos, newText32.size(), newText32);
		}
};

class PLtsql_expr_query_mutator
{
public:
	PLtsql_expr_query_mutator(PLtsql_expr *expr, ParserRuleContext* baseCtx);

	void add(int antlr_pos, std::string orig_text, std::string repl_text);
	void markSelectFragment(ParserRuleContext *ctx);

	void run();

	PLtsql_expr *expr;
	ParserRuleContext* ctx;

protected:
	// intentionally use std::map to iterate it via sorted order.
	std::map<int, std::pair<std::string, std::string>> m; // pos -> (orig_text, repl_text)

	int base_idx;

	// Indicate the fragment being processed is an expression that was prefixed with 'SELECT ', 
	// so that offsets can be adjusted when doing the rewriting
	bool isSelectFragment = false;
	int idxStart = 0;
	int idxEnd = 0;
	int idxStartShift = 0;
};

PLtsql_expr_query_mutator::PLtsql_expr_query_mutator(PLtsql_expr *e, ParserRuleContext* baseCtx)
	: expr(e)
	, ctx(baseCtx)
	, base_idx(-1)
{
	if (!e)
		throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, "can't mutate an internal query. NULL expression", getLineAndPos(baseCtx));

	size_t base_index = baseCtx->getStart()->getStartIndex();

	if (base_index == INVALID_INDEX)
		throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, "can't mutate an internal query. base index is invalid", getLineAndPos(baseCtx));
	base_idx = base_index;
	isSelectFragment = false;
}

void PLtsql_expr_query_mutator::markSelectFragment(ParserRuleContext *ctx)
{
	Assert(ctx);
	Assert(selectFragmentOffsets.count(ctx) > 0);

	auto p = selectFragmentOffsets.at(ctx);

	isSelectFragment = true;
	idxStart = p.first;
	idxEnd = p.second.first;
	idxStartShift = p.second.second;
}

void PLtsql_expr_query_mutator::add(int antlr_pos, std::string orig_text, std::string repl_text)
{
	int offset = antlr_pos - base_idx;

	if (isSelectFragment) 
	{
		// For SELECT fragments, only apply the item when antlr_pos is between idxStart and idxEnd:
		// when there are multiple expressions per statement (only for DECLARE), the rewrites must be 
		// applied to the correct expression
		if ((antlr_pos < idxStart) || (antlr_pos > idxEnd)) 
		{
			return;
		}

		// Adjust offset to reflect the fact that the expression in the fragment is now prefixed with only 'SELECT '
		offset = antlr_pos - idxStart;

		// Adjust offset once more if the expression was shifted left (for a compound SET @v operator)
		if (idxStartShift > 0) 
		{
			offset = offset + idxStartShift;
		}
	}

	if (!orig_text.empty() && (orig_text.front() == '"') && (orig_text.back() == '"') && !repl_text.empty() && (repl_text.front() == '\'') && (repl_text.back() == '\'')) 
	{
		// Do not validate the positions of strings as these are not replaced by their positions
	}
	else {
		/* validation check */
		if (offset < 0)
			throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, "can't mutate an internal query. offset value is negative", 0, 0);
		if (offset > (int)strlen(expr->query))
			throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, "can't mutate an internal query. offset value is too large", 0, 0);
	}

	m.emplace(std::make_pair(offset, std::make_pair(orig_text, repl_text)));
}

void PLtsql_expr_query_mutator::run()
{
	/*
	 * ANTLR parser converts all input to std::u32string (utf-32 string) internally and runs the lexer/parser on that.
	 * This indicates that Token position is based on character position not a byte offset.
	 * To rewrite query based on token position, we have to convert a query string to std::u32string first
	 * so that offset should indicate a correct position to be replaced.
	 */
	if (m.size() == 0) return;  // nothing to do

	std::u32string query = utf8_to_utf32(expr->query);
	std::u32string rewritten_query;

	size_t cursor = 0; // cursor to expr->query where next copy should start
	for (const auto &entry : m)
	{
		size_t offset = entry.first;
		const std::u32string& orig_text = utf8_to_utf32(entry.second.first.c_str());
		const std::u32string& repl_text = utf8_to_utf32(entry.second.second.c_str());
		if (isSelectFragment) offset += fragment_SELECT_prefix.length(); // because this is an expression prefixed with 'SELECT '

		if (orig_text.length() == 0 || orig_text.c_str(), query.substr(offset, orig_text.length()) == orig_text) // local_id maybe already deleted in some cases such as select-assignment. check here if it still exists)
		{
			/* detect multiple mutations on the same position */
			if (offset < cursor)
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, 
					"Can't mutate an internal query: detected multiple mutations on the same position", 0, 0);
			}
			if (offset - cursor > 0) // if offset==cursor, no need to copy
				rewritten_query += query.substr(cursor, offset - cursor); // copy substring of expr->query. ranged [cursor, offset)
			rewritten_query += repl_text;
			cursor = offset + orig_text.length();
		}
	}
	if (cursor < strlen(expr->query))
		rewritten_query += query.substr(cursor); // copy remaining expr->query

	// update query string
	std::string new_query = antlrcpp::Utf8::lenientEncode(std::u32string_view(rewritten_query));
	expr->query = pstrdup(new_query.c_str());
}

static void
clear_rewritten_query_fragment()
{
	rewritten_query_fragment.clear();
	local_id_positions.clear();
	xmlnamespace_ctx.clear();
	xmlnamespace_ctx_by_clause.clear();
}

static void
add_rewritten_query_fragment_to_mutator(PLtsql_expr_query_mutator *mutator)
{
	Assert(mutator);
	for (auto &entry : rewritten_query_fragment)
		mutator->add(entry.first, entry.second.first, entry.second.second);
}

/*
 * Strip the T-SQL string-literal decoration from a char_string token, leaving
 * the bare text. Used for namespace URIs and for the FOR XML row/ROOT names.
 *
 * getFullText() returns the literal exactly as written. The STRING lexer rule
 * is "'N'? ( '...' | \"...\" )", so besides the surrounding quotes the literal
 * may carry a national-character prefix (N'uri') and, when QUOTED_IDENTIFIER
 * is OFF, may be double-quoted. All of those forms have to be reduced to the
 * bare text before it is embedded in an array literal or an xmlns declaration.
 *
 * A delimiter doubled inside the literal is collapsed here, so what comes back
 * is the value the user wrote rather than its source form. The two consumers
 * need different escaping of it and neither wants the source form: the xmlns
 * declaration string is emitted as written and wants the bare character, while
 * the array literal is spliced into a single-quoted PostgreSQL literal and has
 * to re-double it (see escape_for_pg_array_literal).
 */
static std::string
strip_string_literal(const std::string &literal)
{
	std::string s = literal;
	char		quote = '\0';

	/* optional national-character prefix */
	if (s.size() >= 3 && (s[0] == 'N' || s[0] == 'n') &&
		(s[1] == '\'' || s[1] == '"'))
		s = s.substr(1);

	/* surrounding quotes */
	if (s.size() >= 2 &&
		((s.front() == '\'' && s.back() == '\'') ||
		 (s.front() == '"' && s.back() == '"')))
	{
		quote = s.front();
		s = s.substr(1, s.size() - 2);
	}

	if (quote == '\0')
		return s;

	/* collapse the doubling that escaped the delimiter */
	std::string collapsed;

	collapsed.reserve(s.size());
	for (size_t i = 0; i < s.size(); i++)
	{
		collapsed += s[i];
		if (s[i] == quote && i + 1 < s.size() && s[i + 1] == quote)
			i++;
	}

	return collapsed;
}

/*
 * Apply the xs:anyURI whitespace collapse that T-SQL applies to a
 * WITH XMLNAMESPACES URI: TAB, LF and CR become a space, runs of spaces become
 * one, and leading and trailing spaces are dropped. A whitespace-only URI thus
 * becomes empty and is rejected like ''.
 *
 * Only those four ASCII characters count. isspace() is not used because it
 * also matches \v and \f and depends on the locale, and U+00A0 is kept as
 * T-SQL keeps it.
 */
static std::string
collapse_uri_whitespace(const std::string &s)
{
	std::string out;
	bool pending_space = false;

	out.reserve(s.size());
	for (char c : s)
	{
		if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
		{
			pending_space = true;
			continue;
		}
		if (pending_space && !out.empty())
			out += ' ';
		pending_space = false;
		out += c;
	}
	return out;
}

/*
 * Escape a prefix or URI for embedding inside a PG string-form array literal.
 *
 * The literal is spliced into the rewritten SQL as
 * CAST('{...}' AS pg_catalog._text), so
 * there are two nested levels to satisfy:
 *
 * - The array parser reads double-quoted elements, where " and \ have to be
 *   backslash-escaped. Without this a URI containing '"' produces a malformed
 *   array literal error and one containing '\' is silently corrupted, since the
 *   array parser drops the backslash.
 * - The single-quoted string literal around the whole thing needs any ' in the
 *   URI doubled. Leaving it bare would end the literal early and the rest of the
 *   URI would be parsed as SQL.
 */
static std::string
escape_for_pg_array_literal(const std::string &s)
{
	std::string out;
	out.reserve(s.size());
	for (char c : s)
	{
		if (c == '"' || c == '\\')
			out += '\\';
		else if (c == '\'')
			out += '\'';
		out += c;
	}
	return out;
}

/*
 * Escape characters that have XML attribute-value significance: &, <, >, ".
 * The single quote is left alone because we always wrap the URI in double
 * quotes. Returns a copy with replacements; the input is not modified.
 */
static std::string
xml_escape_attr_value(const std::string &in)
{
	std::string out;
	out.reserve(in.size());
	for (char c : in)
	{
		switch (c)
		{
			case '&':  out += "&amp;";  break;
			case '<':  out += "&lt;";   break;
			case '>':  out += "&gt;";   break;
			case '"':  out += "&quot;"; break;
			default:   out += c;        break;
		}
	}
	return out;
}

/*
 * Parse, validate and record the WITH XMLNAMESPACES context from a list of
 * xml_declaration parse nodes. Each declaration is either
 *   'uri' AS prefix   -> that prefix
 *   DEFAULT 'uri'     -> the default namespace (empty prefix)
 *
 * One pass over the declarations produces both representations the rewrite
 * needs, so the parse tree is walked and the literals are stripped only once:
 *
 *   array_literal      CAST('{{"ns","http://a"},{"","http://d"}}'
 *                           AS pg_catalog._text)
 *                      appended to the rewritten XML data type method calls and
 *                      passed on to xpath(). The string form is used rather
 *                      than ARRAY[...] because the T-SQL dialect reads square
 *                      brackets as identifier delimiters, and CAST rather than
 *                      '::' because a routine body is re-parsed by the T-SQL
 *                      grammar, which has no '::' cast.
 *
 *   decls_for_forxml   xmlns:ns="http://a" xmlns="http://d"
 *                      emitted on the FOR XML row/root element, in REVERSE
 *                      declaration order to match T-SQL's output.
 *                      A declared 'xml' is left out, as T-SQL never emits it.
 *
 * It also records declared_prefixes (excluding DEFAULT) for FOR XML column
 * alias validation, and xsi_declared_uri for the ELEMENTS XSINIL conflict
 * check.
 *
 * Rejects an empty URI (after the xs:anyURI whitespace collapse), a URI with a
 * character XML does not allow and an empty prefix (these three except during
 * a restore, see below; a literally empty URI is always rejected, except with
 * an empty prefix during a restore), a prefix that is not a valid
 * XML NCName, a duplicate prefix or a second DEFAULT, the reserved 'xmlns'
 * prefix, and 'xml' bound to any URI other than the xml namespace URI (or that
 * URI bound to any other prefix).
 *
 * The result goes to 'out'.
 *
 * Note: a declared xsi prefix IS included in decls_for_forxml. Deduplication
 * with the xmlns:xsi declaration that ELEMENTS XSINIL emits is handled
 * downstream in forxml.c by ns_decls_has_xsi(), which detects xsi already
 * present in ns_decls and suppresses the redundant per-row XSINIL declaration.
 */
static void
build_xmlnamespace_context(
	const std::vector<TSqlParser::Xml_declarationContext *> &decls,
	XmlNamespaceContext &out)
{
	static const std::string xml_ns_uri = "http://www.w3.org/XML/1998/namespace";

	/*
	 * Earlier versions took a whitespace-only URI and one with a character
	 * XML does not allow, which T-SQL rejects at CREATE. A restore (and so a
	 * major version upgrade) keeps such a URI as written, so the database
	 * restores; anything that compiles the T-SQL again, a call of the
	 * stored routine included, gets the error. An empty prefix is treated
	 * the same way.
	 */
	bool		restoring = babelfish_dump_restore;
	std::set<std::string> seen_prefixes;
	bool has_default = false;
	/* (prefix, uri) in declaration order; prefix is empty for DEFAULT */
	std::vector<std::pair<std::string, std::string>> parsed;

	out.clear();
	if (decls.empty())
		return;

	for (auto *decl : decls)
	{
		std::string prefix;
		std::string written;	/* the URI as written */
		std::string uri;
		bool is_default = (decl->DEFAULT() != nullptr);

		/* All checks below and both outputs use the collapsed URI */
		if (is_default)
			written = strip_string_literal(::getFullText(decl->char_string()));
		else
		{
			written = strip_string_literal(
				::getFullText(decl->xml_namespace_uri));
			prefix = stripQuoteFromId(decl->id());
		}
		uri = collapse_uri_whitespace(written);

		/*
		 * [] and "" strip to an empty prefix, which the NCName loop below
		 * would let through. A restore keeps it as written, with no further
		 * checks on the declaration, so the database restores; the outputs
		 * then hold it as a DEFAULT (with a DEFAULT as well, twice), which
		 * is never run during a restore. A call compiles the body again and
		 * gets the error.
		 */
		if (!is_default && prefix.empty())
		{
			if (!restoring)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					"An object or column name is missing or empty. For SELECT INTO "
					"statements, verify each column has a name. For other statements, "
					"look for empty alias names. Aliases defined as \"\" or [] are not "
					"allowed. Change the alias to a valid name.", 0, 0);
			parsed.emplace_back(prefix, written);
			continue;
		}

		if (is_default)
		{
			/* Only one DEFAULT declaration is allowed */
			if (has_default)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					"Attempt to redefine namespace prefix 'default'", 0, 0);
			has_default = true;
			/* The xml namespace URI is reserved for the 'xml' prefix */
			if (uri == xml_ns_uri)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					"XML namespace prefix 'xml' can only be associated with the URI "
					"http://www.w3.org/XML/1998/namespace. "
					"This URI cannot be used with other prefixes.", 0, 0);
		}
		else
		{
			/* The prefix must be a valid XML NCName.
			 *
			 * NameStartChar: '_' | letter | non-ASCII byte (permissive proxy
			 * for the W3C NameStartChar set).
			 * NameChar: NameStartChar | digit | '-' | '.'.
			 *
			 * Report the first invalid character, mirroring T-SQL's
			 * error message format. ':' is reported via its own message
			 * because T-SQL's check is colon-specific.
			 */
			for (size_t i = 0; i < prefix.size(); i++)
			{
				unsigned char c = (unsigned char) prefix[i];
				if (c == ':')
					throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
						format_errmsg("Prefix '%s' used in WITH XMLNAMESPACES clause "
							"contains an invalid XML identifier. ':'(0x003A) is the "
							"first character at fault.", prefix.c_str()), 0, 0);
				bool is_name_start = (c == '_') ||
					(c >= 'A' && c <= 'Z') ||
					(c >= 'a' && c <= 'z') ||
					c >= 0x80;
				bool is_name_char = is_name_start ||
					(c >= '0' && c <= '9') ||
					c == '-' || c == '.';
				bool ok = (i == 0) ? is_name_start : is_name_char;
				if (!ok)
					throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
						format_errmsg("Prefix '%s' used in WITH XMLNAMESPACES clause "
							"contains an invalid XML identifier. '%c'(0x%04X) is the "
							"first character at fault.", prefix.c_str(), c, c), 0, 0);
			}
			/* 'xmlns' is reserved and cannot be a user-defined prefix */
			if (prefix == "xmlns")
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					"Prefix 'xmlns' used in WITH XMLNAMESPACES is reserved and "
					"cannot be used as a user-defined prefix.", 0, 0);
			/* The 'xml' prefix may only be bound to the xml namespace URI */
			if (prefix == "xml" && uri != xml_ns_uri)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					"XML namespace prefix 'xml' can only be associated with the URI "
					"http://www.w3.org/XML/1998/namespace. "
					"This URI cannot be used with other prefixes.", 0, 0);
			/* ...and conversely that URI may only be bound to the 'xml' prefix */
			if (uri == xml_ns_uri && prefix != "xml")
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					"XML namespace prefix 'xml' can only be associated with the URI "
					"http://www.w3.org/XML/1998/namespace. "
					"This URI cannot be used with other prefixes.", 0, 0);
			/* A prefix cannot be declared twice */
			if (seen_prefixes.count(prefix) > 0)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					format_errmsg("Attempt to redefine namespace prefix '%s'",
						prefix.c_str()), 0, 0);
			seen_prefixes.insert(prefix);
			/*
			 * Capture the xsi binding for the downstream xsi/ELEMENTS XSINIL
			 * conflict check, so that check does not have to re-parse the
			 * assembled array literal.
			 */
			if (prefix == "xsi")
				out.xsi_declared_uri = uri;
		}

		/*
		 * The URI must consist of XML 1.0 characters: C0 controls other than
		 * TAB, LF and CR (already collapsed to spaces) and U+FFFE/U+FFFF are
		 * rejected, the first one is reported. T-SQL checks this after the
		 * prefix, so it sits here.
		 *
		 * T-SQL shows a message argument that holds U+FFFF cut right after
		 * it, with its last three characters turned into dots.
		 *
		 * The URI is a substring of the batch text, which the server has
		 * already verified as UTF-8, cut only at ASCII bytes. So EF BF is
		 * always followed by its third byte here.
		 */
		auto shown = [](const std::string &s) {
			size_t		cut = s.find("\xEF\xBF\xBF");
			std::string t;
			int			dots = 0;

			if (cut == std::string::npos)
				return s;
			t = s.substr(0, cut + 3);
			while (dots < 3 && !t.empty())
			{
				size_t		j = t.size() - 1;

				while (j > 0 && ((unsigned char) t[j] & 0xC0) == 0x80)
					j--;
				t.erase(j);
				dots++;
			}
			return t + std::string(dots, '.');
		};

		for (size_t i = 0; i < uri.size(); i++)
		{
			unsigned char c = (unsigned char) uri[i];
			bool is_nonchar = (c == 0xEF && i + 2 < uri.size() &&
							   (unsigned char) uri[i + 1] == 0xBF &&
							   ((unsigned char) uri[i + 2] == 0xBE ||
								(unsigned char) uri[i + 2] == 0xBF));

			if ((c < 0x20 || is_nonchar) && restoring)
			{
				uri = written;
				break;
			}
			if (c < 0x20 || is_nonchar)
			{
				std::string bad = shown(uri.substr(i, is_nonchar ? 3 : 1));
				std::string uri_shown = shown(uri);
				/* The code shown with %04X, at most 0xFFFF */
				unsigned int code = is_nonchar ?
					(0xFFC0 | ((unsigned char) uri[i + 2] & 0x3F)) : c;

				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					format_errmsg("URI '%s' used in WITH XMLNAMESPACES is invalid. "
						"'%s'(0x%04X) is the first character at fault.",
						uri_shown.c_str(), bad.c_str(), code), 0, 0);
			}
		}

		/*
		 * Checked last: T-SQL reports a problem with the prefix, or a second
		 * DEFAULT, ahead of an empty URI in the same declaration.
		 */
		if (uri.empty() && restoring)
			uri = written;
		if (uri.empty())
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
				"Empty URI is not allowed in WITH XMLNAMESPACES clause.", 0, 0);

		parsed.emplace_back(prefix, uri);
	}

	/* Namespace array for xpath(), in declaration order */
	std::string array_literal = "CAST('{{";
	bool first = true;
	for (const auto &entry : parsed)
	{
		if (!first)
			array_literal += "},{";
		first = false;
		array_literal += "\"" + escape_for_pg_array_literal(entry.first) +
			"\",\"" + escape_for_pg_array_literal(entry.second) + "\"";
	}
	/*
	 * Qualified, so a type named _text in a schema ahead of pg_catalog on the
	 * search path (dbo, for one) is not picked instead.
	 */
	array_literal += "}}' AS pg_catalog._text)";

	/*
	 * xmlns declarations for FOR XML, in reverse declaration order. Exactly one
	 * space between declarations, none leading or trailing. 'xml' is bound
	 * implicitly, and T-SQL never emits xmlns:xml.
	 */
	std::string decls_string;
	bool non_xml_declared = false;
	for (auto it = parsed.rbegin(); it != parsed.rend(); ++it)
	{
		if (it->first == "xml")
			continue;
		non_xml_declared = true;
		if (!decls_string.empty())
			decls_string += " ";
		std::string escaped_uri = xml_escape_attr_value(it->second);
		if (it->first.empty())
			decls_string += "xmlns=\"" + escaped_uri + "\"";
		else
			decls_string += "xmlns:" + it->first + "=\"" + escaped_uri + "\"";
	}

	out.array_literal = array_literal;
	out.decls_for_forxml = decls_string;
	out.declared_prefixes = seen_prefixes;
	out.non_xml_namespace_declared = non_xml_declared;
}

/*
 * The WITH XMLNAMESPACES clause owned by a statement node, or nullptr. Only
 * these five rules carry a with_expression.
 */
static TSqlParser::With_expressionContext *
owned_xmlnamespaces_clause(antlr4::tree::ParseTree *node)
{
	TSqlParser::With_expressionContext *wctx = nullptr;

	if (auto *sel =
		dynamic_cast<TSqlParser::Select_statement_standaloneContext *>(node))
		wctx = sel->with_expression();
	else if (auto *ins =
			 dynamic_cast<TSqlParser::Insert_statementContext *>(node))
		wctx = ins->with_expression();
	else if (auto *upd =
			 dynamic_cast<TSqlParser::Update_statementContext *>(node))
		wctx = upd->with_expression();
	else if (auto *del =
			 dynamic_cast<TSqlParser::Delete_statementContext *>(node))
		wctx = del->with_expression();
	else if (auto *mrg =
			 dynamic_cast<TSqlParser::Merge_statementContext *>(node))
		wctx = mrg->with_expression();

	return (wctx && wctx->XMLNAMESPACES()) ? wctx : nullptr;
}

/*
 * The namespace array to append to an XML data type method call, or "" when
 * no WITH XMLNAMESPACES applies to it. 'declared' (optional) receives the
 * prefixes that clause binds, DEFAULT excluded.
 *
 * The tsqlBuilder walk has already built the statement's context. The
 * batch-level walk of CREATE/ALTER PROCEDURE/FUNCTION/TRIGGER runs only
 * tsqlCommonMutator, which never builds it, yet its rewrite is what gets
 * stored as the routine body. So find the clause of the enclosing statement
 * here instead; that also keeps the bindings to that one statement. For
 * CREATE/ALTER VIEW the batch-level path builds the context itself.
 */
static std::string
xml_method_namespace_array(antlr4::ParserRuleContext *ctx,
						   std::set<std::string> *declared = nullptr)
{
	if (!xmlnamespace_ctx.array_literal.empty())
	{
		if (declared)
			*declared = xmlnamespace_ctx.declared_prefixes;
		return xmlnamespace_ctx.array_literal;
	}

	for (antlr4::tree::ParseTree *node = ctx->parent; node; node = node->parent)
	{
		TSqlParser::With_expressionContext *wctx;
		TSqlParser::Declare_xmlnamespaces_statementContext *dctx;
		std::vector<TSqlParser::Xml_declarationContext *> decls;
		antlr4::tree::ParseTree *clause = nullptr;

		/* a clause never reaches past the statement that carries it */
		if (dynamic_cast<TSqlParser::Sql_clausesContext *>(node))
			break;

		/* the call is inside one of the clause's CTEs */
		wctx = dynamic_cast<TSqlParser::With_expressionContext *>(node);
		if (wctx && wctx->XMLNAMESPACES())
		{
			decls = wctx->xml_dec;
			clause = wctx;
		}

		dctx = dynamic_cast<
			TSqlParser::Declare_xmlnamespaces_statementContext *>(node);
		if (decls.empty() && dctx)
		{
			decls = dctx->xml_dec;
			clause = dctx;
		}

		/* the call is in the statement that carries the clause */
		if (decls.empty())
		{
			TSqlParser::With_expressionContext *owned =
				owned_xmlnamespaces_clause(node);

			if (owned)
			{
				decls = owned->xml_dec;
				clause = owned;
			}
		}

		if (!decls.empty())
		{
			auto		cached = xmlnamespace_ctx_by_clause.find(clause);
			XmlNamespaceContext found;

			if (cached != xmlnamespace_ctx_by_clause.end())
			{
				if (declared)
					*declared = cached->second.declared_prefixes;
				return cached->second.array_literal;
			}

			/*
			 * Fragments collected so far would be left behind for the next
			 * statement, so drop them on the way out (as in
			 * process_select_statement).
			 */
			try
			{
				build_xmlnamespace_context(decls, found);
			}
			catch (PGErrorWrapperException &e)
			{
				clear_rewritten_query_fragment();
				throw;
			}
			if (declared)
				*declared = found.declared_prefixes;
			xmlnamespace_ctx_by_clause[clause] = found;
			return found.array_literal;
		}
	}
	return "";
}

/*
 * T-SQL binds every prefix of an XML method's XQuery when the batch or the
 * routine is compiled, and raises 2229 for one that is not bound. Bound are
 * the clause's prefixes ('declared') and the prefixes XQuery predefines.
 * String literals and variable names hold no prefix.
 *
 * Only XPath 1.0 is supported. A query that holds an XQuery-only construct
 * (a prolog, a comment, a direct constructor or a doubled quote in a string
 * literal) is not checked here, so that it gets the runtime "invalid XPath
 * expression" error rather than a 2229 that a prolog or a constructor could
 * have made wrong.
 */
static void
check_xquery_prefixes(const std::string &xq,
					  const std::set<std::string> &declared,
					  const char *method, antlr4::ParserRuleContext *where)
{
	std::set<std::string> bound = declared;
	std::string unbound;		/* the first prefix that is not bound */
	bool		found = false;
	char		last = '\0';	/* last significant character */
	bool		after_keyword = false;	/* last token is a keyword */
	size_t		n = xq.size();
	size_t		i = 0;
	auto at = [&](size_t k) -> unsigned char {
		return k < n ? (unsigned char) xq[k] : '\0';
	};
	auto name_start = [](unsigned char c) {
		return isalpha(c) || c == '_' || c >= 0x80;
	};
	auto name_char = [&](unsigned char c) {
		return name_start(c) || isdigit(c) || c == '-' || c == '.';
	};
	auto read_name = [&](size_t k) {
		while (k < n && name_char(at(k)))
			k++;
		return k;
	};
	auto operand_ends = [&]() {
		return last != '\0' && (name_char((unsigned char) last) ||
								strchr(")]*\"'", last) != NULL);
	};

	/*
	 * Words after which "<name" starts a constructor, not a comparison. A word
	 * is a keyword only where an operand ends before it; elsewhere it is a
	 * name test, as div in "/r[a and div<b]" or "/r/div <b".
	 */
	static const std::set<std::string> expr_keywords = {
		"return", "then", "else", "in", "satisfies", "and", "or", "div",
		"idiv", "mod", "eq", "ne", "lt", "le", "gt", "ge", "is", "to",
		"union", "intersect", "except"
	};

	for (const char *p : {"xml", "xs", "xsi", "fn", "xdt", "sql"})
		bound.insert(p);

	while (i < n)
	{
		unsigned char c = at(i);

		/* a prolog separator, an enclosed expression or a comment */
		if (c == ';' || c == '{' || c == '}' || (c == '(' && at(i + 1) == ':'))
			return;
		/* a direct constructor, comment, CDATA section or PI */
		if (c == '<' && (name_start(at(i + 1)) || at(i + 1) == '!' ||
						 at(i + 1) == '?') &&
			(after_keyword || !operand_ends()))
			return;
		if (!isspace(c))
			after_keyword = false;

		if (c == '"' || c == '\'')
		{
			size_t		q = xq.find((char) c, i + 1);

			/* a doubled quote */
			if (q != std::string::npos && at(q + 1) == c)
				return;
			i = (q == std::string::npos) ? n : q + 1;
			last = (char) c;
		}
		else if (c == '$')
		{
			i++;
			while (i < n && (name_char(at(i)) || at(i) == ':'))
				i++;
			last = 'v';
		}
		else if (name_start(c) && (i == 0 || !name_char(at(i - 1))))
		{
			size_t		end = read_name(i);
			std::string name = xq.substr(i, end - i);

			if (at(end) == ':' && at(end + 1) == ':')
			{
				/* an axis: the name after it is a name test */
				i = end + 2;
				last = ':';
				continue;
			}
			if (at(end) == ':' &&
				(name_start(at(end + 1)) || at(end + 1) == '*'))
			{
				if (!found && bound.count(name) == 0)
				{
					unbound = name;
					found = true;
				}
				i = (at(end + 1) == '*') ? end + 2 : read_name(end + 1);
			}
			else
			{
				i = end;
				after_keyword = expr_keywords.count(name) > 0 && operand_ends();
			}
			last = after_keyword ? '+' : 'n';	/* an operator, or an operand */
		}
		else
		{
			if (!isspace(c))
				last = (char) c;
			i++;
		}
	}

	if (found)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
			format_errmsg("XQuery [%s()]: The name \"%s\" does not denote a "
				"namespace.", method, unbound.c_str()),
			getLineAndPos(where));
}

/*
 * Run check_xquery_prefixes for the string literal XQuery of an exist(),
 * value() or query() call. A non-literal argument has already been rejected
 * by validateXMLFunctionArgs.
 */
static void
check_xml_method_prefixes(TSqlParser::Xml_func_argContext *fn,
						  TSqlParser::Expression_listContext *args,
						  const std::set<std::string> &declared)
{
	const char *method = fn->EXIST() ? "exist" : fn->VALUE() ? "value" :
		fn->QUERY() ? "query" : nullptr;
	TSqlParser::Constant_exprContext *cexpr;

	if (!method || !args || args->expression().empty())
		return;
	cexpr = dynamic_cast<TSqlParser::Constant_exprContext *>(
		args->expression()[0]);
	if (cexpr && cexpr->constant()->char_string())
	{
		TSqlParser::Char_stringContext *xq = cexpr->constant()->char_string();

		check_xquery_prefixes(strip_string_literal(::getFullText(xq)), declared,
							  method, xq);
	}
}

/*
 * Does this subtree declare XML namespaces anywhere below it?
 *
 * Both spellings count: the statement form, which is a
 * declare_xmlnamespaces_statement, and the CTE form, which is a with_expression
 * carrying XMLNAMESPACES.
 */
static bool
subtree_declares_xmlnamespaces(antlr4::tree::ParseTree *node)
{
	for (auto *child : node->children)
	{
		TSqlParser::With_expressionContext *wctx;

		if (dynamic_cast<TSqlParser::Declare_xmlnamespaces_statementContext *>(child))
			return true;

		wctx = dynamic_cast<TSqlParser::With_expressionContext *>(child);
		if (wctx && wctx->XMLNAMESPACES())
			return true;

		if (subtree_declares_xmlnamespaces(child))
			return true;
	}
	return false;
}

/*
 * Validate every WITH XMLNAMESPACES clause below 'node', in source order.
 */
static void
validate_subtree_xmlnamespaces(antlr4::tree::ParseTree *node)
{
	/* a C++ exception, since an ereport would skip the destructors */
	if (stack_is_too_deep())
		throw PGErrorWrapperException(ERROR, ERRCODE_STATEMENT_TOO_COMPLEX,
			"stack depth limit exceeded", 0, 0);

	for (auto *child : node->children)
	{
		TSqlParser::Declare_xmlnamespaces_statementContext *dctx;
		TSqlParser::With_expressionContext *wctx;

		dctx = dynamic_cast<
			TSqlParser::Declare_xmlnamespaces_statementContext *>(child);
		if (dctx)
		{
			XmlNamespaceContext tmp;

			build_xmlnamespace_context(dctx->xml_dec, tmp);
		}

		wctx = dynamic_cast<TSqlParser::With_expressionContext *>(child);
		if (wctx && wctx->XMLNAMESPACES())
		{
			XmlNamespaceContext tmp;

			build_xmlnamespace_context(wctx->xml_dec, tmp);
		}

		validate_subtree_xmlnamespaces(child);
	}
}

/*
 * Strip the XMLNAMESPACES clause from the SQL text sent to PG.
 * Grammar: WITH (XMLNAMESPACES(...) COMMA?)? (CTEs)*
 *
 * If CTEs follow, strip "XMLNAMESPACES(...) ," leaving "WITH cte AS(...)".
 * If no CTEs follow, strip "WITH XMLNAMESPACES(...)" entirely.
 */
static void
strip_xmlnamespaces_clause(TSqlParser::With_expressionContext *ctx)
{
	size_t strip_start;
	size_t strip_end;
	if (!ctx->ctes.empty())
	{
		/* CTEs present: strip from XMLNAMESPACES up to the first CTE */
		strip_start = ctx->XMLNAMESPACES()->getSymbol()->getStartIndex();
		strip_end = ctx->ctes[0]->start->getStartIndex();
	}
	else
	{
		/* No CTEs: strip from WITH to end of RR_BRACKET */
		strip_start = ctx->WITH()->getSymbol()->getStartIndex();
		strip_end = ctx->RR_BRACKET()->getSymbol()->getStopIndex() + 1;
	}
	std::string original_text = ctx->start->getInputStream()->getText(
		antlr4::misc::Interval(strip_start, strip_end - 1));
	rewritten_query_fragment.emplace(std::make_pair(strip_start,
		std::make_pair(original_text, "")));
}

/*
 * Should the FOR XML prefix validation be left to a later walk?
 *
 * A routine body is walked as part of the CREATE statement's tree before the
 * body's own WITH XMLNAMESPACES clause has been processed, so the declared set
 * is still empty there and validating would report every prefix as undeclared.
 * When the body carries such a clause it is walked again on its own with the
 * declarations in place, and that walk is the one that can tell a real missing
 * declaration from a declared one - so defer to it.
 *
 * A body with no clause at all never gets that second walk, so there is nothing
 * to defer to. Validate here instead, where an empty declared set is the truth
 * rather than an artefact of walk order.
 */
static bool
defer_forxml_prefix_validation(antlr4::ParserRuleContext *ctx)
{
	for (auto *pctx = ctx->parent; pctx; pctx = pctx->parent)
	{
		if (dynamic_cast<TSqlParser::Create_or_alter_procedureContext *>(pctx) ||
			dynamic_cast<TSqlParser::Create_or_alter_functionContext *>(pctx) ||
			dynamic_cast<TSqlParser::Create_or_alter_triggerContext *>(pctx))
			return subtree_declares_xmlnamespaces(pctx);
	}
	return false;
}

/*
 * Raise T-SQL's error 6846 when a FOR XML identifier carries a namespace prefix
 * that WITH XMLNAMESPACES did not declare, and 6850 when an 'xml' name has an
 * empty local part or a further colon.
 *
 * 'probe' is the name the prefix is read from and 'reported_name' the name that
 * goes into the message: they differ for a PATH attribute alias, where the
 * leading '@' is not part of the prefix but is still echoed back by T-SQL.
 * 'name_kind' is the position the identifier was used in ("column name",
 * "row name", "ROOT name"), which T-SQL spells out in the message.
 * 'invalid_kind' starts the 6850 message ("Column", "Row", "ROOT", or "" for a
 * RAW/AUTO column name, as T-SQL leaves the position out).
 */
static void
validate_forxml_name_prefix(const std::string &probe,
							const std::string &reported_name,
							const char *name_kind,
							const char *invalid_kind)
{
	size_t colon = probe.find(':');

	if (colon == std::string::npos)
		return;					/* unprefixed, nothing to check */

	/*
	 * A leading colon is a malformed XML name rather than a missing
	 * declaration. T-SQL reports a different error (6850) for it, so leave it
	 * to the downstream XML name validation.
	 */
	if (colon == 0)
		return;

	std::string prefix = probe.substr(0, colon);

	/* 'xml' is always bound; its local part must be non-empty, with no colon */
	if (prefix == "xml")
	{
		std::string local = probe.substr(colon + 1);

		if (local.empty() || local.find(':') != std::string::npos)
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
				format_errmsg("%s name '%s' contains an invalid XML identifier "
					"as required by FOR XML; ':'(0x003A) is the first "
					"character at fault.",
					invalid_kind, reported_name.c_str()), 0, 0);
		return;
	}

	if (xmlnamespace_ctx.declared_prefixes.count(prefix) == 0)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
			format_errmsg("XML name space prefix '%s' declaration is missing "
				"for FOR XML %s '%s'.",
				prefix.c_str(), name_kind, reported_name.c_str()), 0, 0);
}

/*
 * Validate the prefixes of the FOR XML row name and ROOT name.
 *
 * for_clause holds more than one char_string child - RAW('row'), PATH('row')
 * and XMLSCHEMA('uri') all use it - so the row name cannot be picked out by
 * position. Walk the children in source order instead and bind a char_string to
 * the keyword that introduced it, which also keeps the XMLSCHEMA argument out
 * of the check (it is a target namespace URI, not an XML name). ROOT('name')
 * sits one level down, in the xml_common_directives subrule.
 *
 * Unlike a column alias, T-SQL validates these two names even when there is no
 * WITH XMLNAMESPACES clause at all, so this runs unconditionally. It also runs
 * before the column aliases are checked, because when both are undeclared
 * T-SQL reports the row name first, then the ROOT name, then the column.
 */
static void
validate_forxml_row_and_root_prefixes(TSqlParser::For_clauseContext *forCtx)
{
	bool row_name_next = false;

	if (!forCtx)
		return;

	for (auto *child : forCtx->children)
	{
		if (auto *term = dynamic_cast<antlr4::tree::TerminalNode *>(child))
		{
			size_t type = term->getSymbol()->getType();

			/*
			 * RAW('name') and PATH('name') introduce the row name. Only these
			 * two keywords touch the flag: the brackets and commas in between
			 * have to leave it set, and XMLSCHEMA has to clear it for the
			 * "FOR XML RAW, XMLSCHEMA('uri')" form where RAW takes no name.
			 */
			if (type == TSqlParser::RAW || type == TSqlParser::PATH)
				row_name_next = true;
			else if (type == TSqlParser::XMLSCHEMA)
				row_name_next = false;
			continue;
		}

		if (auto *str = dynamic_cast<TSqlParser::Char_stringContext *>(child))
		{
			if (row_name_next)
			{
				std::string row_name = strip_string_literal(::getFullText(str));

				validate_forxml_name_prefix(row_name, row_name, "row name", "Row");
			}
			row_name_next = false;
			continue;
		}

		if (auto *dir = dynamic_cast<TSqlParser::Xml_common_directivesContext *>(child))
		{
			if (dir->ROOT() && dir->char_string())
			{
				std::string root_name = strip_string_literal(::getFullText(dir->char_string()));

				validate_forxml_name_prefix(root_name, root_name, "ROOT name", "ROOT");
			}
		}
	}
}

/*
 * Does the FOR XML clause carry the TYPE directive? With TYPE the result is
 * an xml value, so T-SQL checks the RAW/AUTO column alias prefixes even when
 * no WITH XMLNAMESPACES clause is in scope (6846).
 *
 * Only when the statement is validated (a batch, or CREATE and ALTER), not
 * when a stored routine is compiled to run or restored: a routine stored
 * before this check existed keeps running.
 */
static bool
forxml_has_type(TSqlParser::For_clauseContext *fc)
{
	if (!fc || !pltsql_check_syntax || babelfish_dump_restore)
		return false;
	for (auto *d : fc->xml_common_directives())
		if (d->TYPE())
			return true;
	return false;
}

/*
 * Validate prefixed FOR XML column aliases against declared namespace prefixes.
 *
 * For every SELECT list alias of the form 'prefix:local' (only the char_string
 * form can carry a colon since 'id' aliases reject it), check that 'prefix' was
 * declared via WITH XMLNAMESPACES or is 'xml'; raise 6846 or 6850 if not.
 * As in T-SQL, PATH always checks; RAW and AUTO check when a namespace other
 * than 'xml' is declared, and otherwise, with TYPE, only undeclared prefixes.
 *
 * Helper handles both alias positions in select_list_elem:
 *   - SELECT col AS 'ns:Name'           -> expression_elem->as_column_alias
 *   - SELECT 'ns:Name' = col            -> expression_elem->column_alias (left side)
 */
static void
validate_forxml_column_alias_prefixes(TSqlParser::Select_listContext *selectList, bool is_path,
									  bool is_type = false)
{
	/*
	 * For PATH mode, T-SQL always validates prefixed aliases (and errors when
	 * the prefix isn't declared) regardless of whether WITH XMLNAMESPACES is
	 * present. For RAW/AUTO, validation applies when a namespace other than
	 * 'xml' is declared or the output is TYPE.
	 */
	bool		no_declarations = !xmlnamespace_ctx.non_xml_namespace_declared;

	if (!is_path && !is_type && no_declarations)
		return;

	/*
	 * Checked only because of TYPE: the predefined 'xml' prefix is always
	 * bound, so an alias such as xml:lang is valid there.
	 */
	bool		type_only = !is_path && is_type && no_declarations;
	if (!selectList)
		return;
	auto check_alias = [is_path, type_only](TSqlParser::Column_aliasContext *alias_ctx) {
		if (!alias_ctx)
			return;
		std::string raw;
		if (alias_ctx->char_string())
		{
			raw = ::getFullText(alias_ctx->char_string());
			/* strip surrounding quotes */
			if (raw.size() >= 2 && (raw.front() == '\'' || raw.front() == '"'))
			{
				char quote = raw.front();
				raw = raw.substr(1, raw.size() - 2);
				/*
				 * Collapse the doubled quotes the literal used to escape the
				 * delimiter, so the prefix compared against the declared ones
				 * (and reported if undeclared) is the alias's real value.
				 */
				std::string collapsed;
				collapsed.reserve(raw.size());
				for (size_t i = 0; i < raw.size(); i++)
				{
					collapsed += raw[i];
					if (raw[i] == quote && i + 1 < raw.size() && raw[i + 1] == quote)
						i++;
				}
				raw = collapsed;
			}
		}
		else if (alias_ctx->id())
		{
			/* bracketed/quoted identifier: [ns:a], "ns:a" */
			raw = stripQuoteFromId(alias_ctx->id());
		}
		else
		{
			return;
		}
		/*
		 * Keep the alias as written for the error message, and probe a copy for
		 * the prefix. In PATH mode a leading '@' marks the column as an
		 * attribute and is not part of the prefix, so drop it before looking:
		 * T-SQL still validates the prefix of an attribute alias.
		 */
		std::string name = raw;
		std::string probe = raw;
		if (is_path && !probe.empty() && probe.front() == '@')
			probe.erase(0, 1);
		size_t colon = probe.find(':');
		if (colon == std::string::npos)
			return;	/* unprefixed alias, nothing to check */
		/*
		 * Path-expression aliases (e.g. 'Name/@ns:lang') address nested
		 * elements, and a '@' anywhere other than the front is part of such an
		 * expression. Babelfish does not implement that form, so leave them
		 * alone rather than validating a prefix that would not be honoured.
		 */
		if (probe.find('/') != std::string::npos || probe.find('@') != std::string::npos)
			return;
		if (type_only && probe.compare(0, 4, "xml:") == 0)
			return;
		validate_forxml_name_prefix(probe, name, "column name",
									is_path ? "Column" : "");
	};
	for (auto *elem : selectList->select_list_elem())
	{
		if (!elem->expression_elem())
			continue;
		auto *exp_elem = elem->expression_elem();
		/* alias on the right: expr AS 'ns:Name' */
		if (exp_elem->as_column_alias())
			check_alias(exp_elem->as_column_alias()->column_alias());
		/* alias on the left: 'ns:Name' = expr */
		if (exp_elem->column_alias())
			check_alias(exp_elem->column_alias());
	}
}

/*
 * get_insert_exec_info - Extract all INSERT EXEC target info from the parse
 * context and return a populated InsertExecInfo struct.
 */
static InsertExecInfo *
get_insert_exec_info(TSqlParser::Dml_statementContext *ctx)
{
	InsertExecInfo *info = makeNode(InsertExecInfo);
	char *tbl_name = NULL;
	char *tbl_schema = NULL;
	char *tbl_db = NULL;

	extract_ddl_object_names(ctx->insert_statement()->ddl_object(),
							 &tbl_name, &tbl_schema, &tbl_db);

	/*
	 * Temp tables live in pg_temp, not user schemas. Strip any schema/db
	 * the user may have provided (e.g., dbo.#temp).
	 */
	if (tbl_name && tbl_name[0] == '#')
	{
		if (tbl_schema) { pfree(tbl_schema); tbl_schema = NULL; }
		if (tbl_db)     { pfree(tbl_db);     tbl_db = NULL; }
	}

	if (!tbl_name)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
			"INSERT EXEC requires a valid target table",
			getLineAndPos(ctx->insert_statement()));

	info->target  = tbl_name;
	info->schema  = tbl_schema;
	info->db_name = tbl_db;

	/* Build column list */
	List *column_list = NIL;
	auto column_list_ctx = ctx->insert_statement()->insert_column_name_list();
	if (column_list_ctx)
	{
		for (auto col : column_list_ctx->col)
		{
			auto ids = col->id();
			Assert(!ids.empty());
			if (!ids.empty() && ids.back() != nullptr)
			{
				std::string col_name = stripQuoteFromId(ids.back());
				if (!col_name.empty())
					column_list = lappend(column_list,
						makeString(downcase_truncate_identifier(col_name.c_str(), col_name.length(), true)));
			}
		}
	}
	info->columns = column_list;

	return info;
}

/*
 * set_insert_exec_info - Apply an InsertExecInfo pointer to the correct
 * statement type based on cmd_type.
 */
static void
set_insert_exec_info(PLtsql_stmt *stmt, InsertExecInfo *info)
{
	if (stmt->cmd_type == PLTSQL_STMT_EXEC)
		((PLtsql_stmt_exec *) stmt)->insert_exec = info;
	else if (stmt->cmd_type == PLTSQL_STMT_EXEC_BATCH)
		((PLtsql_stmt_exec_batch *) stmt)->insert_exec = info;
	else if (stmt->cmd_type == PLTSQL_STMT_EXEC_SP)
		((PLtsql_stmt_exec_sp *) stmt)->insert_exec = info;
	else
		Assert(false); /* INSERT EXEC can only target EXEC, EXEC_BATCH, or EXEC_SP */
}

/*
 * apply_exec_expression_rewriting - Apply expression rewriting for EXEC
 * and EXEC_BATCH statement types. This handles double-quoted identifier
 * rewriting and other query mutations for the execute statement.
 *
 * Note: PLTSQL_STMT_EXEC_SP (sp_executesql, sp_execute, sp_prepexec) does
 * not need expression rewriting — system SP arguments are explicit typed
 * parameters, not general SQL expressions containing double-quoted identifiers.
 */
static void
apply_exec_expression_rewriting(PLtsql_stmt *stmt, ParserRuleContext *baseCtx)
{
	/*
	 * For INSERT EXEC, any rewrite recorded for the INSERT
	 * target (e.g. the db/schema qualifier in "otherdb..t_target") sits before
	 * the EXEC start and would map to a negative offset. Those entries belong
	 * to the INSERT destination, not the executed statement, so drop them
	 * before running the mutator.
	 */
	size_t exec_start = baseCtx->getStart()->getStartIndex();
	for (auto it = rewritten_query_fragment.begin(); it != rewritten_query_fragment.end(); )
	{
		if (it->first < exec_start)
			it = rewritten_query_fragment.erase(it);
		else
			++it;
	}

	if (stmt->cmd_type == PLTSQL_STMT_EXEC)
	{
		PLtsql_stmt_exec *exec_stmt = (PLtsql_stmt_exec *) stmt;
		PLtsql_expr_query_mutator mutator(exec_stmt->expr, baseCtx);
		add_rewritten_query_fragment_to_mutator(&mutator);
		mutator.run();
	}
	else if (stmt->cmd_type == PLTSQL_STMT_EXEC_BATCH)
	{
		PLtsql_stmt_exec_batch *exec_batch_stmt = (PLtsql_stmt_exec_batch *) stmt;
		PLtsql_expr_query_mutator mutator(exec_batch_stmt->expr, baseCtx);
		/*
		 * We don't call markSelectFragment here — selectFragmentOffsets was
		 * recorded with ctx->parent as key, not baseCtx. For dynamic SQL in
		 * INSERT EXEC, we rewrite the entire expression string.
		 */
		add_rewritten_query_fragment_to_mutator(&mutator);
		mutator.run();
	}
}

static void
add_query_hints(PLtsql_expr_query_mutator *mutator, int contextOffset)
{
	std::string hint = validate_and_stringify_hints();
	int baseOffset = mutator->ctx->start->getStartIndex();
	int queryOffset = contextOffset - baseOffset;
	int initialTokenOffset = find_hint_offset(&mutator->expr->query[queryOffset]);
	mutator->add(contextOffset + initialTokenOffset, "", hint);
}

static std::string
validate_and_stringify_hints()
{
	ParserRuleContext* ctx = nullptr;
	// If a query has both join hint and query hint which is a join hint, it should have all the join hints as the query hints as well
	if (isJoinHintInOptionClause && ((join_hints_info[LOOP_JOIN_HINT] && !join_hints_info[LOOP_QUERY_HINT]) || (join_hints_info[HASH_JOIN_HINT] && !join_hints_info[HASH_QUERY_HINT]) || (join_hints_info[MERGE_JOIN_HINT] && !join_hints_info[MERGE_QUERY_HINT])))
	{
		clear_query_hints();
		clear_tables_info();
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Conflicting JOIN optimizer hints specified", getLineAndPos(ctx));
	}
	std::string hint =  "/*+ ";
	for (auto q_hint: query_hints)
	{
		hint += q_hint;
		hint += " ";
	}
	if (!leading_hint.empty())
		hint += leading_hint;
	hint += "*/";
	transform(hint.begin(), hint.end(), hint.begin(), ::tolower);

	return hint;
}

static int
find_hint_offset(const char *query)
{
	std::string queryString(query);
	size_t spaceIdx = queryString.find_first_of(" \t\n\v\f\r");
	size_t commentStartIdx = queryString.find("/*");

	//if there is no space and no comment default to beginning of statement
	if (commentStartIdx == std::string::npos && spaceIdx == std::string::npos)
		return 0;

	//if no comment return spaceIdx
	if (commentStartIdx == std::string::npos && spaceIdx < INT_MAX)
		return static_cast<int>(spaceIdx);

	//if no space return comment
	if (spaceIdx == std::string::npos && commentStartIdx < INT_MAX)
		return static_cast<int>(commentStartIdx);

	//if both comments and space return the index of the smaller.
	if (commentStartIdx != std::string::npos && spaceIdx != std::string::npos) {
		size_t smallest = min(spaceIdx, commentStartIdx);
		if (smallest < INT_MAX)
			return static_cast<int>(smallest);
	}
	return 0;
}

static void
clear_query_hints()
{
	query_hints.clear();
	leading_hint.clear();
	for (size_t i=0; i<JOIN_HINTS_INFO_VECTOR_SIZE; i++)
		join_hints_info[i] = false;
	isJoinHintInOptionClause = false;
}

static void
clear_tables_info()
{
	table_names.clear();
	alias_to_table_mapping.clear();
	table_to_alias_mapping.clear();
	num_of_tables = 0;
}

/*
 * NOTE: Currently there exist several similar mutator for historical reasons.
 * tsqlMutator is the first invented one, which modifies input stream directly.
 * However it has a limitation that rewritten fragment string should be shorter than
 * original string.
 * tsqlBuilder's main role is to create PLtsql_stmt_*. But, many query rewriting
 * logic was also added here because it already had a listner implementation.
 * To overcomse the limitation of tsqlBuilder, query fragment rewriting was invented
 * (please see the comment on rewritten_query_fragment).
 * tsqlSelectMutator was introduced to cover corner cases such as CREATE-VIEW and DECLARE-CURSOR
 * which need to deal with inner SELECT statement.
 * tsqlCommonMutator was added to cover a rewriting logic which needs to be applied in
 * batch-level statement and normal statement.
 *
 * TODO:
 * The plan is to incorporate all rewriting logics to tsqlCommonMutator. Other
 * mutators will be deprecated and existing query rewriting logics in tsqlBuilder
 * will be also moved. tsqlBuilder will focus on create Pltsql_stmt_* only.
 */

////////////////////////////////////////////////////////////////////////////////
// tsql Common Mutator
////////////////////////////////////////////////////////////////////////////////
class tsqlCommonMutator : public TSqlParserBaseListener
{
	/* see comment above. */
public:
	explicit tsqlCommonMutator() = default;
	bool in_create_or_alter_function = false;
	bool in_create_or_alter_procedure = false;
	bool in_create_or_alter_trigger = false;

	void enterCreate_or_alter_function(TSqlParser::Create_or_alter_functionContext *ctx) override {
		in_create_or_alter_function = true;
	}

	void exitCreate_or_alter_function(TSqlParser::Create_or_alter_functionContext *ctx) override {
		in_create_or_alter_function = false;
	}

	void enterCreate_or_alter_procedure(TSqlParser::Create_or_alter_procedureContext *ctx) override {
		in_create_or_alter_procedure = true;
	}

	void exitCreate_or_alter_procedure(TSqlParser::Create_or_alter_procedureContext *ctx) override {
		in_create_or_alter_procedure = false;
	}

	void enterCreate_or_alter_trigger(TSqlParser::Create_or_alter_triggerContext *ctx) override {
		in_create_or_alter_trigger = true;
	}

	void exitCreate_or_alter_trigger(TSqlParser::Create_or_alter_triggerContext *ctx) override {
		in_create_or_alter_trigger = false;
	}

	void enterTransaction_statement(TSqlParser::Transaction_statementContext *ctx) override {
		if (in_create_or_alter_function && ctx->COMMIT()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'COMMIT TRANSACTION' within a function.", 0, 0);
		}
		if (in_create_or_alter_function && ctx->ROLLBACK()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'ROLLBACK TRANSACTION' within a function.", 0, 0);
		}
		if (in_create_or_alter_function && ctx->SAVE()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'SAVEPOINT' within a function.", 0, 0);
		}
	}

	void enterPrint_statement(TSqlParser::Print_statementContext *ctx) override { 
		if (in_create_or_alter_function && ctx->PRINT()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'PRINT' within a function.", 0, 0);
		}
	}
	void enterRaiseerror_statement(TSqlParser::Raiseerror_statementContext * ctx) override { 
		if (in_create_or_alter_function && ctx->RAISERROR()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'RAISERROR' within a function.", 0, 0);
		}
	}

	void enterExecute_statement(TSqlParser::Execute_statementContext *ctx) override {
		if (in_create_or_alter_function && (ctx->EXEC() || ctx->EXECUTE())){
			TSqlParser::Execute_bodyContext *body = ctx->execute_body();
			if (body->LR_BRACKET())
			{
				std::vector<TSqlParser::Execute_var_stringContext *> exec_strings = body->execute_var_string();
				if (!exec_strings.empty())
				{
					throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'EXECUTE STRING' within a function.", 0, 0);
				}

			}
		}
	}

	void enterWaitfor_statement(TSqlParser::Waitfor_statementContext *ctx) override {
		if (in_create_or_alter_function && ctx->WAITFOR()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'WAITFOR' within a function.", 0, 0);
		}
	 }
	 
	void enterWaitfor_receive_statement(TSqlParser::Waitfor_receive_statementContext * ctx) override { 
		if (in_create_or_alter_function && ctx->WAITFOR()){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'WAITFOR' within a function.", 0, 0);
		}
	}

	void enterKill_statement(TSqlParser::Kill_statementContext *ctx) override {
		if (in_create_or_alter_function){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'KILL' within a function.", 0, 0);
		}
	}

	void enterCreate_partition_function(TSqlParser::Create_partition_functionContext *ctx) override {
		if (in_create_or_alter_function){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'CREATE PARTITION FUNCTION' within a function.", 0, 0);
		}
	}

	void enterDrop_partition_function(TSqlParser::Drop_partition_functionContext *ctx) override {
		if (in_create_or_alter_function){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'DROP PARTITION FUNCTION' within a function.", 0, 0);
		}
	}

	void enterCreate_partition_scheme(TSqlParser::Create_partition_schemeContext *ctx) override {
		if (in_create_or_alter_function){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'CREATE PARTITION SCHEME' within a function.", 0, 0);
		}
	}

	void enterDrop_partition_scheme(TSqlParser::Drop_partition_schemeContext *ctx) override {
		if (in_create_or_alter_function){
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Invalid use of a side-effecting operator 'DROP PARTITION SCHEME' within a function.", 0, 0);
		}
	}

	/* Column Name */
	void exitSimple_column_name(TSqlParser::Simple_column_nameContext *ctx) override
	{
		if (does_object_name_need_delimiter(ctx->id()))
			rewritten_query_fragment.emplace(std::make_pair(ctx->id()->start->getStartIndex(), std::make_pair(::getFullText(ctx->id()), delimit_identifier(ctx->id()))));
	}

	void exitInsert_column_id(TSqlParser::Insert_column_idContext *ctx) override
	{
		// qualifier and DOT is totally ignored
		for (auto dot : ctx->DOT())
			rewritten_query_fragment.emplace(std::make_pair(dot->getSymbol()->getStartIndex(), std::make_pair(::getFullText(dot), ""))); // remove dot
		for (auto ign : ctx->ignore)
			rewritten_query_fragment.emplace(std::make_pair(ign->start->getStartIndex(), std::make_pair(::getFullText(ign), ""))); // remove ignore

		// qualified identifier doesn't need delimiter
		if (ctx->DOT().empty() && does_object_name_need_delimiter(ctx->id().back()))
			rewritten_query_fragment.emplace(std::make_pair(ctx->id().back()->start->getStartIndex(), std::make_pair(::getFullText(ctx->id().back()), delimit_identifier(ctx->id().back()))));
	}

	/*
	 * PG's multi-argument GROUPING() returns the same bitmask as T-SQL
	 * GROUPING_ID(), so only the function name needs rewriting.
	 */
	void exitAggregate_windowed_function(TSqlParser::Aggregate_windowed_functionContext *ctx) override
	{
		if (ctx->GROUPING_ID())
			rewritten_query_fragment.emplace(std::make_pair(ctx->GROUPING_ID()->getSymbol()->getStartIndex(),
				std::make_pair(::getFullText(ctx->GROUPING_ID()), "GROUPING")));
	}

	void exitFunction_call(TSqlParser::Function_callContext *ctx) override
	{
		handleGeospatialFunctionsInFunctionCall(ctx);
		handleXMLFunctionsInFunctionCall(ctx);

		if (ctx->func_proc_name_server_database_schema())
		{
			auto fpnsds = ctx->func_proc_name_server_database_schema();

			if (fpnsds->DOT().empty() && fpnsds->id().back()->keyword()) /* built-in functions */
			{
				auto id = fpnsds->id().back();

				if (id->keyword()->NULLIF()) /* NULLIF */
				{
					if (ctx->function_arg_list() && !ctx->function_arg_list()->expression().empty())
					{
						auto first_arg = ctx->function_arg_list()->expression().front();
						if (dynamic_cast<TSqlParser::Constant_exprContext*>(first_arg) && static_cast<TSqlParser::Constant_exprContext*>(first_arg)->constant()->NULL_P())
							throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, "The first argument to NULLIF cannot be a constant NULL.", getLineAndPos(first_arg));
					}
				}
				if (id->keyword()->CHECKSUM())
				{
					if (ctx->function_arg_list() && !ctx->function_arg_list()->expression().empty())
					{
						for (auto arg: ctx->function_arg_list()->expression())
						{
							if (dynamic_cast<TSqlParser::Constant_exprContext*>(arg) && static_cast<TSqlParser:: Constant_exprContext*>(arg)->constant()->NULL_P())
								throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, "Argument NULL is invalid for CHECKSUM().", getLineAndPos(arg));
						}
					}
				}
				if (id->keyword()->TRIM())
				{
					size_t startPosition = id->keyword()->start->getStartIndex();
					rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair("", "sys.")));
				}
			}

			if (ctx->func_proc_name_server_database_schema()->procedure)
			{
				std::string proc_name = stripQuoteFromId(ctx->func_proc_name_server_database_schema()->procedure);
				if (pg_strcasecmp(proc_name.c_str(), "identity") == 0) 
				{
					has_identity_function = true;
				}

				if (pg_strcasecmp(proc_name.c_str(), "identity_into_bigint") == 0)
				{
					throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, 
						format_errmsg("function %s does not exist", proc_name.c_str()), getLineAndPos(ctx));
				}
			}
		}
	}

	void exitTRIM(TSqlParser::TRIMContext *ctx) override
	{
		rewrite_function_trim_to_sys_trim(ctx);
	}

	void exitXml_func_arg(TSqlParser::Xml_func_argContext *ctx) override
	{
		if (ctx->EXIST() || ctx->VALUE() || ctx->QUERY())
		{
			size_t startPosition = ctx->start->getStartIndex();
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair("", "bbf_xml")));
		}
	}

	void exitXml_nodes_method(TSqlParser::Xml_nodes_methodContext *ctx) override
	{
		validateXMLNodeFunctionArg(ctx);
				
		std::string ctx_str = ::getFullText(ctx);			
					
		size_t startPosition = ctx->NODES()->getSymbol()->getStartIndex();
		rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair("", "bbf_xml")));

		std::string original_expr = ctx_str.substr(0, ctx->DOT()->getSymbol()->getStartIndex() - ctx->start->getStartIndex() + 1);		
		std::string expr = original_expr;
				
		/* quoting local_id here so as to remove possibility of multiple rewrites in a single context */
		int offset1 = 0;
		std::vector<size_t> keysToRemove;
		for (auto &entry : local_id_positions)
		{
			if(entry.first >= ctx->start->getStartIndex() && entry.first < ctx->DOT()->getSymbol()->getStartIndex())
			{
				/* Here we are quoting local_id which is before the function name */
				int local_index = (int)entry.first - ctx->start->getStartIndex() + offset1;
				if(expr.substr(local_index, entry.second.size()) ==  entry.second)
				{
					keysToRemove.push_back(entry.first);
					expr = expr.substr(0, local_index) + "\"" + entry.second + "\"" + expr.substr(local_index + entry.second.size());
					offset1 += 2;
				}
			}
		}
		for (const auto &key : keysToRemove) local_id_positions.erase(key);
		keysToRemove.clear();
		
		rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(original_expr, "")));		
		
		expr.pop_back(); /* remove the trailing dot character */
		/*
		 * Rewrite: xmlcol.nodes('xpath') -> bbf_xml('xpath', xmlcol[, nsarray])
		 * If WITH XMLNAMESPACES context is active, append the namespace array
		 * literal as an extra argument so the namespace-aware bbf_xmlnodes
		 * overload is resolved.
		 */
		std::string nodes_tail = ", " + expr;
		std::set<std::string> declared;
		std::string ns_array = xml_method_namespace_array(ctx, &declared);
		if (ctx->xquery)
			check_xquery_prefixes(
				strip_string_literal(::getFullText(ctx->xquery)),
				declared, "nodes", ctx->xquery);
		if (!ns_array.empty())
			nodes_tail += ", " + ns_array;
		rewritten_query_fragment.emplace(std::make_pair(ctx->RR_BRACKET()->getSymbol()->getStartIndex(), std::make_pair("", nodes_tail)));		
	}
	
	void enterGroup_by_item(TSqlParser::Group_by_itemContext *ctx) override
	{
	    // Recursively search for xml_proc_name_table_column in the subtree
	    if (hasDescendantOfType<TSqlParser::Xml_proc_name_table_columnContext>(ctx))
	    {
	        throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED,
	            "XML methods are not allowed in a GROUP BY clause.", 0, 0);
	    }
	}
	
	// Determine if this node has a particular type of child node somewhere in the tree below it
	template <class T>
	static bool hasDescendantOfType(antlr4::tree::ParseTree *node)
	{
	    for (auto *child : node->children)
	    {
	        if (dynamic_cast<T *>(child))
	            return true;
	        if (hasDescendantOfType<T>(child))
	            return true;
	    }
	    return false;
	}

	void exitDatatype_coloncolon_methods(TSqlParser::Datatype_coloncolon_methodsContext *ctx) override
	{
		std::string typeStr = ::getFullText(ctx->data_type());
		PLtsql_type *type = parse_datatype(typeStr.c_str(), 0);

		if (is_tsql_geometry_or_geography_datatype(type->typoid))
		{
			/* 
			 * Rewrite the Static methods of geometry and geography as follows 
			 * ([sys.]geometry::method / [sys.]geography::method )-> geometry__method / geography__method
			 */
			if (ctx->datatype_static_method())
			{
				std::string ctx_str = ::getFullText(ctx);
				std::string original_exp = ctx_str.substr(0, ctx->datatype_static_method()->stop->getStopIndex() - ctx->start->getStartIndex() + 1);
				std::string rewritten_exp = std::string(type->typname) + "__" + ::getFullText(ctx->datatype_static_method());

				rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(original_exp, rewritten_exp)));
			}
			else
			{
				if (ctx->datatype_field_or_method()->method)
				{
					TSqlParser::IdContext *method = ctx->datatype_field_or_method()->method;
					std::string methodNameStr;

					methodNameStr = stripQuoteFromId(method);
					throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_OBJECT, format_errmsg("Could not find method '%s' for type %s.", methodNameStr.c_str(), typeStr.c_str()), getLineAndPos(ctx));
				}
				else if (ctx->datatype_field_or_method()->field)
				{
					TSqlParser::IdContext *field = ctx->datatype_field_or_method()->field;
					std::string fieldNameStr;

					fieldNameStr = stripQuoteFromId(field);
					throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_OBJECT, format_errmsg("Could not find property or field '%s' for type %s.", fieldNameStr.c_str(), typeStr.c_str()), getLineAndPos(ctx));
				}
			}
		}
		else
		{
			// if type is not a datatype which support static methods/fields throw error
			throw PGErrorWrapperException(ERROR, ERRCODE_DATATYPE_MISMATCH, format_errmsg("Cannot call methods on %s.", typeStr.c_str()), getLineAndPos(ctx->data_type()));
		}

	}

	/* We are adding handling for CLR_UDT Types in:
	 * tsqlCommonMutator: for cases CREATE/ALTER View, Procedure, Function
	 */
	void exitClr_udt_func_call(TSqlParser::Clr_udt_func_callContext *ctx) override
	{
		handleClrUdtFuncCall(ctx);
	}

	void exitFull_column_name(TSqlParser::Full_column_nameContext *ctx) override
	{
		handleFullColumnNameCtx(ctx);
	}

	/* Object Name */

	void exitFull_object_name(TSqlParser::Full_object_nameContext *ctx) override
	{
		if (ctx->DOT().size() >= 3 && ctx->server) /* server.db.schema.objname */
		{
			TSqlParser::IdContext *obj_server = ctx->server;
			TSqlParser::IdContext *obj_database = ctx->database;
			TSqlParser::IdContext *obj_schema = ctx->schema;
			TSqlParser::IdContext *obj_name = ctx->object_name;

			std::string full_object_name = ::getFullText(ctx);
			std::string server_name_str;

			if (obj_server->keyword())
				server_name_str = getFullText(obj_server->keyword());
			else
				server_name_str = getIDName(obj_server->DOUBLE_QUOTE_ID(), obj_server->SQUARE_BRACKET_ID(), obj_server->ID());

			std::string quoted_server_str = std::string("'") + server_name_str + std::string("'");

			std::string three_part_name = ::getFullText(obj_database) + std::string(".") + ::getFullText(obj_schema) + std::string(".") + ::getFullText(obj_name);

			/*
			 * When we come across a four-part object name, we will replace it with OPENQUERY(). Currently,
			 * we only support four-part object names in read-only context. So, a call like:
			 *
			 *	SELECT col_a, col_b FROM server_name.db_name.schema_name.obj_name
			 *
			 * will be re-written as:
			 *
			 *	SELECT col_a, col_b FROM openquery_internal('server_name', 'SELECT * FROM db_name.schema_name.obj_name')
			 */
			std::string str = std::string("openquery_internal(") + quoted_server_str + std::string(", 'SELECT * FROM ") + three_part_name + std::string("')");

			rewritten_query_fragment.emplace(std::make_pair(obj_server->start->getStartIndex(), std::make_pair(::getFullText(ctx), str)));
		}
		else
		{
			GetCtxFunc<TSqlParser::Full_object_nameContext *> getDatabase = [](TSqlParser::Full_object_nameContext *o) { return o->database; };
			GetCtxFunc<TSqlParser::Full_object_nameContext *> getSchema = [](TSqlParser::Full_object_nameContext *o) { return o->schema; };
			GetCtxFunc<TSqlParser::Full_object_nameContext *> getObject = [](TSqlParser::Full_object_nameContext *o) { return o->object_name; };
			std::string rewritten_name = rewrite_object_name_with_omitted_db_and_schema_name(ctx, getDatabase, getSchema, getObject);
			std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
			if (!rewritten_name.empty())
				rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_name)));
			if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
				rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));

			// qualified identifier doesn't need delimiter
			if (ctx->DOT().empty() && does_object_name_need_delimiter(ctx->object_name))
				rewritten_query_fragment.emplace(std::make_pair(ctx->object_name->start->getStartIndex(), std::make_pair(::getFullText(ctx->object_name), delimit_identifier(ctx->object_name))));
		}
	}

	void exitTable_name(TSqlParser::Table_nameContext *ctx) override
	{
		GetCtxFunc<TSqlParser::Table_nameContext *> getDatabase = [](TSqlParser::Table_nameContext *o) { return o->database; };
		GetCtxFunc<TSqlParser::Table_nameContext *> getSchema = [](TSqlParser::Table_nameContext *o) { return o->schema; };
		GetCtxFunc<TSqlParser::Table_nameContext *> getObject = [](TSqlParser::Table_nameContext *o) { return o->table; };
		std::string rewritten_name = rewrite_object_name_with_omitted_db_and_schema_name(ctx, getDatabase, getSchema, getObject);
		std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
		if (!rewritten_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_name)));
		if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));

		// qualified identifier doesn't need delimiter
		if (ctx->DOT().empty() && does_object_name_need_delimiter(ctx->table))
			rewritten_query_fragment.emplace(std::make_pair(ctx->table->start->getStartIndex(), std::make_pair(::getFullText(ctx->table), delimit_identifier(ctx->table))));
	}

	void exitTable_alias(TSqlParser::Table_aliasContext *ctx) override
	{
		if (does_object_name_need_delimiter(ctx->id()))
			rewritten_query_fragment.emplace(std::make_pair(ctx->id()->start->getStartIndex(), std::make_pair(::getFullText(ctx->id()), delimit_identifier(ctx->id()))));
	}

	void exitSimple_name(TSqlParser::Simple_nameContext *ctx) override
	{
		GetCtxFunc<TSqlParser::Simple_nameContext *> getDatabase = [](TSqlParser::Simple_nameContext *o) { return nullptr; }; // can't exist
		GetCtxFunc<TSqlParser::Simple_nameContext *> getSchema = [](TSqlParser::Simple_nameContext *o) { return o->schema; };
		GetCtxFunc<TSqlParser::Simple_nameContext *> getObject = [](TSqlParser::Simple_nameContext *o) { return o->name; };
		std::string rewritten_name = rewrite_object_name_with_omitted_db_and_schema_name(ctx, getDatabase, getSchema, getObject);
		std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
		if (!rewritten_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_name)));
		if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));

		// qualified identifier doesn't need delimiter
		if (ctx->DOT().empty() && does_object_name_need_delimiter(ctx->name))
			rewritten_query_fragment.emplace(std::make_pair(ctx->name->start->getStartIndex(), std::make_pair(::getFullText(ctx->name), delimit_identifier(ctx->name))));
	}

	void exitFunc_proc_name_schema(TSqlParser::Func_proc_name_schemaContext *ctx) override
	{
		GetCtxFunc<TSqlParser::Func_proc_name_schemaContext *> getDatabase = [](TSqlParser::Func_proc_name_schemaContext *o) { return nullptr; }; // can't exist
		GetCtxFunc<TSqlParser::Func_proc_name_schemaContext *> getSchema = [](TSqlParser::Func_proc_name_schemaContext *o) { return o->schema; };
		GetCtxFunc<TSqlParser::Func_proc_name_schemaContext *> getObject = [](TSqlParser::Func_proc_name_schemaContext *o) { return o->procedure; };
		std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
		std::string rewritten_name = rewrite_object_name_with_omitted_db_and_schema_name(ctx, getDatabase, getSchema, getObject);
		if (!rewritten_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_name)));
		if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));

		// don't need to call does_object_name_need_delimiter() because problematic keywords are already allowed as function name
	}

	void exitFunc_proc_name_database_schema(TSqlParser::Func_proc_name_database_schemaContext *ctx) override
	{
		GetCtxFunc<TSqlParser::Func_proc_name_database_schemaContext *> getDatabase = [](TSqlParser::Func_proc_name_database_schemaContext *o) { return o->database; };
		GetCtxFunc<TSqlParser::Func_proc_name_database_schemaContext *> getSchema = [](TSqlParser::Func_proc_name_database_schemaContext *o) { return o->schema; };
		GetCtxFunc<TSqlParser::Func_proc_name_database_schemaContext *> getObject = [](TSqlParser::Func_proc_name_database_schemaContext *o) { return o->procedure; };
		std::string rewritten_name = rewrite_object_name_with_omitted_db_and_schema_name(ctx, getDatabase, getSchema, getObject);
		std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
		if (!rewritten_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_name)));
		if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
			rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));

		// don't need to call does_object_name_need_delimiter() because problematic keywords are already allowed as function name
	}

	void enterExecute_body_batch(TSqlParser::Execute_body_batchContext *ctx) override
	{
		in_execute_body_batch = true;
	}

	void exitExecute_body_batch(TSqlParser::Execute_body_batchContext *ctx) override
	{
		in_execute_body_batch = false;
	}

	void exitFunc_proc_name_server_database_schema(TSqlParser::Func_proc_name_server_database_schemaContext *ctx) override
	{
		GetCtxFunc<TSqlParser::Func_proc_name_server_database_schemaContext *> getDatabase = [](TSqlParser::Func_proc_name_server_database_schemaContext *o) { return o->database; };
		GetCtxFunc<TSqlParser::Func_proc_name_server_database_schemaContext *> getSchema = [](TSqlParser::Func_proc_name_server_database_schemaContext *o) { return o->schema; };
		GetCtxFunc<TSqlParser::Func_proc_name_server_database_schemaContext *> getObject = [](TSqlParser::Func_proc_name_server_database_schemaContext *o) { return o->procedure; };
		std::string rewritten_name = rewrite_object_name_with_omitted_db_and_schema_name(ctx, getDatabase, getSchema, getObject);
		std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
		if (!rewritten_name.empty())
		{
			int EXEC_prepend_length = (in_execute_body_batch) ? fragment_EXEC_prefix.length() : 0;  // add length of prefix prepended internally for execute_body_batch 
			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex()+EXEC_prepend_length, std::make_pair(::getFullText(ctx), rewritten_name)));
		}
		if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
		{
			rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));
		}

		// don't need to call does_object_name_need_delimiter() because problematic keywords are already allowed as function name
	}

	void exitGrant_statement(TSqlParser::Grant_statementContext* ctx) override
	{
		if (ctx->permissions())
		{
			const auto &permissions = ctx->permissions()->permission();
			for (const auto perm : permissions)
			{
				const auto exec = perm->single_permission()->EXEC();
				if (exec)
					rewritten_query_fragment.emplace(std::make_pair(exec->getSymbol()->getStartIndex(),
													 std::make_pair(::getFullText(exec), "EXECUTE")));
			}
		}
	}

	void exitRevoke_statement(TSqlParser::Revoke_statementContext* ctx) override
	{
		if (ctx->permissions())
		{
			const auto &permissions = ctx->permissions()->permission();
			for (const auto perm : permissions)
			{
				const auto exec = perm->single_permission()->EXEC();
				if (exec)
					rewritten_query_fragment.emplace(std::make_pair(exec->getSymbol()->getStartIndex(),
													 std::make_pair(::getFullText(exec), "EXECUTE")));
			}
		}
	}

	void exitOpen_xml(TSqlParser::Open_xmlContext *ctx) override
	{
		if(ctx->table_name())
		{
			rewritten_query_fragment.emplace(std::make_pair(ctx->table_name()->start->getStartIndex(),
											 std::make_pair("", "TABLE ")));

		}
	}

	void exitOpen_query(TSqlParser::Open_queryContext *ctx) override
	{
		TSqlParser::IdContext *linked_srv = ctx->linked_server;

		/* 
		 * The calling syntax for T-SQL OPENQUERY is OPENQUERY(linked_server, 'query')
		 * which means that linked_server is passed as an identifier (without quotes)
		 * 
		 * Since we have implemented OPENQUERY as a PG function, the linked_server gets
		 * interpreted as a column. To fix this, we enclose the linked_server in single
		 * quotes, so that the function now gets called as openquery_internal('linked_server', 'query')
		 */
		if (linked_srv)
		{
			std::string linked_srv_name;

			if (linked_srv->keyword())
				linked_srv_name = getFullText(linked_srv->keyword());
			else
				linked_srv_name = getIDName(linked_srv->DOUBLE_QUOTE_ID(), linked_srv->SQUARE_BRACKET_ID(), linked_srv->ID());

			std::string str = std::string("'") + linked_srv_name + std::string("'");

			rewritten_query_fragment.emplace(std::make_pair(ctx->OPENQUERY()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->OPENQUERY()), "openquery_internal")));
			rewritten_query_fragment.emplace(std::make_pair(linked_srv->start->getStartIndex(), std::make_pair(linked_srv_name, str)));
		}
	}

	void exitSTRING_AGG(TSqlParser::STRING_AGGContext *ctx) override
	{
		/* 
		 * For User Defined Function/Procedure/Trigger the language of the body of Function/Procedure/Trigger is set as 'pltsql' 
		 * hence we cannot rewrite the STRING_AGG query into PG syntax during creation of this objects, 
		 * hence skipped the rewriting of STRING_AGG query for Function/Procedure/Trigger. 
		 * Also, Function's/Procedure's/Trigger's body gets compiled during its execution so the rewriting of
		 * STRING_AGG query will happen during execution.
		 */
		if (!(in_create_or_alter_function || in_create_or_alter_procedure || in_create_or_alter_trigger))
			rewrite_string_agg_query(ctx);
	}

	/*
	 * The $PARTITION function handling is implemented in the
	 * tsqlCommonMutator to support its usage not only from direct calls
	 * but also within Views, Procedures, and Functions.
	 */
	void exitPartition_function_call(TSqlParser::Partition_function_callContext *ctx) override
	{
		/*
		 * Re-write db_name.$PARTITION.partition_func_name(exp)
		 * to sys.search_partition(partition_func_name, exp, db_name)
		 * where db_name is optional.
		 */

		/* Replace "$PARTITION" with "sys.search_partition(partition_func_name, ".*/
		rewritten_query_fragment.emplace(std::make_pair(ctx->DOLLAR_PARTITION()->getSymbol()->getStartIndex(),
					std::make_pair(::getFullText(ctx->DOLLAR_PARTITION()),  "sys.search_partition('" + stripQuoteFromId(ctx->func_name) + "', ")));

		/* Remove dot after the $PARTITION, partition function name and "(" from query. */
		rewritten_query_fragment.emplace(std::make_pair(ctx->DOT().back()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->DOT().back()), "")));
		rewritten_query_fragment.emplace(std::make_pair(ctx->id().back()->start->getStartIndex(), std::make_pair(::getFullText(ctx->id().back()), "")));
		rewritten_query_fragment.emplace(std::make_pair(ctx->LR_BRACKET()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->LR_BRACKET()),"")));

		/* Re-write db_name only if exits in the query. */
		if (ctx->db_name)
		{
			/* Replace the ")" with the ", db_name) ". */
			rewritten_query_fragment.emplace(std::make_pair(ctx->RR_BRACKET()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->RR_BRACKET()), ", '" + stripQuoteFromId(ctx->db_name) + "')")));
			/* Remove db_name and dot after that from query. */
			rewritten_query_fragment.emplace(std::make_pair(ctx->id().front()->start->getStartIndex(), std::make_pair(::getFullText(ctx->id().front()), "")));
			rewritten_query_fragment.emplace(std::make_pair(ctx->DOT().front()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->DOT().front()), "")));
		}
	}
};

////////////////////////////////////////////////////////////////////////////////
// tsql Select Statement Mutator
////////////////////////////////////////////////////////////////////////////////
class tsqlSelectStatementMutator : public TSqlParserBaseListener
{
	/*
	 * For some cases, e.g., batch level statement, declare statement, etc, we cannot rely only on tsqlBuilder.
	 * However, we need to mutate select statements regardless of having tsqlBuilder.
	 * This mutator should be used for the case where tsqlBuilder::exitSelect_statement() cannot be called.
	 */
public:
	PLtsql_expr_query_mutator *mutator;
	bool in_create_or_alter_view = false;
public:
	tsqlSelectStatementMutator() = default;
	/* Corner case check. If a view is created on a temporary table, we should throw an exception.
	 * Here we are setting up flags for later check.
	 */ 
	void enterCreate_or_alter_view(TSqlParser::Create_or_alter_viewContext *ctx)
	{
		in_create_or_alter_view = true;
	}

	void exitCreate_or_alter_view(TSqlParser::Create_or_alter_viewContext *ctx)
	{
		in_create_or_alter_view = false;
	}

	void exitSelect_statement(TSqlParser::Select_statementContext *ctx) override
	{
		if (mutator)
			process_select_statement(ctx, mutator);
	}

	void exitQuery_specification(TSqlParser::Query_specificationContext *ctx) override
	{
		if (mutator)
			process_query_specification(ctx, mutator, false);
	}

	void exitTable_source_item(TSqlParser::Table_source_itemContext *ctx) override 
	{
		std::string table_name = extractTableName(nullptr, ctx);

		if (in_create_or_alter_view && !table_name.empty() && table_name.at(0)=='#')
		{
			in_create_or_alter_view = false;
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Views or functions are not allowed on temporary tables. Table names that begin with '#' denote temporary tables.", 0, 0);
		}
	}

	void exitDml_statement(TSqlParser::Dml_statementContext *ctx) override
	{
		process_execsql_remove_unsupported_tokens(ctx, mutator);
		if (mutator && query_hints.size() && enable_hint_mapping)
		{
			add_query_hints(mutator, ctx->start->getStartIndex());
			clear_query_hints();
		}
		if (table_names.size())
			clear_tables_info();
	}
};

////////////////////////////////////////////////////////////////////////////////
// tsqlBuilder
////////////////////////////////////////////////////////////////////////////////

/*
 * In order to exploit common rewriting logic in tsqlCommonMutator and
 * existing logic in tsqlBuilder, inherit TSqlCommonMutator, all rewriting
 * logic will run in one walker.
 * This will be refactored later. Please see the comment on TSqlCommonMutator
 * for details.
 * */
class tsqlBuilder : public tsqlCommonMutator
{
public:
	std::unique_ptr<tree::ParseTreeProperty<void *>> code;
	const std::vector<std::string> &ruleNames;
	TSqlParser::Tsql_fileContext *root;

    int nodeID = 0;
    tree::ParseTree *parser;
    MyInputStream &stream;

	const std::vector<int> double_quota_places;
	int parameterIndex = 0;

	bool is_cross_db = false;
	std::string schema_name;
	std::string db_name;
	bool in_func_body_return_select_body = false;

	// We keep a stack of the containers that are active during a traversal.
	// A container will correspond to a block or a batch - these are containers
	// because they contain a list of the PLtsql_stmt structures.

	// When we walk the parse tree, we  push an entry onto the containers
	// stack each time we enter a block (or a batch).  We pop the top of
	// the stack when we leave (exit) a block or batch.

	// When we enter a cfl_stmt, a ddl_statement, a dml_statement, or
	// any other statement, we create a PLtsql_stmt structure and add
	// that to the list at the top of the container stack.

	// Since we don't have an otherwise convenient way to amend the
	// the ParserRuleContext class, we will use the 'bodies' hash -
	// the key to the hash is the address of the container and the
	// payload is a pointer to the List of members of tha container.


	std::vector<ParserRuleContext *> containers;
	std::unordered_map<ParserRuleContext  *, List *> bodies;
	std::unique_ptr<PLtsql_expr_query_mutator> statementMutator;

    tsqlBuilder(tree::ParseTree *p, const std::vector<std::string> &rules, MyInputStream &s, 
	std::vector<int> &quota_places)
		: code(std::make_unique<tree::ParseTreeProperty<void *>>()),
		  ruleNames(rules),
		  root(nullptr),
		  parser(p),
		  stream(s),
		  double_quota_places(quota_places)
    {
		rootInitializers = NIL;
		statementMutator = nullptr;
    }

	~tsqlBuilder()
	{
		//		ListCell *s;

		//		foreach(s, rootInitializers)
		//		{
			//PLtsql_stmt *stmt = (PLtsql_stmt *) lfirst(s);

		//		}
	}

	std::string
	getNodeDesc(ParseTree *t)
	{
		std::string result = Trees::getNodeText(t, this->ruleNames);

		return result;
	}

	ParserRuleContext *
	peekContainer()
	{
		return containers.back();
	}

	void
	pushContainer(ParserRuleContext *container)
	{
		if (pltsql_enable_antlr_detailed_log)
			std::cout << "    pushing container " << (void *) container << std::endl;

		containers.push_back(container);
		setCode(container, NIL);
	}

	ParserRuleContext *
	popContainer(ParserRuleContext *container)
	{
		auto result = containers.back();

		if (pltsql_enable_antlr_detailed_log)
			std::cout << " popping container " << (void *) result << std::endl;

		containers.pop_back();

		// NOTE: if the caller provided a container, we want
		//       to verify that the pointer we just popped
		//		 is the same.

		return result;
	}

    void
    setCode(tree::ParseTree *node, List *newList)
    {
		code->put(node, (void *) newList);
    }

    List *
    getCode(tree::ParseTree *node)
    {
		return (List *) (code->get(node));
    }

	// Tree listener overrides

	void enterEveryRule(ParserRuleContext *ctx) override
	{
		std::string desc{getNodeDesc(ctx)};

		if (pltsql_enable_antlr_detailed_log)
			std::cout << "+entering (tsqlBuilder)" << (void *) ctx << "[" << desc << "]" << std::endl;
	}

	void exitEveryRule(ParserRuleContext *ctx) override
	{
		std::string desc{getNodeDesc(ctx)};

		if (pltsql_enable_antlr_detailed_log)
			std::cout << "-leaving (tsqlBuilder)" << (void *) ctx << "[" << desc << "]" << std::endl;
	}

	void graft(PLtsql_stmt *stmt, ParserRuleContext *container)
	{
		if (stmt)
		{
			List *siblings = getCode(container);

			if (pltsql_enable_antlr_detailed_log)
				std::cout << "    grafting stmt (" << (void *) stmt << ") to list for container(" << (void *) container << ")" << std::endl;

			setCode(container, lappend(siblings, stmt));
		}
		else
		{
			if (pltsql_enable_antlr_detailed_log)
				std::cout << "    grafting stmt (" << (void *) stmt << ") to list for container(" << (void *) container << ")" << std::endl;
		}
	}

	// stmt is meaningless. change it to NOP
	void make_nop(PLtsql_stmt *stmt, ParserRuleContext *container)
	{
		List *siblings = getCode(container);

		if (pltsql_enable_antlr_detailed_log)
			std::cout << "    remove stmt (" << (void *) stmt << ") from list for container(" << (void *) container << ")" << std::endl;
		setCode(container, list_delete_ptr(siblings, stmt));
	}

	/*
	 * Replace a grafted statement with a new one.
	 * Used for INSERT EXEC where we replace PLtsql_stmt_execsql with PLtsql_stmt_exec
	 */
	void replaceGraftedStatement(ParserRuleContext *ctx, PLtsql_stmt *new_stmt)
	{
		PLtsql_stmt *old_stmt = getPLtsql_fragment(ctx);
		ParserRuleContext *container = peekContainer();

		/*
		 * old_stmt is always set for INSERT EXEC — exitDml_statement attaches
		 * a PLtsql_stmt_execsql fragment before this function is called.
		 * Reaching here means a broken parser state.
		*/
		Assert(old_stmt != NULL && container != NULL);
		if (!old_stmt || !container)
			elog(ERROR, "INSERT EXEC: internal parser state error in replaceGraftedStatement");

		List *siblings = getCode(container);
		ListCell *lc;
		int pos = 0;

		if (pltsql_enable_antlr_detailed_log)
			std::cout << "    replacing stmt (" << (void *) old_stmt << ") with (" << (void *) new_stmt << ") in container(" << (void *) container << ")" << std::endl;

		/* Find the position of the old statement */
		bool found = false;
		foreach(lc, siblings)
		{
			if (lfirst(lc) == old_stmt) 
			{ 
				found = true; 
				break; 
			}
			pos++;
		}
		if (!found)
			elog(ERROR, "INSERT EXEC: grafted statement not found in container");

		/* Remove old statement and insert new one at the same position */
		siblings = list_delete_ptr(siblings, old_stmt);
		siblings = list_insert_nth(siblings, pos, new_stmt);
		setCode(container, siblings);

		/* Update the fragment mapping */
		attachPLtsql_fragment(ctx, new_stmt);
	}

	//////////////////////////////////////////////////////////////////////////////
	// Container statement management
	//////////////////////////////////////////////////////////////////////////////

	void enterTsql_file(TSqlParser::Tsql_fileContext *ctx) override
    {
		// The root of the parse tree is typically a batch - we
		// will store the root here (in 'root').
		//
		// A batch is also a container (the highest container in
		// the tree) so we call pushContainer() to push this
		// node onto the container stack.

		// Since this is the root of the parse tree, we expect
		// 'root' to be null on entry, if it's not null, that
		// implies that we are re-using a tsqlBuilder instead
		// creating a new one.

		Assert(root == nullptr);

		root = ctx;

		pushContainer(ctx);
    }

    void exitTsql_file(TSqlParser::Tsql_fileContext *ctx) override
    {
		// We are finished walking the parse tree (the root of the
		// parse tree is typically a batch node). We give the PLtsql_stmt
		// tree to the caller by setting pltsql_parse_result, just like
		// the (obsolete) bison parser.
		pltsql_parse_result = (PLtsql_stmt_block *) makeBatch(ctx, *this);

		// Reset 'root' to indicate that we no longer have a PLtsql_stmt tree.
		root = nullptr;

		// A batch is a container so we pop it off the container
		// stack.
		popContainer(ctx);
    }

  	void enterBlock_statement(TSqlParser::Block_statementContext *ctx) override
	{
		// A (BEGIN/END) block is a container so push this node to the
		// top of the container stack. As we continue to walk the ANTLR
		// parse tree and create new PLtsql_stmt nodes, we graft those
		// new nodes to the most-recently seen container node (that is,
	    // the container on top of the container stack).
		pushContainer(ctx);
	}

	void exitBlock_statement(TSqlParser::Block_statementContext *ctx) override
	{
		// We've now processed all of the descendant ANTLR parse tree nodes
		// that belong to this block (which is a container). As we walked
		// through the descendant nodes, we created a List of PLtsql_stmt
		// nodes that should be controlled by this BEGIN/END block.  We
		// can find that list by calling getCode(ctx).
		//
		// Now add these children to the PLtsql_stmt_block (which we
		// store in our parse tree parent node).  We can find that PLtsql_stmt_block
		// by calling getPLtsql_fragment()	   
		PLtsql_stmt_block *block = (PLtsql_stmt_block *) getPLtsql_fragment(ctx->parent);

		if (block)
			block->body = getCode(ctx);

		// And finally, pop this parse tree node from the container stack
		popContainer(ctx);
	}

	void enterWhile_statement(TSqlParser::While_statementContext *ctx) override
    {
 		// A WHILE statement is a container - it stores the statements in the
		// body of the loop
		//
		// See enterBlock_statement() for a more complete description.
		pushContainer(ctx);
    }

    void exitWhile_statement(TSqlParser::While_statementContext *ctx) override
    {
		// See exitBlock_statement() for a more complete description.
		PLtsql_stmt_while *fragment = (PLtsql_stmt_while *) getPLtsql_fragment(ctx->parent);

		fragment->body = getCode(ctx);

		popContainer(ctx);
	}

	void enterIf_statement(TSqlParser::If_statementContext *ctx) override
	{
 		// An IF statement is a container - it stores the statements in the
		// then_body of the loop
		//
		// FIXME: how do we handle the else_body?
		// FIXME: how do we handle the remaining ELSIF nodes?
		//
		// See enterBlock_statement() for a more complete description.
		pushContainer(ctx);
	}

	void exitIf_statement(TSqlParser::If_statementContext *ctx) override
	{
		// See exitBlock_statement() for a more complete description.
		PLtsql_stmt_if *fragment = (PLtsql_stmt_if *) getPLtsql_fragment(ctx->parent);
		List *code = getCode(ctx);

		if (!code) // defensive code
			throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, "IF-block is empty. It might be an internal bug due to unsupported statements.", getLineAndPos(ctx));

		fragment->then_body = (PLtsql_stmt *) linitial(code);

		if (list_length(code) >  1)
			fragment->else_body = (PLtsql_stmt *) lsecond(code);

		popContainer(ctx);
	}

	void enterTry_catch_statement(TSqlParser::Try_catch_statementContext *ctx) override
	{
		pushContainer(ctx);
	}

	void exitTry_catch_statement(TSqlParser::Try_catch_statementContext *ctx) override
	{
		PLtsql_stmt_try_catch *fragment = (PLtsql_stmt_try_catch *) getPLtsql_fragment(ctx->parent);
		List *code = getCode(ctx);

		if (!code) // defensive code
			throw PGErrorWrapperException(ERROR, ERRCODE_INTERNAL_ERROR, "TRY-block is empty. It might be an internal bug due to unsupported statements.", getLineAndPos(ctx));

		fragment->body = (PLtsql_stmt *) linitial(code);

		if (list_length(code) > 1)
			fragment->handler = (PLtsql_stmt *) lsecond(code);
		else
			fragment->handler = (PLtsql_stmt *) makeEmptyBlockStmt(getLineNo(ctx->catch_block()));

		popContainer(ctx);

	}

	void enterTry_block(TSqlParser::Try_blockContext *ctx) override
	{
		pushContainer(ctx);
	}

	void exitTry_block(TSqlParser::Try_blockContext *ctx) override
	{
		PLtsql_stmt_block *result = (PLtsql_stmt_block *) makeBlockStmt(ctx, *this);
		result->body = getCode(ctx);
		popContainer(ctx);
		graft((PLtsql_stmt *) result, peekContainer());
	}

	void enterCatch_block(TSqlParser::Catch_blockContext *ctx) override
	{
		pushContainer(ctx);
	}

	void exitCatch_block(TSqlParser::Catch_blockContext *ctx) override
	{
		PLtsql_stmt_block *result = (PLtsql_stmt_block *) makeBlockStmt(ctx, *this);
		result->body = getCode(ctx);
		popContainer(ctx);
		graft((PLtsql_stmt *) result, peekContainer());
	}

	void enterCreate_or_alter_procedure(TSqlParser::Create_or_alter_procedureContext *ctx) override
	{
		pushContainer(ctx);
	}

	void exitCreate_or_alter_procedure(TSqlParser::Create_or_alter_procedureContext *ctx) override
	{
		// just throw away all PLtsql_stmt in the container.
		// procedure body is a sequence of sql_clauses. In create-procedure, we don't need to generate PLtsql_stmt.
		//
		// TODO: Ideally, we may stop visiting or disable vistior logic inside the procedure body. It will save the resoruce.

		popContainer(ctx);
	}

	void enterCreate_or_alter_function(TSqlParser::Create_or_alter_functionContext *ctx) override
	{
		pushContainer(ctx);
	}

	void exitCreate_or_alter_function(TSqlParser::Create_or_alter_functionContext *ctx) override
	{
		// just throw away all PLtsql_stmts in the container. Please see the comment in exitCreate_or_alter_procedure()
		popContainer(ctx);
	}

	void enterCreate_or_alter_trigger(TSqlParser::Create_or_alter_triggerContext *ctx) override
	{
		pushContainer(ctx);
	}

	void exitCreate_or_alter_trigger(TSqlParser::Create_or_alter_triggerContext *ctx) override
	{
		// just throw away all PLtsql_stmts in the container. Please see the comment in exitCreate_or_alter_procedure()
		popContainer(ctx);
	}

	void exitAlter_table(TSqlParser::Alter_tableContext *ctx) override
	{
		if (ctx->TRIGGER() && ctx->id().size() > 1)	/* condition to filter alter table statements which contains TRIGGER keyword and multiple trigger names */
		{
			/*
			 * When we come across a alter table query which enable/disable trigger with multiple trigger name, 
			 * we will replace it with list of alter table statements, a statement for each trigger.
			 * As Postgres only support enabling/disabling of only one trigger using alter table syntax, so a call like:
			 * 
			 * 	ALTER TABLE Employees { ENABLE | DISABLE } TRIGGER trigger_a, trigger_b
			 *	GO
			 * 
			 * will be re-written as:
			 * 
			 * 	ALTER TABLE Employees { ENABLE | DISABLE } TRIGGER trigger_a; 
			 *  ALTER TABLE Employees { ENABLE | DISABLE } TRIGGER trigger_b;
			 */

			std::vector<TSqlParser::IdContext *> list_id = ctx->id();
			TSqlParser::Table_nameContext *table_name = ctx->tabname;

			std::string str = std::string("");
			std::string action_type;
			if (ctx->ENABLE() != nullptr)
			{
				action_type = std::string(" ENABLE");
			}
			else
			{
				action_type = std::string(" DISABLE");
			}

			for (TSqlParser::IdContext *id : list_id) {
				str += std::string("ALTER TABLE ") + ::getFullText(table_name) + action_type + std::string(" TRIGGER ") + ::getFullText(id) + "; ";
			}

			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), str)));
		}
		else if(ctx->TRIGGER() && ctx->ALL())
		{
			rewritten_query_fragment.emplace(std::make_pair(ctx->ALL()->getSymbol()->getStartIndex(),std::make_pair(::getFullText(ctx->ALL()), "USER")));
		}
	}

	void exitEnable_trigger(TSqlParser::Enable_triggerContext *ctx) override
	{
		if(ctx->SERVER() || ctx->DATABASE())
		{
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'DDL trigger' is not currently supported in Babelfish.", 0, 0);
		}
	}

	void exitDisable_trigger(TSqlParser::Disable_triggerContext *ctx) override
	{
		if(ctx->SERVER() || ctx->DATABASE())
		{
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'DDL trigger' is not currently supported in Babelfish.", 0, 0);
		}
	}

	//////////////////////////////////////////////////////////////////////////////
	// Non-container statement management
	//////////////////////////////////////////////////////////////////////////////

   	void enterDml_statement(TSqlParser::Dml_statementContext *ctx) override
	{
		// We ran into a DML clause while walking down the ANTLR parse
		// tree - we create a PLtsql_stmt_execsql statement to handle
		// this clause and graft it into the list of PLtsql_stmts kept
		// in the top-most container.
		//
		// execsql statements are used to handle non-control-of-flow
		// statements (aka SQL statements) - we just make a copy of
		// the string that makes up the statement, store that string
		// inside of the PLtsql_stmt_execsql, and send that string
		// to the main SQL parser when we execute the statement.

        if (ctx->bulk_insert_statement())
        {
            graft(makeInsertBulkStatement(ctx), peekContainer());
        }
        else
        {
            graft(makeSQL(ctx), peekContainer());
        }

		is_cross_db = false;
		// prepare rewriting
		clear_rewritten_query_fragment();
		PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(ctx);
		Assert(stmt);
		statementMutator = std::make_unique<PLtsql_expr_query_mutator>(stmt->sqlstmt, ctx);
	}

	/*
	 * handleInsertExec - Handle the INSERT EXEC new code path.
	 * Contains the entire INSERT EXEC logic for the new implementation.
	 */
	void handleInsertExec(TSqlParser::Dml_statementContext *ctx)
	{
		/* INSERT EXEC is not allowed in a function */
		if (is_compiling_create_function())
		{
			auto ddl_object = ctx->insert_statement()->ddl_object();
			if (ddl_object)
				throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION,
					"'INSERT EXEC' cannot be used within a function", getLineAndPos(ddl_object));
		}

		/* OUTPUT clause is not allowed with INSERT EXEC */
		if (ctx->insert_statement()->output_clause())
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
				"The OUTPUT clause cannot be used in an INSERT...EXEC statement.",
				getLineAndPos(ctx->insert_statement()->output_clause()));

		TSqlParser::Execute_statementContext *ctxES =
			ctx->insert_statement()->insert_statement_value()->execute_statement();

		PLtsql_stmt *base_stmt = makeExecuteStatement(ctxES);

		/* Extract INSERT EXEC info and apply to statement */
		InsertExecInfo *info = get_insert_exec_info(ctx);
		set_insert_exec_info(base_stmt, info);

		/* Apply expression rewriting for EXEC and EXEC_BATCH statement types */
		apply_exec_expression_rewriting(base_stmt, ctxES);

		replaceGraftedStatement(ctx, base_stmt);
		statementMutator.reset();
		clear_rewritten_query_fragment();
	}

	void exitDml_statement(TSqlParser::Dml_statementContext *ctx) override
	{
		if (ctx->bulk_insert_statement())
		{
			clear_rewritten_query_fragment();
			return;
		}
		PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(ctx);
		Assert(stmt);
		Assert(stmt->sqlstmt = statementMutator->expr);
		try
		{
			process_execsql_destination(ctx, stmt);
		}
		catch (PGErrorWrapperException &e)
		{
			clear_rewritten_query_fragment();
			throw;
		}

		process_execsql_remove_unsupported_tokens(ctx, statementMutator.get());

		// record whether the stmt is an INSERT-EXEC stmt
		bool is_insert_exec =
			ctx->insert_statement() &&
			ctx->insert_statement()->insert_statement_value() &&
			ctx->insert_statement()->insert_statement_value()->execute_statement();

		/*
		 * For INSERT EXEC, build a PLtsql_stmt_exec node so the executor can capture
		 * procedure output via a DestReceiver into a temp table.
		 *
		 * Note : process_execsql_remove_unsupported_tokens() populates rewritten_query_fragment
		 * which apply_exec_expression_rewriting() inside handleInsertExec() depends on.
		 * Moving the check above it would break expression rewriting.
		 */
		if (is_insert_exec)
		{
			handleInsertExec(ctx);
			clear_query_hints();
			clear_tables_info();
			return;
		}

		// record whether stmt is cross-db
		if (is_cross_db)
		{
			stmt->is_cross_db = true;
			is_cross_db = false;
		}

		if (!schema_name.empty())
			stmt->schema_name = pstrdup(downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true));
		// record db name for the cross db query
		if (!db_name.empty())
			stmt->db_name = pstrdup(downcase_truncate_identifier(db_name.c_str(), db_name.length(), true));

		if (is_compiling_create_function())
		{
			/* select without destination should be blocked. We can use already information about desitnation, which is already processed. */
			if (ctx->select_statement_standalone() && stmt->need_to_push_result)
				throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "SELECT statement returning result to a client cannot be used in a function", getLineAndPos(ctx->select_statement_standalone()));

			/* T-SQL doesn't allow side-effecting operations in CREATE FUNCTION */
			if (ctx->insert_statement())
			{
				auto ddl_object = ctx->insert_statement()->ddl_object();
				if (ddl_object && !ddl_object->local_id()) /* insert into non-local object */
				{
					if (ddl_object->full_object_name() && isDelimitedAtAtUserVarName(getFullText(ddl_object->full_object_name())))
					{
						/* This is a table variable name enclosed in delimiters, which is OK */
					}
					else
						throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "'INSERT' cannot be used within a function", getLineAndPos(ddl_object));
				}
			}
			else if (ctx->update_statement() || ctx->delete_statement() || ctx->merge_statement())
			{
				std::string dmlType = "";
				TSqlParser::Ddl_objectContext *ddl_object = nullptr;
				TSqlParser::Table_sourcesContext * table_sources = nullptr;
				std::pair<int,int> line_and_pos;

				if (ctx->update_statement())
				{
					ddl_object = ctx->update_statement()->ddl_object();
					table_sources = ctx->update_statement()->table_sources();
					dmlType = "UPDATE";
				}
				else if (ctx->merge_statement())
				{
					ddl_object = ctx->merge_statement()->ddl_object();
					table_sources = ctx->merge_statement()->table_sources();
					dmlType = "MERGE";
				}
				else
				{
					ddl_object = ctx->delete_statement()->delete_statement_from()->ddl_object();
					table_sources = ctx->delete_statement()->table_sources();
					dmlType = "DELETE";
				}

				bool dmlTargetAllowed = false;
				if (ddl_object && ddl_object->local_id())
				{
					// DML target is a table variable
					dmlTargetAllowed = true;
				}
				else if (ddl_object && !ddl_object->local_id())
				{
					if (ddl_object && ddl_object->full_object_name() && isDelimitedAtAtUserVarName(getFullText(ddl_object->full_object_name()) ))
					{
						/* DML target is a table variable name enclosed in delimiters, which is OK */
						dmlTargetAllowed = true;
					}
					else 
					{
						if (ddl_object && ddl_object->full_object_name())
						{
							/* DML target can be an alias: verify that the alias is for a table variable */
							line_and_pos = getLineAndPos(ddl_object);
							if (table_sources)
							{
								line_and_pos = getLineAndPos(ddl_object->full_object_name());
								std::string dmlTarget = getFullText(ddl_object->full_object_name());
								dmlTargetAllowed = dmlTargetIsTabvar(table_sources->table_source_item(), dmlTarget);
							}
						}
					}
				}
				if (!dmlTargetAllowed)
					throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, format_errmsg("'%s' cannot be used within a function", dmlType.c_str()), line_and_pos);
			}

			/*
			 * Reject if OUTPUT clause is missing INTO (returning to client) or OUTPUT INTO non local object
			 */

			if (ctx->insert_statement() && ctx->insert_statement()->output_clause() && (!ctx->insert_statement()->output_clause()->INTO() || !ctx->insert_statement()->output_clause()->LOCAL_ID()))
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "Invalid use of a side-effecting operator 'INSERT' within a function.", getLineAndPos(ctx->insert_statement()->output_clause()));
			}
			else if (ctx->update_statement() && ctx->update_statement()->output_clause() && (!ctx->update_statement()->output_clause()->INTO() || !ctx->update_statement()->output_clause()->LOCAL_ID()))
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "Invalid use of a side-effecting operator 'UPDATE' within a function.", getLineAndPos(ctx->update_statement()->output_clause()));
			}
			else if (ctx->delete_statement() && ctx->delete_statement()->output_clause() && (!ctx->delete_statement()->output_clause()->INTO() || !ctx->delete_statement()->output_clause()->LOCAL_ID()))
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "Invalid use of a side-effecting operator 'DELETE' within a function.", getLineAndPos(ctx->delete_statement()->output_clause()));
			}
		}

		/* we must add previous rewrite at first. */
		add_rewritten_query_fragment_to_mutator(statementMutator.get());

		// post-processing of execsql stmt query
		for (auto &entry : local_id_positions)
		{
			// Adding quote to tsql local_id (starting with '@') because backend parser is expecting that.
			std::string quoted_local_id = std::string("\"") + entry.second + "\"";
			statementMutator->add(entry.first, entry.second, quoted_local_id);
		}

		/* Add query hints */
		if (query_hints.size() && enable_hint_mapping)
		{
			add_query_hints(statementMutator.get(), ctx->start->getStartIndex());
			clear_query_hints();
		}

		statementMutator->run();
		statementMutator = nullptr;
		clear_rewritten_query_fragment();
		clear_tables_info();
	}

	bool dmlTargetIsTabvar(std::vector<TSqlParser::Table_source_itemContext *> table_source_item, std::string dmlTarget)
	{
		// Potential optimization: as soon as we find the alias matching the DML target, and it's not a table variable, 
		// we can stop searching through the rest of the table_source_items. 
		// But some quick testing did not show a measurable difference so this may not be worth doing.

		// Search through table_source_item, including nested ones, to find the alias and whether it is for a table variable
		for (size_t i=0; i<table_source_item.size(); ++i)
		{
			// First recurse deep until the lowest level of nested table_source_item, if any
			if (table_source_item[i]->table_source_item().size() > 0)
			{
				if (dmlTargetIsTabvar(table_source_item[i]->table_source_item(), dmlTarget))
					return true;
			}

			// At this point, there is no deeper nested table_source_item so we can look for the alias

			// Find alias matching the DML target
			if (table_source_item[i]->as_table_alias().size() == 0)
				continue;  // No alias found in this table_source_item

			std::string alias = getFullText(table_source_item[i]->as_table_alias()[0]->table_alias());
			if (pg_strcasecmp(alias.c_str(), dmlTarget.c_str()) != 0)
				continue;  // This alias is not matching the DML target

			if (table_source_item[i]->local_id())
			{
				// Table variable name, with alias matching the DML target
				return true;
			}

			if (isDelimitedAtAtUserVarName(getFullText(table_source_item[i]->full_object_name())))
			{
				// Delimited table variable name, with alias matching the DML target
				return true;
			}
		}

		// We did not find the target alias, or it was not a table variable
		return false;
	}

	void exitSelect_statement(TSqlParser::Select_statementContext *selectCtx) override
	{
		if (statementMutator)
			process_select_statement(selectCtx, statementMutator.get());
		else if (in_func_body_return_select_body &&
				 pltsql_check_syntax && !babelfish_dump_restore &&
				 selectCtx->for_clause() && selectCtx->for_clause()->XML())
		{
			/*
			 * An inline table-valued function body is built by handleITVFBody
			 * without a statement mutator, so make its FOR XML checks here.
			 * Only when CREATE or ALTER validates the body, as T-SQL does: a
			 * function stored before these checks existed still restores and
			 * runs. The clause's URI checks still apply when it is called.
			 */
			validate_forxml_clause(selectCtx);
		}
	}

	void enterBatch_level_statement(TSqlParser::Batch_level_statementContext *ctx) override
	{
		// See the comments in enterDml_statement() for an explanation of this code
		graft(makeSQL(ctx), peekContainer());
	}

	void enterDdl_statement(TSqlParser::Ddl_statementContext *ctx) override
	{
		// See the comments in enterDml_statement() for an explanation of this code
		PLtsql_stmt *stmt;
		if (ctx->alter_authorization())
		{
			stmt = makeChangeDbOwnerStatement(ctx->alter_authorization());
		}
		else if (ctx->alter_database())
		{
			stmt = makeAlterDatabaseStatement(ctx->alter_database());
		}
		else if (ctx->create_fulltext_index())
		{
			stmt = makeCreateFulltextIndexStmt(ctx->create_fulltext_index());
		}
		else if (ctx->drop_fulltext_index())
		{
			stmt = makeDropFulltextIndexStmt(ctx->drop_fulltext_index());
		}
		else if (ctx->create_partition_function())
		{
			stmt = makeCreatePartitionFunction(ctx->create_partition_function());
		}
		else if (ctx->drop_partition_function())
		{
			stmt = makeDropPartitionFunction(ctx->drop_partition_function());
		}
		else if (ctx->create_partition_scheme())
		{
			stmt = makeCreatePartitionScheme(ctx->create_partition_scheme());
		}
		else if (ctx->drop_partition_scheme())
		{
			stmt = makeDropPartitionScheme(ctx->drop_partition_scheme());
		}
		else
		{
			stmt = makeSQL(ctx);
		}
		graft(stmt, peekContainer());
		clear_rewritten_query_fragment();
	}

	void exitDdl_statement(TSqlParser::Ddl_statementContext *ctx) override
	{
		if (ctx->alter_authorization()) 
		{
			// Exit in case of Change DB owner
			return;
		}
		if (ctx->alter_database())
		{
			return;
		}
		if (ctx->create_fulltext_index())
		{
			clear_rewritten_query_fragment();
			return;
		}
		if (ctx->drop_fulltext_index())
		{
			clear_rewritten_query_fragment();
			return;
		}
		if (ctx->create_partition_function() || ctx->drop_partition_function()
			 || ctx->create_partition_scheme() || ctx->drop_partition_scheme())
		{
			return;
		}
		PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(ctx);
		Assert(stmt);
		// record that the stmt is ddl
	 	stmt->is_ddl = true;

		if (is_compiling_create_function())
		{
			/* T-SQL doesn't allow side-effecting operations in CREATE FUNCTION */
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "DDL cannot be used within a function", getLineAndPos(ctx));
		}


		bool nop = false;
		if (ctx->create_table())
			nop = post_process_create_table(ctx->create_table(), stmt, ctx);
		else if (ctx->alter_table())
			nop = post_process_alter_table(ctx->alter_table(), stmt, ctx);
		else if (ctx->create_index())
			nop = post_process_create_index(ctx->create_index(), stmt, ctx);
		else if (ctx->create_spatial_index())
			nop = post_process_create_spatial_index(ctx->create_spatial_index(), stmt, ctx);
		else if (ctx->create_database())
			nop = post_process_create_database(ctx->create_database(), stmt, ctx);
		else if (ctx->create_type())
			nop = post_process_create_type(ctx->create_type(), stmt, ctx);
		else if (ctx->alter_fulltext_index())
		{
			ereport(WARNING,
					(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
					 errmsg("ALTER FULLTEXT INDEX statement will be ignored.")));
			nop = true;
		}

		if (nop)
		{
			make_nop((PLtsql_stmt *) stmt, peekContainer());
			return;
		}
		else
		{
			// post-processing of execsql stmt query
			PLtsql_expr_query_mutator mutator(stmt->sqlstmt, ctx);
			add_rewritten_query_fragment_to_mutator(&mutator);
			mutator.run();
		}
		clear_rewritten_query_fragment();
	}

    void exitCfl_statement(TSqlParser::Cfl_statementContext *ctx) override
    {
		PLtsql_expr *expr = nullptr;
		if (ctx->print_statement())
		{
			PLtsql_stmt_print *stmt = (PLtsql_stmt_print *) getPLtsql_fragment(ctx);
			expr = (PLtsql_expr *) linitial(stmt->exprs);
		}
		else if (ctx->raiseerror_statement() && 
			     ctx->raiseerror_statement()->raiseerror_msg() && 
			       (ctx->raiseerror_statement()->raiseerror_msg()->char_string() || 
			        ctx->raiseerror_statement()->raiseerror_msg()->local_id()
			       )
			    )
		{
			PLtsql_stmt_raiserror *stmt = (PLtsql_stmt_raiserror *) getPLtsql_fragment(ctx);
			expr = (PLtsql_expr *) linitial(stmt->params);
		}
		else if (ctx->return_statement())
		{
			if (pltsql_curr_compile && pltsql_curr_compile->fn_prokind != PROKIND_PROCEDURE)
			{
				PLtsql_stmt_return *stmt = (PLtsql_stmt_return *) getPLtsql_fragment(ctx);
				expr = (PLtsql_expr *) stmt->expr;
			}
		}
		if (expr) 
		{
			PLtsql_expr_query_mutator mutator(expr, ctx);
			mutator.markSelectFragment(ctx);
			add_rewritten_query_fragment_to_mutator(&mutator);
			mutator.run();

			// remove the offsets for processed fragments
			selectFragmentOffsets.clear();

			clear_rewritten_query_fragment();
		}
	}

	void exitSecurity_statement(TSqlParser::Security_statementContext *ctx) override
	{
		if (ctx->grant_statement())
		{
			auto grant = ctx->grant_statement();
			if (!grant->permission_object() && grant->permissions())
			{
				for (auto perm : grant->permissions()->permission())
				{
					auto single_perm = perm->single_permission();
					if (single_perm->CONNECT())
					{
						clear_rewritten_query_fragment();
						return;
					}
				}
			}
			else if (grant->ON() && grant->permission_object() && grant->permission_object()->permission_object_type() && grant->permission_object()->permission_object_type()->SCHEMA())
			{
				if (grant->principals() && grant->permissions())
				{
					for (auto perm: grant->permissions()->permission())
					{
						auto single_perm = perm->single_permission();
						if (single_perm->CONNECT())
						{
							throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("Incorrect syntax near '%s'.", ::getFullText(single_perm->CONNECT()).c_str()),  getLineAndPos(single_perm));
						}
						if (single_perm->EXECUTE()
							|| single_perm->EXEC()
							|| single_perm->SELECT()
							|| single_perm->INSERT()
							|| single_perm->UPDATE()
							|| single_perm->DELETE()
							|| single_perm->REFERENCES())
						{
							return;
						}
					}
				}
			}
		}
		else if (ctx->revoke_statement())
		{
			auto revoke = ctx->revoke_statement();
			if (!revoke->permission_object() && revoke->permissions())
			{
				for (auto perm : revoke->permissions()->permission())
				{
					auto single_perm = perm->single_permission();
					if (single_perm->CONNECT())
					{
						clear_rewritten_query_fragment();
						return;
					}
				}
			}

			else if (revoke->ON() && revoke->permission_object() && revoke->permission_object()->permission_object_type() && revoke->permission_object()->permission_object_type()->SCHEMA())
			{
				if (revoke->principals() && revoke->permissions())
				{
					for (auto perm: revoke->permissions()->permission())
					{
						auto single_perm = perm->single_permission();
						if (single_perm->CONNECT())
						{
							throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("Incorrect syntax near '%s'.", ::getFullText(single_perm->CONNECT()).c_str()),  getLineAndPos(single_perm));
						}
						if (single_perm->EXECUTE()
							|| single_perm->EXEC()
							|| single_perm->SELECT()
							|| single_perm->INSERT()
							|| single_perm->UPDATE()
							|| single_perm->DELETE()
							|| single_perm->REFERENCES())
						{
							return;
						}
					}
				}
			}
		}

		PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(ctx);
		Assert(stmt);

		PLtsql_expr_query_mutator mutator(stmt->sqlstmt, ctx);
		add_rewritten_query_fragment_to_mutator(&mutator);
		mutator.run();
		clear_rewritten_query_fragment();
	}

	void enterWith_expression(TSqlParser::With_expressionContext *ctx) override
	{
		if (ctx->XMLNAMESPACES())
		{
			std::vector<TSqlParser::Xml_declarationContext *> decls;
			for (auto *d : ctx->xml_dec)
				decls.push_back(d);
			build_xmlnamespace_context(decls, xmlnamespace_ctx);
			strip_xmlnamespaces_clause(ctx);
		}
	}

	void enterAnother_statement(TSqlParser::Another_statementContext *ctx) override
	{
		// We've encountered an "another_statement" while descending the ANTLR
		// parse tree. "another_statement" is a grammar rule that matches DECLARE,
		// EXECUTE, cursor-related statements, conversation statements, and several
		// others (basically, statements that don't belong in some other category).
		//
		// Most of these statements will end up as PLtsql_stmt_execsql statements,
		// but a few (such as DECLARE and SET) require special handling.
		//
		// Please note that one "another_statement" may return a list of PLtsql_stmt
		// in case of DECLARE multiple variable with initializers at a time.
		if (ctx->declare_xmlnamespaces_statement())
		{
			/*
			 * WITH XMLNAMESPACES (...) <DML>
			 * Handle like enterDml_statement: create the stmt from the inner DML,
			 * set up the mutator so the walker can collect rewrites as it descends.
			 */
			TSqlParser::Declare_xmlnamespaces_statementContext *xmlns_ctx = ctx->declare_xmlnamespaces_statement();
			/* Capture namespace declarations */
			std::vector<TSqlParser::Xml_declarationContext *> decls;
			for (auto *d : xmlns_ctx->xml_dec)
				decls.push_back(d);
			build_xmlnamespace_context(decls, xmlnamespace_ctx);
			/* Find the inner DML and create a PLtsql_stmt for it */
			ParserRuleContext *inner_dml = nullptr;
			if (xmlns_ctx->select_statement())
				inner_dml = xmlns_ctx->select_statement();
			else if (xmlns_ctx->insert_statement())
				inner_dml = xmlns_ctx->insert_statement();
			else if (xmlns_ctx->update_statement())
				inner_dml = xmlns_ctx->update_statement();
			else if (xmlns_ctx->delete_statement())
				inner_dml = xmlns_ctx->delete_statement();
			else if (xmlns_ctx->merge_statement())
				inner_dml = xmlns_ctx->merge_statement();
			if (inner_dml)
			{
				/*
				 * clear_rewritten_query_fragment() wipes the namespace context,
				 * so save the whole struct and restore it instead of rebuilding.
				 */
				XmlNamespaceContext saved_ctx = xmlnamespace_ctx;
				graft(makeSQL(inner_dml), peekContainer());
				clear_rewritten_query_fragment();
				/* Restore namespace context after clear */
				xmlnamespace_ctx = saved_ctx;
				PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(inner_dml);
				Assert(stmt);
				statementMutator = std::make_unique<PLtsql_expr_query_mutator>(stmt->sqlstmt, inner_dml);
			}
			return;
		}
		std::vector<PLtsql_stmt *> result = makeAnother(ctx, *this);
		for (PLtsql_stmt *stmt : result)
			graft(stmt, peekContainer());

		clear_rewritten_query_fragment();
	}

	void exitAnother_statement(TSqlParser::Another_statementContext *ctx) override
	{
		// currently, declare_cursor only need rewriting because it contains select statement
		if (ctx->cursor_statement() && ctx->cursor_statement()->declare_cursor())
		{
			PLtsql_stmt_decl_cursor *decl_cursor_stmt = (PLtsql_stmt_decl_cursor *) getPLtsql_fragment(ctx);
			post_process_declare_cursor_statement(decl_cursor_stmt, ctx->cursor_statement()->declare_cursor(), *this);
		}

		// Declare table type statement might need rewriting in column definition list.
		else if (ctx->declare_statement() && ctx->declare_statement()->table_type_definition())
		{
			PLtsql_stmt_decl_table *decl_table_stmt = (PLtsql_stmt_decl_table *) getPLtsql_fragment(ctx);
			post_process_declare_table_statement(decl_table_stmt, ctx->declare_statement()->table_type_definition());
		}

		else if (ctx->execute_statement())
		{
			PLtsql_stmt_exec *stmt = (PLtsql_stmt_exec *) getPLtsql_fragment(ctx);
			if (stmt->cmd_type == PLTSQL_STMT_EXEC)
			{
				PLtsql_expr_query_mutator mutator(stmt->expr, ctx);
				add_rewritten_query_fragment_to_mutator(&mutator); // move information of rewritten_query_fragment to mutator.
				mutator.run(); // expr->query will be rewitten here
			}
			else if (stmt->cmd_type == PLTSQL_STMT_EXEC_BATCH)
			{
				PLtsql_stmt_exec_batch *stmtExec = (PLtsql_stmt_exec_batch *) getPLtsql_fragment(ctx);
				PLtsql_expr_query_mutator mutator(stmtExec->expr, ctx);
				mutator.markSelectFragment(ctx);
				add_rewritten_query_fragment_to_mutator(&mutator);
				mutator.run();
			}
		}

		else if (ctx->set_statement() && ctx->set_statement()->expression())
		{
			// There should always be offsets for SET expressions
			Assert(selectFragmentOffsets.find(ctx->set_statement()) != selectFragmentOffsets.end());

			PLtsql_stmt_assign *stmt = (PLtsql_stmt_assign *) getPLtsql_fragment(ctx->set_statement());
			PLtsql_expr_query_mutator mutator(stmt->expr, ctx->set_statement());
			mutator.markSelectFragment(ctx->set_statement());
			add_rewritten_query_fragment_to_mutator(&mutator); 
			mutator.run();
		}
		else if (ctx->set_statement() && 
			     ctx->set_statement()->set_special() && 
			     ctx->set_statement()->set_special()->constant_LOCAL_ID() && 
			     ctx->set_statement()->set_special()->constant_LOCAL_ID()->local_id())
		{
			PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(ctx->set_statement());
			PLtsql_expr_query_mutator mutator(stmt->sqlstmt, ctx->set_statement());
			add_rewritten_query_fragment_to_mutator(&mutator); 
			mutator.run();
		}

		else if (ctx->declare_statement()) 
		{
			if (ctx->declare_statement()->declare_local().size() > 0) 
			{
				// For each assignment to a @variable, a fragment was created (via makeInitializer).
				// There can be multiple declarations and assignments in a single DECLARE, and these are processed below.
				for (TSqlParser::Declare_localContext *d : ctx->declare_statement()->declare_local() ) 
				{
					if (d->expression())
					{  
						ParserRuleContext *ctx_fragment = (ParserRuleContext *) ctx;
						if (selectFragmentOffsets.find(d->expression()) != selectFragmentOffsets.end()) 
						{ 
							ctx_fragment = d->expression();
						}

						PLtsql_stmt_assign *stmt = (PLtsql_stmt_assign *) getPLtsql_fragment(ctx_fragment);
						PLtsql_expr_query_mutator mutator(stmt->expr, ctx_fragment);
						mutator.markSelectFragment(ctx_fragment);
						add_rewritten_query_fragment_to_mutator(&mutator);
						mutator.run(); 
					}
				}
			}
		}
		else if (ctx->transaction_statement())
		{
			PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) getPLtsql_fragment(ctx);
			PLtsql_expr_query_mutator mutator(stmt->sqlstmt, ctx);
			add_rewritten_query_fragment_to_mutator(&mutator);
			mutator.run();
		}
		else if (ctx->declare_xmlnamespaces_statement())
		{
			/*
			 * Apply the collected rewrites to the inner DML statement.
			 * The statementMutator was set up in enterAnother_statement.
			 */
			if (statementMutator)
			{
				add_rewritten_query_fragment_to_mutator(statementMutator.get());
				statementMutator->run();
				statementMutator = nullptr;
			}
		}

		// remove the offsets for processed fragments
		selectFragmentOffsets.clear();

		clear_rewritten_query_fragment();
	}

	// NB: similar code is in tsqlMutator
	void exitChar_string(TSqlParser::Char_stringContext *ctx) override
	{
		/*
		 * A WITH XMLNAMESPACES URI never reaches the backend: the clause is
		 * taken out of the query text and the URI is read from the parse
		 * tree, which handles a double-quoted literal itself. Rewriting it
		 * here would put a second mutation inside the stripped range.
		 */
		if (dynamic_cast<TSqlParser::Xml_declarationContext *>(ctx->parent))
			return;

		std::string str = getFullText(ctx);

		if (str.front() == 'N')
		{
			// Temporarily remove the leading 'N' only locally here, to make the assertion on str.front() easy (below)
			str.erase(0, 1);
		}

		if (str.front() == '"')
		{
			Assert(str.back() == '"');

			// Change double-quoted string to single-quoted string:
			str = rewriteDoubleQuotedString(str);
			size_t startPosition = ctx->start->getStartIndex();
			if (in_execute_body_batch_parameter) startPosition += fragment_EXEC_prefix.length(); // add length of prefix prepended internally for execute_body_batch  
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(::getFullText(ctx), str)));
		}
		else
		{
			// This is a single-quoted string, no further action needed
			Assert(str.front() == '\'');
			Assert(str.back() == '\'');		    						
		}
	}

	void enterExecute_parameter(TSqlParser::Execute_parameterContext *ctx) override
	{
		if (in_execute_body_batch) in_execute_body_batch_parameter = true;
	}

	void exitExecute_parameter(TSqlParser::Execute_parameterContext *ctx) override
	{
		if (ctx->id())
		{
			// A stored procedure parameter which is parsed as a column name (= identifier)
			// is either an unquoted string, a double-quoted string, or a bracketed string.
			// For a procedure call parameter, a double-quoted string is interpreted 
			// as a string even with QUOTED_IDENTIFIER=ON.
			std::string str = getFullText(ctx->id());
			size_t startPosition = ctx->id()->start->getStartIndex();
			if (in_execute_body_batch_parameter) startPosition += fragment_EXEC_prefix.length(); // add length of prefix prepended internally for execute_body_batch

			if (str.front() == '"')
			{
				Assert(str.back() == '"');

				// Change double-quoted string to single-quoted string
				str = rewriteDoubleQuotedString(str);		    	  	
				rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(getFullText(ctx->id()), str)));
			}
			else if (str.front() == '\'')
			{
				// This is a single-quoted string, no further action needed
				Assert(str.back() == '\'');		    						
			}
			else if (str.front() == '[') 
			{
				// When it's a bracketed identifier, remove the delimiters as T-SQL treats it as a string
				Assert(str.back() == ']');

				// Temporarily turn this into a double-quoted string so that we can handle embedded quotes.
				// Since embedded double quotes inside a bracketed identifier are not escaped (as they would be in a 
				// double-quoted string), escape them first. We cannot just call rewriteDoubeQuotedString() since if we'd
				// have two adjacent double quotes, i.e. [a""b], this would then become [a"b] so we'd lose one quote.
				str = escapeDoubleQuotes(str);
				str = '"' + str.substr(1,str.length()-2) + '"';
				str = rewriteDoubleQuotedString(str);
				rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(getFullText(ctx->id()), str)));
			}
			else 
			{
				// This is an unquoted string parameter which has been parsed as an identifier(column name).
				// Put quotes around it: even though it is an identifier in the ANTLR parse tree, it will be 
				// parsed as a string by the backend parser
				str = "'" + str + "'";
				rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(getFullText(ctx->id()), str)));
			}
		}
		if (in_execute_body_batch_parameter) in_execute_body_batch_parameter = false;
	}

    void enterCfl_statement(TSqlParser::Cfl_statementContext *ctx) override
    {
		// We ran into a control-of-flow (CFL) statement while descending the
		// ANTLR parse tree. CFL statements are things like BREAK, GOTO, IF,
		// WHILE, and others.
		//
		// In general, each CFL statement requires custom handling.  So we call
		// makeCfl() to create the appropriate PLtsql_stmt and then graft that
		// into the topmost container.
		graft(makeCfl(ctx, *this), peekContainer());

		clear_rewritten_query_fragment();
	}

	void enterDbcc_statement(TSqlParser::Dbcc_statementContext *ctx) override
	{
		if (ctx->CHECKIDENT())
        		graft(makeDbccCheckidentStatement(ctx), peekContainer());

		clear_rewritten_query_fragment();
	}

	void exitDbcc_statement(TSqlParser::Dbcc_statementContext *ctx) override
	{
		// TO-DO
	}

	void exitExecute_statement_arg_named(TSqlParser::Execute_statement_arg_namedContext *ctx) override
	{
		// Look for named arguments with an @@variable with no preceding whitespace, i.e. 'exec myproc @p=@@spid'
		Assert(ctx->EQUAL());
		Assert(ctx->execute_parameter());
		size_t startPosition = ctx->execute_parameter()->start->getStartIndex();
		if ((startPosition - ctx->EQUAL()->getSymbol()->getStopIndex()) == 1)
		{
			std::string var = getFullText(ctx->execute_parameter());

			// The subsequent expression must be a variable starting with '@@'
			if (var.front() == '@') 
			{
				if (var.at(1) == '@') 
				{
					// Insert a space before the variable name
					if (in_execute_body_batch) startPosition += fragment_EXEC_prefix.length(); // add length of prefix prepended internally for execute_body_batch
					rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(var, " "+var)));
				}
			}
		}
	}

	void exitOrder_by_clause(TSqlParser::Order_by_clauseContext *ctx) override
	{
		handleOrderByOffsetFetch(ctx);
	}

	void exitTRIM(TSqlParser::TRIMContext *ctx) override
	{
		rewrite_function_trim_to_sys_trim(ctx);
	}
  
	// NB: the following are copied in tsqlMutator
	void exitColumn_def_table_constraints(TSqlParser::Column_def_table_constraintsContext *ctx)
	{
		handleTableConstraintWithoutComma(ctx);
	}
	void exitConstant(TSqlParser::ConstantContext *ctx) override
	{
		// Check for floating-point number without exponent
		handleFloatWithoutExponent(ctx);
	}
	void exitPredicate(TSqlParser::PredicateContext *ctx) override
	{
		// Check for comparison operators directly followed by an '@@' variable, like =@@
		handleAtAtVarInPredicate(ctx);
	}
	void exitUnary_op_expr(TSqlParser::Unary_op_exprContext *ctx) override
	{
		handleBitNotOperator(ctx);
	}
	void exitPlus_minus_bit_expr(TSqlParser::Plus_minus_bit_exprContext *ctx) override
	{
		handleBitOperators(ctx);
	}
	void exitMult_div_percent_expr(TSqlParser::Mult_div_percent_exprContext *ctx) override
	{
		handleModuloOperator(ctx);
	}

	//////////////////////////////////////////////////////////////////////////////
	// Special handling of non-statement context
	//////////////////////////////////////////////////////////////////////////////
	void enterLocal_id(TSqlParser::Local_idContext *ctx) override
	{
		std::string local_id_str = getFullText(ctx);
		if (local_id_str.length() > 2 && local_id_str[0] == '@' && local_id_str[1] == '@')
		{
			// Starting with '@@': this is a T-SQL global variable; these are handled separately
			return;
		}

		// Keep start position of the <local_id> to add quotes around the variable name later
		if (ctx->start)
		{
			local_id_positions.emplace(std::make_pair(ctx->start->getStartIndex(), local_id_str));
		}
	}

	void exitLocal_id(TSqlParser::Local_idContext *ctx) override
	{
		handleLocal_id(ctx, in_create_or_alter_procedure || in_create_or_alter_trigger);
	}

	void exitFull_object_name(TSqlParser::Full_object_nameContext *ctx) override
	{
		if (ctx && (ctx->DOT().size() <= 2) && ctx->schema)
		{
			schema_name = stripQuoteFromId(ctx->schema);
		}

		// The flag setSysSchema is used exclusively in case of rewriting a cross-DB catalog reference
		// that uses 'dbo' as schema: this puts 'sys' in tsqlBuilder::schema_name, which ends up
		// in (PLtsql_stmt_execsql *stmt)->schema_name; this is required for correct resolution
		// of the catalog reference at run time.
		setSysSchema = false;
		tsqlCommonMutator::exitFull_object_name(ctx);
		// When server is specified, the query is handed off to openquery_internal()
		if (ctx && (!ctx->server))
		{
			// 3 dots: cover the leading-dot case '.dbname.schema.object'
			if (ctx && (ctx->DOT().size() <= 3) && ctx->database)
			{
				db_name = stripQuoteFromId(ctx->database);

				if (!string_matches(db_name.c_str(), get_cur_db_name()))
					is_cross_db = true;

				if (setSysSchema)
					schema_name = "sys";
			}
		}
	}

	void exitTable_name(TSqlParser::Table_nameContext *ctx) override
	{
		tsqlCommonMutator::exitTable_name(ctx);
		if (ctx && ctx->database)
		{
			db_name = stripQuoteFromId(ctx->database);

			if (!string_matches(db_name.c_str(), get_cur_db_name()))
				is_cross_db = true;
		}
	}

	void exitFull_column_name(TSqlParser::Full_column_nameContext *ctx) override
	{
		handleFullColumnNameCtx(ctx);

		if (in_func_body_return_select_body) 
		{
			if (ctx->DOT().empty())
			{
				std::string local_id_str = getFullText(ctx);
				if (isDelimitedAtAtUserVarName(local_id_str)) {
					// We're in the RETURN clause of an ITVF, and any variables names @@var or @var# will be delimited at this point.
					// Downstream these need to be temporarily replaced with CAST(NULL as <type>), and to make that work we need
					// to record their positions here. 
					local_id_positions_atatuservar.emplace(std::make_pair(ctx->start->getStartIndex(), local_id_str));
				}
			}
		}
	}

	/* We are adding handling for CLR_UDT Types in:
	 * tsqlBuilder: for cases other than inside CREATE/ALTER View, Procedure, Function
	 */
	void exitClr_udt_func_call(TSqlParser::Clr_udt_func_callContext *ctx) override
	{
		handleClrUdtFuncCall(ctx);
	}

	//////////////////////////////////////////////////////////////////////////////
	// function/procedure call analysis
	//////////////////////////////////////////////////////////////////////////////

	void exitFunction_call(TSqlParser::Function_callContext *ctx) override
	{
		if (ctx->NEXT() && ctx->full_object_name())
		{
			TSqlParser::Full_object_nameContext *fctx = (TSqlParser::Full_object_nameContext *) ctx->full_object_name();
			std::string seq_name = ::getFullText(fctx);
			std::string nextval_string = "nextval('" + seq_name + "')";
			if (fctx->schema)
			{
				TSqlParser::IdContext *dctx = fctx->database;
				TSqlParser::IdContext *sctx = fctx->schema;
				TSqlParser::IdContext *octx = fctx->object_name;
				char *database;
				char *schema;

				if(dctx)
					database = pstrdup(stripQuoteFromId(dctx).c_str());
				else
					database = get_cur_db_name();

				schema = get_physical_schema_name(database, stripQuoteFromId(sctx).c_str());

				if(strcmp(schema, "") == 0)
					nextval_string = "nextval('" + ::stripQuoteFromId(octx) + "')";
				else
					// Need to directly use the backend schema name since nextval is a postgres function
					nextval_string = "nextval('" + std::string(schema) + '.' + ::stripQuoteFromId(octx) + "')";

				pfree(database);
			}

			rewritten_query_fragment.emplace(std::make_pair(ctx->NEXT()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->NEXT()), "")));
			rewritten_query_fragment.emplace(std::make_pair(ctx->VALUE()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->VALUE()), "")));
			rewritten_query_fragment.emplace(std::make_pair(ctx->FOR()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->FOR()), "")));
			rewritten_query_fragment.emplace(std::make_pair(ctx->full_object_name()->start->getStartIndex(), std::make_pair(::getFullText(ctx->full_object_name()), nextval_string)));
		}
		/*
		 * The generic function call alternative accepts an OVER clause so that
		 * user-defined aggregates can be used as window functions. T-SQL only
		 * allows OVER on aggregate and ranking functions, and a user-defined
		 * aggregate is always invoked with a schema-qualified name, so an
		 * unqualified name followed by OVER is a built-in function that is not
		 * an aggregate (e.g. ISNULL). Raise the T-SQL error here instead of
		 * letting the backend report a PostgreSQL-specific one.
		 */
		if (ctx->over_clause() && ctx->func_proc_name_server_database_schema())
		{
			auto fpnsds = ctx->func_proc_name_server_database_schema();

			if (fpnsds->DOT().empty())
				throw PGErrorWrapperException(ERROR, ERRCODE_WRONG_OBJECT_TYPE,
											  format_errmsg("The function '%s' is not a valid windowing function, and cannot be used with the OVER clause.",
															::stripQuoteFromId(fpnsds->id().back()).c_str()),
											  getLineAndPos(ctx->over_clause()));
		}

		if (ctx->analytic_windowed_function())
		{
			auto actx = ctx->analytic_windowed_function();
			Assert(actx);

			if (actx->PERCENTILE_CONT() || actx->PERCENTILE_DISC())
			{
				if (actx->over_clause())
				{
					std::string funcName = actx->PERCENTILE_CONT() ? ::getFullText(actx->PERCENTILE_CONT()) : ::getFullText(actx->PERCENTILE_DISC());

					if (actx->over_clause()->row_or_range_clause())
						throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s cannot have a window frame", funcName.c_str()), getLineAndPos(actx->over_clause()->row_or_range_clause()));
					else if (actx->over_clause()->order_by_clause())
						throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s cannot have ORDER BY in OVER clause", funcName.c_str()), getLineAndPos(actx->over_clause()->order_by_clause()));
				}
			}
		}

		if (ctx->built_in_functions())
		{
			auto bctx = ctx->built_in_functions();

			/* Re-write system_user to sys.system_user(). */
			if (bctx->bif_no_brackets && bctx->SYSTEM_USER())
				rewritten_query_fragment.emplace(std::make_pair(bctx->bif_no_brackets->getStartIndex(), std::make_pair(::getFullText(bctx->SYSTEM_USER()), "sys.system_user()")));

			/* Re-write session_user to sys.session_user(). */
			if (bctx->bif_no_brackets && bctx->SESSION_USER())
				rewritten_query_fragment.emplace(std::make_pair(bctx->bif_no_brackets->getStartIndex(), std::make_pair(::getFullText(bctx->SESSION_USER()), "sys.session_user()")));
		}

		tsqlCommonMutator::exitFunction_call(ctx);
	}

	//////////////////////////////////////////////////////////////////////////////
	// statement analysis
	//////////////////////////////////////////////////////////////////////////////

	void enterQuery_specification(TSqlParser::Query_specificationContext *ctx) override
	{
		has_identity_function = false;
	}

	void exitOrder_by_expression(TSqlParser::Order_by_expressionContext *ctx) override
	{
		/*
		 * If there are multiple Order by clauses then we do not need to append
		 * NULLS LAST since cummulative order bys do not choose an index scan.
		 */
		if (!(ctx->parent && ((TSqlParser::Order_by_clauseContext *)ctx->parent)->order_bys.size() == 1))
			return;
		/*
		 * If the order by clause expression has a vector operator then we need to append
		 * NULLS LAST as the sort option such that vector index types can be chosen. This
		 * is done because the TSQL ordering is NULLS FIRST but for PG it's the opposite
		 * and the order does not matter for bit indexes.
		 */
		if (statementMutator && ctx->expression() && ((TSqlParser::Vector_exprContext *) ctx->expression())->vector_operator())
		{
			PLtsql_expr_query_mutator *mutator = statementMutator.get();
			if (ctx->ASC())
			{
				mutator->add(ctx->ASC()->getSymbol()->getStopIndex()+1, "", " NULLS LAST");
			}
			else if (ctx->DESC())
			{
				mutator->add(ctx->DESC()->getSymbol()->getStopIndex()+1, "", " NULLS LAST");
			}
			else
			{
				mutator->add(ctx->expression()->stop->getStopIndex()+1, "", " NULLS LAST");
			}
		}
	}

	void exitQuery_specification(TSqlParser::Query_specificationContext *ctx) override
	{
		// if select doesnt contains into but it contains identity we should throw error
		if(has_identity_function && !ctx->INTO()){
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "The IDENTITY function can only be used when the SELECT statement has an INTO clause.", getLineAndPos(ctx));
		}
		has_identity_function = false;
		if (statementMutator)
			process_query_specification(ctx, statementMutator.get(), true);
	}

	void exitDrop_relational_or_xml_or_spatial_index(TSqlParser::Drop_relational_or_xml_or_spatial_indexContext *ctx) override
	{
		/* 
		 * Rewrite 'DROP INDEX index_name ON schema.table' as 'DROP INDEX index_name ON table SCHEMA schema'
		 * Note that using a 3-part or 4-part table name is not currently supported and has already been intercepted at this point.
		 */
		Assert(ctx->full_object_name());
		if (ctx->full_object_name()->schema)
		{
			std::string str = getFullText(ctx->full_object_name());
			size_t startPosition = ctx->full_object_name()->start->getStartIndex();
			std::string tbName = getFullText(ctx->full_object_name()->object_name);
			std::string schemaName = " SCHEMA " +getFullText(ctx->full_object_name()->schema);
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(str, tbName+schemaName)));
		}
	}

	void exitDrop_backward_compatible_index(TSqlParser::Drop_backward_compatible_indexContext *ctx) override
	{
		/*
		 * Rewrite 'DROP INDEX [schema.]table.index_name' as 'DROP INDEX index_name ON table [ SCHEMA schema ]'
		 */
		std::string str = getFullText(ctx);
		size_t startPosition = ctx->start->getStartIndex();
		std::string ixName = getFullText(ctx->index_name);
		std::string tbName = getFullText(ctx->table_or_view_name);
		std::string schemaName = "";
		if (ctx->owner_name) {
			schemaName = " SCHEMA " +getFullText(ctx->owner_name);
		}
		rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(str, ixName+" ON "+tbName+schemaName)));
	}

	//////////////////////////////////////////////////////////////////////////////
	// Special handling of ITVF
	//////////////////////////////////////////////////////////////////////////////
	void enterFunc_body_return_select_body(TSqlParser::Func_body_return_select_bodyContext *ctx) override
	{
		// prepare rewriting
		clear_rewritten_query_fragment();
		local_id_positions_atatuservar.clear();
		in_func_body_return_select_body = true;
	}

	void exitFunc_body_return_select_body(TSqlParser::Func_body_return_select_bodyContext *ctx) override
	{
		handleITVFBody(ctx);
		clear_rewritten_query_fragment();
		local_id_positions_atatuservar.clear();
		in_func_body_return_select_body = false;
	}

	void enterExecute_body_batch(TSqlParser::Execute_body_batchContext *ctx) override
	{
		in_execute_body_batch = true;
		PLtsql_stmt *stmt = makeExecBodyBatch(ctx);
		attachPLtsql_fragment(ctx, stmt);
		graft(stmt, peekContainer());
		clear_rewritten_query_fragment();
	}

	void exitExecute_body_batch(TSqlParser::Execute_body_batchContext *ctx) override
	{
		in_execute_body_batch = false;
		PLtsql_stmt *stmt = (PLtsql_stmt *) getPLtsql_fragment(ctx);

		/*
		 * The query mutator only applies to PLtsql_stmt_exec (regular EXEC
		 * of a user procedure), which has an expr field containing the
		 * rewritable query text.
		 *
		 * System procedures (sp_executesql, sp_cursor*, etc.) are handled by
		 * makeSpStatement() and return PLtsql_stmt_exec_sp, which has a
		 * different struct layout and no expr field. We must not cast to
		 * PLtsql_stmt_exec in that case — the field offsets differ, especially
		 * now that NodeTag was added as the first field of all PLtsql statement
		 * structs for enable_antlr_parse_cache serialization support.
		 */
		if (stmt->cmd_type == PLTSQL_STMT_EXEC)
		{
			PLtsql_stmt_exec *exec_stmt = (PLtsql_stmt_exec *) stmt;
			PLtsql_expr_query_mutator mutator(exec_stmt->expr, ctx);
			add_rewritten_query_fragment_to_mutator(&mutator);
			mutator.run();
		}
		clear_rewritten_query_fragment();
	}

	PLtsql_expr *rewrite_if_condition(TSqlParser::Search_conditionContext *ctx, PLtsql_expr *expr)
	{
		if (!expr)
			expr = makeTsqlExpr(ctx, false);
		if (statementMutator)
		{
			add_rewritten_query_fragment_to_mutator(statementMutator.get());
			statementMutator->run();
			statementMutator = nullptr;
		}
		else
		{
			PLtsql_expr_query_mutator mutator(expr, ctx);
			add_rewritten_query_fragment_to_mutator(&mutator);
			mutator.run();
		}
		clear_rewritten_query_fragment();

		/* Now we can prepend SELECT to rewritten search_condition */
		expr->query = pstrdup((std::string("SELECT ") + std::string(expr->query)).c_str());
		return expr;
	}

	void enterSearch_condition(TSqlParser::Search_conditionContext *ctx) override
	{
		if (((TSqlParser::Cfl_statementContext *) ctx->parent->parent)->if_statement())
		{
			PLtsql_stmt_if *fragment = (PLtsql_stmt_if *) getPLtsql_fragment(ctx->parent->parent);
			fragment->cond = makeTsqlExpr(ctx, false);
			clear_rewritten_query_fragment();
			statementMutator = std::make_unique<PLtsql_expr_query_mutator>(fragment->cond, ctx);
		}
	}

	void exitSearch_condition(TSqlParser::Search_conditionContext *ctx) override
	{
		if (!ctx->parent || !ctx->parent->parent)
			return;

		if (((TSqlParser::Cfl_statementContext *) ctx->parent->parent)->if_statement())
		{
			PLtsql_stmt_if *fragment = (PLtsql_stmt_if *) getPLtsql_fragment(ctx->parent->parent);
			fragment->cond = rewrite_if_condition(ctx, fragment->cond);
		}
		else if (((TSqlParser::Cfl_statementContext *) ctx->parent->parent)->while_statement())
		{
			PLtsql_stmt_while *fragment = (PLtsql_stmt_while *) getPLtsql_fragment(ctx->parent->parent);
			fragment->cond = rewrite_if_condition(ctx, fragment->cond);
		}
	}
};

////////////////////////////////////////////////////////////////////////////////
// tsqlMutator
//
//  This listener class can mutate the parse tree (or input stream) before
//  the tsqlBuilder gets a chance to traverse the tree.  We use this class
//  to, for example, change the name of a function that appears in the given
//  source code.


class tsqlMutator : public TSqlParserBaseListener
{
public:
	const std::vector<std::string> &ruleNames;
	MyInputStream &stream;
	bool in_procedure_parameter = false;
	bool in_procedure_parameter_id = false;
	bool in_func_body_return_select_body = false;
	bool in_create_or_alter_procedure = false;
	bool in_create_or_alter_trigger = false;

	std::vector<int> double_quota_places;

    explicit tsqlMutator(const std::vector<std::string> &rules, MyInputStream &s)
        : ruleNames(rules), stream(s)
    {
    }

private:
    void handleCharNcharTypeRename(const std::string &procNameStr, TSqlParser::IdContext *proc, 
				TSqlParser::IdContext *schema)
    {

	int startIndex = proc->start->getStartIndex();
	std::string alias;
	std::string formattedName;

	if (pg_strcasecmp(procNameStr.c_str(), "char") == 0)
		alias = "cht_";
	else if (pg_strcasecmp(procNameStr.c_str(), "nchar") == 0)
		alias = "ncht_";

	if(schema && pg_strcasecmp(stripQuoteFromId(schema).c_str(), "sys") != 0)
		return;

	if (proc->DOUBLE_QUOTE_ID())
		formattedName = "\"" + alias + "\"";
	else if (proc->SQUARE_BRACKET_ID())
		formattedName = "[" + alias + "]";
	else
		formattedName = alias;

	stream.setText(startIndex, formattedName.c_str());
    }

public:
    void enterFunc_proc_name_schema(TSqlParser::Func_proc_name_schemaContext *ctx) override
    {
	// We are looking at a function name; it may be a function call, or a
	// DROP function statement, or some other reference.
	//
	// If the function is named "char", change it to " chr" since 
	// "char" is a data type name in PostgreSQL

	TSqlParser::IdContext *proc = ctx->procedure;
	TSqlParser::IdContext *schema = ctx->schema;

	//  According to the grammar, an id can be any of the following:
	//
    //  id
	//	: ID
	//	| DOUBLE_QUOTE_ID
	//	| SQUARE_BRACKET_ID
	//	| keyword
	//	| id colon_colon id
	//
	//  We only translate CHAR to CHR for ID, DOUBLE_QUOTE_ID, or SQUARE_BRACKET_ID
	//  tokens.  CHAR is not a keyword so we just ignore that token type.  The last
	//  rule (id colon_colon id) looks like it might be a call to a type method; we
	//  ignore those as well.

	if (proc->keyword())
	    return;

	std::string procNameStr = getIDName(proc->DOUBLE_QUOTE_ID(), proc->SQUARE_BRACKET_ID(), proc->ID());

	if (pg_strcasecmp(procNameStr.c_str(), "char") == 0 || pg_strcasecmp(procNameStr.c_str(), "nchar") == 0)
	{
		handleCharNcharTypeRename(procNameStr, proc, schema);
	}
    }
    
	std::string
	getNodeDesc(ParseTree *t)
	{
		std::string result = Trees::getNodeText(t, this->ruleNames);
		return result;
	}

	void enterCreate_or_alter_procedure(TSqlParser::Create_or_alter_procedureContext *ctx) override {
		in_create_or_alter_procedure = true;
	}

	void exitCreate_or_alter_procedure(TSqlParser::Create_or_alter_procedureContext *ctx) override {
		in_create_or_alter_procedure = false;
	}

	void enterCreate_or_alter_trigger(TSqlParser::Create_or_alter_triggerContext *ctx) override {
		in_create_or_alter_trigger = true;
	}

	void exitCreate_or_alter_trigger(TSqlParser::Create_or_alter_triggerContext *ctx) override {
		in_create_or_alter_trigger = false;
	}

	void enterComparison_operator(TSqlParser::Comparison_operatorContext *ctx) override
	{
		// Handle multiple cases:
		// - 2-char comparison operators containing whitespace, i.e. '! =', '< >', etc.
		// - operators !< and !> (which may also contains whitespace), convert to >= and <= 
		std::string str = getFullText(ctx);
		std::string operator_final = "";
		int fill = 0;

		if (str.length() > 2)
		{
			// This operator contains whitespace, remove it	        
			for(size_t i = 0; i < str.length(); i++) 
			{
			    if (!isspace(str[i])) 
			    	operator_final += str[i];
			}	   
			fill = str.length() - operator_final.length();
		}

		// Handle !> and !< operators by converting to <= and >=
		if      (pg_strncasecmp(str.c_str(),            "!<", 2) == 0) operator_final = ">=";
		else if (pg_strncasecmp(operator_final.c_str(), "!<", 2) == 0) operator_final = ">=";
		else if (pg_strncasecmp(str.c_str(),            "!>", 2) == 0) operator_final = "<=";
		else if (pg_strncasecmp(operator_final.c_str(), "!>", 2) == 0) operator_final = "<=";

		// Fill with spaces until original length 
		operator_final.append(fill, ' ');  

		if (operator_final.length() > 0)
		{
			stream.setText(ctx->start->getStartIndex(), operator_final.c_str());
		}
	}

	// Tree listener overrides
	void enterEveryRule(ParserRuleContext *ctx) override
	{
		std::string desc{getNodeDesc(ctx)};

		if (pltsql_enable_antlr_detailed_log)
			std::cout << "+entering (tsqlMutator)" << (void *) ctx << "[" << desc << "]" << std::endl;
	}

	void exitEveryRule(ParserRuleContext *ctx) override
	{
		std::string desc{getNodeDesc(ctx)};

		if (pltsql_enable_antlr_detailed_log)
			std::cout << "-leaving (tsqlMutator)" << (void *) ctx << "[" << desc << "]" << std::endl;
	}

	void enterFunc_body_return_select_body(TSqlParser::Func_body_return_select_bodyContext *ctx) override
	{
		in_func_body_return_select_body = true;
	}

	void exitFunc_body_return_select_body(TSqlParser::Func_body_return_select_bodyContext *ctx) override
	{
		in_func_body_return_select_body = false;
	}

  void enterFunc_proc_name_server_database_schema(TSqlParser::Func_proc_name_server_database_schemaContext *ctx) override
  {
	// We are looking at a function name; it may be a function call, or a
	// DROP function statement, or some other reference.
	//
	// If the function is named "char", change it to " chr" since 
	// "char" is a data type name in PostgreSQL

	TSqlParser::IdContext *proc = ctx->procedure;
	TSqlParser::IdContext *schema = ctx->schema;

	// if the func name contains colon_colon, it must begin with it. see grammar
    if (ctx->colon_colon())
    {
        // Treat ::func() as func()
        stream.setText(ctx->start->getStartIndex(), "  ");
    }

	// See the commment in enterFunc_proc_name_schema() for an explanation of this code

	if (proc->keyword())
	    return;

	std::string procNameStr = getIDName(proc->DOUBLE_QUOTE_ID(), proc->SQUARE_BRACKET_ID(), proc->ID());

	if (pg_strcasecmp(procNameStr.c_str(), "char") == 0 || pg_strcasecmp(procNameStr.c_str(), "nchar") == 0)
	{
		handleCharNcharTypeRename(procNameStr, proc, schema);
	}
    }

    // When a user exports an MSSQL application using a tool such as SSMS,
    // all type names are delimited by square brackets ([INT]). That forces
    // Postgres to compare the type name in a case-sensitive manner. Since
    // we don't have a type named INT (or Int, or iNT, ...), we throw a
    // "type name unknown" error when trying to use those delimited identifier.
    //
    // We know that no standard type names require delimited identifiers so
    // we strip off the delimiters here. This transforms [INT] to INT, which
    // is no longer delimited and will perform as a case-insensitive identifier.

    void enterData_type(TSqlParser::Data_typeContext *ctx) override
    {
	TSqlParser::Simple_nameContext *nameContext;

	// Make sure that we only adjust type names that match
	// the ext_type and unscaled_type parser rules

	if (ctx->ext_type)
	    nameContext = ctx->ext_type;
	else if (ctx->unscaled_type)
	    nameContext = ctx->unscaled_type;
	else
	    return;

	TSqlParser::IdContext *name = nameContext->name;

	if (name)
	{
	    tree::TerminalNode *terminal;

	    // And then remove the delimiters for double-quoted
	    // and square-bracketed names
	    
	    if (name->DOUBLE_QUOTE_ID())
		terminal = name->DOUBLE_QUOTE_ID();
	    else if (name->SQUARE_BRACKET_ID())
		terminal = name->SQUARE_BRACKET_ID();
	    else
		return;
	    
	    std::string str = terminal->getSymbol()->getText();

	    Assert(str.front() == '[' || str.front() == '"');
	    Assert(str.back() == ']' || str.back() == '"');
	    
	    str.front() = ' ';
	    str.back() = ' ';

	    stream.setText(name->start->getStartIndex(), str.c_str());
	}
    }

	void exitFunction_call(TSqlParser::Function_callContext *ctx) override
	{
		if (ctx->func_proc_name_server_database_schema())
		{
			auto fpnsds = ctx->func_proc_name_server_database_schema();

			if (fpnsds->DOT().empty() && fpnsds->id().back()->keyword()) /* built-in functions */
			{
				auto id = fpnsds->id().back();

				if (id->keyword()->SUBSTRING()) /* SUBSTRING */
				{
					if (ctx->function_arg_list() && !ctx->function_arg_list()->expression().empty())
					{
						auto first_arg = ctx->function_arg_list()->expression().front();
						if (dynamic_cast<TSqlParser::Constant_exprContext*>(first_arg) && static_cast<TSqlParser::Constant_exprContext*>(first_arg)->constant()->NULL_P())
							ereport(ERROR, (errcode(ERRCODE_SUBSTRING_ERROR), errmsg("Argument data type NULL is invalid for argument 1 of substring function")));
					}
				}
			}
		}
	}

	void enterProcedure_param(TSqlParser::Procedure_paramContext *ctx) override
	{
		if (ctx->expression()) {
			in_procedure_parameter = true;
		}

		CheckDeclareAtAtGlobalVarName(getFullText(ctx->local_id()), getLineNo(ctx));
	}

	void enterFull_column_name(TSqlParser::Full_column_nameContext *ctx) override
	{
		if (in_procedure_parameter) {
			in_procedure_parameter_id = true;
		}
	}

	void exitLocal_id(TSqlParser::Local_idContext *ctx) override
	{
		handleLocal_id(ctx, in_create_or_alter_procedure || in_create_or_alter_trigger);
	}

	void exitFunc_body_returns_scalar(TSqlParser::Func_body_returns_scalarContext *ctx) override
	{
		// If no AS keyword is specified, insert it prior to the BEGIN keyword.
		// This only applies to scalar functions; for other function types, the optional AS keyword 
		// is already supported.
		// Formally, this fix is required only for all Babelfish-defined function result datatypes such as
		// TINYINT, but for simplicity it's done for all data types.
		if (!ctx->AS() && ctx->BEGIN())
		{
			std::string b = getFullText(ctx->BEGIN());
			size_t startPosition = ctx->BEGIN()->getSymbol()->getStartIndex();
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(b, "AS "+b)));
		}
	}

	void exitProcedure_param(TSqlParser::Procedure_paramContext *ctx) override
	{
		in_procedure_parameter = false;
		in_procedure_parameter_id = false;

		// Look for parameter defaults that use an @@variable with no preceding whitespace
		if (ctx->EQUAL())
		{
			// The '=' char must be followed immediately by the variable without any character in between
			Assert(ctx->expression());
			size_t startPosition = ctx->expression()->start->getStartIndex();
			if ((startPosition - ctx->EQUAL()->getSymbol()->getStopIndex()) == 1)
			{
				std::string var = getFullText(ctx->expression());
				// The subsequent default expression must be a variable starting with '@@'
				if (var.front() == '@') 
				{
					if (var.at(1) == '@') 
					{
						// Insert a space before the default variable name
						rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(var, " "+var)));
					}
				}
			}
		}
	}

	void exitId(TSqlParser::IdContext *ctx) override
	{
		if (in_procedure_parameter_id)
		{
			// This is a string parameter default which has been parsed as an identifier.
			// Put quotes around it: even though it is an identifier in the ANTLR parse tree, it will then be 
			// parsed as a string by the backend parser
			std::string str = getFullText(ctx);

			// When it's a bracketed identifier, remove the delimiters as T-SQL treats it as a string
			// When it's a quoted identifier, T-SQL also treats it as a string independent of the QUOTED_IDENTIFIER setting
			// (as we get here, it means QUOTED_IDENTIFIER=ON)
			// When it none of the above, it is an unquoted string 
			if (str.front() == '[') {
				Assert(str.back() == ']');

				// Temporarily turn this into a double-quoted string so that we can handle embedded quotes.
				// Since embedded double quotes inside a bracketed identifier are not escaped (as they would be in a 
				// double-quoted string), escape them first. We cannot just call rewriteDoubeQuotedString() since if we'd
				// have two adjacent double quotes, i.e. [a""b], this would then become [a"b] so we'd lose one quote.
				str = escapeDoubleQuotes(str);
				str = '"' + str.substr(1,str.length()-2) + '"';
				str = rewriteDoubleQuotedString(str);
			}
			else if (str.front() == '"') {
				Assert(str.back() == '"');
				str = rewriteDoubleQuotedString(str);
			}
			else {
				// Unquoted string, add quotes: there cannot be any quotes in the string otherwise it would 
				// not have been parsed as an identifier
				str = "'" + str + "'";
			}

			rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(getFullText(ctx), str)));
		}
	}

	void enterChar_string(TSqlParser::Char_stringContext *ctx) override
	{
		std::string str = getFullText(ctx);
		if ((str.front() == '"') && (str.back() == '"') && (str.length() == 2))
		{
			// This means we have a double-quoted empty, zero-length string. The PG equivalent is a zero-length 
			// single-quoted string.
			// Whenever we reference a double-quoted empty string inside the body of a T-SQL procedure, function or trigger,
			// this is passed onto the PG backend where PG interprets double-quoted items as delimited identifiers. 
			// However those cannot be zero-length, so an error is then raised.
			// By changing any double-quoted empty string to a single-quoted empty string we address this use case here.
			// This also addresses any references outside those objects; those would otherwise have been rewritten as a
			// single-quoted string by rewriteDoubleQuotedString() in the exitChar_string() functions, but doing it 
			// here preempts that and removes potential complexity from the rewriting in the mutator. 
			stream.setText(ctx->start->getStartIndex(), "''");
		}
	}

	// NB: similar code is in tsqlBuilder
	void exitChar_string(TSqlParser::Char_stringContext *ctx) override
	{
		if (in_procedure_parameter)
		{
			std::string str = getFullText(ctx);
			if (str.front() == 'N')
			{
				// This is only to make the assertion on str.front() easy (below)
				str.erase(0, 1);
			}

			if (str.front() == '\'') 
			{
				// This is a single-quoted string used as parameter default: no further action needed
				Assert(str.back() == '\'');
			}
			else
			{
				// This is a double-quoted string used as parameter default.
				// (as we get here, it means QUOTED_IDENTIFIER=OFF)

				Assert(str.front() == '"');
				Assert(str.back() == '"');

				// Change to PG-compatible single-quoted string
				str = rewriteDoubleQuotedString(str);
				rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(getFullText(ctx), str)));
			}
		}
	}

	// NB: the following are copied in tsqlBuilder
	void exitColumn_def_table_constraints(TSqlParser::Column_def_table_constraintsContext *ctx)
	{
		handleTableConstraintWithoutComma(ctx);
  }
	void exitConstant(TSqlParser::ConstantContext *ctx) override
	{
		// Check for floating-point number without exponent
		handleFloatWithoutExponent(ctx);
	}
	void exitPredicate(TSqlParser::PredicateContext *ctx) override
	{
		// Check for comparison operators directly followed by an '@@' variable, like =@@
		handleAtAtVarInPredicate(ctx);
	}

	void exitPlus_minus_bit_expr(TSqlParser::Plus_minus_bit_exprContext *ctx) override
	{
		handleBitOperators(ctx);
	}
	void exitMult_div_percent_expr(TSqlParser::Mult_div_percent_exprContext *ctx) override
	{
		handleModuloOperator(ctx);
	}

	void enterUnary_op_expr(TSqlParser::Unary_op_exprContext *ctx) override
	{
		/* 
		 * The T-SQL grammar allows an arbitrary number of unary '+' operators to precede an expression, 
		 * but PG only supports that for numeric expressions. For string expressions, such a '+' will raise an error in PG.
		 * In SQL this shows as redundant operators, for example for concatenation: SELECT 'a' ++ 'b'. Expressions
		 * such as +++(+++@v)) are also valid syntax according to the T-SQL grammar even though they look unusual.
		 * Here we remove such unary '+' operators, which are redundant anyway. 
		 * However we do not touch numeric constants (e.g. +123) since the '+', although still redundant, may
		 * have been included for code clarity (e.g. +123 as opposed to -123).
		 */
		std::string op = getFullText(ctx->op);
		if (op.front() == '+') {
			auto rhsctx = ctx->expression();
			while (true) {
				std::string rhs = getFullText(rhsctx);
				if (
					(rhs.front() == '\'') ||    // single-quoted strings
					(rhs.front() == '"')  ||    // both double-quoted strings and double-quoted identifiers
					(rhs.front() == '@')  ||    // variables
					(rhs.front() == '(')  ||    // bracketed expressions
					(rhs.front() == '[')  ||    // bracket-delimited identifiers
					(rhs.front() == '_')  ||    // identifiers starting with an underscore
					std::isalpha(rhs.front())   // identifiers as well as the N'...' string notation
				   ) {
					stream.setText(ctx->op->getStartIndex(), " ");
					break;
				}
				if (rhs.front() == '+')  {
					if (dynamic_cast<TSqlParser::Unary_op_exprContext *>(rhsctx)) {
						TSqlParser::Unary_op_exprContext *uctx = static_cast<TSqlParser::Unary_op_exprContext *>(rhsctx);
						op = getFullText(uctx->op);
						if (op.front() == '+') {
							rhsctx = uctx->expression();
							continue;
						}
					}
				}
				break; 
			}
		}
		return;
	}
	void exitUnary_op_expr(TSqlParser::Unary_op_exprContext *ctx) override
	{
		handleBitNotOperator(ctx);
	}

	void enterDeclare_local(TSqlParser::Declare_localContext * ctx) override {
		CheckDeclareAtAtGlobalVarName(getFullText(ctx->LOCAL_ID()), getLineNo(ctx));
	}

	void enterDeclare_statement(TSqlParser::Declare_statementContext * ctx) override {
		if (ctx->local_id()) {
			CheckDeclareAtAtGlobalVarName(getFullText(ctx->local_id()), getLineNo(ctx));
		}
	}

	void enterFunc_body_returns_table(TSqlParser::Func_body_returns_tableContext * ctx) override {
		CheckDeclareAtAtGlobalVarName(getFullText(ctx->local_id()), getLineNo(ctx));
	}

	void enterExecute_statement_arg_named(TSqlParser::Execute_statement_arg_namedContext * ctx) override {
		CheckDeclareAtAtGlobalVarName(getFullText(ctx->local_id()), getLineNo(ctx));
	}
};

////////////////////////////////////////////////////////////////////////////////
// Error listener
////////////////////////////////////////////////////////////////////////////////

class MyParserErrorListener: public antlr4::BaseErrorListener
{
	virtual void syntaxError(antlr4::Recognizer *recognizer, antlr4::Token *offendingSymbol, size_t line, size_t charPositionInLine, const std::string &msg, std::exception_ptr e) override
	{
		/*
		 * ErrorData->cursorpos indicates character position from the beginning of query.
		 * This a character position not a byte-offset meaning multi-byte character is counted as 1.
		 * antlr4::Token::startIndex() returns the similar thing but it does not count '\n'. add (line#-1) here to adjust the index accordingly.
		 *
		 * TODO: from the connection of Windows, the query string may contain '\r'. We need more investigation here.
		 */
		int errorpos = offendingSymbol->getStartIndex() + line - 1;

		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("syntax error near %s at line %lu and character position %lu", recognizer->getTokenErrorDisplay(offendingSymbol).c_str(), line, charPositionInLine), line, errorpos);
	}
};

/*
 * handle_local_ids_for_expression - removes all the local_ids from local_id_positions of given expression.
 * This is useful in case of local_id assignement as part of select elements for which we don't want to quote local_id.
 */
static void
handle_local_ids_for_expression(TSqlParser::ExpressionContext *ectx)
{
	std::vector<size_t> keysToRemove;
	for(auto &it : local_id_positions)
	{
		if (it.first >= ectx->start->getStartIndex() && it.first <= ectx->stop->getStopIndex())
		{
			keysToRemove.push_back(it.first);
		}
	}
	for (const auto &key : keysToRemove) local_id_positions.erase(key);
	keysToRemove.clear();
}

/*
 * add_rewritten_query_fragment_for_select_expression - should be called from the context of
 * variable assignment expression. It will add all the already re-written query fragments to
 * expression().
 */
static void
add_rewritten_query_fragment_for_select_expression(PLtsql_expr_query_mutator *mutator)
{
	std::vector<size_t> keysToRemove;
	Assert(mutator);
	TSqlParser::ExpressionContext *ectx = (TSqlParser::ExpressionContext *) mutator->ctx;
	for (auto &entry : rewritten_query_fragment)
	{
		if (entry.first >= ectx->start->getStartIndex() && entry.first <= ectx->stop->getStopIndex())
		{
			mutator->add(entry.first, entry.second.first, entry.second.second);
			keysToRemove.push_back(entry.first);
		}
	}
	for (const auto &key : keysToRemove) rewritten_query_fragment.erase(key);
	keysToRemove.clear();
}

/*
 * rewrite_assignment_expression - This will re-write assignment expression by adding already re-written fragments to it.
 * It also add appropriate cast around expression needed by sys.pltsql_assign_var to assign value to var.
 */
static char *
rewrite_assignment_expression(PLtsql_var *var, TSqlParser::ExpressionContext *ectx)
{
	char *new_expr = NULL;
	char *type_str = tsql_format_type_extended(var->datatype->typoid, var->datatype->atttypmod, FORMAT_TYPE_TYPEMOD_GIVEN);
	PLtsql_expr *elem_expr = makeTsqlExpr(ectx, false);
	PLtsql_expr_query_mutator expr_mutator(elem_expr, ectx);
	add_rewritten_query_fragment_for_select_expression(&expr_mutator);
	expr_mutator.run();

	Assert(type_str);
	/*
	 * Extra handling for type - If var->datatype->atttypmod = -1 and if "max" typmod is allowed for type (e.g., varchar, varbinary etc)
	 * then append explicit (max). Check implementation of parse_datatype and tsql_format_type_extended for more details.
	 */
	if (var->datatype->atttypmod == -1 && is_tsql_datatype_with_max_scale_expr_allowed(var->datatype->typoid))
	{
		char *tmp = psprintf("%s(max)", type_str);
		pfree(type_str);
		type_str = tmp;
	}

	new_expr = psprintf("cast((%s) as %s)",
						elem_expr->query,
						type_str);

	return new_expr;
}

/*
 * Necessary checks and mutations for query_specification.
 * @process_local_id_assignment indicates whether local_id assignement should be re-written or not. Passed false when we are handling
 * statement like create or alter function.
 */
static void process_query_specification(
	TSqlParser::Query_specificationContext *qctx,
	PLtsql_expr_query_mutator *mutator,
	bool process_local_id_assignment)
{
	Assert(qctx->select_list());
	std::vector<TSqlParser::Select_list_elemContext *> select_elems = qctx->select_list()->select_list_elem();
	for (size_t i=0; i<select_elems.size(); ++i)
	{
		TSqlParser::Select_list_elemContext *elem = select_elems[i];

		if (elem->EQUAL() || elem->assignment_operator())
		{
			/* check if assignment is used in top-level select */
			if (!is_top_level_query_specification(qctx))
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "variable assignment can be used only in top-level SELECT", getLineAndPos(elem));

			/* check if assignment is involved with sql_union */
			auto pctx = qctx->parent;
			while (pctx)
			{
				if (dynamic_cast<TSqlParser::Query_expressionContext *>(pctx))
				{
					TSqlParser::Query_expressionContext *qectx = static_cast<TSqlParser::Query_expressionContext *>(pctx);
					if (!qectx->sql_union().empty())
						throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "variable assignment cannot be used with UNION, EXCEPT or INTERSECT", getLineAndPos(elem));
				}
				else if (dynamic_cast<TSqlParser::Sql_unionContext *>(pctx))
				{
					throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "variable assignment cannot be used in UNION, EXCEPT or INTERSECT", getLineAndPos(elem));
				}

				else
					break; /* no interest */

				pctx = pctx->parent;
			}
		}
	}

	bool is_freetext_predicate = false;
	List *column_name = NIL;
	if(qctx->where)
		is_freetext_predicate = check_freetext_predicate(qctx->where, &column_name);

	PLtsql_expr *expr = mutator->expr;
	ParserRuleContext* baseCtx = mutator->ctx;

	/* remove unsupported_tokens */
	if (qctx->table_sources())
	{
		for (auto tctx : qctx->table_sources()->table_source_item()) // from-clause (to remove hints)
			post_process_table_source(tctx, expr, baseCtx, column_name, is_freetext_predicate);
	}

	/* handle special alias syntax and quote alias */
	for (size_t i=0; i<select_elems.size(); ++i)
	{
		TSqlParser::Select_list_elemContext *elem = select_elems[i];
		if (elem->expression_elem() && elem->expression_elem()->EQUAL())
		{
			/* rewrite "SELECT COL=expr" to "SELECT expr as "COL"" */
			auto expr_elem = elem->expression_elem();

			/* 1. remove "COL=" */
			std::string orig_text = ::getFullText(expr_elem->column_alias());
			mutator->add(expr_elem->column_alias()->start->getStartIndex(), orig_text, "");

			orig_text = ::getFullText(elem->expression_elem()->EQUAL());
			mutator->add(elem->expression_elem()->EQUAL()->getSymbol()->getStartIndex(), orig_text, "");

			/* 2. append "AS COL" to the end of expr */
			std::string repl_text(" AS ");
			if (is_quotation_needed_for_column_alias(expr_elem->column_alias()))
				repl_text += "\"" + ::getFullText(expr_elem->column_alias()) + "\"";
			else
				repl_text += ::getFullText(expr_elem->column_alias());
			mutator->add(expr_elem->expression()->stop->getStopIndex()+1, "", repl_text);
		}
		else if (elem->expression_elem() && elem->expression_elem()->as_column_alias())
		{
			/* if AS is missing, add it. */
			auto column_alias_as = elem->expression_elem()->as_column_alias();
			if (!column_alias_as->AS())
			{
				if (is_quotation_needed_for_column_alias(column_alias_as->column_alias()))
				{
					mutator->add(column_alias_as->start->getStartIndex(), "", " AS \"");
					mutator->add(column_alias_as->stop->getStopIndex() + 1, "", "\"");
				}
				else
					mutator->add(column_alias_as->start->getStartIndex(), "", " AS ");
			}
		}
		else if(process_local_id_assignment && elem->LOCAL_ID() && elem->EQUAL())
		{
			const char *var_str = downcase_truncate_identifier(::getFullText(elem->LOCAL_ID()).c_str(),  ::getFullText(elem->LOCAL_ID()).length(), true);
			PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, var_str, nullptr, nullptr, nullptr);
			char *repl_text = NULL;

			Assert(elem->expression());
			if (!nse)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("\"%s\" is not a known variable", ::getFullText(elem->LOCAL_ID()).c_str()), getLineAndPos(elem));

			/*
			 * Rewrite @var = expr to @var=sys.pltsql_assign_var(dno, cast((expr) as type)).
			 * assigned_xmlnodes_column() in pl_handler.c finds expr by its position in
			 * this text and in the compound form below; keep them in step (tests in
			 * xml_nodes_column_usage).
			 */
			repl_text = psprintf("sys.pltsql_assign_var(%d, %s)",
									nse->itemno,
									rewrite_assignment_expression((PLtsql_var *) pltsql_Datums[nse->itemno],
																	elem->expression()));

			handle_local_ids_for_expression(elem->expression());
			mutator->add(elem->expression()->start->getStartIndex(), ::getFullText(elem->expression()), std::string(repl_text));
		}
		else if(process_local_id_assignment && elem->LOCAL_ID() && elem->assignment_operator())
		{
			const char *var_str = downcase_truncate_identifier(::getFullText(elem->LOCAL_ID()).c_str(), ::getFullText(elem->LOCAL_ID()).length(), true);
			PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, var_str, nullptr, nullptr, nullptr);
			char *repl_text = NULL;
			tree::TerminalNode *anode = nullptr;

			if (elem->assignment_operator())
			{
				if (elem->assignment_operator()->PLUS_ASSIGN())
					anode = elem->assignment_operator()->PLUS_ASSIGN();
				else if (elem->assignment_operator()->MINUS_ASSIGN())
					anode = elem->assignment_operator()->MINUS_ASSIGN();
				else if (elem->assignment_operator()->MULT_ASSIGN())
					anode = elem->assignment_operator()->MULT_ASSIGN();
				else if (elem->assignment_operator()->DIV_ASSIGN())
					anode = elem->assignment_operator()->DIV_ASSIGN();
				else if (elem->assignment_operator()->MOD_ASSIGN())
					anode = elem->assignment_operator()->MOD_ASSIGN();
				else if (elem->assignment_operator()->AND_ASSIGN())
					anode = elem->assignment_operator()->AND_ASSIGN();
				else if (elem->assignment_operator()->XOR_ASSIGN())
					anode = elem->assignment_operator()->XOR_ASSIGN();
				else if (elem->assignment_operator()->OR_ASSIGN())
					anode = elem->assignment_operator()->OR_ASSIGN();
				else
					Assert(0);
			}

			Assert(elem->expression());
			if (!nse)
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
												format_errmsg("\"%s\" is not a known variable",
												::getFullText(elem->LOCAL_ID()).c_str()), getLineAndPos(elem));

			/* 
			 * Rewrite @var += expr to @var += sys.pltsql_assign_var(dno, "@var" + cast((expr) as type)).
			 * Note that we only update expr with sys.pltsql_assign_var(dno, "@var" + (expr) here and
			 * additional handling of assignment opetator will be done in process_execsql_destination_select
			 * when we create target row.
			 */
			repl_text = psprintf("sys.pltsql_assign_var(%d, %s %s %s)",
									nse->itemno,
									delimitIfAtAtUserVarName(::getFullText(elem->LOCAL_ID())).c_str(),
									rewrite_assign_operator(anode),
									rewrite_assignment_expression((PLtsql_var *) pltsql_Datums[nse->itemno],
																	elem->expression()));

			handle_local_ids_for_expression(elem->expression());
			mutator->add(elem->expression()->start->getStartIndex(), ::getFullText(elem->expression()), std::string(repl_text));
		}
	}
}

/*
 * Necessary mutations for select_statement_standalone which cannot be covered by tsqlBuilder
 */
static void process_select_statement_standalone(
	TSqlParser::Select_statement_standaloneContext *standaloneCtx,
	PLtsql_expr_query_mutator *mutator, tsqlBuilder &builder)
{
	Assert(mutator);
	auto ssm = std::make_unique<tsqlSelectStatementMutator>();
	ssm->mutator = mutator;
	antlr4::tree::ParseTreeWalker walker;
	walker.walk(ssm.get(), standaloneCtx);
}

/*
 * The checks T-SQL makes on a FOR XML clause when the statement is compiled:
 * an xsi prefix bound elsewhere together with ELEMENTS XSINIL, and the
 * prefixes of the row name, the ROOT name and the column aliases.
 */
static void
validate_forxml_clause(TSqlParser::Select_statementContext *selectCtx)
{
	/*
	 * Validate xsi prefix conflict with ELEMENTS XSINIL.
	 * If XSINIL is specified and the user declared the 'xsi' prefix
	 * via WITH XMLNAMESPACES to a URI other than the schema-instance
	 * URI, reject the statement. The xsi binding is captured directly
	 * in build_xmlnamespace_context (source of truth) so this check is
	 * a simple string compare with no re-parsing.
	 */
	if (!xmlnamespace_ctx.xsi_declared_uri.empty() &&
		!selectCtx->for_clause()->XSINIL().empty() &&
		xmlnamespace_ctx.xsi_declared_uri != "http://www.w3.org/2001/XMLSchema-instance")
	{
		throw PGErrorWrapperException(ERROR,
			ERRCODE_SYNTAX_ERROR,
			"Redefinition of 'xsi' XML namespace prefix is not supported "
			"with ELEMENTS XSINIL option of FOR XML.",
			0, 0);
	}
	/* Left to the walk of the body's own parse tree where applicable */
	if (!defer_forxml_prefix_validation(selectCtx))
	{
		/*
		 * Rewrite fragments collected so far are keyed by position in
		 * this statement. Throwing out of the walk would leave them
		 * behind for the next statement to trip over, so drop them on
		 * the way out (same handling as exitDml_statement).
		 */
		try
		{
			/*
			 * Validate the prefixes on the row name and the ROOT name.
			 * This is checked ahead of the column aliases to match the
			 * order T-SQL reports them in, and is not conditional on a
			 * WITH XMLNAMESPACES clause being present.
			 */
			validate_forxml_row_and_root_prefixes(selectCtx->for_clause());
			/*
			 * Validate prefixed FOR XML column aliases against the
			 * declared namespace prefixes. T-SQL raises error 6846
			 * when an alias references a prefix not in the
			 * WITH XMLNAMESPACES declaration. PATH mode validates even
			 * without WITH XMLNAMESPACES; RAW/AUTO validate when a
			 * namespace other than 'xml' is declared or the output is TYPE.
			 */
			TSqlParser::Query_specificationContext *qctx = get_query_specification(selectCtx);
			if (qctx && qctx->select_list())
				validate_forxml_column_alias_prefixes(qctx->select_list(),
					selectCtx->for_clause()->PATH() != nullptr,
					forxml_has_type(selectCtx->for_clause()));
		}
		catch (PGErrorWrapperException &e)
		{
			clear_rewritten_query_fragment();
			throw;
		}
	}
}

/*
 * Necessary mutations for select_statement
 */
static void process_select_statement(
	TSqlParser::Select_statementContext *selectCtx,
	PLtsql_expr_query_mutator *mutator)
{
	/* remove unsupported_tokens */
	if (selectCtx->for_clause()) 
	{
		Assert(selectCtx->for_clause()->XML() || selectCtx->for_clause()->JSON());
		if (selectCtx->for_clause()->XML()) // FOR XML
		{
			Assert(selectCtx->for_clause()->RAW() || selectCtx->for_clause()->PATH() || selectCtx->for_clause()->AUTO());
			validate_forxml_clause(selectCtx);
			/*
			 * Attach namespace declarations to the enclosing exec stmt so the
			 * backend parser can include them as the last (10th) aggregate
			 * argument when it builds the FOR XML aggregate call.
			 */
			if (!xmlnamespace_ctx.decls_for_forxml.empty() && mutator->ctx)
			{
				PLtsql_stmt *parentStmt = (PLtsql_stmt *) getPLtsql_fragment(mutator->ctx);
				if (parentStmt && parentStmt->cmd_type == PLTSQL_STMT_EXECSQL)
				{
					PLtsql_stmt_execsql *execStmt = (PLtsql_stmt_execsql *) parentStmt;
					execStmt->xml_namespace_decls = pstrdup(xmlnamespace_ctx.decls_for_forxml.c_str());
				}
			}
		}
		else // for JSON
		{
			Assert(selectCtx->for_clause()->PATH() || selectCtx->for_clause()->AUTO());
		}
	}

	Assert(mutator);
	PLtsql_expr *expr = mutator->expr;
	ParserRuleContext* baseCtx = mutator->ctx;
	for (auto octx : selectCtx->option_clause()) // query hint
	{
		extractQueryHintsFromOptionClause(octx);
		removeCtxStringFromQuery(expr, octx, baseCtx);
	}
}

////////////////////////////////////////////////////////////////////////////////
// Entry point for ANTLR parser
////////////////////////////////////////////////////////////////////////////////
ANTLR_result
antlr_parser_cpp(const char *sourceText)
{
	ANTLR_result result = {
		false,	/* success */
		false,	/* parseTreeCreated */
		0,	/* errpos */
		0,	/* errcod */
		NULL,	/* errfmt */
		0,	/* n_errargs */
		{}	/* errargs */
	};
	instr_time	parseStart;
	instr_time	parseEnd;
	INSTR_TIME_SET_CURRENT(parseStart);
	INSTR_TIME_SET_ZERO(antlr_parse_time);

	// special handling for empty sourceText
	if (strlen(sourceText) == 0)
	{
		pltsql_parse_result = makeEmptyBlockStmt(0);
		result.success = true;
		result.parseTreeCreated = false;
		result.errpos = 0;
		result.errcod = 0;
		result.errfmt = NULL;
		result.n_errargs = 0;

		return result;
	}

	if (pltsql_enable_antlr_detailed_log)
	{
		std::string sep(120, '=');

		std::cout << sep << std::endl;
		std::cout << sourceText << std::endl;
		std::cout << sep << std::endl;
	}

	result = antlr_parse_query(sourceText, pltsql_enable_sll_parse_mode);

	/* 
	 * Only try to reparse if creation of the parse tree failed.  If parse tree is created, parsing mode will make no difference
	 * Generally the mutator steps are non-reentrant, if parsetree is created and mutators are run, subsequent parsing may produce
	 * incorrect error messages
	*/
	if (!result.success && !result.parseTreeCreated && pltsql_enable_sll_parse_mode)
	{
		elog(DEBUG1, "Query failed using SLL parser mode, retrying with LL parser mode query_text: %s", sourceText);
		result = antlr_parse_query(sourceText, false);
		if (result.parseTreeCreated)
			elog(WARNING, "Query parsing failed using SLL parser mode but succeeded with LL mode: %s", sourceText);
	}
	INSTR_TIME_SET_CURRENT(parseEnd);
	INSTR_TIME_SUBTRACT(parseEnd, parseStart);
	elog(DEBUG1, "ANTLR Query Parse Time for query: %s | %f ms", sourceText, 1000.0 * INSTR_TIME_GET_DOUBLE(parseEnd));

	/* And store time spent in ANTLR parsing so that we can emit it for EXPLAIN info if required */
	antlr_parse_time = parseEnd;

	return result;
}

ANTLR_result
antlr_parse_query(const char *sourceText, bool useSLLParsing) {
	ANTLR_result result = {
		false,	/* success */
		false,	/* parseTreeCreated */
		0,	/* errpos */
		0,	/* errcod */
		NULL,	/* errfmt */
		0,	/* n_errargs */
		{}	/* errargs */
	};
	MyInputStream sourceStream(sourceText);

	TSqlLexer lexer(&sourceStream);
	CommonTokenStream tokens(&lexer);

	MyParserErrorListener errorListner;

	TSqlParser parser(&tokens);
	volatile bool parseTreeCreated = false;

	if (useSLLParsing)
		parser.getInterpreter<atn::ParserATNSimulator>()->setPredictionMode(atn::PredictionMode::SLL);
	parser.removeErrorListeners();
	parser.addErrorListener(&errorListner);

	/* initialize line number. Correspoding to location_lineno_init() in non-antlr path */
	CurrentLineNumber = 1;

	try
	{
		// TSqlParser::Tsql_fileContext *tree = parser.tsql_file();
		tree::ParseTree *tree = nullptr;

		/*
		 * Rewrite state belongs to one parse. A parse that failed part-way
		 * through can leave it set, and this parse would apply it to its own
		 * text.
		 */
		clear_rewritten_query_fragment();

		/*
		 * The semantic of "RETURN SELECT ..." depends on whether it is used in Inlined Table Value Function or not.
		 * In ITVF, they should be interpeted as return a result tuple of SELECT statement.
		 * but in the other case (i.e. procedure or SQL batch), it should be interpreted as two separate statements like "RETURN; SELECT ..."
		 *
		 * Currently, we have only proc_body in input so accessing pltsql_curr_compile to check this is a body of ITVF or not.
		 * If it is ITVF, we parsed it with func_body_return_select_body grammar.
		 */
		if (pltsql_curr_compile && pltsql_curr_compile->is_itvf) /* special path to itvf */
			tree = parser.func_body_return_select_body();
		else /* normal path */
			tree = parser.tsql_file();
		parseTreeCreated = true;
		if (pltsql_enable_antlr_detailed_log)
			std::cout << tree->toStringTree(&parser, true) << std::endl;

		/* visit all the node and publish instrumentation for unsupported feature */
		std::unique_ptr<TsqlUnsupportedFeatureHandler> unsupportedFeatureHandler = TsqlUnsupportedFeatureHandler::create();
		unsupportedFeatureHandler->setPublishInstr(true);
		unsupportedFeatureHandler->visit(tree);

		if (unsupportedFeatureHandler->hasUnsupportedFeature())
		{
			/* revisit the parsed tree and throw an error when we meet the first unsupported feature */
			unsupportedFeatureHandler->setPublishInstr(false);
			unsupportedFeatureHandler->setThrowError(true);
			unsupportedFeatureHandler->visit(tree);
		}

		std::unique_ptr<tsqlMutator> mutator = std::make_unique<tsqlMutator>(parser.getRuleNames(), sourceStream);
		antlr4::tree::ParseTreeWalker firstPass;
		firstPass.walk(mutator.get(), tree);
		// for batch-level statement (i.e. create procedure), we don't need to create actual PLtsql_stmt* by tsqlBuilder.
		// We can just relay the query string to backend parser via one PLtsql_stmt_execsql.
		TSqlParser::Tsql_fileContext *tsql_file = dynamic_cast<TSqlParser::Tsql_fileContext *>(tree);
		if (tsql_file && tsql_file->batch_level_statement())
		{
			/* By tsql grammar, batch-level statement can exist in tsql_file only
			 * and there should be exactly one batch_level_statement there
			 */
			auto ssm = std::make_unique<tsqlSelectStatementMutator>();
			handleBatchLevelStatement(tsql_file->batch_level_statement(), ssm.get(), sourceText);

			/* If PARSEONLY is enabled, replace with empty statement */
			if (pltsql_parseonly)
				pltsql_parse_result = makeEmptyBlockStmt(0);

			result.success = true;
			return result;
		}
		else
		{
			if (pltsql_curr_compile && pltsql_curr_compile->fn_oid == InvalidOid) /* new batch */
			{
				pltsql_curr_compile_body_position = 0;
				pltsql_curr_compile_body_lineno = 0;
			}
		}

		std::unique_ptr<tsqlBuilder> builder = std::make_unique<tsqlBuilder>(tree, parser.getRuleNames(), 
			sourceStream, mutator.get()->double_quota_places);
		antlr4::tree::ParseTreeWalker secondPass;
		secondPass.walk(builder.get(), tree);

		if (pltsql_dump_antlr_query_graph)
			toDotRecursive(tree, parser.getRuleNames(), sourceText);

		if (pltsql_parseonly)
			pltsql_parse_result = makeEmptyBlockStmt(0);

		result.parseTreeCreated = parseTreeCreated;
		result.success = true;

		return result;
	}
	catch (PGErrorWrapperException &e)
	{
		result.success = false;
		result.parseTreeCreated = parseTreeCreated;
		result.errcod = e.get_errcode();
		result.errpos = e.get_errpos();
		result.errfmt = e.get_errmsg();
		result.n_errargs = (e.get_errargs().size() < 5) ? e.get_errargs().size() : 5;
		for (size_t i=0; i<e.get_errargs().size(); ++i)
			result.errargs[i] = e.get_errargs()[i];

		CurrentLineNumber = e.get_errorline();

		return result; /* to avoid compiler warning. should not reach */
	}
	catch (std::exception &e) /* not to cause a crash just in case */
	{
		result.success = false;
		result.parseTreeCreated = parseTreeCreated;
		result.errcod = ERRCODE_SYNTAX_ERROR;
		result.errpos = 0;
		result.errfmt = pstrdup(e.what());
		result.n_errargs = 0;

		return result;
	}
	catch (...) /* not to cause a crash just in case. consume all exception before C-layer */
	{
		result.success = false;
		result.parseTreeCreated = parseTreeCreated;
		result.errcod = ERRCODE_SYNTAX_ERROR;
		result.errpos = 0;
		result.errfmt = "unknown error";
		result.n_errargs = 0;

		return result;
	}
}

extern "C"
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-security"

void report_antlr_error(ANTLR_result r)
{
	Assert(r.n_errargs <= 5);
	switch (r.n_errargs)
	{
		case 0:
			ereport(ERROR, (errcode(r.errcod), errmsg(r.errfmt), errposition(r.errpos)));
			break;
		case 1:
			ereport(ERROR, (errcode(r.errcod), errmsg(r.errfmt, r.errargs[0]), errposition(r.errpos)));
			break;
		case 2:
			ereport(ERROR, (errcode(r.errcod), errmsg(r.errfmt, r.errargs[0], r.errargs[1]), errposition(r.errpos)));
			break;
		case 3:
			ereport(ERROR, (errcode(r.errcod), errmsg(r.errfmt, r.errargs[0], r.errargs[1], r.errargs[2]), errposition(r.errpos)));
			break;
		case 4:
			ereport(ERROR, (errcode(r.errcod), errmsg(r.errfmt, r.errargs[0], r.errargs[1], r.errargs[2], r.errargs[3]), errposition(r.errpos)));
			break;
		case 5:
			ereport(ERROR, (errcode(r.errcod), errmsg(r.errfmt, r.errargs[0], r.errargs[1], r.errargs[2], r.errargs[3], r.errargs[4]), errposition(r.errpos)));
			break;
		default:
			break;
	}
}

#pragma GCC diagnostic pop
} // extern "C"

template <class T>
bool
removeTokenFromOptionList(PLtsql_expr *expr, std::vector<T>& options, std::vector<antlr4::tree::TerminalNode *>& commas, antlr4::ParserRuleContext *ctx, GetTokenFunc<T> getTokenFunc)
{
	Assert(options.size() -1 == commas.size());

	bool all_removed = true;
	bool comma_carry_over = false;

	for (size_t i=0; i<options.size(); ++i)
	{
		if (getTokenFunc(options[i]))
		{
			removeCtxStringFromQuery(expr, options[i], ctx);

			// Concetually we have to remove any nearest COMMA.
			// But code is little bit dirty to handle some corner cases (the first few elems are removed or the last few elems are removed)
			if ((i==0 || comma_carry_over) && i<commas.size())
			{
				/* we have to remove next COMMA because it is the first elem or the prev COMMA is already removed */
				removeTokenStringFromQuery(expr, commas[i], ctx); // remove COMMA as well
				comma_carry_over = true;
			}
			else if (i-1<commas.size())
			{
				/* remove prev COMMA by default */
				removeTokenStringFromQuery(expr, commas[i-1], ctx);
			}
		}
		else
		{
			all_removed = false; /* there is a token not removed. don't remove WITH */
			comma_carry_over = false;
		}
	}

	return all_removed;
}

void
rewriteBatchLevelStatement(
	TSqlParser::Batch_level_statementContext *ctx, tsqlSelectStatementMutator *ssm, PLtsql_expr *expr)
{
	// rewrite batch-level stmt query
	PLtsql_expr_query_mutator mutator(expr, ctx);
	/* cppcheck-suppress autoVariables */
	ssm->mutator = &mutator;

	/*
	 * remove unnecessary create-options such as SCHEMABINDING, EXECUTE_AS_CALLER.
	 * basically, we check SCHEMABINDING,EXECUTE_AS_CALLER is specified of each kind of statement
	 * each code is very similar the grammar can be little bit different
	 * so handle them by one by one
	 */
	if (ctx->create_or_alter_function())
	{
		if (ctx->create_or_alter_function()->func_body_returns_select()) /* CREATE FUNCTION ... RETURNS TABLE RETURN SELECT ... */
		{
			auto cctx = ctx->create_or_alter_function()->func_body_returns_select();
			if (cctx->WITH())
			{
				auto options = cctx->function_option();
				auto commas = cctx->COMMA();
				GetTokenFunc<TSqlParser::Function_optionContext*> getToken = getTokenFromFunctionOption;
				bool all_removed = removeTokenFromOptionList(expr, options, commas, ctx, getToken);
				if (all_removed)
					removeTokenStringFromQuery(expr, cctx->WITH(), ctx);
			}
		}
		else if (ctx->create_or_alter_function()->func_body_returns_table()) /* CREATE FUNCTION ... RETURNS TABLE(COLUMN_DEFINITION) AS BEGIN ... END */
		{
			auto cctx = ctx->create_or_alter_function()->func_body_returns_table();
			if (cctx->WITH())
			{
				auto options = cctx->function_option();
				auto commas = cctx->COMMA();
				GetTokenFunc<TSqlParser::Function_optionContext*> getToken = getTokenFromFunctionOption;
				bool all_removed = removeTokenFromOptionList(expr, options, commas, ctx, getToken);
				if (all_removed)
					removeTokenStringFromQuery(expr, cctx->WITH(), ctx);
			}

			if (cctx->table_type_definition() && cctx->table_type_definition()->column_def_table_constraints())
			{
				for (auto cdtctx : cctx->table_type_definition()->column_def_table_constraints()->column_def_table_constraint())
				{
					if (cdtctx->table_constraint() && cdtctx->table_constraint()->UNIQUE())
						rewritten_query_fragment.emplace(std::make_pair(cdtctx->table_constraint()->UNIQUE()->getSymbol()->getStopIndex()+1 , std::make_pair("", " NULLS NOT DISTINCT")));

					if (cdtctx->column_definition() && !cdtctx->column_definition()->column_constraint().empty())
					{
						for (auto actx: cdtctx->column_definition()->column_constraint())
						{
							if (actx->UNIQUE())
								rewritten_query_fragment.emplace(std::make_pair(actx->UNIQUE()->getSymbol()->getStopIndex()+1 , std::make_pair("", " NULLS NOT DISTINCT")));
						}
					}

				}
			}
		}
		else if (ctx->create_or_alter_function()->func_body_returns_scalar()) /* CREATE FUNCTON ... RETURNS INT RETURN ... */
		{
			auto cctx = ctx->create_or_alter_function()->func_body_returns_scalar();
			if (cctx->WITH())
			{
				auto options = cctx->function_option();
				auto commas = cctx->COMMA();
				GetTokenFunc<TSqlParser::Function_optionContext*> getToken = getTokenFromFunctionOption;
				bool all_removed = removeTokenFromOptionList(expr, options, commas, ctx, getToken);
				if (all_removed)
					removeTokenStringFromQuery(expr, cctx->WITH(), ctx);
			}
		}
		else if (ctx->create_or_alter_function()->func_body_returns_table_clr())
		{
			auto cctx = ctx->create_or_alter_function()->func_body_returns_table_clr();
			if (cctx->WITH())
			{
				auto options = cctx->function_option();
				auto commas = cctx->COMMA();
				GetTokenFunc<TSqlParser::Function_optionContext*> getToken = getTokenFromFunctionOption;
				bool all_removed = removeTokenFromOptionList(expr, options, commas, ctx, getToken);
				if (all_removed)
					removeTokenStringFromQuery(expr, cctx->WITH(), ctx);
			}
		}
		else
			Assert(0);

		for (auto param : ctx->create_or_alter_function()->procedure_param())
			if (param->VARYING())
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "Cannot use the VARYING option in a CREATE FUNCTION statement.", getLineAndPos(param->VARYING()));
	}
	else if (ctx->create_or_alter_procedure())
	{
		auto cctx = ctx->create_or_alter_procedure();
		if (cctx->WITH())
		{
			size_t num_commas_in_procedure_param = cctx->COMMA().size();
			auto options = cctx->procedure_option();
			/* COMMA is shared between procedure-param and WITH-clause. calculate the number of COMMA so that it can be removed properly */
			num_commas_in_procedure_param -= (cctx->procedure_option().size() - 1);
			auto commas = cctx->COMMA();
			std::vector<antlr4::tree::TerminalNode *> commas_in_with_clause;
			commas_in_with_clause.insert(commas_in_with_clause.begin(), commas.begin() + num_commas_in_procedure_param, commas.end());
			GetTokenFunc<TSqlParser::Procedure_optionContext*> getToken = [](TSqlParser::Procedure_optionContext* o) {
				if (o->execute_as_clause())
					return o->execute_as_clause()->CALLER();
				return o->SCHEMABINDING();
			};
			bool all_removed = removeTokenFromOptionList(expr, options, commas_in_with_clause, ctx, getToken);
			if (all_removed)
				removeTokenStringFromQuery(expr, cctx->WITH(), ctx);
		}

		for (auto param : ctx->create_or_alter_procedure()->procedure_param())
			if (param->VARYING())
					removeTokenStringFromQuery(expr, param->VARYING(), ctx);
	}
	else if (ctx->create_or_alter_trigger() && ctx->create_or_alter_trigger()->create_or_alter_dml_trigger())
	{
		auto cctx = ctx->create_or_alter_trigger()->create_or_alter_dml_trigger();
		/* DML trigger can have two WITH. one for trigger options and the other for WITH APPEND */
		if (cctx->WITH().size() > 1 || (cctx->WITH().size() == 1 && !cctx->APPEND()))
		{
			size_t num_commas_in_dml_trigger_operation = cctx->COMMA().size();
			auto options = cctx->trigger_option();
			/* COMMA is shared between dml_trigger_operation and WITH-clause. calculate the number of COMMA so that it can be removed properly */
			num_commas_in_dml_trigger_operation -= (cctx->trigger_option().size() - 1);
			auto commas = cctx->COMMA();
			std::vector<antlr4::tree::TerminalNode *> commas_in_with_clause;
			commas_in_with_clause.insert(commas_in_with_clause.begin(), commas.begin() , commas.end() - num_commas_in_dml_trigger_operation);
			GetTokenFunc<TSqlParser::Trigger_optionContext*> getToken = [](TSqlParser::Trigger_optionContext* o) {
				if (o->execute_as_clause())
					return o->execute_as_clause()->CALLER();
				return o->SCHEMABINDING();
			};
			bool all_removed = removeTokenFromOptionList(expr, options, commas_in_with_clause, ctx, getToken);
			if (all_removed)
				removeTokenStringFromQuery(expr, cctx->WITH(0), ctx);
		}
	}
	else if (ctx->create_or_alter_trigger() && ctx->create_or_alter_trigger()->create_or_alter_ddl_trigger())
	{
		auto cctx = ctx->create_or_alter_trigger()->create_or_alter_ddl_trigger();
		if (cctx->WITH())
		{
			size_t num_commas_in_ddl_trigger_operaion = cctx->COMMA().size();
			auto options = cctx->trigger_option();
			/* COMMA is shared between ddl_trigger_operation and WITH-clause. calculate the number of COMMA so that it can be removed properly */
			num_commas_in_ddl_trigger_operaion -= (cctx->trigger_option().size() - 1);
			auto commas = cctx->COMMA();
			std::vector<antlr4::tree::TerminalNode *> commas_in_with_clause;
			commas_in_with_clause.insert(commas_in_with_clause.begin(), commas.begin() , commas.end() - num_commas_in_ddl_trigger_operaion);
			GetTokenFunc<TSqlParser::Trigger_optionContext*> getToken = [](TSqlParser::Trigger_optionContext* o) {
				if (o->execute_as_clause())
					return o->execute_as_clause()->CALLER();
				return o->SCHEMABINDING();
			};
			bool all_removed = removeTokenFromOptionList(expr, options, commas_in_with_clause, ctx, getToken);
			if (all_removed)
				removeTokenStringFromQuery(expr, cctx->WITH(), ctx);
		}
	}
	else if (ctx->create_or_alter_view())
	{
		auto cctx = ctx->create_or_alter_view();
		/* view can have two WITH. one for view attribute and the other for WITH CHECK OPTION */
		if (cctx->WITH().size() > 1 || (cctx->WITH().size() == 1 && !cctx->CHECK()))
		{
			auto options = cctx->view_attribute();
			auto commas = cctx->COMMA();
			GetTokenFunc<TSqlParser::View_attributeContext*> getToken = [](TSqlParser::View_attributeContext* o) { return o->SCHEMABINDING(); };
			bool all_removed = removeTokenFromOptionList(expr, options, commas, ctx, getToken);
			if (all_removed)
				removeTokenStringFromQuery(expr, cctx->WITH(0), ctx);
		}
	}

	/* for_replication */
	if (ctx->create_or_alter_procedure())
		if (ctx->create_or_alter_procedure()->for_replication())
			removeCtxStringFromQuery(expr, ctx->create_or_alter_procedure()->for_replication(), ctx);
	if (ctx->create_or_alter_trigger() && ctx->create_or_alter_trigger()->create_or_alter_dml_trigger())
		if (ctx->create_or_alter_trigger()->create_or_alter_dml_trigger()->for_replication())
			removeCtxStringFromQuery(expr, ctx->create_or_alter_trigger()->create_or_alter_dml_trigger()->for_replication(), ctx);

	/*
	 * The backend parser reads the CREATE text before a routine body is
	 * compiled and rejects AS [] with its own lexer error, so every clause is
	 * checked here first, in source order.
	 */
	validate_subtree_xmlnamespaces(ctx);

	/*
	 * A view's SELECT is parsed only by the backend grammar, which has no
	 * WITH XMLNAMESPACES, so the clause is taken out here and its bindings
	 * kept for this walk, as tsqlBuilder does for other statements.
	 */
	if (ctx->create_or_alter_view())
	{
		auto *vctx = ctx->create_or_alter_view();
		TSqlParser::With_expressionContext *vwctx =
			owned_xmlnamespaces_clause(vctx->select_statement_standalone());

		if (vwctx)
		{
			build_xmlnamespace_context(vwctx->xml_dec, xmlnamespace_ctx);
			strip_xmlnamespaces_clause(vwctx);
		}
	}

	// Run common mutator
	tsqlCommonMutator cm;
	antlr4::tree::ParseTreeWalker cmwalker;
	cmwalker.walk(&cm, ctx);
	add_rewritten_query_fragment_to_mutator(&mutator);

	// Run select statement mutator
	antlr4::tree::ParseTreeWalker walker;
	walker.walk(ssm, ctx);
	add_rewritten_query_fragment_to_mutator(&mutator);

	mutator.run();
	ssm->mutator = nullptr;
	clear_rewritten_query_fragment();
}

static Token *
get_start_token_of_batch_level_stmt_body(TSqlParser::Batch_level_statementContext *ctx)
{
	if (ctx->create_or_alter_function())
	{
		auto fctx = ctx->create_or_alter_function();
		if (fctx->func_body_returns_select())
			return fctx->func_body_returns_select()->func_body_return_select_body()->getStart();
		else if (fctx->func_body_returns_table() && !fctx->func_body_returns_table()->sql_clauses().empty())
			return fctx->func_body_returns_table()->sql_clauses()[0]->getStart();
		else if (fctx->func_body_returns_scalar() && !fctx->func_body_returns_scalar()->sql_clauses().empty())
			return fctx->func_body_returns_scalar()->sql_clauses()[0]->getStart();
	}
	else if (ctx->create_or_alter_procedure())
	{
		auto pctx = ctx->create_or_alter_procedure();
		if (!pctx->sql_clauses().empty())
			return pctx->sql_clauses()[0]->getStart();
	}
	else if (ctx->create_or_alter_trigger() && ctx->create_or_alter_trigger()->create_or_alter_dml_trigger())
	{
		auto tctx = ctx->create_or_alter_trigger()->create_or_alter_dml_trigger();
		if (!tctx->sql_clauses().empty())
			return tctx->sql_clauses()[0]->getStart();
	}
	else if (ctx->create_or_alter_trigger() && ctx->create_or_alter_trigger()->create_or_alter_ddl_trigger())
	{
		auto tctx = ctx->create_or_alter_trigger()->create_or_alter_ddl_trigger();
		if (!tctx->sql_clauses().empty())
			return tctx->sql_clauses()[0]->getStart();
	}
	else if (ctx->create_or_alter_view())
	{
		auto vctx = ctx->create_or_alter_view();
		return vctx->select_statement_standalone()->getStart();
	}

	return nullptr;
}

char*
storeOriginalQueryForBatchLevelStatement(TSqlParser::Batch_level_statementContext *ctx, const char *originalQuery)
{
	int startIndex = -1;
	int endIndex = -1;
	int alterIndex = -1;
	std::string originalQueryCopy = originalQuery;

	if ((ctx->create_or_alter_procedure() && ctx->create_or_alter_procedure()->ALTER()))
	{
		startIndex = ctx->create_or_alter_procedure()->ALTER()->getSymbol()->getStartIndex();
		endIndex = startIndex + 5;
		originalQueryCopy.replace(startIndex, endIndex - startIndex, "CREATE");
		return pstrdup(originalQueryCopy.c_str());
	}
	else if (ctx->create_or_alter_function() && ctx->create_or_alter_function()->ALTER())
	{
		startIndex = ctx->create_or_alter_function()->ALTER()->getSymbol()->getStartIndex();
		endIndex = startIndex + 5;
		originalQueryCopy.replace(startIndex, endIndex - startIndex, "CREATE");
		return pstrdup(originalQueryCopy.c_str());
	}
	/* Replace ALTER VIEW definitions with CREATE VIEW */
	else if (ctx->create_or_alter_view() && ctx->create_or_alter_view()->ALTER())
	{
		startIndex = ctx->create_or_alter_view()->ALTER()->getSymbol()->getStartIndex();
		endIndex = startIndex + 5;
		/* if the statement is "ALTER VIEW" */
		if (!ctx->create_or_alter_view()->CREATE())
		{
			originalQueryCopy.replace(startIndex, endIndex - startIndex, "CREATE");
		}
		/* if the statement is "CREATE OR ALTER VIEW" */
		else
		{
			startIndex = ctx->create_or_alter_view()->CREATE()->getSymbol()->getStartIndex();
			alterIndex = ctx->create_or_alter_view()->ALTER()->getSymbol()->getStartIndex();
			endIndex = alterIndex + 5;
			originalQueryCopy.replace(startIndex, endIndex - startIndex, "CREATE");
		}
		return pstrdup(originalQueryCopy.c_str());
	}
	else
		return pstrdup(originalQueryCopy.c_str());
}

void
handleBatchLevelStatement(TSqlParser::Batch_level_statementContext *ctx, tsqlSelectStatementMutator *ssm, const char *originalQuery)
{
	// batch-level statment can be inputted in SQL batch only (by inline_handler) or has empty body. getLineNo() will not be affected by uninitialized pltsql_curr_compile_body_lineno.
	Assert(pltsql_curr_compile->fn_oid == InvalidOid || ctx->SEMI());

	PLtsql_stmt_block *result = makeNode(PLtsql_stmt_block);
	result->cmd_type = PLTSQL_STMT_BLOCK;
	result->lineno = getLineNo(ctx);
	result->label = NULL;
	result->body = NIL;
	result->n_initvars = 0;
	result->initvarnos = nullptr;
	result->exceptions = nullptr;

	PLtsql_stmt_init *init = (PLtsql_stmt_init *) makeNode(PLtsql_stmt_init);
	init->cmd_type = PLTSQL_STMT_INIT;
	init->lineno = getLineNo(ctx);
	init->label = NULL;
	init->inits = rootInitializers;

	result->body = list_make1(init);
	// create PLtsql_stmt_execsql to wrap all query string
	PLtsql_stmt_execsql *execsql = (PLtsql_stmt_execsql *) makeSQL(ctx);
	execsql->original_query = storeOriginalQueryForBatchLevelStatement(ctx, originalQuery);

	rewriteBatchLevelStatement(ctx, ssm, execsql->sqlstmt);
	result->body = lappend(result->body, execsql);

	// check if it is a CREATE VIEW statement
	if (ctx->create_or_alter_view())
	{
		execsql->is_create_view = true;
		// Check if the view has SCHEMABINDING
		if (ctx->create_or_alter_view()->WITH().size() > 0)
		{
			auto options = ctx->create_or_alter_view()->view_attribute();
			for (auto option : options)
			{
				if (option->SCHEMABINDING())
				{
					execsql->is_schemabinding = true;
					break;
				}
			}
		}
		if (ctx->create_or_alter_view()->simple_name() && ctx->create_or_alter_view()->simple_name()->schema)
		{
			std::string schema_name = stripQuoteFromId(ctx->create_or_alter_view()->simple_name()->schema);
			if (!schema_name.empty())
				execsql->schema_name = pstrdup(downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true));
		}
	}

	Token* start_body_token = get_start_token_of_batch_level_stmt_body(ctx);

	pltsql_curr_compile_body_position = (start_body_token ? start_body_token->getStartIndex() : 0);
	pltsql_curr_compile_body_lineno = (start_body_token ? start_body_token->getLine() : 0);
	pltsql_parse_result = result;
}

bool
handleITVFBody(TSqlParser::Func_body_return_select_bodyContext *ctx)
{
	PLtsql_stmt_block *result = makeNode(PLtsql_stmt_block);
	result->cmd_type = PLTSQL_STMT_BLOCK;
	result->lineno = getLineNo(ctx);
	result->label = NULL;
	result->body = NIL;
	result->n_initvars = 0;
	result->initvarnos = nullptr;
	result->exceptions = nullptr;
	result->body = list_make1(makeReturnQueryStmt(ctx->select_statement_standalone(), true/*itvf*/));

	pltsql_parse_result = result;

	return true;
}

////////////////////////////////////////////////////////////////////////////////
// Diagrammer for PLtsql_stmt-based parse tree
////////////////////////////////////////////////////////////////////////////////

class tsqlGrapher
{
public:
	tsqlGrapher(const char *fileName)
		: out{fileName},
		  nodeID{1},
		  separator{""}
	{
	}

	int graphBlock(PLtsql_stmt_block *stmt, int parent, const char *parentField);
	int graphWhile(PLtsql_stmt_while *stmt, int parent, const char *parentField);
	int graphIf(PLtsql_stmt_if *stmt, int parent, const char *parentField);
	int graphGoto(PLtsql_stmt_goto *stmt, int parent, const char *parentField);
	int graphStmt(PLtsql_stmt *stmt, int parent, const char *parentField);
	int graphOther(PLtsql_stmt *stmt, int parent, const char *parentField);
	int graphPrint(PLtsql_stmt_print *stmt, int parent, const char *parentField);
	void graphLink(int from, int to, const char *fromField, const char *toField, int linkNo = -1);
	void graphStmtBeg(void *stmtPtr, int nodeID, const char *verb);
	void graphStmtEnd(int from, int to, const char *fromField, const char *toField);
	void graphAddField(const char *field, const std::string &payload);

	std::string quote(const std::string &src, const char *justify = "\\n");

	std::ofstream	out;


private:

	int				nodeID;
	const char *	separator;

};

extern "C"
{
	/* True while SET PARSEONLY is ON: every parse returns an empty block */
	bool pltsql_parseonly_enabled(void)
	{
		return pltsql_parseonly;
	}

	void toDotTSql(PLtsql_stmt *tree, const char *source, const char *fileName)
	{
		if (!pltsql_dump_antlr_query_graph)
			return;

		tsqlGrapher grapher(fileName);

		grapher.out << "digraph parsetree {" << std::endl;
		grapher.out << "   node [shape=record, fontname=\"Courier New\"];" << std::endl;
		grapher.out << "   graph [ " << std::endl;
		grapher.out << "     fontname = \"Courier New\"" << std::endl;
		grapher.out << "     label = \"" << grapher.quote(source, "\\l") << "\"" << std::endl;
		grapher.out << "   ];" << std::endl;

		grapher.graphStmt(tree, 0, nullptr);

		grapher.out << "}" << std::endl;
	}
}

void
tsqlGrapher::graphStmtBeg(void *stmtPtr, int nodeID, const char *verb)
{
	PLtsql_stmt *stmt = (PLtsql_stmt *) stmtPtr;

	out << "  node_" << nodeID << " ";
	out << "  [label = \"<f0> " << nodeID << "| <f1> " << (verb ? verb : pltsql_stmt_typename(stmt)) << "|{";

	// out << " [label = \"<next>|line:" << stmt->lineno << " " << "|" << (verb ? verb : pltsql_stmt_typename(stmt)) << "|{";

	separator = "";
}

int
tsqlGrapher::graphStmt(PLtsql_stmt *stmt, int parent, const char *parentField)
{

	if (stmt == 0)
		return 0;

	switch (stmt->cmd_type)
	{
		case PLTSQL_STMT_IF:
			return graphIf((PLtsql_stmt_if *) stmt, parent, parentField);

		case PLTSQL_STMT_BLOCK:
			return graphBlock((PLtsql_stmt_block *) stmt, parent, parentField);

		case PLTSQL_STMT_WHILE:
			return graphWhile((PLtsql_stmt_while *) stmt, parent, parentField);

		case PLTSQL_STMT_GOTO:
			return graphGoto((PLtsql_stmt_goto *) stmt, parent, parentField);

		case PLTSQL_STMT_PRINT:
			return graphPrint((PLtsql_stmt_print *) stmt, parent, parentField);

		default:
			return graphOther(stmt, parent, parentField);
	}
}

int
tsqlGrapher::graphWhile(PLtsql_stmt_while *stmt, int parent, const char *parentField)
{
	int myNodeID = ++nodeID;

	std::string cond{quote(stmt->cond->query)};

	this->graphStmtBeg(stmt, myNodeID, nullptr);
	this->graphAddField("cond", cond);
	this->graphAddField("body", "body");
	this->graphStmtEnd(parent, myNodeID, parentField, nullptr);

	ListCell *s;

	foreach(s, stmt->body)
	{
		nodeID = graphStmt((PLtsql_stmt *) lfirst(s), nodeID, nullptr);
	}

	return myNodeID;
}

int tsqlGrapher::graphGoto(PLtsql_stmt_goto *stmt, int parent, const char *parentField)
{
	int myNodeID = ++nodeID;

	this->graphStmtBeg(stmt, myNodeID, nullptr);
	this->graphAddField("targetLabel", std::string(stmt->target_label));
	this->graphStmtEnd(parent, myNodeID, parentField, nullptr);

	return myNodeID;
}

int tsqlGrapher::graphPrint(PLtsql_stmt_print *stmt, int parent, const char *parentField)
{
	int myNodeID = ++nodeID;
	PLtsql_expr *expr = (PLtsql_expr *) linitial(stmt->exprs);
	std::string predicate{quote(expr->query)};

	graphStmtBeg(stmt, myNodeID, nullptr);
	graphAddField("expr", std::string(quote(expr->query)));
	graphStmtEnd(parent, myNodeID, parentField, nullptr);

	return myNodeID;
}

int
tsqlGrapher::graphIf(PLtsql_stmt_if *stmt, int parent, const char *parentField)
{
	int myNodeID = ++nodeID;

	std::string predicate{quote(stmt->cond->query)};

	this->graphStmtBeg(stmt, myNodeID, nullptr);
	this->graphAddField("predicate", predicate);
	this->graphAddField("then_body", "true");
	this->graphAddField("else_body", "false");
	this->graphStmtEnd(parent, myNodeID, parentField, nullptr);

	graphStmt((PLtsql_stmt *) stmt->then_body, myNodeID, "then_body");
	graphStmt((PLtsql_stmt *) stmt->else_body, myNodeID, "else_body");

	return myNodeID;
}

int
tsqlGrapher::graphOther(PLtsql_stmt *stmt, int parent, const char *parentField)
{
	int myNodeID = ++nodeID;

	graphStmtBeg(stmt, myNodeID, nullptr);
	graphStmtEnd(parent, myNodeID, parentField, nullptr);

	return myNodeID;
}

void
tsqlGrapher::graphStmtEnd(int from, int to, const char *fromField, const char *toField)
{
	out << "}\"];" << std::endl;

	graphLink(from, to, fromField, toField);
}

void
tsqlGrapher::graphAddField(const char *field, const std::string &payload)
{
	out << separator;

	if (field)
		out << "<" << field << ">";
							   
	out << payload;

    separator = "|";
}

int
tsqlGrapher::graphBlock(PLtsql_stmt_block *stmt, int parent, const char *parentField)
{
	int myNodeID = ++nodeID;

	if (stmt->exceptions)
	{
		this->graphStmtBeg(stmt, myNodeID, "try/catch");
		this->graphAddField("body", "try");
		this->graphAddField("handler", "catch");
		this->graphStmtEnd(parent, myNodeID, parentField, nullptr);
	}
	else
	{
		this->graphStmtBeg(stmt, myNodeID, "block");
		this->graphAddField("body", "body");
		this->graphStmtEnd(parent, myNodeID, parentField, nullptr);
	}

	//int			 node	= myNodeID;
	const char	*fieldName = "body";

	ListCell	*s;

	foreach(s, stmt->body)
	{
		//node = graphStmt((PLtsql_stmt *) lfirst(s), myNodeID, fieldName);
		graphStmt((PLtsql_stmt *) lfirst(s), myNodeID, fieldName);
	}

#if 0
	foreach(s, stmt->exceptions->action)
	{
		node = graphStmt((PLtsql_stmt *) lfirst(s), nodeID, fieldName);
		fieldName = ":next";
	}
#endif
	return myNodeID;
}

void
tsqlGrapher::graphLink(int from, int to, const char *fromField, const char *toField, int linkNo)
{
	if (from == 0 || to == 0)
		return;

	out << "    node_" << from;
	if (fromField)
		out << ":" << fromField;

	out << " -> ";

	out << "node_" << to;
	if(toField)
		out << ":" << toField;

	if (linkNo != -1)
		out << " [label=" << linkNo << "]";

	out << ";" << std::endl;
}

std::string
tsqlGrapher::quote(const std::string &src, const char *justify)
{
	std::string dst;

	for (auto i : src)
	{
		switch (i)
		{
			case '<':
			case '>':
			case '\"':
			case '\\':
			case '|':
			case '\'':
				dst += '\\';
				dst += i;
				break;

			case '\n':
				dst += justify;
				break;

			default:
				dst += i;
				break;
		}
	}

	return dst;
}

////////////////////////////////////////////////////////////////////////////////
// Diagrammer for ANTLR-generated parse tree
////////////////////////////////////////////////////////////////////////////////

class grapher
{

public:
	grapher(const char *fileName, const std::vector<std::string> &ruleNames)
		: out(fileName),
		  nodeID(1),
		  ruleNames(ruleNames)
	{
	}

	std::ofstream					 out;
	int								 nodeID;
	const std::vector<std::string>	&ruleNames;

	void toDotAddNode(ParseTree *t, int parentNodeId);

	std::string quote(const std::string &src);

private:

};

void
grapher::toDotAddNode(ParseTree *t, int parentNodeId)
{
	int myNodeID = this->nodeID++;

    std::string nodeDesc = this->quote(antlrcpp::escapeWhitespace(Trees::getNodeText(t, this->ruleNames), false));
	PLtsql_stmt *fragment = getPLtsql_fragment(t);
	std::string fragmentDesc;

	if (fragment == nullptr)
		fragmentDesc = "";
	else
		fragmentDesc = std::string("| <f3> ") + pltsql_stmt_typename(fragment);

	out << "  node_" << myNodeID << " ";
	out << "  [label = \"" << "{<f0> " << myNodeID << "| <f1> " << nodeDesc << "| <f2> " << (void *) t << fragmentDesc << "} \"];" << std::endl;

    if (parentNodeId)
		out << "node_" << parentNodeId << " -> node_" << myNodeID << ";" << std::endl;
							  
	for (size_t c = 0; c < t->children.size(); c++)
		toDotAddNode(t->children[c], myNodeID);

}

std::string
grapher::quote(const std::string &src)
{
	std::string dst;

	for (auto i : src)
	{
		switch (i)
		{
			case '<':
			case '>':
			case '\"':
			case '\\':
			case '|':
			case '\'':
				dst += '\\';
				dst += i;
				break;

			case '\n':
				dst += "\\n";
				break;

			default:
				dst += i;
				break;
		}
	}

	return dst;
}

static void
toDotRecursive(ParseTree *t, const std::vector<std::string> &ruleNames, const std::string &sourceText)
{
	grapher ctx("/tmp/antlr.dot", ruleNames);

	ctx.out << "digraph parsetree {" << std::endl;
	ctx.out << "   node [shape=record, fontname=\"Courier New\"];" << std::endl;
	ctx.out << "   graph [ " << std::endl;
	ctx.out << "     fontname = \"Courier New\"" << std::endl;
	ctx.out << "     label = \"" << ctx.quote(sourceText) << "\"" << std::endl;
	ctx.out << "   ];" << std::endl;

	ctx.toDotAddNode(t, 0);

	ctx.out << "}" << std::endl;
}

////////////////////////////////////////////////////////////////////////////////
// Node construction code
////////////////////////////////////////////////////////////////////////////////

PLtsql_stmt *
makeExecSql(ParserRuleContext *ctx)
{
	PLtsql_stmt_execsql *stmt = makeNode(PLtsql_stmt_execsql);

	stmt->cmd_type = PLTSQL_STMT_EXECSQL;
	stmt->lineno = getLineNo(ctx);
	stmt->sqlstmt = makeTsqlExpr(ctx, false);
	stmt->into = false;
	stmt->strict = false;
	stmt->target = NULL;
	stmt->need_to_push_result = false;
	stmt->is_tsql_select_assign_stmt = false;
	stmt->xml_namespace_decls = NULL;

	return (PLtsql_stmt *) stmt;
}

PLtsql_expr *
makeTsqlExpr(const std::string &fragment, bool addSelect)
{
    PLtsql_expr *result = makeNode(PLtsql_expr);

	if (addSelect)
		result->query = pstrdup((fragment_SELECT_prefix + delimitIfAtAtUserVarName(fragment)).c_str());
	else
		result->query = pstrdup(delimitIfAtAtUserVarName(fragment).c_str());

	result->plan     = NULL;
	result->paramnos = NULL;
	result->rwparam  = -1;
	result->ns	     = pltsql_ns_top();

	return result;
}

PLtsql_expr *
makeTsqlExpr(ParserRuleContext *ctx, bool addSelect)
{
	return makeTsqlExpr(::getFullText(ctx), addSelect);
}

// Helper function to remove/replace token from the query string in PLtsql_expr.
// Please make sure to pass correct baseCtx which generates PLtsql_expr
// because we'll figure out internal indices to be replaced based on relative indices
// Also, we support in-place replacement only. 'repl' string should not be longer than original one
void replaceTokenStringFromQuery(PLtsql_expr* expr, Token* startToken, Token* endToken, const char *repl, ParserRuleContext *baseCtx)
{
	size_t startIdx = startToken->getStartIndex();
	if (startIdx == INVALID_INDEX)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "can't generate an internal query", getLineAndPos(baseCtx));

	size_t endIdx = endToken->getStopIndex();
	if (endIdx == INVALID_INDEX)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "can't generate an internal query", getLineAndPos(baseCtx));

	size_t baseIdx = baseCtx->getStart()->getStartIndex();
	if (baseIdx == INVALID_INDEX)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "can't generate an internal query", getLineAndPos(baseCtx));

	// repl string is too long. we cannot replace with it in place.
	if (repl && strlen(repl) > endIdx - startIdx + 1)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "can't generate an internal query", getLineAndPos(baseCtx));

	Assert(expr->query);

	/* store and rewrite instead of in-place rewrite */
	rewritten_query_fragment.emplace(std::make_pair(startIdx, std::make_pair(startToken->getInputStream()->getText(misc::Interval(startIdx, endIdx)), repl ? std::string(repl) : std::string(endIdx - startIdx + 1, ' '))));
}

void replaceTokenStringFromQuery(PLtsql_expr* expr, TerminalNode* tokenNode, const char * repl, ParserRuleContext *baseCtx)
{
	replaceTokenStringFromQuery(expr, tokenNode->getSymbol(), tokenNode->getSymbol(), repl, baseCtx);
}

void replaceCtxStringFromQuery(PLtsql_expr* expr, ParserRuleContext *ctx, const char *repl, ParserRuleContext *baseCtx)
{
	replaceTokenStringFromQuery(expr, ctx->getStart(), ctx->getStop(), repl, baseCtx);
}

void removeTokenStringFromQuery(PLtsql_expr* expr, TerminalNode* tokenNode, ParserRuleContext *baseCtx)
{
	replaceTokenStringFromQuery(expr, tokenNode->getSymbol(), tokenNode->getSymbol(), NULL, baseCtx);
}

void removeCtxStringFromQuery(PLtsql_expr* expr, ParserRuleContext *ctx, ParserRuleContext *baseCtx)
{
	replaceTokenStringFromQuery(expr, ctx->getStart(), ctx->getStop(), NULL, baseCtx);
}

void extractQueryHintsFromOptionClause(TSqlParser::Option_clauseContext *octx)
{
	if (!enable_hint_mapping)
		return; // do nothing

	for (auto option: octx->option())
	{
		if (option->TABLE())
		{
			std::string table_name = ::getFullText(option->table_name()->table);
			if (!table_name.empty())
			{
				for (auto table_hint: option->table_hint())
				{
					extractTableHint(table_hint, table_name);
				}
			}
		}
		else if (option->JOIN())
			extractJoinHintFromOption(option);
		else if (option->FORCE() && option->ORDER())
			query_hints.push_back("Set(join_collapse_limit 1)");
		else if (option->MAXDOP() && option->DECIMAL())
		{
			std::string value = ::getFullText(option->DECIMAL());
			if (!value.empty())
			{
				/* 
				 * The MAXDOP hint should be handled specially the hint value is 0
				 * This is because in T-SQL, setting MAXDOP to 0 allows SQL Server to use all the available processors up to 64 processors
 				 * However, if we set the GUC max_parallel_workers_per_gather to 0, it disables parallelism in P-SQL
 				 * Thus, we need to set the GUC value to 64 instead.
 				 */
				if (stoi(value) == 0)
					value = "64";
				query_hints.push_back("Set(max_parallel_workers_per_gather " + value + ")");
			}
		}
	}

	if (isJoinHintInOptionClause)
	{
		if (!join_hints_info[LOOP_QUERY_HINT])
			query_hints.push_back("Set(enable_nestloop off)");
		if (!join_hints_info[HASH_QUERY_HINT])
			query_hints.push_back("Set(enable_hashjoin off)");
		if (!join_hints_info[MERGE_QUERY_HINT])
			query_hints.push_back("Set(enable_mergejoin off)");
	}
}

void extractTableHints(TSqlParser::With_table_hintsContext *tctx, std::string table_name)
{
	if (enable_hint_mapping && !table_name.empty())
	{
		for (auto table_hint: tctx->table_hint())
			extractTableHint(table_hint, table_name);
	}
}

std::string extractSchemaName(TSqlParser::Ddl_objectContext *dctx, TSqlParser::Table_source_itemContext *tctx)
{
	std::string schema_name = "";
	if (dctx == nullptr)
	{
		if (tctx && tctx->full_object_name() && tctx->full_object_name()->schema)
			schema_name = stripQuoteFromId(tctx->full_object_name()->schema);
	}
	else
	{
		if (dctx->full_object_name() && dctx->full_object_name()->schema)
			schema_name = stripQuoteFromId(dctx->full_object_name()->schema);
	}
	return schema_name;
}

std::string extractTableName(TSqlParser::Ddl_objectContext *dctx, TSqlParser::Table_source_itemContext *tctx)
{
	std::string table_name;
	if (dctx == nullptr && tctx != nullptr)
	{
		if (tctx->full_object_name())
			table_name = stripQuoteFromId(tctx->full_object_name()->object_name);
		else if (tctx->local_id())
			table_name = ::getFullText(tctx->local_id());
	}
	else if(dctx != nullptr)
	{
		if (dctx->full_object_name())
			table_name = stripQuoteFromId(dctx->full_object_name()->object_name);
		else if (dctx->local_id())
			table_name = ::getFullText(dctx->local_id());
	}
	return table_name;
}

void extractTableHint(TSqlParser::Table_hintContext *table_hint, std::string table_name)
{
	if (table_hint->INDEX())
	{
		std::string index_values = extractIndexValues(table_hint->index_value(), table_name);
		if (!index_values.empty())
			query_hints.push_back("IndexScan(" + table_name + " " + index_values + ")");
	}
}

void extractJoinHint(TSqlParser::Join_hintContext *join_hint, std::string table_names)
{
	if (join_hint->LOOP())
	{
		join_hints_info[LOOP_JOIN_HINT] = true;
		query_hints.push_back("NestLoop(" + table_names + ")");
	}
	else if (join_hint->HASH())
	{
		join_hints_info[HASH_JOIN_HINT] = true;
		query_hints.push_back("HashJoin(" + table_names + ")");
	}
	else if (join_hint->MERGE())
	{
		join_hints_info[MERGE_JOIN_HINT] = true;
		query_hints.push_back("MergeJoin(" + table_names + ")");
	}
}

void extractJoinHintFromOption(TSqlParser::OptionContext *option) {
	isJoinHintInOptionClause = true;
	if (option->LOOP())
		join_hints_info[LOOP_QUERY_HINT] = true;
	else if (option->HASH())
		join_hints_info[HASH_QUERY_HINT] = true;
	else if (option->MERGE())
		join_hints_info[MERGE_QUERY_HINT] = true;
}

std::string extractIndexValues(std::vector<TSqlParser::Index_valueContext *> index_valuesCtx, std::string table_name)
{
	if (alias_to_table_mapping.find(table_name) != alias_to_table_mapping.end())
		table_name = alias_to_table_mapping[table_name];

	//lowercase table names and later index names since they are lowercase in pg when hashed
	transform(table_name.begin(), table_name.end(), table_name.begin(), ::tolower);

	std::string index_values;
	for (auto ictx: index_valuesCtx)
	{
		if (ictx->id())
		{
			if (index_values.size())
				index_values += " ";
			std::string indexName = ::getFullText(ictx->id());

			transform(indexName.begin(), indexName.end(), indexName.begin(), ::tolower);
			char * index_value = construct_unique_index_name(const_cast <char *>(indexName.c_str()), const_cast <char *>(table_name.c_str()));
			index_values += std::string(index_value);
		}
	}
	return index_values;
}


#if 0
static void *
makeBatch(TSqlParser::Block_statementContext *ctx, tsqlBuilder &tsql)
{
	breakHere();

	PLtsql_stmt_block *result = makeNode(PLtsql_stmt_block);

	result->cmd_type = PLTSQL_STMT_BLOCK;
	result->lineno = getLineNo(ctx);
	result->label = NULL;
	result->body = NIL;

	PLtsql_stmt_init *init = (PLtsql_stmt_init *) makeNode(PLtsql_stmt_init);

	init->cmd_type = PLTSQL_STMT_INIT;
	init->lineno = getLineNo(ctx);
	init->label = NULL;
	init->inits = rootInitializers;

	result->body = list_make1(init);

	for (auto clause : ctx->sql_clauses())
	{
		void *ptr = (void *) getPLtsql_fragment(clause->cfl_statement());

		result->body = lappend(result->body, ptr);
	}

	result->n_initvars = 0;
	result->initvarnos = nullptr;
	result->exceptions = nullptr;

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) result);

	return result;
}
#endif

static void *
makeBatch(TSqlParser::Tsql_fileContext *ctx, tsqlBuilder &builder)
{
	breakHere();

	PLtsql_stmt_block *result = makeNode(PLtsql_stmt_block);

	result->cmd_type = PLTSQL_STMT_BLOCK;
	result->lineno = getLineNo(ctx);
	result->label = NULL;
	result->body = NIL;

    PLtsql_stmt_init *init = (PLtsql_stmt_init *) makeNode(PLtsql_stmt_init);

	init->cmd_type = PLTSQL_STMT_INIT;
	init->lineno = getLineNo(ctx);
	init->label = NULL;
	init->inits = rootInitializers;

	result->body = list_make1(init);

	List *code = builder.getCode(ctx);
	ListCell *s;

	foreach(s, code)
	{
		result->body = lappend(result->body, lfirst(s));
	}
#if 0
	for (auto x : ctx->children)
	{
		void *ptr = (void *) x;
		PLtsql_stmt *stmt = getPLtsql_fragment(x);

		ptr = nullptr;
	}

	for (auto clause : ctx->sql_clauses())
	{
		PLtsql_stmt *ptr = getPLtsql_fragment(clause->cfl_statement());

		if (ptr)
			result->body = lappend(result->body, (void *) ptr);
	}
#endif

	result->n_initvars = 0;
	result->initvarnos = nullptr;
	result->exceptions = nullptr;

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) result);

	return result;
}

void *
makeBlockStmt(ParserRuleContext *ctx, tsqlBuilder &builder)
{
	PLtsql_stmt_block *result = makeNode(PLtsql_stmt_block);

	result->cmd_type = PLTSQL_STMT_BLOCK;
	result->lineno = getLineNo(ctx);
	result->label = NULL;
	result->body = NIL;
	result->n_initvars = 0;
	result->initvarnos = nullptr;
	result->exceptions = nullptr;

	return result;
}

PLtsql_stmt_block *
makeEmptyBlockStmt(int lineno)
{
	PLtsql_stmt_block *result = makeNode(PLtsql_stmt_block);

	result->cmd_type = PLTSQL_STMT_BLOCK;
	result->lineno = lineno;
	result->label = NULL;
	result->body = NIL;
	result->n_initvars = 0;
	result->initvarnos = nullptr;
	result->exceptions = nullptr;

	return result;
}

PLtsql_stmt *
makeBreakStmt(TSqlParser::Break_statementContext *ctx)
{
	PLtsql_stmt_exit	*result;

	result = makeNode(PLtsql_stmt_exit);

	result->cmd_type = PLTSQL_STMT_EXIT;
	result->is_exit  = true;
	result->lineno = getLineNo(ctx);
	result->label	 = NULL;
	result->cond	 = NULL;

	return (PLtsql_stmt *) result;
}

void *
makeContinueStmt(TSqlParser::Continue_statementContext *ctx)
{
	PLtsql_stmt_exit	*result;

	result = makeNode(PLtsql_stmt_exit);

	result->cmd_type = PLTSQL_STMT_EXIT;
	result->is_exit  = false;
	result->lineno = getLineNo(ctx);
	result->label	 = NULL;
	result->cond	 = NULL;

	return (PLtsql_stmt *) result;

}

PLtsql_stmt *
makeGotoStmt(TSqlParser::Goto_statementContext *ctx)
{
	// The grammar uses a single rule (goto_statement) to parse a
	// GOTO statement and to parse a label.
	//
	// If we have a GOTO statement, ctx->GOTO() will return non-null
	// If we are parsing a label, ctx->GOTO() will return null
	//
	// In either case, ctx->id() will return the name of the label

	if (ctx->GOTO() == nullptr)
	{
		// This is a statement label
		PLtsql_stmt_label *result = makeNode(PLtsql_stmt_label);

		result->cmd_type = PLTSQL_STMT_LABEL;
		result->lineno = getLineNo(ctx);
		std::string label_str = ::getFullText(ctx->id());
		result->label = pstrdup(downcase_truncate_identifier(label_str.c_str(), label_str.length(), true));

		return (PLtsql_stmt *) result;
	}
	else
	{
		// This is a GOTO statement
		PLtsql_stmt_goto *result = makeNode(PLtsql_stmt_goto);

		result->cmd_type = PLTSQL_STMT_GOTO;
		result->lineno = getLineNo(ctx);
		result->cond = NULL;
		result->target_pc = -1;
		std::string label_str = ::getFullText(ctx->id());
		result->target_label = pstrdup(downcase_truncate_identifier(label_str.c_str(), label_str.length(), true));

		return (PLtsql_stmt *) result;
	}
}

void *
makeIfStmt(TSqlParser::If_statementContext *ctx)
{
	// IF search_condition sql_clauses (ELSE sql_clauses)? ';'?

	PLtsql_stmt_if	*result = makeNode(PLtsql_stmt_if);

	result->cmd_type = PLTSQL_STMT_IF;
	result->lineno = getLineNo(ctx);

	/*
	 * Note that 
	 * 1/ We fill in result->cond during exitIf_statement so that search_condition would have
	 *    been rewritten at that point. 
	 * 2/ We record the then_body and the else_body in exitIf_statement().
	 */

	return result;
}

void *
makeReturnStmt(TSqlParser::Return_statementContext *ctx)
{
	PLtsql_stmt_return *result = makeNode(PLtsql_stmt_return);

	result->cmd_type = PLTSQL_STMT_RETURN;
	result->lineno = getLineNo(ctx);
	result->retvarno = -1;
	if (ctx->expression())
	{
		if (pltsql_curr_compile && pltsql_curr_compile->fn_prokind == PROKIND_PROCEDURE)
		{
			// create "CAST(%s AS INT)" expression to force int used for return-datatype. PG Optimizer can remove casting if unnecessary.
			std::string expr = std::string("CAST( ") + ::getFullText(ctx->expression()) + " AS INT)";
			result->expr = makeTsqlExpr(expr, true);
		}
		else 
		{
			result->expr = makeTsqlExpr(ctx->expression(), true);
			recordSelectFragmentOffsets(ctx->parent, ctx->expression());
		}
	}
	else
		result->expr = NULL;

	if (pltsql_curr_compile->fn_prokind == PROKIND_PROCEDURE)
	{
		/*
		 * If we have any OUT parameters, remember which variable
		 * will hold the output tuple.
		 */
		if (pltsql_curr_compile->out_param_varno >= 0)
			result->retvarno = pltsql_curr_compile->out_param_varno;
	}

	return result;
}

void *
makeReturnQueryStmt(TSqlParser::Select_statement_standaloneContext *ctx, bool itvf)
{
	PLtsql_stmt_return_query *result = (PLtsql_stmt_return_query *) makeNode(PLtsql_stmt_return_query);

	result->cmd_type = PLTSQL_STMT_RETURN_QUERY;
	result->lineno =getLineNo(ctx);

	auto *expr = makeTsqlExpr(ctx, false);
	PLtsql_expr_query_mutator mutator(expr, ctx);
	add_rewritten_query_fragment_to_mutator(&mutator);
	mutator.run();
	result->query = expr;
	if (itvf)
	{
		auto *itvf_expr = makeTsqlExpr(ctx, false);
		PLtsql_expr_query_mutator itvf_mutator(itvf_expr, ctx);

		/*
		 * For inline table-valued function, we need to save another version of the query
		 * statement that we can call SPI_prepare to generate a plan, in order to figure
		 * out the column definition list. So, we replace all variable references by
		 * "CAST(NULL AS <type>)" in order to get the correct columnn list from
		 * planning.
		 */
		size_t base_index = ctx->getStart()->getStartIndex();
		if (base_index == INVALID_INDEX)
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "can't generate an internal query", getLineAndPos(ctx));

		/* we must add previous rewrite at first. */
		add_rewritten_query_fragment_to_mutator(&itvf_mutator);

		std::u32string query = utf8_to_utf32(itvf_expr->query);

		/* 
		 * Add the positions of @@var / @var# names to make the logic below work
		 * for getting the column list.
		 */
		for (const auto &entryA : local_id_positions_atatuservar)
		{
			std::string varName = delimitIfAtAtUserVarName(entryA.second);
			local_id_positions.emplace(std::make_pair(entryA.first, varName));
		}

		for (const auto &entry : local_id_positions)
		{
			const std::string& local_id = entry.second;
			std::string local_id_lookup = local_id;
			if (isDelimitedAtAtUserVarName(local_id)) local_id_lookup = local_id.substr(1,local_id.length()-2);
			const std::u32string& local_id_u32 = utf8_to_utf32(local_id.c_str());
			size_t offset = entry.first - base_index;
			if (query.substr(offset, local_id_u32.length()) == local_id_u32) // local_id maybe already deleted in some cases such as select-assignment. check here if it still exists)
			{
				int dno;
				/* namespace entries are stored downcased and truncated, long names must be looked up the same way */
				const char *ns_name = downcase_truncate_identifier(local_id_lookup.c_str(), local_id_lookup.length(), false);
				PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, ns_name, nullptr, nullptr, nullptr);
				if (nse)
					dno = nse->itemno;
				else
					throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("\"%s\" is not a known variable", local_id_lookup.c_str()), getLineAndPos(ctx));

				PLtsql_var *var = (PLtsql_var *) pltsql_Datums[dno];
				std::string repl_text = std::string("CAST(NULL AS ") + std::string(var->datatype->typname) + std::string(")");
				itvf_mutator.add(entry.first, entry.second, repl_text);
			}
		}
		itvf_mutator.run();
		result->query->itvf_query = itvf_expr->query;

		/*
		 * The body of an inline table-valued function runs as this RETURN
		 * QUERY rather than as a PLtsql_stmt_execsql, so its WITH
		 * XMLNAMESPACES declarations for FOR XML are kept here, where the
		 * backend grammar finds them when the body is executed. The planning
		 * of itvf_query at CREATE time, which only derives the column list,
		 * does not see them; the FOR XML result type does not depend on them.
		 */
		if (!xmlnamespace_ctx.decls_for_forxml.empty())
			result->xml_namespace_decls =
				pstrdup(xmlnamespace_ctx.decls_for_forxml.c_str());
	}
	return result;
}

void *
makeThrowStmt(TSqlParser::Throw_statementContext *ctx)
{
	PLtsql_stmt_throw *result = (PLtsql_stmt_throw *) makeNode(PLtsql_stmt_throw);

	result->cmd_type = PLTSQL_STMT_THROW;
	result->lineno = getLineNo(ctx);
	result->params = NIL;

	if (ctx->throw_error_number())
	{
		result->params = lappend(result->params, makeTsqlExpr(ctx->throw_error_number(), true));
		result->params = lappend(result->params, makeTsqlExpr(ctx->throw_message(), true));
		result->params = lappend(result->params, makeTsqlExpr(ctx->throw_state(), true));
	}

	return result;
}

void *
makeTryCatchStmt(TSqlParser::Try_catch_statementContext *ctx)
{
	PLtsql_stmt_try_catch *result = makeNode(PLtsql_stmt_try_catch);

	result->cmd_type = PLTSQL_STMT_TRY_CATCH;
	result->lineno = getLineNo(ctx);

	// Note that we record the then_body and the else_body
	// in exitIf_statement()

	return result;
}

void *
makeWaitForStmt(TSqlParser::Waitfor_statementContext *ctx)
{
	return nullptr;
}

void *
makeWhileStmt(TSqlParser::While_statementContext *ctx)
{
	PLtsql_stmt_while *result = makeNode(PLtsql_stmt_while);
	result->cmd_type = PLTSQL_STMT_WHILE;

	/* We will populate result->cond during exitSearch_condition() */

	return result;
}

void *
makePrintStmt(TSqlParser::Print_statementContext *ctx)
{
	PLtsql_stmt_print *result = makeNode(PLtsql_stmt_print);

	result->cmd_type = PLTSQL_STMT_PRINT;
	result->exprs = list_make1(makeTsqlExpr(ctx->expression(), true));
	recordSelectFragmentOffsets(ctx->parent, ctx->expression());

	return result;
}

void *
makeRaiseErrorStmt(TSqlParser::Raiseerror_statementContext *ctx)
{
	PLtsql_stmt_raiserror *result = (PLtsql_stmt_raiserror *) makeNode(PLtsql_stmt_raiserror);

	result->cmd_type = PLTSQL_STMT_RAISERROR;
	result->lineno   = getLineNo(ctx);
	result->params   = NIL;
	result->paramno  = 3;
	result->log      = false;
	result->nowait   = false;
	result->seterror = false;

	// msg, severity, state
	result->params = lappend(result->params, makeTsqlExpr(delimitIfAtAtUserVarName(ctx->msg->getText()), true));
	recordSelectFragmentOffsets(ctx->parent, ctx->raiseerror_msg());

	result->params = lappend(result->params, makeTsqlExpr(ctx->severity, true));
	result->params = lappend(result->params, makeTsqlExpr(ctx->state, true));

	// additional arguments
	if (ctx->argument.size() > 20)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "Too many substitution parameters for RAISERROR. Cannot exceed 20 substitution parameters.", getLineAndPos(ctx));

	if(does_msg_exceeds_params_limit(ctx->msg->getText()))
	{
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "Message text expects more than the maximum number of arguments (20).", getLineAndPos(ctx));
	}

	for (auto arg : ctx->argument)
	{
		result->params = lappend(result->params, makeTsqlExpr(arg->getText(), true));
		result->paramno++;
	}

	// WITH ...
	if (ctx->WITH())
	{
		for (auto raiseerror_option : ctx->raiseerror_option())
		{
			if (pg_strcasecmp(raiseerror_option->getText().c_str(), "LOG") == 0)
			{
				result->log = true;
				ereport(NOTICE,
						(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
						 errmsg("The LOG option is currently ignored.")));
			}
			else if (pg_strcasecmp(raiseerror_option->getText().c_str(), "NOWAIT") == 0)
				result->nowait = true;
			else if (pg_strcasecmp(raiseerror_option->getText().c_str(), "SETERROR") == 0)
				result->seterror = true;
			else
				Assert(0);
		}
	}

	return result;
}

/*
 * Validate the namespace prefixes on a FOR XML nested inside a variable
 * initializer.
 *
 * An initializer's expression becomes an assignment statement of its own and
 * never reaches process_select_statement, so the FOR XML in it is not covered by
 * the validation there. T-SQL does not accept WITH XMLNAMESPACES ahead of SET or
 * DECLARE, so nothing can be in scope on this path and a prefixed identifier is
 * always an undeclared one.
 */
static void
validate_forxml_prefixes_in_initializer(antlr4::tree::ParseTree *node)
{
	for (auto *child : node->children)
	{
		TSqlParser::Select_statementContext *sctx;

		sctx = dynamic_cast<TSqlParser::Select_statementContext *>(child);
		if (sctx && sctx->for_clause() && sctx->for_clause()->XML())
		{
			TSqlParser::Query_specificationContext *qctx;

			validate_forxml_row_and_root_prefixes(sctx->for_clause());

			qctx = get_query_specification(sctx);
			if (qctx && qctx->select_list())
				validate_forxml_column_alias_prefixes(qctx->select_list(),
					sctx->for_clause()->PATH() != nullptr,
					forxml_has_type(sctx->for_clause()));
		}

		validate_forxml_prefixes_in_initializer(child);
	}
}

PLtsql_stmt *
makeInitializer(int varno, int lineno, TSqlParser::ExpressionContext *val)
{
	PLtsql_stmt_assign *result = makeNode(PLtsql_stmt_assign);

	/*
	 * Rewrite fragments are keyed by position in the current statement, so a
	 * throw from here would leave them behind for the next statement to apply
	 * against its own text (same handling as process_select_statement).
	 */
	try
	{
		validate_forxml_prefixes_in_initializer(val);
	}
	catch (PGErrorWrapperException &e)
	{
		clear_rewritten_query_fragment();
		throw;
	}

	result->cmd_type = PLTSQL_STMT_ASSIGN;
	result->lineno   = lineno;
	result->varno    = varno;
	result->expr     = makeTsqlExpr(val, true);

	// We've created an assignment statement out of the
	// initializer.  Now we want to attach that to the
	// initializer list for the function/procedure/batch.
	//
	// Note that for TSQL, we don't attach this initializer
	// the nearest enclosing block - variables are scoped
	// to the function/procedure/batch.

	return (PLtsql_stmt *) result;
}

std::vector<PLtsql_stmt *>
makeDeclareStmt(TSqlParser::Declare_statementContext *ctx, std::map<PLtsql_stmt *, ParseTree *> *declare_local_expr)
{
	std::vector<PLtsql_stmt *> result;

	// NOTE: This function returns nullptr if no initializer.
	//       otherwise, it will return assign_stmt for each
	//       declared variables as a vector.
	//
	//       Please note that we should keep the order of
	//       statement because initializer can be a function or
	//       global variable so they can be affected by
	//       preceeding statements. That's the reason why
	//       we don't use rootInitializer any more.

	if (ctx->local_id() && ctx->table_type_definition())
	{
		std::string nameStr = getFullText(ctx->local_id());
		std::string typeStr = getFullText(ctx->table_type_definition());
		const char *name = downcase_truncate_identifier(nameStr.c_str(), nameStr.length(), true);
		check_dup_declare(name);
		PLtsql_type *type = parse_datatype(typeStr.c_str(), 0);

		PLtsql_variable *var = pltsql_build_variable(name, 0, type, true);

		result.push_back(makeDeclTableStmt(var, type, getLineNo(ctx)));
	}
	else
	{
		for (TSqlParser::Declare_localContext *local : ctx->loc)
		{
			// FIXME: handle collation associated with data type

			std::string nameStr = getFullText(local->LOCAL_ID());
			const char *name = downcase_truncate_identifier(nameStr.c_str(), nameStr.length(), true);
			check_dup_declare(name);

			PLtsql_variable *var = nullptr;

			if (local->data_type()->CURSOR())
			{
				// cursor datatype needs a special build process
				var = (PLtsql_variable *) build_cursor_variable(name, getLineNo(local));
			}
			else
			{
				std::string typeStr = ::getFullText(local->data_type());
				PLtsql_type *type = parse_datatype(typeStr.c_str(), 0);  // FIXME: the second arg should be 'location'

				if (is_tsql_text_ntext_or_image_datatype(type->typoid))
				{
					throw PGErrorWrapperException(ERROR, ERRCODE_DATATYPE_MISMATCH, "The text, ntext, and image data types are invalid for local variables.", getLineAndPos(local->data_type()));
				}

				var = pltsql_build_variable(name, 0, type, true);

				if (var->dtype == PLTSQL_DTYPE_TBL)
					result.push_back(makeDeclTableStmt(var, type, getLineNo(ctx)));
				else if (local->expression()) 
				{
					PLtsql_stmt *e = makeInitializer(var->dno, getLineNo(ctx), local->expression());
					result.push_back(e);

					// DECLARE is different from other stmts under Another_statement, in that multiple fragments may be created.
					// By associating these with the expression() node, they can be stored without issues (otherwise, exitAnother_statement 
					// would use the context of the Another_statement rule for all fragments and all but the last would be lost).
					(*declare_local_expr).emplace(std::make_pair(e, local->expression()));

					// Each variable assignment in DECLARE becomes a fragment, for which rewriting may be required. Since all rewrite actions
					// will be accumulated by the time the rewriting happens (in exitAnother_statement), we need to keep track of where 
					// the assignment is located (start-end of range) so that we can apply the rewrites correctly.
					recordSelectFragmentOffsets(local->expression(), local->expression());
				}
			}
		}
	}

	return result;
}

static PLtsql_stmt *
makeDeclTableStmt(PLtsql_variable *var, PLtsql_type *type, int lineno)
{
	Assert(var->dtype == PLTSQL_DTYPE_TBL);

	PLtsql_stmt_decl_table *result = (PLtsql_stmt_decl_table *) makeNode(PLtsql_stmt_decl_table);
	result->cmd_type = PLTSQL_STMT_DECL_TABLE;
	result->lineno = lineno;
	result->dno = var->dno;
	result->tbltypname = NULL;
	result->coldef = NULL;

	if (type->origtypname && type->origtypname->names)
		result->tbltypname = pstrdup(NameListToQuotedString(type->origtypname->names));

	if (type->coldef)
		result->coldef = pstrdup(type->coldef);

	return (PLtsql_stmt *) result;
}

// The following node types contain a vector of statements
//
//	* Tsql_fileContext
//	* Block_statementContext
//  * If_statementContext
//	* Try_catch_statementContext
//	Create_or_alter_procedureContext
/// Create_or_alter_triggerContext
//  Create_or_alter_dml_triggerContext
//  Create_or_alter_ddl_triggerContext
//	Func_body_returns_tableContext
//	Func_body_returns_scalarContext


PLtsql_stmt *
makeCfl(TSqlParser::Cfl_statementContext *ctx, tsqlBuilder &builder)
{
	void *result = nullptr;

	if (ctx->block_statement())
		result = makeBlockStmt(ctx->block_statement(), builder);
	else if (ctx->break_statement())
		result = makeBreakStmt(ctx->break_statement());
	else if (ctx->continue_statement())
		result = makeContinueStmt(ctx->continue_statement());
	else if (ctx->goto_statement())
		result = makeGotoStmt(ctx->goto_statement());
	else if (ctx->if_statement())
		result = makeIfStmt(ctx->if_statement());
	else if (ctx->return_statement())
		result = makeReturnStmt(ctx->return_statement());
	else if (ctx->throw_statement())
		result = makeThrowStmt(ctx->throw_statement());
	else if (ctx->try_catch_statement())
		result = makeTryCatchStmt(ctx->try_catch_statement());
	else if (ctx->waitfor_statement())
		result = makeWaitForStmt(ctx->waitfor_statement());
	else if (ctx->while_statement())
		result = makeWhileStmt(ctx->while_statement());
	else if (ctx->print_statement())
		result = makePrintStmt(ctx->print_statement());
	else if (ctx->raiseerror_statement())
		result = makeRaiseErrorStmt(ctx->raiseerror_statement());

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) result);

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeSQL(ParserRuleContext *ctx)
{
	PLtsql_stmt *result;
	result = makeExecSql(ctx);

	attachPLtsql_fragment(ctx, result);

	return result;
}

static bool is_valid_set_option(std::string val)
{
	/* ON/OFF option and other special options (i.e. TRANSACTION ISOLATION LEVEL) are not included in this function because they are handled by grammar */
	return (pg_strcasecmp("DATEFIRST", val.c_str()) == 0) ||
		(pg_strcasecmp("DATEFORMAT", val.c_str()) == 0) ||
		(pg_strcasecmp("DEADLOCK_PRIORITY", val.c_str()) == 0) ||
		(pg_strcasecmp("LOCK_TIMEOUT", val.c_str()) == 0) ||
		(pg_strcasecmp("CONTEXT_INFO", val.c_str()) == 0) ||
		(pg_strcasecmp("LANGUAGE", val.c_str()) == 0) ||
		(pg_strcasecmp("QUERY_GOVERNOR_COST_LIMIT", val.c_str()) == 0);
}

static PLtsql_var * build_babelfish_guc_variable(TSqlParser::Special_variableContext *guc_ctx)
{
	PLtsql_var *var;
	int type;
	std::string command = ::getFullText(guc_ctx);
	std::transform(command.begin(), command.end(), command.begin(), ::tolower);

	if (guc_ctx->ROWCOUNT() || guc_ctx->DATEFIRST())
		type = INT4OID;
	else 
		type = TEXTOID;

	var = (PLtsql_var *) pltsql_build_variable(command.c_str(), 
						  0, 
						  pltsql_build_datatype(type, -1, InvalidOid, NULL), 
						  false);
	var->is_babelfish_guc = true;
	return var;
}

PLtsql_stmt *
makeSetStatement(TSqlParser::Set_statementContext *ctx, tsqlBuilder &builder)
{

	auto *expr = ctx->expression();
	auto *localID = ctx->LOCAL_ID();

	if (expr && localID)
	{
		auto targetText = ::getFullText(localID);
		int dno = check_assignable(localID);

		PLwdatum wdatum;
		PLword word;

		char *target = pstrdup(targetText.c_str());
		pltsql_parse_word(target, target, &wdatum, &word);
		PLtsql_stmt_assign *result =  (PLtsql_stmt_assign *) makeInitializer(dno, getLineNo(ctx), expr);

		int posStart = expr->getStart()->getStartIndex();
		int posEnd   = expr->getStop()->getStopIndex() ;
		int posBracket = 0; // assigned below

		if (ctx->assignment_operator())
		{
			tree::TerminalNode *anode = nullptr;
			if (ctx->assignment_operator()->PLUS_ASSIGN())
				anode = ctx->assignment_operator()->PLUS_ASSIGN();
			else if (ctx->assignment_operator()->MINUS_ASSIGN())
				anode = ctx->assignment_operator()->MINUS_ASSIGN();
			else if (ctx->assignment_operator()->MULT_ASSIGN())
				anode = ctx->assignment_operator()->MULT_ASSIGN();
			else if (ctx->assignment_operator()->DIV_ASSIGN())
				anode = ctx->assignment_operator()->DIV_ASSIGN();
			else if (ctx->assignment_operator()->MOD_ASSIGN())
				anode = ctx->assignment_operator()->MOD_ASSIGN();
			else if (ctx->assignment_operator()->AND_ASSIGN())
				anode = ctx->assignment_operator()->AND_ASSIGN();
			else if (ctx->assignment_operator()->XOR_ASSIGN())
				anode = ctx->assignment_operator()->XOR_ASSIGN();
			else if (ctx->assignment_operator()->OR_ASSIGN())
				anode = ctx->assignment_operator()->OR_ASSIGN();
			else
				Assert(0);

			/*
			 * Now replace the query (new->expr->query) with a new
			 * form that eliminates the complex assignment operator.
			 *
			 * In other words, change the query from:
			 *    SET @var ^= 5 - 1
			 * to
			 *    SET @var = "@var" ^ (5 -1)
			 */
						 
			StringInfoData new_query;
			initStringInfo(&new_query);
			appendStringInfo(&new_query, "SELECT \"%s\" %s (%s)", 
			                 target, 
			                 rewrite_assign_operator(anode), 
			                 result->expr->query + strlen("SELECT "));  // Pointer arithmetic: skip over the string  
			                                                            // preceding the expression, prior to the rewrite
			result->expr->query = new_query.data;

			// Record how many chars are added prior to the expression
			// "SELECT " : preceding chars before this reformatting the expression
			// +1 : the opening bracket
			posBracket = strcspn(new_query.data, "(") - strlen("SELECT ") + 1;
			                                                                 		
		}

		// Each variable assignment becomes a fragment, for which rewriting may be required. We need to keep track of where 
		// the assignment is located (start-end of range) so that we can apply the rewrites correctly
		recordSelectFragmentOffsets(ctx, posStart, posEnd, posBracket);

		return (PLtsql_stmt *) result;
	}
	else if (ctx->CURSOR())
	{
		PLtsql_stmt_assign *result = makeNode(PLtsql_stmt_assign);
		result->cmd_type = PLTSQL_STMT_ASSIGN;
		result->lineno = getLineNo(ctx);

		auto targetText = ::getFullText(localID);
		result->varno = lookup_cursor_variable(targetText.c_str())->dno;

		/* Generate cursor name based on pointer of PLtsql_stmt_assign since it is unique until procedure is dropped */
		StringInfoData ds;
		initStringInfo(&ds);
		appendStringInfo(&ds, "%s##sys_gen##%p", targetText.c_str(), (void *) result);
		PLtsql_var *curvar = build_cursor_variable(ds.data, getLineNo(ctx));

		int cursor_option = 0;
		for (auto pctx : ctx->declare_cursor_options())
			cursor_option = read_extended_cursor_option(pctx, cursor_option);

		/* as for DECLARE CURSOR: refuse WHERE CURRENT OF for these */
		if (ctx->READ() && ctx->ONLY())
			cursor_option |= TSQL_CURSOR_OPT_READ_ONLY;
		if (ctx->UPDATE() && ctx->column_name_list())
			cursor_option |= TSQL_CURSOR_OPT_UPDATE_OF;

		TSqlParser::Select_statement_standaloneContext *sctx = ctx->select_statement_standalone();
		Assert(sctx);

		auto expr = makeTsqlExpr(sctx, false);

		/*
		 * This statement is built before the walk reaches the query, so take
		 * its WITH XMLNAMESPACES clause out here, as for a view, and keep the
		 * declarations on the query for FOR XML when the cursor is opened.
		 */
		TSqlParser::With_expressionContext *xmlns_wctx =
			owned_xmlnamespaces_clause(sctx);

		if (xmlns_wctx)
		{
			build_xmlnamespace_context(xmlns_wctx->xml_dec, xmlnamespace_ctx);
			strip_xmlnamespaces_clause(xmlns_wctx);
		}

		PLtsql_expr_query_mutator mutator(expr, sctx);
		process_select_statement_standalone(sctx, &mutator, builder);
		add_rewritten_query_fragment_to_mutator(&mutator);
		mutator.run();

		if (xmlns_wctx && !xmlnamespace_ctx.decls_for_forxml.empty())
			expr->xml_namespace_decls =
				pstrdup(xmlnamespace_ctx.decls_for_forxml.c_str());

		curvar->cursor_explicit_expr = expr;
		curvar->cursor_explicit_argrow = -1;
		curvar->cursor_options = CURSOR_OPT_FAST_PLAN | cursor_option | PGTSQL_CURSOR_ANONYMOUS;
		curvar->isconst = true;

		resetStringInfo(&ds);
		appendStringInfo(&ds, "\"%s\"", curvar->refname);
		PLtsql_expr *new_curvar_expr = makeTsqlExpr(ds.data, true);
		new_curvar_expr->query = pstrdup(curvar->default_val->query);
		new_curvar_expr->ns = pltsql_ns_top();

		result->expr = new_curvar_expr;

		return (PLtsql_stmt *) result;
	}
	else if (ctx->set_special())
	{
		// Relaying set statement to main parser by default.
		// Please note that, internally backend parser adds a prefix "babelfish_pgsql.".
		// If the invalid set-option is used, as it is a qualifed SET-option, SET statement will not fail and add a placeholder variable. (please see find_option())
		TSqlParser::Set_specialContext *set_special_ctx = static_cast<TSqlParser::Set_specialContext*> (ctx->set_special());

		if (set_special_ctx->set_on_off_option().size() > 1)
		{
			PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) makeNode(PLtsql_stmt_execsql);
			std::string query;
			for (auto option : set_special_ctx->set_on_off_option())
			{
				query += "SET ";
				query += getFullText(option);
				query += " ";
				query += getFullText(set_special_ctx->on_off());
				query += "; ";

				if (option->PARSEONLY())
				{
					if (pg_strcasecmp("on", getFullText(set_special_ctx->on_off()).c_str()) == 0)
					{
						pltsql_parseonly = true;
					}
					else if (pg_strcasecmp("off", getFullText(set_special_ctx->on_off()).c_str()) == 0)
					{
						pltsql_parseonly = false;
					}
				}
			}

			if (query.empty())
				return nullptr;

			stmt->cmd_type = PLTSQL_STMT_EXECSQL;
			stmt->lineno = getLineNo(ctx);
			stmt->sqlstmt = makeTsqlExpr(query, false);
			stmt->into = false;
			stmt->strict = false;
			stmt->target = NULL;
			stmt->need_to_push_result = false;
			stmt->is_tsql_select_assign_stmt = false;

			attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
			return (PLtsql_stmt *) stmt;
		}
		else if (set_special_ctx->set_on_off_option().size() == 1)
		{
			auto option = set_special_ctx->set_on_off_option().front();
			if (option->BABELFISH_SHOWPLAN_ALL() || (option->SHOWPLAN_ALL() && escape_hatch_showplan_all == EH_IGNORE))
				return makeSetExplainModeStatement(ctx, true);
			// PARSEONLY is handled at parse time.
			if (option->PARSEONLY())
			{
				if (pg_strcasecmp("on", getFullText(set_special_ctx->on_off()).c_str()) == 0)
				{
					pltsql_parseonly = true;
				}
				else if (pg_strcasecmp("off", getFullText(set_special_ctx->on_off()).c_str()) == 0)
				{
					pltsql_parseonly = false;
				}
			}

			return makeSQL(ctx);
		}
		else if (!set_special_ctx->id().empty())
		{
			// invalid SET-option will be ignored in backend. We have to figure out it is a valid SET-option or not here.
			// we don't have a detaield grammar for valid set option. check it with string comparison.
			std::string val = getFullText(set_special_ctx->id().front());
			if (!is_valid_set_option(val))
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("unrecognized configuration parameter: %s", val.c_str()), getLineAndPos(set_special_ctx->id().front()));
			}
			if (pg_strcasecmp("CONTEXT_INFO", val.c_str()) == 0)
			{
				std::string param = getFullText(set_special_ctx->constant_LOCAL_ID());
				if (pg_strncasecmp(param.c_str(), "NULL", 4) == 0 || param.length() == 0 || (pg_strncasecmp(param.c_str(), "0x", 2) == 0 && param.length() - 2 > 256))
					throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, "SET CONTEXT_INFO option requires varbinary (128) NOT NULL parameter.", getLineAndPos(set_special_ctx->constant_LOCAL_ID()));

				PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) makeNode(PLtsql_stmt_execsql);
				std::string query;
				query += "CALL sys.bbf_set_context_info(convert(varbinary(128), ";
				query += param;
				query += "));";

				stmt->cmd_type = PLTSQL_STMT_EXECSQL;
				stmt->lineno = getLineNo(ctx);
				stmt->sqlstmt = makeTsqlExpr(query, false);
				stmt->into = false;
				stmt->strict = false;
				stmt->target = NULL;
				stmt->need_to_push_result = false;
				stmt->is_tsql_select_assign_stmt = false;

				attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
				return (PLtsql_stmt *) stmt;
			}
			else
			{
				// We add a check for DATEFIRST to only accept valid input
				if (pg_strcasecmp("DATEFIRST", val.c_str()) == 0)
				{
					if(ctx->set_special()->constant_LOCAL_ID() && ctx->set_special()->constant_LOCAL_ID()->constant())
					{
						std::string datefirst_value = ::getFullText(ctx->set_special()->constant_LOCAL_ID()->constant());
						char *datefirst_val = pstrdup(datefirst_value.c_str());

						// Non integral values and strings are not a valid input
						if (strchr(datefirst_val, '.') || strchr(datefirst_val, '\''))
						{
							ereport(ERROR,
								(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
									errmsg("SET DATEFIRST option requires integer parameter.")));
						}

						pfree(datefirst_val);
					}
					else
					{
						ereport(ERROR,
							(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
								errmsg("SET DATEFIRST option requires integer parameter.")));
					}
				}
				// We get here for other SET options that do not fall under set_on_off_option or special_variable, like DATEFORMAT
				return makeSQL(ctx);
			}
		}
		else if (set_special_ctx->OFFSETS())
			return nullptr;
		else if (set_special_ctx->STATISTICS())
		{
			for (auto kw : set_special_ctx->set_statistics_keyword())
			{
				if (kw->PROFILE() && escape_hatch_showplan_all == EH_IGNORE)
					return makeSetExplainModeStatement(ctx, false);
			}
			return nullptr;
		}
		else if (set_special_ctx->BABELFISH_STATISTICS() && set_special_ctx->PROFILE())
			return makeSetExplainModeStatement(ctx, false);
		else if(set_special_ctx->ISOLATION())
		{
			PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) makeSQL(ctx);
			stmt->is_set_tran_isolation = true;
			return (PLtsql_stmt *) stmt;
		}
		else if(set_special_ctx->special_variable())
		{
			TSqlParser::Special_variableContext *guc_ctx = static_cast<TSqlParser::Special_variableContext*> (set_special_ctx->special_variable());
			/* build expression with the input variable */
			PLtsql_expr* input_expr = makeTsqlExpr(delimitIfAtAtUserVarName(getFullText(set_special_ctx->LOCAL_ID())), true);
			/* build target variable for this GUC, so that in backend we can identify that target is GUC */
			PLtsql_var *target_var = build_babelfish_guc_variable(guc_ctx);
			/* assign expression to target */
			PLtsql_stmt_assign *result = makeNode(PLtsql_stmt_assign);
			result->cmd_type = PLTSQL_STMT_ASSIGN;
			result->lineno   = getLineNo(ctx);
			result->varno    = target_var->dno;
			result->expr     = input_expr;
			return (PLtsql_stmt *) result;
		}
		else
		{
			return makeSQL(ctx);
		}
	}
	else
		return nullptr;
}

PLtsql_stmt *
makeSetExplainModeStatement(TSqlParser::Set_statementContext *ctx, bool is_explain_only)
{
	TSqlParser::Set_specialContext *set_special_ctx;
	PLtsql_stmt_set_explain_mode *stmt;
	std::string on_off;
	size_t len;

	set_special_ctx = static_cast<TSqlParser::Set_specialContext*> (ctx->set_special());
	if (!set_special_ctx)
		return nullptr;

	stmt = (PLtsql_stmt_set_explain_mode *) makeNode(PLtsql_stmt_set_explain_mode);
	on_off = getFullText(set_special_ctx->on_off());
	len = on_off.length();

	stmt->cmd_type = PLTSQL_STMT_SET_EXPLAIN_MODE;
	stmt->lineno = getLineNo(ctx);
	stmt->query = pstrdup(getFullText(ctx).c_str());
	if (is_explain_only)
	{
		stmt->is_explain_only = true;
		stmt->is_explain_analyze = false;
	}
	else
	{
		stmt->is_explain_only = false;
		stmt->is_explain_analyze = true;
	}

	if (pg_strncasecmp(on_off.c_str(), "on", len) == 0)
		stmt->val = true;
	else if (pg_strncasecmp(on_off.c_str(), "off", len) == 0)
		stmt->val = false;
	else
		return nullptr;

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeInsertBulkStatement(TSqlParser::Dml_statementContext *ctx)
{
	PLtsql_stmt_insert_bulk *stmt = (PLtsql_stmt_insert_bulk *) makeNode(PLtsql_stmt_insert_bulk);
	TSqlParser::Bulk_insert_statementContext *bulk_ctx = ctx->bulk_insert_statement();
	std::vector<TSqlParser::Insert_bulk_column_definitionContext *> column_list = bulk_ctx->insert_bulk_column_definition();
	std::vector<TSqlParser::Bulk_insert_optionContext *> option_list = bulk_ctx->bulk_insert_option();

	char *table_name = NULL;
	char *schema_name = NULL;
	char *db_name = NULL;
	stmt->column_refs = NIL;

	if (!bulk_ctx)
	{
		return nullptr;
	}

	stmt->cmd_type = PLTSQL_STMT_INSERT_BULK;
	if (bulk_ctx->ddl_object())
	{
		extract_ddl_object_names(bulk_ctx->ddl_object(), &table_name, &schema_name, &db_name);

		stmt->table_name = table_name;
		stmt->schema_name = schema_name;
		stmt->db_name = db_name;

		/* create a list of columns to insert into */
		if (!column_list.empty())
		{
			for (size_t i = 0; i < column_list.size(); i++)
			{
				std::string column_refs;
				column_refs = ::stripQuoteFromId(column_list[i]->simple_column_name()->id());
				if (!column_refs.empty())
					stmt->column_refs = lappend(stmt->column_refs , downcase_truncate_identifier(column_refs.c_str(), column_refs.length(), true));
			}
		}

		if (!option_list.empty())
		{
			for (size_t i = 0; i < option_list.size(); i++)
			{
				if (option_list[i]->ORDER())
					throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "insert bulk option order is not yet supported in babelfish", getLineAndPos(bulk_ctx->WITH()));

				else if (pg_strcasecmp("ROWS_PER_BATCH", ::getFullText(option_list[i]->id()).c_str()) == 0)
				{
					if (option_list[i]->expression())
						stmt->rows_per_batch = pstrdup(::getFullText(option_list[i]->expression()).c_str());
					else
						throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("incorrect syntax near %s",
													::getFullText(option_list[i]->id()).c_str()),
													getLineAndPos(option_list[i]->expression()));
				}
				else if (pg_strcasecmp("KILOBYTES_PER_BATCH", ::getFullText(option_list[i]->id()).c_str()) == 0)
				{
					if (option_list[i]->expression())
						stmt->kilobytes_per_batch = pstrdup(::getFullText(option_list[i]->expression()).c_str());
					else
						throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("incorrect syntax near %s",
													::getFullText(option_list[i]->id()).c_str()),
													getLineAndPos(option_list[i]->expression()));
				}
				else if (pg_strcasecmp("KEEP_NULLS", ::getFullText(option_list[i]->id()).c_str()) == 0)
					stmt->keep_nulls = true;

				else if (pg_strcasecmp("CHECK_CONSTRAINTS", ::getFullText(option_list[i]->id()).c_str()) == 0)
				{
					stmt->check_constraints = true;
				}
				else if (pg_strcasecmp("FIRE_TRIGGERS", ::getFullText(option_list[i]->id()).c_str()) == 0)
				{
					/* Throw Unsupported error only when escape hatch is set to strict. */
					if (escape_hatch_insert_bulk_options == EH_STRICT)
						throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "insert bulk option fire_triggers is not yet supported in babelfish", getLineAndPos(bulk_ctx->WITH()));
				}
				else if (pg_strcasecmp("TABLOCK", ::getFullText(option_list[i]->id()).c_str()) == 0)
				{
					/* Throw Unsupported error only when escape hatch is set to strict. */
					if (escape_hatch_insert_bulk_options == EH_STRICT)
						throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "insert bulk option tablock is not yet supported in babelfish", getLineAndPos(bulk_ctx->WITH()));
				}
				else
					throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("invalid insert bulk option %s", ::getFullText(option_list[i]->id()).c_str()), getLineAndPos(bulk_ctx->WITH()));
			}
		}
	}
	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeExecuteStatement(TSqlParser::Execute_statementContext *ctx)
{
	TSqlParser::Execute_bodyContext *body = ctx->execute_body();
	Assert(body);

	if (body->LR_BRACKET()) /* execute a character string */
	{
		PLtsql_stmt_exec_batch *result = (PLtsql_stmt_exec_batch *) makeNode(PLtsql_stmt_exec_batch);
		result->cmd_type = PLTSQL_STMT_EXEC_BATCH;
		result->lineno = getLineNo(ctx);

		std::vector<TSqlParser::Execute_var_stringContext *> exec_strings = body->execute_var_string();
		std::stringstream ss;
		if (!exec_strings.empty())
		{
			ss << ::getFullText(exec_strings[0]);
			for (size_t i = 1; i < exec_strings.size(); i++)
			{
				ss << " + " << ::getFullText(exec_strings[i]);
			}
		}
		std::string expr_query = ss.str();
		result->expr = makeTsqlExpr(expr_query, true);
		if (!exec_strings.empty())
		{
			recordSelectFragmentOffsets(ctx->parent, exec_strings[0]->getStart()->getStartIndex(), exec_strings[exec_strings.size()-1]->getStop()->getStopIndex(), 0);
		}

		return (PLtsql_stmt *) result;
	}
	else /* execute a stored procedure or function */
	{
		return makeExecuteProcedure(ctx, "execute_statement");
	}
}

PLtsql_stmt *
makeDeclareCursorStatement(TSqlParser::Declare_cursorContext *ctx)
{
	Assert(ctx->cursor_name());
	std::string cursor_name_raw = ::getFullText(ctx->cursor_name());
	std::string cursor_name = downcase_truncate_identifier(cursor_name_raw.c_str(), cursor_name_raw.length(), true);

	PLtsql_var *curvar = nullptr;
	PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, cursor_name.c_str(), nullptr, nullptr, nullptr);
	if (nse)
	{
		// Unlike other variable, cursor variable can be declared multiple times in a batch.
		// In compilation time, we should make them refer to the same variable so that in runtime, duplicate declaration will be judged to whether valid or not.
		curvar = (PLtsql_var *) pltsql_Datums[nse->itemno];
	}
	else
	{
		curvar = build_cursor_variable(cursor_name.c_str(), getLineNo(ctx));

		/* A long name is hashed; keep the original so it can be reported. */
		if (cursor_name.length() >= BBF_ORIGINAL_NAME_LOOKUP_THRESHOLD)
			curvar->cursor_orig_name = downcase_identifier(cursor_name_raw.c_str(), cursor_name_raw.length(), false, false);
	}

	int cursor_option = 0;
	for (auto pctx : ctx->declare_cursor_options())
			cursor_option = read_extended_cursor_option(pctx, cursor_option);

	/* ANSI grammar */
	if (ctx->SCROLL())
	{
		if (cursor_option != 0)
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "mixture of ISO syntax and T-SQL extended syntax", getLineAndPos(ctx->SCROLL()));
		else
			cursor_option |= CURSOR_OPT_SCROLL;
	}

	if (ctx->READ() && ctx->ONLY())
	{
		if (cursor_option & TSQL_CURSOR_OPT_READ_ONLY)
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "both READ_ONLY and FOR READ ONLY cannot be specified on a cursor declaration", getLineAndPos(ctx->READ()));

		// note: SCROLL_LOCKS and OPTIMISTIC is not supported. so unsupported-feature error should be thrown already.
		if (cursor_option & TSQL_CURSOR_OPT_SCROLL_LOCKS)
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "both SCROLL_LOCKS and FOR READ ONLY cannot be specified on a cursor declaration", getLineAndPos(ctx->READ()));
		if (cursor_option & TSQL_CURSOR_OPT_OPTIMISTIC)
			throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "both OPTIMISTIC and FOR READ ONLY cannot be specified on a cursor declaration", getLineAndPos(ctx->READ()));

		/* so that WHERE CURRENT OF is refused for this cursor */
		cursor_option |= TSQL_CURSOR_OPT_READ_ONLY;
	}

	/* an INSENSITIVE cursor is read-only: refuse WHERE CURRENT OF for it */
	if (ctx->INSENSITIVE())
		cursor_option |= CURSOR_OPT_INSENSITIVE;

	/*
	 * FOR UPDATE OF limits the columns that may be updated through the
	 * cursor; WHERE CURRENT OF does not check that, so it refuses the cursor.
	 */
	if (ctx->UPDATE() && ctx->full_column_name_list())
		cursor_option |= TSQL_CURSOR_OPT_UPDATE_OF;

	/*
	 * Other than pl/pgsql, T-SQL can distinguish a constant cursor (DECLARE CURSOR FOR QUERY)
	 * from a cursor variable (DECLARE @curvar CURSOR; SET @curvar = CURSOR FOR query).
	 * if query is given at declaration, mark it as constant.
	 * It is not assignable and it will affect cursor system function such as CURSOR_STATUS
	 */
	TSqlParser::Select_statement_standaloneContext *sctx = ctx->select_statement_standalone();
	if (sctx)
	{
		auto expr = makeTsqlExpr(sctx, false);
		curvar->cursor_explicit_expr = expr;
		curvar->cursor_explicit_argrow = -1;
		curvar->isconst = true;
	}

	PLtsql_stmt_decl_cursor *result = (PLtsql_stmt_decl_cursor *) makeNode(PLtsql_stmt_decl_cursor);
	result->cmd_type = PLTSQL_STMT_DECL_CURSOR;
	result->lineno = getLineNo(ctx);
	result->curvar = curvar->dno;
	result->cursor_explicit_expr = curvar->cursor_explicit_expr;
	result->cursor_options = CURSOR_OPT_FAST_PLAN | cursor_option;

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeOpenCursorStatement(TSqlParser::Cursor_statementContext *ctx)
{
	Assert(ctx->OPEN());

	if (ctx->GLOBAL())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "GLOBAL CURSOR is not supported yet", getLineAndPos(ctx->GLOBAL()));

	PLtsql_stmt_open *result = (PLtsql_stmt_open *) makeNode(PLtsql_stmt_open);
	result->cmd_type = PLTSQL_STMT_OPEN;
	result->lineno = getLineNo(ctx);
	result->curvar = -1;
	result->cursor_options = CURSOR_OPT_FAST_PLAN;

	auto targetText = ::getFullText(ctx->cursor_name());
	result->curvar = lookup_cursor_variable(targetText.c_str())->dno;

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeFetchCursorStatement(TSqlParser::Fetch_cursorContext *ctx)
{
	PLtsql_stmt_fetch *result = (PLtsql_stmt_fetch *) makeNode(PLtsql_stmt_fetch);
	result->cmd_type = PLTSQL_STMT_FETCH;
	result->lineno = getLineNo(ctx);
	result->target = NULL;
	result->is_move = false;
	/* set direction defaults: */
	result->direction = FETCH_FORWARD;
	result->how_many = 1;
	result->expr = NULL;
	result->returns_multiple_rows = false;

	/* cursor_name */
	auto targetText = ::getFullText(ctx->cursor_name());
	result->curvar = lookup_cursor_variable(targetText.c_str())->dno;

	/* FETCH CURSOR without destination should be blocked inside a function. */

	if (is_compiling_create_function() && !ctx->INTO())
	{
		throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_FUNCTION_DEFINITION, "SELECT statements included within a function cannot return data to a client.", getLineAndPos(ctx));
	}
	/* fetch option */
	if (ctx->NEXT()) {
		result->direction = FETCH_FORWARD;
	} else if (ctx->PRIOR()) {
		result->direction = FETCH_BACKWARD;
	} else if (ctx->FIRST()) {
		result->direction = FETCH_ABSOLUTE;
	} else if (ctx->LAST()) {
		result->direction = FETCH_ABSOLUTE;
		result->how_many = -1;
	} else if (ctx->ABSOLUTE()) {
		result->direction = FETCH_ABSOLUTE;
		result->expr = makeTsqlExpr(ctx->expression(), true);
	} else if (ctx->RELATIVE()) {
		result->direction = FETCH_RELATIVE;
		result->expr = makeTsqlExpr(ctx->expression(), true);
	} else {
		/* use default */
	}


	/* target handling: we'll do similar thing with read_into_scalar_list() */

	auto localIDs = ctx->LOCAL_ID();
	if (localIDs.empty()) /* no target */
		return (PLtsql_stmt *) result;

	if (localIDs.size() > 1024)
		throw PGErrorWrapperException(ERROR, ERRCODE_PROGRAM_LIMIT_EXCEEDED, "too many INTO variables specified", getLineAndPos(ctx->LOCAL_ID()[0]));

	PLtsql_row *row = (PLtsql_row *) makeNode(PLtsql_row);
	row->dtype = PLTSQL_DTYPE_ROW;
	row->refname = pstrdup("*internal*");
	row->lineno = getLineNo(ctx);
	row->rowtupdesc = NULL;
	row->nfields = localIDs.size();
	row->fieldnames = (char **) palloc(sizeof(char *) * row->nfields);
	row->varnos = (int *) palloc(sizeof(int) * row->nfields);

	for (size_t i=0; i<localIDs.size(); ++i)
	{
		targetText = getFullText(localIDs[i]);
		const char *nameLookup = downcase_truncate_identifier(targetText.c_str(), targetText.length(), true);
		PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, nameLookup, nullptr, nullptr, nullptr);
		if (nse)
		{
			if (nse->itemtype == PLTSQL_NSTYPE_REC ||
			    nse->itemtype == PLTSQL_NSTYPE_TBL)
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "FETCH into non-scalar type is not supported yet", getLineAndPos(localIDs[i]));
			}
			else if (nse->itemtype == PLTSQL_NSTYPE_VAR)
			{
				PLtsql_var *var = (PLtsql_var *) pltsql_Datums[nse->itemno];
				if (is_tsql_text_ntext_or_image_datatype(var->datatype->typoid))
					throw PGErrorWrapperException(ERROR, ERRCODE_DATATYPE_MISMATCH, "Cannot fetch into text, ntext, and image variables.", getLineAndPos(localIDs[i]));
			}
			/* please refer to read_into_scalar_list */
			row->fieldnames[i] = pstrdup(targetText.c_str());
			row->varnos[i] = nse->itemno;
		}
		else
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("\"%s\" is not a known variable", targetText.c_str()), getLineAndPos(localIDs[i]));
	}

	pltsql_adddatum((PLtsql_datum *)row);
	result->target = (PLtsql_variable *) row;

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeCloseCursorStatement(TSqlParser::Cursor_statementContext *ctx)
{
	Assert(ctx->CLOSE());

	if (ctx->GLOBAL())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "GLOBAL CURSOR is not supported yet", getLineAndPos(ctx->GLOBAL()));

	PLtsql_stmt_close *result = (PLtsql_stmt_close *) makeNode(PLtsql_stmt_close);
	result->cmd_type = PLTSQL_STMT_CLOSE;
	result->lineno = getLineNo(ctx);
	result->curvar = -1;

	auto targetText = ::getFullText(ctx->cursor_name());
	result->curvar = lookup_cursor_variable(targetText.c_str())->dno;

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeDeallocateCursorStatement(TSqlParser::Cursor_statementContext *ctx)
{
	if (ctx->GLOBAL())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "GLOBAL CURSOR is not supported yet", getLineAndPos(ctx->GLOBAL()));

	PLtsql_stmt_deallocate *result = makeNode(PLtsql_stmt_deallocate);
	result->cmd_type = PLTSQL_STMT_DEALLOCATE;
	result->lineno = getLineNo(ctx);;
	result->curvar = -1;

	auto targetText = ::getFullText(ctx->cursor_name());
	result->curvar = lookup_cursor_variable(targetText.c_str())->dno;

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeCursorStatement(TSqlParser::Cursor_statementContext *ctx)
{
	if (ctx->declare_cursor())
		return makeDeclareCursorStatement(ctx->declare_cursor());
	else if (ctx->OPEN())
		return makeOpenCursorStatement(ctx);
	else if (ctx->fetch_cursor())
		return makeFetchCursorStatement(ctx->fetch_cursor());
	else if (ctx->CLOSE())
		return makeCloseCursorStatement(ctx);
	else if (ctx->DEALLOCATE())
		return makeDeallocateCursorStatement(ctx);
	else
		Assert(0);
	return nullptr; /* not reachable. to bypass compilation warning */
}

PLtsql_stmt *
makeUseStatement(TSqlParser::Use_statementContext *ctx)
{
	PLtsql_stmt_usedb *result = (PLtsql_stmt_usedb *) makeNode(PLtsql_stmt_usedb);
	result->cmd_type = PLTSQL_STMT_USEDB;
	result->lineno = getLineNo(ctx);

	Assert(ctx->id());
	std::string id_str = ::getFullText(ctx->id());
	if (ctx->id()->SQUARE_BRACKET_ID() || ctx->id()->DOUBLE_QUOTE_ID())
	{
		// remove [] or "" from the identifier
		id_str.erase(id_str.begin());
		id_str.erase(id_str.end() -1);
	}

	result->db_name = pstrdup(downcase_truncate_identifier(id_str.c_str(), id_str.length(), true));
	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeKillStatement(TSqlParser::Kill_statementContext *ctx)
{
	PLtsql_stmt_kill *result = (PLtsql_stmt_kill *) makeNode(PLtsql_stmt_kill);

	result->cmd_type = PLTSQL_STMT_KILL;
	result->lineno = getLineNo(ctx);

	/* 
	 * Only supporting numeric argument for the spid,
	 * other flavours of KILL are intercepted in the parser.
	 */
	if (ctx->kill_process()) {
		char *strtol_endptr;
		std::string spidStr = ::getFullText(ctx->kill_process());
		result->spid = (int) strtol(spidStr.c_str(), &strtol_endptr, 10);
	}

	return (PLtsql_stmt *) result;
}

PLtsql_stmt *
makeGrantdbStatement(TSqlParser::Security_statementContext *ctx)
{
	if (ctx->grant_statement())
	{
		auto grant = ctx->grant_statement();
		if (!grant->permission_object() && grant->permissions())
		{
			for (auto perm : grant->permissions()->permission())
			{
				auto single_perm = perm->single_permission();
				if (single_perm->CONNECT())
				{
					PLtsql_stmt_grantdb *result = makeNode(PLtsql_stmt_grantdb);
					result->cmd_type = PLTSQL_STMT_GRANTDB;
					result->lineno = getLineNo(grant);
					result->is_grant = true;
					List *grantee_list = NIL;
					for (auto prin : grant->principals()->principal_id())
					{
						if (prin->id())
						{
							std::string id_str = ::getFullText(prin->id());
							char *grantee_name = pstrdup(downcase_truncate_identifier(id_str.c_str(), id_str.length(), true));
							grantee_list = lappend(grantee_list, makeString(grantee_name));
						}
						if (prin->PUBLIC())
						{
							char *grantee_name = pstrdup(PUBLIC_ROLE_NAME);
							grantee_list = lappend(grantee_list, makeString(grantee_name));
						}
					}
					result->grantees = grantee_list;
					return (PLtsql_stmt *) result;
				}
			}
		}
		else if (grant->ON() && grant->permission_object() && grant->permission_object()->permission_object_type() && grant->permission_object()->permission_object_type()->SCHEMA())
		{
			if (grant->principals() && grant->permissions())
			{
				PLtsql_stmt_grantschema *result = makeNode(PLtsql_stmt_grantschema);
				result->cmd_type = PLTSQL_STMT_GRANTSCHEMA;
				result->lineno = getLineNo(grant);
				result->is_grant = true;
				std::string schema_name;
				if (grant->permission_object()->full_object_name()->object_name)
				{
					schema_name = stripQuoteFromId(grant->permission_object()->full_object_name()->object_name);
					if (string_matches(schema_name.c_str(), "information_schema"))
						schema_name = "information_schema_tsql";
					result->schema_name = pstrdup(downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true));
				}
				List *grantee_list = NIL;
				for (auto prin : grant->principals()->principal_id())
				{
					if (prin->id())
					{
						std::string id_str = stripQuoteFromId(prin->id());
						char *grantee_name = pstrdup(downcase_truncate_identifier(id_str.c_str(), id_str.length(), true));
						grantee_list = lappend(grantee_list, makeString(grantee_name));
					}
					if (prin->PUBLIC())
					{
						char *grantee_name = pstrdup(PUBLIC_ROLE_NAME);
						grantee_list = lappend(grantee_list, makeString(grantee_name));
					}
				}
				int privileges = 0;
				for (auto perm: grant->permissions()->permission())
				{
					auto single_perm = perm->single_permission();
					if (single_perm->EXECUTE())
						privileges |= ACL_EXECUTE;
					if (single_perm->EXEC())
						privileges |= ACL_EXECUTE;
					if (single_perm->SELECT())
						privileges |= ACL_SELECT;
					if (single_perm->INSERT())
						privileges |= ACL_INSERT;
					if (single_perm->UPDATE())
						privileges |= ACL_UPDATE;
					if (single_perm->DELETE())
						privileges |= ACL_DELETE;
					if (single_perm->REFERENCES())
						privileges |= ACL_REFERENCES;
				}
				result->privileges = privileges;
				if (grant->WITH())
					result->with_grant_option = true;
				result->grantees = grantee_list;
				return (PLtsql_stmt *) result;
			}
		}
	}

	else if (ctx->revoke_statement())
	{
		auto revoke = ctx->revoke_statement();
		if (!revoke->permission_object() && revoke->permissions())
		{
			for (auto perm : revoke->permissions()->permission())
			{
				auto single_perm = perm->single_permission();
				if (single_perm->CONNECT())
				{
					PLtsql_stmt_grantdb *result = makeNode(PLtsql_stmt_grantdb);
					result->cmd_type = PLTSQL_STMT_GRANTDB;
					result->lineno = getLineNo(revoke);
					result->is_grant = false;
					List *grantee_list = NIL;

					for (auto prin : revoke->principals()->principal_id())
					{
						if (prin->id())
						{
							std::string id_str = ::getFullText(prin->id());
							char *grantee_name = pstrdup(downcase_truncate_identifier(id_str.c_str(), id_str.length(), true));
							grantee_list = lappend(grantee_list, makeString(grantee_name));
						}
						if (prin->PUBLIC())
						{
							char *grantee_name = pstrdup(PUBLIC_ROLE_NAME);
							grantee_list = lappend(grantee_list, makeString(grantee_name));
						}
					}
					result->grantees = grantee_list;
					return (PLtsql_stmt *) result;
				}
			}
		}

		else if (revoke->ON() && revoke->permission_object() && revoke->permission_object()->permission_object_type() && revoke->permission_object()->permission_object_type()->SCHEMA())
		{
			if (revoke->principals() && revoke->permissions())
			{
				PLtsql_stmt_grantschema *result = makeNode(PLtsql_stmt_grantschema);
				result->cmd_type = PLTSQL_STMT_GRANTSCHEMA;
				result->lineno = getLineNo(revoke);
				result->is_grant = false;
				std::string schema_name;
				if (revoke->permission_object()->full_object_name()->object_name)
				{
					schema_name = stripQuoteFromId(revoke->permission_object()->full_object_name()->object_name);
					result->schema_name = pstrdup(downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true));
				}
				List *grantee_list = NIL;
				for (auto prin : revoke->principals()->principal_id())
				{
					if (prin->id())
					{
						std::string id_str = stripQuoteFromId(prin->id());
						char *grantee_name = pstrdup(downcase_truncate_identifier(id_str.c_str(), id_str.length(), true));
						grantee_list = lappend(grantee_list, makeString(grantee_name));
					}
					if (prin->PUBLIC())
					{
						char *grantee_name = pstrdup(PUBLIC_ROLE_NAME);
						grantee_list = lappend(grantee_list, makeString(grantee_name));
					}
				}
				int privileges = 0;
				for (auto perm: revoke->permissions()->permission())
				{
					auto single_perm = perm->single_permission();
					if (single_perm->EXECUTE())
						privileges |= ACL_EXECUTE;
					if (single_perm->EXEC())
						privileges |= ACL_EXECUTE;
					if (single_perm->SELECT())
						privileges |= ACL_SELECT;
					if (single_perm->INSERT())
						privileges |= ACL_INSERT;
					if (single_perm->UPDATE())
						privileges |= ACL_UPDATE;
					if (single_perm->DELETE())
						privileges |= ACL_DELETE;
					if (single_perm->REFERENCES())
						privileges |= ACL_REFERENCES;
				}
				result->privileges = privileges;
				result->grantees = grantee_list;
				return (PLtsql_stmt *) result;
			}
		}
	}

	PLtsql_stmt *result;
	result = makeExecSql(ctx);
	attachPLtsql_fragment(ctx, result);
	return result;
}

PLtsql_stmt *
makeTransactionStatement(TSqlParser::Transaction_statementContext *ctx)
{
	PLtsql_stmt *result;

	result = makeExecSql(ctx);

	PLtsql_stmt_execsql *stmt = (PLtsql_stmt_execsql *) result;

	stmt->txn_data = (PLtsql_txn_data *) makeNode(PLtsql_txn_data);
	auto *localID = ctx->local_id();
	if (localID)
	{
		stmt->txn_data->txn_name_expr = makeTsqlExpr(::getFullText(localID), true);
	}
	else if(ctx->id())
	{
		std::string name = stripQuoteFromId(ctx->id());
		stmt->txn_data->txn_name = pstrdup(name.c_str());
	}

	return result;
}

std::vector<PLtsql_stmt *>
makeAnother(TSqlParser::Another_statementContext *ctx, tsqlBuilder &builder)
{
	std::vector<PLtsql_stmt *> result;
	std::map<PLtsql_stmt *, ParseTree *> declare_local_expr;

	if (ctx->declare_statement())
	{
		std::vector<PLtsql_stmt *> decl_result = makeDeclareStmt(ctx->declare_statement(), &declare_local_expr);
		result.insert(result.end(), decl_result.begin(), decl_result.end());
	}
	else if (ctx->set_statement())
		result.push_back(makeSetStatement(ctx->set_statement(), builder));
	else if (ctx->execute_statement())
		result.push_back(makeExecuteStatement(ctx->execute_statement()));
	else if (ctx->cursor_statement())
		result.push_back(makeCursorStatement(ctx->cursor_statement()));
	else if (ctx->security_statement() && (ctx->security_statement()->grant_statement() || ctx->security_statement()->revoke_statement()))
		result.push_back(makeGrantdbStatement(ctx->security_statement()));
	else if (ctx->security_statement())
		result.push_back(makeSQL(ctx->security_statement())); /* relaying security statement to main parser */
	else if (ctx->transaction_statement())
		result.push_back(makeTransactionStatement(ctx->transaction_statement())); /* relaying transaction statement to main parser */
	else if (ctx->use_statement())
		result.push_back(makeUseStatement(ctx->use_statement()));
	else if (ctx->kill_statement())
		result.push_back(makeKillStatement(ctx->kill_statement()));

	// FIXME: handle remaining statement types

	for (PLtsql_stmt *stmt : result) 
	{
		// Associate each fragment with a tree node
		if (!declare_local_expr.empty() && declare_local_expr.find(stmt) != declare_local_expr.end()) 
		{
			attachPLtsql_fragment(declare_local_expr.at(stmt), stmt);
		}
		else if (ctx->set_statement()) 
		{
			attachPLtsql_fragment(ctx->set_statement(), stmt);
		}
		else 
		{
			attachPLtsql_fragment(ctx, stmt);
		}
	}

	return result;
}

// For stored procedure calls without EXECUTE keyword, with the procedure name as first thing in the batch:
PLtsql_stmt *
makeExecBodyBatch(TSqlParser::Execute_body_batchContext *ctx)
{
	return makeExecuteProcedure(ctx, "execute_body_batch");
}

// For stored procedure calls, or functions called with EXECUTE:
PLtsql_stmt *
makeExecuteProcedure(ParserRuleContext *ctx, std::string call_type) 
{
	Assert(string_matches(call_type.c_str(), "execute_statement") || string_matches(call_type.c_str(), "execute_body_batch"));
	Assert(ctx);

	TSqlParser::Func_proc_name_server_database_schemaContext *ctx_name = nullptr;
	TSqlParser::Execute_statement_argContext *func_proc_args = nullptr;
	TSqlParser::Execute_bodyContext *body = nullptr;

	std::string schema_name;
	std::string proc_name;
	std::string db_name;
	std::string name;
	int lineno = getLineNo(ctx);
	int return_code_dno = -1;
	std::string execKeywd = "EXEC"; // DO NOT CHANGE!
	int name_length = 0;

	// Use a boolean for convenience
	bool execute_statement = string_matches(call_type.c_str(), "execute_statement") ? true : false;

	size_t startPos = ctx->start->getStartIndex(); // start position of statement
	size_t namePos = -1;   // start position of procedure name
	size_t argPos = -1;	// start position of first argument

	bool exec_with_recompile = false;  // indicates if WITH RECOMPILE was specified
	std::vector<TSqlParser::Execute_optionContext *> exec_options;

	// Set up calltype-dependent values
	if (execute_statement) 
	{
		/* Executes a procedure with EXEC[UTE] keyword */
		TSqlParser::Execute_statementContext *ctxES = (TSqlParser::Execute_statementContext *) ctx;

		if (ctxES->EXECUTE()) execKeywd = "EXEC   ";  // same length as EXECUTE. DO NOT CHANGE!
		body = ctxES->execute_body();
		Assert(body);

		ctx_name       = body->func_proc_name_server_database_schema();
		func_proc_args = body->execute_statement_arg();
		exec_options   = body->execute_option();
	}
	else // execute_body_batch
	{
		/* Executes a procedure as first statement in the batch, without EXEC[UTE] keyword */
		TSqlParser::Execute_body_batchContext *ctxEBB = (TSqlParser::Execute_body_batchContext *) ctx;
		ctx_name       = ctxEBB->func_proc_name_server_database_schema();
		func_proc_args = ctxEBB->execute_statement_arg();
		exec_options   = ctxEBB->execute_option();
		Assert(ctx_name);
	}

	for (TSqlParser::Execute_optionContext *opt : exec_options)
	{
		if (opt->RECOMPILE())
		{
			/* RECOMPILE option was specified; not processing any other options for now */
			exec_with_recompile = true;
			break;
		}
	}

	if (ctx_name) 
	{
		// Get the name of procedure being executed, and split up in parts
		name = ::getFullText(ctx_name);
		name_length = ctx_name->stop->getStopIndex() - ctx_name->start->getStartIndex() + 1;
		Assert(!name.empty());

		// Original position of the name
		namePos = ctx_name->start->getStartIndex();

		if (ctx_name->database)
		{
			db_name = stripQuoteFromId(ctx_name->database);
		}

		if (ctx_name->schema)
		{
			schema_name = stripQuoteFromId(ctx_name->schema);
		}

		if (ctx_name->procedure)
		{
			proc_name = stripQuoteFromId(ctx_name->procedure);
		}

		// Note: previous code performed rewriting here for procedure names with leading dots (EXEC ..proc1)
		// This is now performed in exitFunc_proc_name_server_database_schema() which is called via the mutator (previously, it wasn't).

		if ((!proc_name.empty() && pg_strncasecmp(proc_name.c_str(), "sp_", 3) == 0) &&
			(schema_name.empty() || pg_strcasecmp(schema_name.c_str(), "dbo") == 0))
		{
			/*
			 * For sp_ prefixed procedures remove database and schema portion if schema name is empty or dbo
			 * We do this because db.dbo.sp_proc should be searched in sys and master.dbo schema as well
			 */
			name.replace(name.begin(), name.end(), proc_name);
			name_length = proc_name.length();
		}
		else if (is_sp_proc(proc_name) && !schema_name.empty() && pg_strcasecmp(schema_name.c_str(), "sys") == 0)
		{
			/*
			 * These sys.sp_procs do not actually exists in sys schema
			 * We handle them as different statement in iterative executor
			 * so only keep the proc name and discard everything else
			 */
			name.replace(name.begin(), name.end(), proc_name);
			name_length = proc_name.length();
		}
	}

	if (!ctx_name && execute_statement) 
	{
		// LOCAL_ID can be placed on return_status and/or proc_var. choose the corresponding index, depending on whether return_status exists or not
		Assert(body->proc_var);
		name = ::getFullText(body->return_status ? body->LOCAL_ID()[1] : body->LOCAL_ID()[0]);
		Assert(!name.empty());

		namePos = body->proc_var->getStartIndex();
	}

	if (execute_statement) 
	{
		// Check for return status variable: EXEC @var = proc
		auto *localID = body->return_status ? body->LOCAL_ID()[0] : nullptr;
		if (localID)
		{
			return_code_dno = getVarno(localID);
		}
	}

	if (is_sp_proc(name))
	{
		// If this is one of the special stored procs, exit here
		return makeSpStatement(name, func_proc_args, lineno, return_code_dno);
	}

	// Build the statement
	PLtsql_stmt_exec *result = (PLtsql_stmt_exec *) makeNode(PLtsql_stmt_exec);
	result->cmd_type = PLTSQL_STMT_EXEC;
	result->lineno = lineno;
	result->is_call = true;
	result->return_code_dno = return_code_dno;
	result->paramno = 0;
	result->params = NIL;
	result->exec_with_recompile = exec_with_recompile;

	// Handle name parts
	if (!proc_name.empty())
	{
		result->proc_name = pstrdup(downcase_truncate_identifier(proc_name.c_str(), proc_name.length(), true));
	}
	else
		result->proc_name = pstrdup("");
	if (!schema_name.empty())
	{
		result->schema_name = pstrdup(downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true));
	}
	if (!db_name.empty())
 	{
		result->db_name = pstrdup(downcase_truncate_identifier(db_name.c_str(), db_name.length(), true));
 	}

	// Handle arguments
	if (func_proc_args)
	{
		argPos = func_proc_args->start->getStartIndex();
		std::vector<tsql_exec_param *> params;
		makeSpParams(func_proc_args, params);
		for (size_t i = 0; i < params.size(); i++) 
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}

	// For execute_body_batch, there was no EXEC[UTE] keyword, so 'EXEC ' will be prepended; 
	// must account for the resulting offset
	if (!execute_statement) 
	{
		namePos += fragment_EXEC_prefix.length();
		argPos  += fragment_EXEC_prefix.length();
	}

	// If there is a comment preceding the statement, startPos will be > 0
	namePos -= startPos;
	Assert(namePos >= 0);

	// Build the statement text
	std::stringstream ss;
	if (execute_statement) 
	{
		// In order for rewriting of the arguments to work correctly, they should be at the same position as in the original
		// SQL text. 
		ss << execKeywd;
	}
	else 
	{
		// For proc execution without EXECUTE, prepend 'EXEC '
		ss << fragment_EXEC_prefix;
	}
	int ssPos = ss.str().length();

	// Because whitespace and comments will be ignored by the logic below, spaces are added as needed 
	// to keep the tokens at the same offsets as originally; this is required for rewriting
	int spacesNeeded = (namePos - ssPos);

	ss << std::string(spacesNeeded, ' ');
	ssPos += spacesNeeded;

	ss << name;
	ssPos += name_length;

	if (func_proc_args) 
	{
		argPos -= startPos;
		spacesNeeded = (argPos - ssPos);
		Assert(spacesNeeded >= 0);

		ss << std::string(spacesNeeded, ' ');
		ssPos += spacesNeeded;

		ss << ::getFullText(func_proc_args);
	}

	if (exec_with_recompile)
	{
		/* 
		 * When displaying the query plan, indicate that EXECUTE ... WITH RECOMPILE was specified.
		 * This may be relevant for understanding the plan.
		 */
		ss << " /* EXECUTE WITH RECOMPILE */";
	}

	std::string expr_query = ss.str();
	result->expr = makeTsqlExpr(expr_query, false);

	return (PLtsql_stmt *) result;
}

PLtsql_stmt*
makeDbccCheckidentStatement(TSqlParser::Dbcc_statementContext *ctx)
{
	PLtsql_stmt_dbcc *stmt = makeNode(PLtsql_stmt_dbcc);

	std::string	new_reseed_value;
	std::string	input_str;
	int	i;
	char	*db_name = NULL;
	char	*schema_name = NULL;
	char	*table_name = NULL;
	char	*input_str_to_split;
	char	**splited_object_name;
	bool	is_reseed = true;
	bool	no_infomsgs = false;

	stmt->cmd_type = PLTSQL_STMT_DBCC;
	stmt->dbcc_stmt_type = PLTSQL_DBCC_CHECKIDENT;

	/* 
	 * FIXME: the table name and new value arguments can be local variables. The grammar supports this but 
	 * the processing below does not yet. These cases are currently caught in TsqlUnsupportedFeatureHandler 
	 * and a polite error message is raised. Consequently, we should never get here for those cases, and
	 * for clarity, the two Assert(0) statements are marking those locations which we should never arrive at. 
	 */
	if (ctx->dbcc_table_name())
	{
		if (ctx->dbcc_table_name()->table)
		{
			input_str = stripQuoteFromId(ctx->dbcc_table_name()->table);
		}
		else if (ctx->dbcc_table_name()->char_string())
		{
			input_str = ctx->dbcc_table_name()->char_string()->STRING()->getSymbol()->getText();
			if (input_str.length() <= 2)
				throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE,
					       	"Parameter 1 is incorrect for this DBCC statement",
					       	getLineAndPos(ctx->dbcc_table_name()));
			input_str = input_str.substr(1, input_str.length()-2);
		}
		else if (ctx->dbcc_table_name()->local_id())
		{
			// This is already caught in TsqlUnsupportedFeatureHandler, so we should not get here
			Assert(0);
		}

		if (ctx->RESEED())
		{
			if (ctx->checkident_new_value())
			{
				if (ctx->checkident_new_value()->local_id())
				{
					// This is already caught in TsqlUnsupportedFeatureHandler, so we should not get here
					Assert(0);
				}

				if (ctx->MINUS())
					stmt->dbcc_stmt_data.dbcc_checkident.new_reseed_value = pstrdup((ctx->checkident_new_value()->getText().insert(0,"-")).c_str());
				else
					stmt->dbcc_stmt_data.dbcc_checkident.new_reseed_value = pstrdup((ctx->checkident_new_value()->getText()).c_str());
			}
		}
		else if (ctx->NORESEED())
		{
			is_reseed = false;
		}

		if(ctx->dbcc_options())
		{
			if (pg_strcasecmp(::getFullText(ctx->dbcc_options()).c_str(), "NO_INFOMSGS") == 0)
			{
				no_infomsgs = true;
			}
			else
			{
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR,
					format_errmsg("\'%s\' is not a recognized option",
						::getFullText(ctx->dbcc_options()).c_str()),
							getLineAndPos(ctx->dbcc_options()));
			}
		}
	}

	input_str_to_split = pstrdup(input_str.c_str());

	/* strip trailing whitespace from input string */
	i = strlen(input_str_to_split);
	while (i > 0 && isspace((unsigned char) input_str_to_split[i - 1]))
		input_str_to_split[--i] = '\0';

	splited_object_name = split_object_name(input_str_to_split);
	db_name = !strcmp(splited_object_name[1], "")? NULL : splited_object_name[1];
	schema_name = !strcmp(splited_object_name[2], "")? NULL : splited_object_name[2];
	table_name = !strcmp(splited_object_name[3], "")? NULL : splited_object_name[3];

	if(db_name)
	{
		stmt->dbcc_stmt_data.dbcc_checkident.db_name = pstrdup(downcase_truncate_identifier(db_name, strlen(db_name), true));
		pfree(db_name);
	}
	if(schema_name)
	{
		stmt->dbcc_stmt_data.dbcc_checkident.schema_name = pstrdup(downcase_truncate_identifier(schema_name, strlen(schema_name), true));
		pfree(schema_name);
	}
	if(table_name)
	{
		stmt->dbcc_stmt_data.dbcc_checkident.table_name = pstrdup(downcase_truncate_identifier(table_name, strlen(table_name), true));
		pfree(table_name);
	}
	stmt->dbcc_stmt_data.dbcc_checkident.is_reseed = is_reseed;
	stmt->dbcc_stmt_data.dbcc_checkident.no_infomsgs = no_infomsgs;

	pfree(splited_object_name);
	pfree(input_str_to_split);

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

// helper function to create target row
PLtsql_row *
create_select_target_row(const char *refname, size_t nfields, int lineno)
{
	/* prepare target if it is not ready */
	PLtsql_row *target = makeNode(PLtsql_row);
	target->dtype = PLTSQL_DTYPE_ROW;
	target->refname = (char *) refname;
	target->lineno = lineno;
	target->rowtupdesc = NULL;
	target->nfields = nfields;
	target->fieldnames = (char **) palloc(sizeof(char *) * target->nfields);
	target->varnos = (int *) palloc(sizeof(int) * target->nfields);
	return target;
}

// Add target column to target row for assignment
void add_assignment_target_field(PLtsql_row *target, antlr4::tree::TerminalNode *localId, size_t idx)
{
	std::string targetText = getFullText(localId);
	const char *nameLookup = downcase_truncate_identifier(targetText.c_str(), targetText.length(), true);
	PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, nameLookup, nullptr, nullptr, nullptr);
	if (!nse)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("\"%s\" is not a known variable", targetText.c_str()), getLineAndPos(localId));

	target->varnos[idx] = nse->itemno;
	if (nse->itemno >= 0 && nse->itemno < pltsql_nDatums)
	{
		PLtsql_var *var = (PLtsql_var *) pltsql_Datums[nse->itemno];
		target->fieldnames[idx] = var->refname;
	}
	else
		target->fieldnames[idx] = NULL;

	// DECLARE @v=0; SELECT @v+=1, @v+=2;
	// In tsql, @v will have 3 because @v+=1 and @v+=2 is executed sequentially. We cannot support this case.
	for (size_t i=0; i<idx; ++i)
		if (target->varnos[i] == nse->itemno)
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("Babelfish does not support assignment to the same variable in SELECT. variable name: \"%s\"", targetText.c_str()), getLineAndPos(localId));
}

void process_execsql_destination_select(TSqlParser::Select_statement_standaloneContext* ctx, PLtsql_stmt_execsql *stmt)
{
	TSqlParser::Query_specificationContext *qctx = get_query_specification(ctx->select_statement());
	Assert(qctx);

	/* check select stmt has INTO-clause */
	if (qctx->INTO()) {
		// FIXME: we need a special handling for INTO-clause.
		return;
	}

	/* check select elem has assingment */
	PLtsql_row *target = NULL;

	Assert(qctx->select_list());
	std::vector<TSqlParser::Select_list_elemContext *> select_elems = qctx->select_list()->select_list_elem();
	for (size_t i=0; i<select_elems.size(); ++i)
	{
		TSqlParser::Select_list_elemContext *elem = select_elems[i];

		if (elem->EQUAL() || elem->assignment_operator())
		{
			if (i>0 && !target) /* one of preceeding elems doesn't have destination */
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "A SELECT statement that assigns a value to a variable must not be combined with data-retrieval operations", getLineAndPos(elem));

			if (!target)
				target = create_select_target_row("(select target)", select_elems.size(), getLineNo(elem));

			add_assignment_target_field(target, elem->LOCAL_ID(), i);

			if (elem->EQUAL())
			{
				/*
				 * In PG main parser, @a=expr will be treated as a boolean expression to compare @a and expr. This is different T-SQL expected.
				 * We have re-written it as @a = sys.pltsql_assign_var(dno, expr) (check process_query_specification) so that appropriate result 
				 * of expr is assigned to destination var dynamically and now we just need to remove '@a=' from the query string so that main parser 
				 * will return the expected result.
				 */
				removeTokenStringFromQuery(stmt->sqlstmt, elem->LOCAL_ID(), ctx);
				removeTokenStringFromQuery(stmt->sqlstmt, elem->EQUAL(), ctx);
			}
			else
			{
				Assert(elem->assignment_operator());

				/* 
				 * select with assignment_operator must be re-written already, check process_query_specification.
				 * For example,  @var += expr is already re-written to @var += sys.pltsql_assign_var(dno, "@var" + (expr))
				 * Now, We'll rewrite the query similar with EQUAL() but we need to remove '@var +=' from query string.
				 */
				removeTokenStringFromQuery(stmt->sqlstmt, elem->LOCAL_ID(), ctx);
				removeCtxStringFromQuery(stmt->sqlstmt, elem->assignment_operator(), ctx);
			}
		}
		else
		{
			if (target) /* one of preceeding elems has a destination */
				throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "A SELECT statement that assigns a value to a variable must not be combined with data-retrieval operations", getLineAndPos(elem));
		}
	}

	if (target)
	{
		pltsql_adddatum((PLtsql_datum *) target);

		stmt->target = (PLtsql_variable *)target;
		stmt->is_tsql_select_assign_stmt = true;
	}
	else
		stmt->need_to_push_result = true;
}

void process_execsql_destination_update(TSqlParser::Update_statementContext *uctx, PLtsql_stmt_execsql *stmt)
{
	/*
	 * If UPDATE statement has SET to local varialbe, we will rewrite a query with RETURNING and set destination
	 * i.e. "UPDATE t SET col=1, @var=2" => "UPDATE t SET col=1 RETURNING 2" and the result will be assigned to @var.
	 */
	size_t target_row_size = 0;
	bool has_combined_variable_and_column_update = false;
	for (auto elem : uctx->update_elem())
	{
		if (elem->LOCAL_ID())
		{
			++target_row_size;
			if (elem->full_column_name())
				has_combined_variable_and_column_update = true;
		}
	}

	if (target_row_size == uctx->update_elem().size() && !has_combined_variable_and_column_update)
	{
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "UPDATE statement with variables without table update is not yet supported", getLineAndPos(uctx));
	}

	if (target_row_size > 0)
	{
		PLtsql_row *target = create_select_target_row("(select target)", target_row_size, getLineNo(uctx->SET()));
		StringInfoData ds;
		initStringInfo(&ds);
		appendStringInfo(&ds, "RETURNING ");
		size_t returning_col_cnt = 0;
		bool comma_carry_over = false; /* true if the prev comma is already removed */

		std::vector<TSqlParser::Update_elemContext *> elems = uctx->update_elem();
		for (size_t i=0; i<elems.size(); ++i)
		{
			auto elem = elems[i];
			if (elem->LOCAL_ID())
			{
				const char *nameStr = downcase_truncate_identifier(::getFullText(elem->LOCAL_ID()).c_str(), ::getFullText(elem->LOCAL_ID()).length(), true);
				PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, nameStr, nullptr, nullptr, nullptr);
				PLtsql_var *var = (PLtsql_var *) pltsql_Datums[nse->itemno];

				add_assignment_target_field(target, elem->LOCAL_ID(), returning_col_cnt);

				if (returning_col_cnt > 0)
					appendStringInfo(&ds, ", ");
				++returning_col_cnt;

				if (elem->EQUAL(0) && elem->full_column_name())
				{
					/* "SET @a=col=expr" => "SET col=expr ... RETURNING sys.pltsql_assign_var(dno, cast(expr as type))" */
					appendStringInfo(&ds, "sys.pltsql_assign_var(%d, %s)",
										nse->itemno,
										rewrite_assignment_expression(var, elem->expression()));

					removeTokenStringFromQuery(stmt->sqlstmt, elem->LOCAL_ID(), uctx);
					removeTokenStringFromQuery(stmt->sqlstmt, elem->EQUAL(0), uctx);
				}
				else if(elem->EQUAL(0) && elem->expression())
				{
					/* "SET @a=expr, col=expr2" => "SET col=expr2 ... RETURNING sys.pltsql_assign_var(dno, cast(expr as type))" */
					appendStringInfo(&ds, "sys.pltsql_assign_var(%d, %s)",
										nse->itemno,
										rewrite_assignment_expression(var, elem->expression()));

					handle_local_ids_for_expression(elem->expression());
					removeTokenStringFromQuery(stmt->sqlstmt, elem->LOCAL_ID(), uctx);
					removeTokenStringFromQuery(stmt->sqlstmt, elem->EQUAL(0), uctx);
					removeCtxStringFromQuery(stmt->sqlstmt, elem->expression(), uctx);
				}
				else if(elem->assignment_operator() && elem->expression())
				{
					/* "SET @a+=expr, col=expr2" => "SET col=expr2 ... RETURNING sys.pltsql_assign_var(dno, "@var" + cast((expr) as type))" */
					tree::TerminalNode *anode = nullptr;

					if (elem->assignment_operator())
					{
						if (elem->assignment_operator()->PLUS_ASSIGN())
							anode = elem->assignment_operator()->PLUS_ASSIGN();
						else if (elem->assignment_operator()->MINUS_ASSIGN())
							anode = elem->assignment_operator()->MINUS_ASSIGN();
						else if (elem->assignment_operator()->MULT_ASSIGN())
							anode = elem->assignment_operator()->MULT_ASSIGN();
						else if (elem->assignment_operator()->DIV_ASSIGN())
							anode = elem->assignment_operator()->DIV_ASSIGN();
						else if (elem->assignment_operator()->MOD_ASSIGN())
							anode = elem->assignment_operator()->MOD_ASSIGN();
						else if (elem->assignment_operator()->AND_ASSIGN())
							anode = elem->assignment_operator()->AND_ASSIGN();
						else if (elem->assignment_operator()->XOR_ASSIGN())
							anode = elem->assignment_operator()->XOR_ASSIGN();
						else if (elem->assignment_operator()->OR_ASSIGN())
							anode = elem->assignment_operator()->OR_ASSIGN();
						else
							Assert(0);
					}
					appendStringInfo(&ds, "sys.pltsql_assign_var(%d, %s %s %s)",
										nse->itemno,
										delimitIfAtAtUserVarName(::getFullText(elem->LOCAL_ID())).c_str(),
										rewrite_assign_operator(anode),
										rewrite_assignment_expression(var, elem->expression()));

					handle_local_ids_for_expression(elem->expression());
					removeTokenStringFromQuery(stmt->sqlstmt, elem->LOCAL_ID(), uctx);
					removeCtxStringFromQuery(stmt->sqlstmt, elem->assignment_operator(), uctx);
					removeCtxStringFromQuery(stmt->sqlstmt, elem->expression(), uctx);
				}
				else
				{
					/* Syntax error should already be handled. */
					Assert(0);
				}

				// Conceptually we have to remove any nearest COMMA.
				// But code is little bit dirty to handle some corner cases (the first few elems are removed or the last few elems are removed)
				if ((i==0 || comma_carry_over) && i<uctx->COMMA().size())
				{
					/* we have to remove next COMMA because it is the first elem or the prev COMMA is already removed */
					removeTokenStringFromQuery(stmt->sqlstmt, uctx->COMMA(i), uctx);
					comma_carry_over = true;
				}
				else if (i-1<uctx->COMMA().size())
				{
					/* remove prev COMMA by default */
					removeTokenStringFromQuery(stmt->sqlstmt, uctx->COMMA(i-1), uctx);
				}

			}
			else
				comma_carry_over = false;
		}

		/*
		 * Should remove semi colon before appending RETURNING clause. Otherwise syntax
		 * error will be thrown.
		 */
		if (uctx->SEMI())
		{
			removeTokenStringFromQuery(stmt->sqlstmt, uctx->SEMI(), uctx);
		}

		pltsql_adddatum((PLtsql_datum *) target);

		stmt->target = (PLtsql_variable *)target;
		stmt->is_tsql_select_assign_stmt = true;

		StringInfoData ds2;
		initStringInfo(&ds2);
		appendStringInfo(&ds2, "%s %s", stmt->sqlstmt->query, ds.data);
		stmt->sqlstmt->query = pstrdup(ds2.data);
	}
}

/*
 * UPDATE/DELETE ... WHERE CURRENT OF cursor: remember which cursor the
 * statement refers to, and give that cursor the hidden variables that hold
 * the identity of the row it is positioned on.
 */
template <class T>
static void
process_execsql_current_of(T *ctx, PLtsql_stmt_execsql *stmt)
{
	if (!ctx->CURRENT())
		return;

	if (ctx->GLOBAL())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "GLOBAL CURSOR is not supported yet", getLineAndPos(ctx->GLOBAL()));
	/* a cursor variable can show up as cursor_name or as cursor_var */
	auto name = ctx->cursor_var ? ctx->cursor_var->getText() : stripQuoteFromId(::getFullText(ctx->cursor_name()));
	const char *lookup_name = downcase_truncate_identifier(name.c_str(), name.length(), true);

	/*
	 * An unknown cursor is reported when the statement runs (see
	 * pltsql_current_of_post_analyze), so that the error ends only that
	 * statement and not the whole batch.
	 */
	if (!pltsql_ns_lookup(pltsql_ns_top(), false, lookup_name, nullptr, nullptr, nullptr))
		return;

	PLtsql_var *curvar = lookup_cursor_variable(name.c_str());

	if (!curvar->cursor_current_of)
	{
		struct { const char *suffix; Oid typoid; int *dno; } hidden[] = {
			{"##current_of_ctid", TIDOID, &curvar->cursor_cof_ctid_dno},
			{"##current_of_xmin", XIDOID, &curvar->cursor_cof_xmin_dno},
			{"##current_of_tableoid", OIDOID, &curvar->cursor_cof_relid_dno}
		};

		for (auto &h : hidden)
		{
			std::string varname = std::string(curvar->refname) + h.suffix;
			PLtsql_variable *var = pltsql_build_variable(pstrdup(varname.c_str()), getLineNo(ctx),
				pltsql_build_datatype(h.typoid, -1, InvalidOid, NULL), false);

			*h.dno = var->dno;
		}
		curvar->cursor_current_of = true;
	}

	stmt->is_current_of = true;
	stmt->current_of_curvar = curvar->dno;
}

void process_execsql_destination(TSqlParser::Dml_statementContext *ctx, PLtsql_stmt_execsql *stmt)
{
	Assert(ctx);
	Assert(stmt);

	if (ctx->select_statement_standalone())
	{
		process_execsql_destination_select(ctx->select_statement_standalone(), stmt);
	}
	else if (ctx->update_statement())
	{
		process_execsql_destination_update(ctx->update_statement(), stmt);
		process_execsql_current_of(ctx->update_statement(), stmt);
	}
	else if (ctx->delete_statement())
	{
		process_execsql_current_of(ctx->delete_statement(), stmt);
	}
}

static bool check_freetext_predicate(TSqlParser::Search_conditionContext *ctx, List **column_name)
{
	if (ctx && ctx->predicate_br().size() > 0)
	{
		for (auto pred : ctx->predicate_br())
		{
			if (pred && pred->predicate() && pred->predicate()->freetext_predicate())
			{
				if(pred->predicate()->freetext_predicate()->full_column_name().size() > 0)
				{
					for(auto col : pred->predicate()->freetext_predicate()->full_column_name())
					{
						if(col && col->column_name)
						{
							std::string str = ::getFullText(col->column_name);
							if(str[0] == '"')
							{
								str = stripQuoteFromId(str);
								ereport(ERROR,
									(errcode(ERRCODE_INVALID_OBJECT_DEFINITION),
										errmsg("Incorrect syntax near \'%s\'.",
											str.c_str())));
							}
							char *c_string  = pstrdup(str.c_str());
							*column_name = lappend(*column_name, c_string);
						}
					}
				}
				return true;
			}
			if (pred && pred->search_condition()) 
			{
				if (check_freetext_predicate(pred->search_condition(), column_name))
				return true;
			}
		}
    	}
   	 return false;
}

static void post_process_table_source(TSqlParser::Table_source_itemContext *ctx, PLtsql_expr *expr, ParserRuleContext *baseCtx, List *column_name, bool is_freetext_predicate)
{
	for (auto cctx : ctx->table_source_item())
		post_process_table_source(cctx, expr, baseCtx, column_name, is_freetext_predicate);

	std::string table_name = extractTableName(nullptr, ctx);

	for (auto wctx : ctx->with_table_hints())
	{
		if (!wctx->sample_clause())
			extractTableHints(wctx, table_name);
		removeCtxStringFromQuery(expr, wctx, baseCtx);
	}

	for (auto actx : ctx->as_table_alias())
	{
		std::string alias_name = ::getFullText(actx->table_alias()->id());
		if (!table_name.empty() && !alias_name.empty())
		{
			alias_to_table_mapping[alias_name] = table_name;
			table_to_alias_mapping[table_name] = alias_name;
		}
		if (actx->table_alias()->with_table_hints())
		{
			if (!actx->table_alias()->with_table_hints()->sample_clause())
				extractTableHints(actx->table_alias()->with_table_hints(), alias_name);
			removeCtxStringFromQuery(expr, actx->table_alias()->with_table_hints(), baseCtx);
		}
	}

	if (!table_name.empty())
	{
		if (table_to_alias_mapping.find(table_name) != table_to_alias_mapping.end())
			table_name = table_to_alias_mapping[table_name];
		num_of_tables++;
		if (!table_names.empty())
			table_names += " ";
		table_names += table_name;
	}

	if (ctx->join_hint())
	{
		if (enable_hint_mapping && num_of_tables > 1)
		{
			leading_hint = "Leading(" + table_names + ")";
			extractJoinHint(ctx->join_hint(), table_names);
		}
		removeCtxStringFromQuery(expr, ctx->join_hint(), baseCtx);
	}

	/* check for freetext predicate CONTAINS() */
	if (is_freetext_predicate)
	{
		std::string schema_name = extractSchemaName(nullptr, ctx);

		/* Use the alias name if available, otherwise use the original table name */
		if (alias_to_table_mapping.find(table_name) != alias_to_table_mapping.end())
			table_name = alias_to_table_mapping[table_name];

		const char *t_name = downcase_truncate_identifier(table_name.c_str(), table_name.length(), true);
		const char *s_name = downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true);

		/* Check if full-text index exists for the table, if not throw an error */
		if (!check_fulltext_exist(const_cast<char *>(s_name), const_cast<char *>(t_name), const_cast<List *>(column_name)))
			throw PGErrorWrapperException(ERROR, ERRCODE_RAISE_EXCEPTION, format_errmsg("Cannot use a CONTAINS or FREETEXT predicate on table or indexed view '%s' because it is not full-text indexed.", table_name.c_str()), getLineAndPos(ctx));
	}
}

void process_execsql_remove_unsupported_tokens(TSqlParser::Dml_statementContext *ctx, PLtsql_expr_query_mutator *exprMutator)
{
	PLtsql_expr * sqlstmt = exprMutator->expr;
	if (ctx->insert_statement())
	{
		auto ictx = ctx->insert_statement();
		if (ictx->with_table_hints() && ictx->with_table_hints()->WITH()) // table hints
		{
			if (!ictx->with_table_hints()->sample_clause() && ictx->ddl_object())
			{
				std::string table_name = extractTableName(ictx->ddl_object(), nullptr);
				extractTableHints(ictx->with_table_hints(), table_name);
			}
			removeCtxStringFromQuery(sqlstmt, ictx->with_table_hints(), exprMutator->ctx);
		}
		if (ictx->option_clause()) // query hints
		{
			removeCtxStringFromQuery(sqlstmt, ictx->option_clause(), exprMutator->ctx);
			extractQueryHintsFromOptionClause(ictx->option_clause());
		}
	}
	else if (ctx->update_statement())
	{
		auto uctx = ctx->update_statement();
		if (uctx->table_sources())
			for (auto tctx : uctx->table_sources()->table_source_item()) // from-clause (to remove hints)
				post_process_table_source(tctx, sqlstmt, exprMutator->ctx);
		if (uctx->with_table_hints()) // table hints
		{
			if (!uctx->with_table_hints()->sample_clause() && uctx->ddl_object())
			{
				std::string table_name = extractTableName(uctx->ddl_object(), nullptr);
				extractTableHints(uctx->with_table_hints(), table_name);
			}
			removeCtxStringFromQuery(sqlstmt, uctx->with_table_hints(), exprMutator->ctx);
		}
		if (uctx->option_clause()) // query hints
		{
			removeCtxStringFromQuery(sqlstmt, uctx->option_clause(), exprMutator->ctx);
			extractQueryHintsFromOptionClause(uctx->option_clause());
		}
	}
	else if (ctx->delete_statement())
	{
		auto dctx = ctx->delete_statement();
		if (dctx->table_sources())
		{
			for (auto tctx : dctx->table_sources()->table_source_item()) // from-clause (to remove hints)
				post_process_table_source(tctx, sqlstmt, exprMutator->ctx);
		}
		if (dctx->delete_statement_from()->table_alias() && dctx->delete_statement_from()->table_alias()->with_table_hints())
		{
			if (!dctx->delete_statement_from()->table_alias()->with_table_hints()->sample_clause()) 
			{
				std::string table_name = ::getFullText(dctx->delete_statement_from()->table_alias()->id());
				extractTableHints(dctx->delete_statement_from()->table_alias()->with_table_hints(), table_name);
			}
			removeCtxStringFromQuery(sqlstmt, dctx->delete_statement_from()->table_alias()->with_table_hints(), exprMutator->ctx);
		}
		if (dctx->with_table_hints()) // table hints
		{
			if (!dctx->with_table_hints()->sample_clause() && dctx->delete_statement_from()->ddl_object()) 
			{
				std::string table_name = extractTableName(dctx->delete_statement_from()->ddl_object(), nullptr);
				extractTableHints(dctx->with_table_hints(), table_name);
			}
			removeCtxStringFromQuery(sqlstmt, dctx->with_table_hints(), exprMutator->ctx);
		}
		if (dctx->option_clause()) // query hints
		{
			removeCtxStringFromQuery(sqlstmt, dctx->option_clause(), exprMutator->ctx);
			extractQueryHintsFromOptionClause(dctx->option_clause());
		}
	}
	else if (ctx->merge_statement())
	{
		auto mctx = ctx->merge_statement();
		post_process_merge_statement(mctx, sqlstmt, exprMutator);
		if (mctx->with_table_hints()) // target table hints
		{
			if (!mctx->with_table_hints()->sample_clause() && mctx->ddl_object())
			{
				std::string table_name = extractTableName(mctx->ddl_object(), nullptr);
				extractTableHints(mctx->with_table_hints(), table_name);
			}
			removeCtxStringFromQuery(sqlstmt, mctx->with_table_hints(), exprMutator->ctx);
		}
		if (mctx->table_sources()) // USING clause (to remove hints)
			for (auto tctx : mctx->table_sources()->table_source_item())
				post_process_table_source(tctx, sqlstmt, exprMutator->ctx);
		if (mctx->option_clause()) // query hints
		{
			removeCtxStringFromQuery(sqlstmt, mctx->option_clause(), exprMutator->ctx);
			extractQueryHintsFromOptionClause(mctx->option_clause());
		}
	}
}

/*
 * Rewrite T-SQL MERGE into PostgreSQL MERGE syntax:
 *   - MERGE <target>           => MERGE INTO <target>
 *   - SET <alias>.<col> = ...  => SET <col> = ...
 *   - SET <col> += <expr>      => SET <col> = <col> + (<expr>)
 * Everything else (WHEN [NOT] MATCHED [BY SOURCE|TARGET] variants,
 * AND conditions, DEFAULT VALUES, ...) is already valid PG MERGE syntax.
 */
static void post_process_merge_statement(TSqlParser::Merge_statementContext *mctx, PLtsql_expr *sqlstmt, PLtsql_expr_query_mutator *exprMutator)
{
	/* PG requires INTO; T-SQL allows omitting it */
	if (!mctx->INTO())
		rewritten_query_fragment.emplace(std::make_pair(mctx->MERGE()->getSymbol()->getStartIndex(),
			std::make_pair(::getFullText(mctx->MERGE()), ::getFullText(mctx->MERGE()) + " INTO")));

	for (auto wctx : mctx->when_matches())
	{
		if (wctx->merge_matched() && wctx->merge_matched()->UPDATE())
		{
			for (auto elem : wctx->merge_matched()->update_elem_merge())
			{
				auto fcn = elem->full_column_name();
				std::string colText;
				if (fcn && fcn->column_name)
				{
					colText = ::getFullText(fcn->column_name);
					/* PG does not accept alias-qualified columns on the SET side */
					if (!fcn->DOT().empty())
						rewritten_query_fragment.emplace(std::make_pair(fcn->start->getStartIndex(),
							std::make_pair(::getFullText(fcn), colText)));
				}

				/* compound assignment: SET c += expr => SET c = c + (expr) */
				if (elem->assignment_operator() && !colText.empty() && elem->expression())
				{
					auto op = elem->assignment_operator();
					std::string opText = ::getFullText(op);
					std::string opchar = opText.substr(0, opText.size() - 1);
					rewritten_query_fragment.emplace(std::make_pair(op->start->getStartIndex(),
						std::make_pair(opText, std::string("= ") + colText + " " + opchar + " (")));
					rewritten_query_fragment.emplace(std::make_pair(elem->expression()->stop->getStopIndex() + 1,
						std::make_pair("", ")")));
				}
			}
		}
	}
}

static void
post_process_column_constraint(TSqlParser::Column_constraintContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->UNIQUE())
		rewritten_query_fragment.emplace(std::make_pair(ctx->UNIQUE()->getSymbol()->getStopIndex()+1 , std::make_pair("", " NULLS NOT DISTINCT")));
	if (ctx && ctx->clustered() && ctx->clustered()->CLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->CLUSTERED(), baseCtx);
	if (ctx && ctx->clustered() && ctx->clustered()->NONCLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->NONCLUSTERED(), baseCtx);
	if (ctx->with_index_options())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->with_index_options(), baseCtx);

	if (ctx && ctx->for_replication())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->for_replication(), baseCtx);
}

static void
post_process_inline_index(TSqlParser::Inline_indexContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->ON())
	{
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->ON(), baseCtx);
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->storage_partition_clause()[0], baseCtx);
	}

	if (ctx->FILESTREAM_ON())
	{
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->FILESTREAM_ON(), baseCtx);
		size_t idx = ctx->ON() ? 1 : 0; // if ON() exists, the second storage_partition_clause belongs to filestream
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->storage_partition_clause()[idx], baseCtx);
	}

	if (ctx->clustered() && ctx->clustered()->CLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->CLUSTERED(), baseCtx);
	if (ctx->clustered() && ctx->clustered()->NONCLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->NONCLUSTERED(), baseCtx);
	if (ctx->with_index_options())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->with_index_options(), baseCtx);
}

static void
post_process_special_column_option(TSqlParser::Special_column_optionContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->for_replication())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->for_replication(), baseCtx);
	if (ctx->SPARSE())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->SPARSE(), baseCtx);
	if (ctx->FILESTREAM())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->FILESTREAM(), baseCtx);
	if (ctx->ROWGUIDCOL())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->ROWGUIDCOL(), baseCtx);
}

static void
post_process_column_definition(TSqlParser::Column_definitionContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	/*
	 * T-SQL allows TIMESTAMP datatype without column name in create/alter table/type
	 * statement and internally assumes "timestamp" as column name. So here if
	 * we find TIMESTAMP token then we will prepend "timestamp" as a column name
	 * in the column definition.
	 */
	if (ctx->TIMESTAMP())
		rewritten_query_fragment.emplace(std::make_pair(ctx->TIMESTAMP()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->TIMESTAMP()), "timestamp " + ::getFullText(ctx->TIMESTAMP()))));

 	/*
	* PG doesn't allow for TIME/DATETIME2/DATETIMEOFFSET to be declared with precision 7, but this is permitted in TSQL.
	* In order to get around this, remove the scale factor so that the typmod is set to -1 (default). Luckily,
	* in TSQL the default scale is also 7, so we can re-add the decimal digits to meet the scale factor on the return side.
	*/
	if (pg_strncasecmp(::getFullText(ctx->data_type()).c_str(), "TIME(7)", 7) == 0)
		rewritten_query_fragment.emplace(std::make_pair(ctx->data_type()->start->getStartIndex(), std::make_pair(::getFullText(ctx->data_type()), "TIME")));
	if (pg_strncasecmp(::getFullText(ctx->data_type()).c_str(), "DATETIME2(7)", 12) == 0)
		rewritten_query_fragment.emplace(std::make_pair(ctx->data_type()->start->getStartIndex(), std::make_pair(::getFullText(ctx->data_type()), "DATETIME2")));
	if (pg_strncasecmp(::getFullText(ctx->data_type()).c_str(), "DATETIMEOFFSET(7)", 17) == 0)
		rewritten_query_fragment.emplace(std::make_pair(ctx->data_type()->start->getStartIndex(), std::make_pair(::getFullText(ctx->data_type()), "DATETIMEOFFSET")));
	 
	if (ctx->inline_index())
		post_process_inline_index(ctx->inline_index(), stmt, baseCtx);

	for (auto cctx : ctx->column_constraint())
		post_process_column_constraint(cctx, stmt, baseCtx);

	for (auto sctx : ctx->special_column_option())
		post_process_special_column_option(sctx, stmt, baseCtx);

	if (ctx->for_replication())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->for_replication(), baseCtx);

	if (ctx->ROWGUIDCOL())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->ROWGUIDCOL(), baseCtx);
}

static void
post_process_table_constraint(TSqlParser::Table_constraintContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->UNIQUE())
		rewritten_query_fragment.emplace(std::make_pair(ctx->UNIQUE()->getSymbol()->getStopIndex()+1 , std::make_pair("", " NULLS NOT DISTINCT")));
	if (ctx->clustered() && ctx->clustered()->CLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->CLUSTERED(), baseCtx);
	if (ctx->clustered() && ctx->clustered()->NONCLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->NONCLUSTERED(), baseCtx);
	if (ctx->with_index_options())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->with_index_options(), baseCtx);

	for (auto frctx : ctx->for_replication())
		removeCtxStringFromQuery(stmt->sqlstmt, frctx, baseCtx);

	if (ctx->ON())
	{
		Assert(ctx->storage_partition_clause());
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->ON(), baseCtx);
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->storage_partition_clause(), baseCtx);
	}
}

static bool
post_process_create_table(TSqlParser::Create_tableContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	/*
	 * visit subclauses and remove unsupported options by backend (assuming corresponding error is already thrown for bbf unsupported error.
	 * we need to handle following keyword options in CREATE-TABLE
	 *  1. filegroup, partitioning scheme, filestream (ON/TEXTIMAGE_ON/FILESTREAM_ON clause)
	 *  2. CLUSTERED/NONCLUSTERED index
	 */

	if (ctx->column_def_table_constraints())
	{
		for (auto cdtctx : ctx->column_def_table_constraints()->column_def_table_constraint())
		{
			if (cdtctx->column_definition())
				post_process_column_definition(cdtctx->column_definition(), stmt, baseCtx);

			if (cdtctx->table_constraint())
				post_process_table_constraint(cdtctx->table_constraint(), stmt, baseCtx);
		}
	}

	// remove storage_partition from query string
	for (auto cctx : ctx->create_table_options())
	{
		if (cctx->ON())
		{
			Assert(cctx->storage_partition_clause());
			/* remove storage_partition_clause only if it's not partitioning clause */
			if (cctx->storage_partition_clause()->id().size() != 2)
			{
				removeTokenStringFromQuery(stmt->sqlstmt, cctx->ON(), baseCtx);
				removeCtxStringFromQuery(stmt->sqlstmt, cctx->storage_partition_clause(), baseCtx);
			}
		}
		else if (cctx->TEXTIMAGE_ON())
		{
			Assert(cctx->storage_partition_clause());
			removeTokenStringFromQuery(stmt->sqlstmt, cctx->TEXTIMAGE_ON(), baseCtx);
			removeCtxStringFromQuery(stmt->sqlstmt, cctx->storage_partition_clause(), baseCtx);
		}
		else if (cctx->FILESTREAM_ON())
		{
			Assert(cctx->storage_partition_clause());
			removeTokenStringFromQuery(stmt->sqlstmt, cctx->FILESTREAM_ON(), baseCtx);
			removeCtxStringFromQuery(stmt->sqlstmt, cctx->storage_partition_clause(), baseCtx);
		}
	}

	// visit options in column definition
	for (auto cdctx : ctx->column_definition())
		post_process_column_definition(cdctx, stmt, baseCtx);

	// viist options in index specification
	for (auto ictx : ctx->inline_index())
	{
		post_process_inline_index(ictx, stmt, baseCtx);
	}

	for (auto ictx : ctx->table_constraint())
	{
		post_process_table_constraint(ictx, stmt, baseCtx);
	}
	return false;
}

static bool
post_process_alter_table(TSqlParser::Alter_tableContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	/*
	 * BABEL-5975: the bbf_original_rel_name / bbf_original_name options are
	 * reserved for Babelfish's internal storage of original (long/mixed-case)
	 * identifiers. A user must not be able to set them via
	 * ALTER TABLE ... SET (<option> = <value>) (which reaches here as a
	 * file_table_option). Reject it with the same "reserved for internal
	 * Babelfish use" error the PG-endpoint guard raises, so both endpoints
	 * report a consistent message.
	 */
	for (auto ftoctx : ctx->file_table_option())
	{
		if (ftoctx->id())
		{
			std::string optname = stripQuoteFromId(ftoctx->id());

			if (pg_strcasecmp(optname.c_str(), ATTOPTION_BBF_ORIGINAL_TABLE_NAME) == 0 ||
				pg_strcasecmp(optname.c_str(), ATTOPTION_BBF_ORIGINAL_NAME) == 0 ||
				pg_strcasecmp(optname.c_str(), ATTOPTION_BBF_TABLE_CREATE_DATE) == 0)
				throw PGErrorWrapperException(ERROR, ERRCODE_INSUFFICIENT_PRIVILEGE,
											  format_errmsg("relation option \"%s\" is reserved for internal Babelfish use and cannot be set", optname.c_str()),
											  getLineAndPos(ftoctx->id()));
		}
	}

	if (ctx->column_def_table_constraints())
	{
		for (auto cdtctx : ctx->column_def_table_constraints()->column_def_table_constraint())
		{
			if (cdtctx->column_definition())
				post_process_column_definition(cdtctx->column_definition(), stmt, baseCtx);

			if (cdtctx->table_constraint())
				post_process_table_constraint(cdtctx->table_constraint(), stmt, baseCtx);
		}
	}

	// visit options in column definition
	if (ctx->column_definition())
		post_process_column_definition(ctx->column_definition(), stmt, baseCtx);

	if (ctx->special_column_option())
		post_process_special_column_option(ctx->special_column_option(), stmt, baseCtx);

	if (ctx->FILESTREAM_ON())
	{
		return true; // not an effective stmt. make this stmt NOP
	}

	if (ctx->ADD())
	{
		if (ctx->WITH())
		{
			Assert(ctx->CHECK().size() == 1 || ctx->NOCHECK().size() == 1);
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->WITH(), baseCtx);
			for (auto node : ctx->CHECK())
				removeTokenStringFromQuery(stmt->sqlstmt, node, baseCtx);
			for (auto node : ctx->NOCHECK())
				removeTokenStringFromQuery(stmt->sqlstmt, node, baseCtx);
		}
	}

	if (ctx->CONSTRAINT())
	{
		return true; // not an effective stmt. make this stmt NOP
	}

	return false;
}

std::tuple<std::string, std::string, std::string> 
getDatabaseSchemaAndTableName(TSqlParser::Table_nameContext* tctx)
{
	std::string table_name = "";
	std::string schema_name = "";
	std::string db_name = "";

	if (tctx->database)
		db_name = stripQuoteFromId(tctx->database);
	if (tctx->schema)
		schema_name = stripQuoteFromId(tctx->schema);
	if (tctx->table)
		table_name = stripQuoteFromId(tctx->table);

	return std::make_tuple(downcase_truncate_identifier(db_name.c_str(), db_name.length(), true),
	                        downcase_truncate_identifier(schema_name.c_str(), schema_name.length(), true),
	                        downcase_truncate_identifier(table_name.c_str(), table_name.length(), true));
}

PLtsql_stmt *
makeCreatePartitionFunction(TSqlParser::Create_partition_functionContext *ctx)
{
	PLtsql_stmt_partition_function *stmt = (PLtsql_stmt_partition_function *) makeNode(PLtsql_stmt_partition_function);
	std::string typeStr = ::getFullText(ctx->data_type());
	PLtsql_type *type = parse_datatype(typeStr.c_str(), 0);

	if (ctx->collation())
		stmt->collation = pstrdup(getFullText(ctx->collation()->id()).c_str());
	else
		stmt->collation = NULL;
	stmt->function_name = pstrdup(stripQuoteFromId(ctx->id()).c_str());
	stmt->datatype = type;
	stmt->lineno = getLineNo(ctx);
	stmt->cmd_type = PLTSQL_STMT_PARTITION_FUNCTION;
	stmt->is_create = true;
	/* TODO: Support LEFT boundary option with partition function */
	stmt->is_right = true; 

	List *arg_list = NIL;
	if (ctx->expression_list())
	{
		for (auto expr : ctx->expression_list()->exp)
		{
			arg_list = lappend(arg_list, makeTsqlExpr(expr, true));
		}

	}
	stmt->args = arg_list;

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeDropPartitionFunction(TSqlParser::Drop_partition_functionContext *ctx)
{
	PLtsql_stmt_partition_function *stmt = (PLtsql_stmt_partition_function *) makeNode(PLtsql_stmt_partition_function);
	stmt->function_name = pstrdup(stripQuoteFromId(ctx->id()).c_str());
	stmt->lineno = getLineNo(ctx);
	stmt->cmd_type = PLTSQL_STMT_PARTITION_FUNCTION;
	stmt->is_create = false;

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeCreatePartitionScheme(TSqlParser::Create_partition_schemeContext *ctx)
{
	PLtsql_stmt_partition_scheme *stmt = (PLtsql_stmt_partition_scheme *) makeNode(PLtsql_stmt_partition_scheme);
	stmt->scheme_name = pstrdup(stripQuoteFromId(ctx->id()[0]).c_str());
	stmt->function_name = pstrdup(stripQuoteFromId(ctx->id()[1]).c_str());
	stmt->is_create = true;
	stmt->lineno = getLineNo(ctx);
	stmt->cmd_type = PLTSQL_STMT_PARTITION_SCHEME;

	if (ctx->ALL())
		stmt->filegroups = -1;
	else
		stmt->filegroups = ctx->filegroup_type().size();

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeDropPartitionScheme(TSqlParser::Drop_partition_schemeContext *ctx)
{
	PLtsql_stmt_partition_scheme *stmt = (PLtsql_stmt_partition_scheme *) makeNode(PLtsql_stmt_partition_scheme);
	stmt->is_create = false;
	stmt->scheme_name = pstrdup(stripQuoteFromId(ctx->id()).c_str());
	stmt->lineno = getLineNo(ctx);
	stmt->cmd_type = PLTSQL_STMT_PARTITION_SCHEME;

	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeCreateFulltextIndexStmt(TSqlParser::Create_fulltext_indexContext *ctx)
{
	PLtsql_stmt_fulltextindex *stmt = (PLtsql_stmt_fulltextindex *) makeNode(PLtsql_stmt_fulltextindex);
	stmt->cmd_type = PLTSQL_STMT_FULLTEXTINDEX;
	stmt->lineno = getLineNo(ctx);
	stmt->is_create = true;

	if (ctx->table_name())
	{
		auto table_info = getDatabaseSchemaAndTableName(ctx->table_name());
		stmt->db_name = pstrdup(get<0>(table_info).c_str());
		stmt->schema_name = pstrdup(get<1>(table_info).c_str());
		stmt->table_name = pstrdup(get<2>(table_info).c_str());
	}
	List *column_name_list = NIL;
	if (ctx->fulltext_index_column().size() > 0)
	{
		for (auto column : ctx->fulltext_index_column())
		{
			if (column->TYPE() && column->COLUMN())
				throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'TYPE COLUMN' option is not currently supported in Babelfish", getLineAndPos(column->TYPE()));
			else if (column->LANGUAGE())
				throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'LANGUAGE' option is not currently supported in Babelfish", getLineAndPos(column->LANGUAGE()));
			else if (column->STATISTICAL_SEMANTICS())
				throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'STATISTICAL_SEMANTICS' option is not currently supported in Babelfish", getLineAndPos(column->STATISTICAL_SEMANTICS()));
			else
			{
				std::string column_name_str = ::getFullText(column->full_column_name());
				char *column_name = pstrdup(downcase_truncate_identifier(column_name_str.c_str(), column_name_str.length(), true));
				column_name_list = lappend(column_name_list, column_name);
			}
		}
		stmt->column_name = column_name_list;
	}
	if (ctx->catalog_filegroup_option())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'CATALOG FILEGROUP OPTION' is not currently supported in Babelfish", getLineAndPos(ctx));
	if (ctx->fulltext_with_option().size() > 0)
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "'WITH OPTION' is not currently supported in Babelfish", getLineAndPos(ctx));
	if (ctx->id())
	{
		std::string index_name = ::getFullText(ctx->id());
		stmt->index_name = pstrdup(downcase_truncate_identifier(index_name.c_str(), index_name.length(), true));
	}
	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

PLtsql_stmt *
makeDropFulltextIndexStmt(TSqlParser::Drop_fulltext_indexContext *ctx)
{
	PLtsql_stmt_fulltextindex *stmt = (PLtsql_stmt_fulltextindex *) makeNode(PLtsql_stmt_fulltextindex);
	stmt->cmd_type = PLTSQL_STMT_FULLTEXTINDEX;
	stmt->lineno = getLineNo(ctx);
	stmt->is_create = false;

	if (ctx->table_name())
	{
		auto table_info = getDatabaseSchemaAndTableName(ctx->table_name());
		stmt->db_name = pstrdup(get<0>(table_info).c_str());
		stmt->schema_name = pstrdup(get<1>(table_info).c_str());
		stmt->table_name = pstrdup(get<2>(table_info).c_str());
	}
	attachPLtsql_fragment(ctx, (PLtsql_stmt *) stmt);
	return (PLtsql_stmt *) stmt;
}

static bool
post_process_create_index(TSqlParser::Create_indexContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->clustered() && ctx->clustered()->CLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->CLUSTERED(), baseCtx);
	if (ctx->clustered() && ctx->clustered()->NONCLUSTERED())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->clustered()->NONCLUSTERED(), baseCtx);
	if (ctx->COLUMNSTORE())
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->COLUMNSTORE(), baseCtx);
	if (ctx->with_index_options() && !ctx->vector_index_method()) /* Vector indexes can have With clause. */
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->with_index_options(), baseCtx);

	return false;
}

static bool
post_process_create_spatial_index(TSqlParser::Create_spatial_indexContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	/* Remove USING clause (GEOMETRY_GRID, GEOGRAPHY_GRID, etc.) */
	if (ctx->spatial_grid_clause())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->spatial_grid_clause(), baseCtx);

	/* Remove WITH clause (BOUNDING_BOX, CELLS_PER_OBJECT, GRIDS, etc.) */
	if (ctx->spatial_grid_option_clause())
		removeCtxStringFromQuery(stmt->sqlstmt, ctx->spatial_grid_option_clause(), baseCtx);

	return false;
}

static antlr4::tree::TerminalNode *
getCreateDatabaseOptionTobeRemoved(TSqlParser::Create_database_optionContext* o)
{
	// remove token needs to be removed
	if (o->FILESTREAM())
		return o->FILESTREAM();
	if (o->DEFAULT_LANGUAGE())
		return o->DEFAULT_LANGUAGE();
	if (o->DEFAULT_FULLTEXT_LANGUAGE())
		return o->DEFAULT_FULLTEXT_LANGUAGE();
	if (o->DB_CHAINING())
		return o->DB_CHAINING();
	if (o->TRUSTWORTHY())
		return o->TRUSTWORTHY();
	if (o->CATALOG_COLLATION())
		return o->CATALOG_COLLATION();
	if (o->PERSISTENT_LOG_BUFFER())
		return o->PERSISTENT_LOG_BUFFER();
	return nullptr;
}

static bool
post_process_create_database(TSqlParser::Create_databaseContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->CONTAINMENT())
	{
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->CONTAINMENT(), baseCtx);
		removeTokenStringFromQuery(stmt->sqlstmt, ctx->EQUAL(), baseCtx);
		if (ctx->NONE())
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->NONE(), baseCtx);
		if (ctx->PARTIAL())
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->PARTIAL(), baseCtx);
	}

	size_t num_commas_in_on_clause = ctx->COMMA().size();

	if (ctx->WITH())
	{
		/* COMMA is shared between ON-clause and WITH-clause. calculate the number of COMMA so that it can be removed properly */
		num_commas_in_on_clause -= (ctx->create_database_option().size() - 1);

		auto options = ctx->create_database_option();
		auto commas = ctx->COMMA();
		std::vector<antlr4::tree::TerminalNode *> commas_in_with_clause;
		commas_in_with_clause.insert(commas_in_with_clause.begin(), commas.begin() + num_commas_in_on_clause, commas.end());

		GetTokenFunc<TSqlParser::Create_database_optionContext*> getToken = getCreateDatabaseOptionTobeRemoved;
		bool all_removed = removeTokenFromOptionList(stmt->sqlstmt, options, commas_in_with_clause, ctx, getToken);
		if (all_removed)
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->WITH(), ctx);
	}

	if (!ctx->ON().empty())
	{
		auto specs = ctx->database_file_spec();
		for (auto sctx : specs)
			removeCtxStringFromQuery(stmt->sqlstmt, sctx, ctx);

		for (size_t i=0; i<num_commas_in_on_clause; ++i)
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->COMMA()[i], ctx);

		for (size_t i=0; i<ctx->ON().size(); ++i)
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->ON()[i], ctx);

		if (ctx->PRIMARY())
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->PRIMARY(), ctx);
		if (ctx->LOG())
			removeTokenStringFromQuery(stmt->sqlstmt, ctx->LOG(), ctx);
	}

	return false;
}

static bool
post_process_create_type(TSqlParser::Create_typeContext *ctx, PLtsql_stmt_execsql *stmt, TSqlParser::Ddl_statementContext *baseCtx)
{
	if (ctx->column_def_table_constraints())
	{
		for (auto cdtctx : ctx->column_def_table_constraints()->column_def_table_constraint())
		{
			if (cdtctx->column_definition())
				post_process_column_definition(cdtctx->column_definition(), stmt, baseCtx);

			if (cdtctx->table_constraint())
				post_process_table_constraint(cdtctx->table_constraint(), stmt, baseCtx);
		}
	}

	return false;
}

static void
post_process_declare_table_statement(PLtsql_stmt_decl_table *stmt, TSqlParser::Table_type_definitionContext *ctx)
{
	if (ctx->column_def_table_constraints())
	{
		for (auto cdtctx : ctx->column_def_table_constraints()->column_def_table_constraint())
		{
			/*
			 * T-SQL allows TIMESTAMP datatype without column name in declare table type
			 * statement and internally assumes "timestamp" as column name. So here if
			 * we find TIMESTAMP token then we will prepend "timestamp" as a column name
			 * in the column definition.
			 */
			if (cdtctx->column_definition() && cdtctx->column_definition()->TIMESTAMP())
			{
				auto tctx = cdtctx->column_definition()->TIMESTAMP();
				std::string rewritten_text = "timestamp " + ::getFullText(tctx);
				rewritten_query_fragment.emplace(std::make_pair(tctx->getSymbol()->getStartIndex(), std::make_pair(::getFullText(tctx), rewritten_text)));
			}

			if (cdtctx->table_constraint() && cdtctx->table_constraint()->UNIQUE())
				rewritten_query_fragment.emplace(std::make_pair(cdtctx->table_constraint()->UNIQUE()->getSymbol()->getStopIndex()+1 , std::make_pair("", " NULLS NOT DISTINCT")));

			if (cdtctx->column_definition() && !cdtctx->column_definition()->column_constraint().empty())
			{
				for (auto actx: cdtctx->column_definition()->column_constraint())
				{
					if (actx->UNIQUE())
						rewritten_query_fragment.emplace(std::make_pair(actx->UNIQUE()->getSymbol()->getStopIndex()+1 , std::make_pair("", " NULLS NOT DISTINCT")));
				}
			}

		}

		/*
		 * Need to run the mutator to perform rewriting not only when items were added above,
		 * but also if rewrite items were added earlier - for example, in exitColumn_def_table_constraints()
		 * in case a table constraint was specified without a separator comma.
		 */
		if (rewritten_query_fragment.size() > 0)
		{
			PLtsql_expr *expr = makeTsqlExpr(ctx, false);
			PLtsql_expr_query_mutator mutator(expr, ctx);
			add_rewritten_query_fragment_to_mutator(&mutator);
			mutator.run();
			char *rewritten_query = expr->query;

			// Save the rewritten column definition list
			stmt->coldef = pstrdup(&rewritten_query[5]);
		}
	}
}

static void
post_process_declare_cursor_statement(PLtsql_stmt_decl_cursor *stmt, TSqlParser::Declare_cursorContext *ctx, tsqlBuilder &builder)
{
	if (stmt->cursor_explicit_expr)
	{
		PLtsql_expr *expr = stmt->cursor_explicit_expr;

		auto sctx = ctx->select_statement_standalone();
		Assert(sctx);

		PLtsql_expr_query_mutator mutator(expr, sctx);
		process_select_statement_standalone(sctx, &mutator, builder);
		add_rewritten_query_fragment_to_mutator(&mutator);
		mutator.run();

		/*
		 * The cursor's query is planned when the cursor is opened, under the
		 * OPEN statement, so its WITH XMLNAMESPACES declarations for FOR XML
		 * are kept on the query itself.
		 */
		if (!xmlnamespace_ctx.decls_for_forxml.empty())
			expr->xml_namespace_decls =
				pstrdup(xmlnamespace_ctx.decls_for_forxml.c_str());
	}
}

static PLtsql_var *
lookup_cursor_variable(const char *varname)
{
	const char *varnameLookup = downcase_truncate_identifier(varname, strlen(varname), true);
	PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, varnameLookup, nullptr, nullptr, nullptr);
	if (!nse)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("\"%s\" is not a known variable", varname), 0, 0);

	PLtsql_datum* datum = pltsql_Datums[nse->itemno];
	if (datum->dtype != PLTSQL_DTYPE_VAR)
		throw PGErrorWrapperException(ERROR, ERRCODE_DATATYPE_MISMATCH, "cursor variable must be a simple variable", 0, 0);

	PLtsql_var *var = (PLtsql_var *) datum;
	if (!is_cursor_datatype(var->datatype->typoid))
		throw PGErrorWrapperException(ERROR, ERRCODE_DATATYPE_MISMATCH, format_errmsg("variable \"%s\" must be of type cursor or refcursor", var->refname), 0, 0);

	return var;
}

static PLtsql_var *
build_cursor_variable(const char *curname, int lineno)
{
	PLtsql_var *curvar = (PLtsql_var *) pltsql_build_variable(pstrdup(curname), lineno,
		pltsql_build_datatype(REFCURSOROID, -1, InvalidOid, NULL), true);

	StringInfoData ds;
	initStringInfo(&ds);
	char		*cp1;
	PLtsql_expr *curname_def = makeNode(PLtsql_expr);
	appendStringInfo(&ds, "SELECT ");
	cp1 = curvar->refname;
	/*
	 * Don't trust standard_conforming_strings here;
	 * it might change before we use the string.
	 */
	if (strchr(cp1, '\\') != NULL)
		appendStringInfo(&ds, "%c", ESCAPE_STRING_SYNTAX);
	appendStringInfo(&ds, "%c", '\'');
	while (*cp1)
	{
		if (SQL_STR_DOUBLE(*cp1, true))
			appendStringInfo(&ds, "%c", *cp1);
		appendStringInfo(&ds, "%c", *cp1++);
	}
	appendStringInfo(&ds, "'::pg_catalog.refcursor");
	curname_def->query = pstrdup(ds.data);

	curvar->default_val = curname_def;

	return curvar;
}

static int
read_extended_cursor_option(TSqlParser::Declare_cursor_optionsContext *ctx, int option)
{
	if (ctx->GLOBAL())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "GLOBAL CURSOR is not supported yet", getLineAndPos(ctx->GLOBAL()));
	if (ctx->LOCAL())
		option |= TSQL_CURSOR_OPT_LOCAL;

	if (ctx->FORWARD_ONLY())
	{
		if ((option & TSQL_CURSOR_OPT_SCROLL) != 0)
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "cannot specify both FORWARD_ONLY and SCROLL", getLineAndPos(ctx->FORWARD_ONLY()));
		option |= (CURSOR_OPT_NO_SCROLL | TSQL_CURSOR_OPT_FORWARD_ONLY);
	}
	if (ctx->SCROLL())
	{
		if ((option & TSQL_CURSOR_OPT_FORWARD_ONLY) != 0)
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "cannot specify both FORWARD_ONLY and SCROLL", getLineAndPos(ctx->SCROLL()));
		option |= (CURSOR_OPT_SCROLL | TSQL_CURSOR_OPT_SCROLL);
	}

	if (ctx->STATIC())
		option |= TSQL_CURSOR_OPT_STATIC;
	if (ctx->KEYSET())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "KEYSET CURSOR is not supported", getLineAndPos(ctx->KEYSET()));
	if (ctx->DYNAMIC())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "DYNAMIC CURSOR is not supported", getLineAndPos(ctx->DYNAMIC()));
	if (ctx->FAST_FORWARD())
	{
		if ((option & TSQL_CURSOR_OPT_SCROLL) != 0)
			throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "cannot specify both FAST_FORWARD and SCROLL", getLineAndPos(ctx->FAST_FORWARD()));

		/* FAST_FORWARD specifies FORWARD_ONLY and READ_ONLY) */
		option |= (CURSOR_OPT_NO_SCROLL | TSQL_CURSOR_OPT_FORWARD_ONLY | TSQL_CURSOR_OPT_READ_ONLY);
	}

	if (ctx->READ_ONLY())
	{
		/*
		 * TODO:
		 * All the PG cursor is updatable. As READ_ONLY is one of commonly used options,
		 * let babelfish allow and ignore it. We may need to throw an error if the update/delete
		 * statement is running with 'where current of' clause.
		 */
		option |= TSQL_CURSOR_OPT_READ_ONLY;
	}
	if (ctx->SCROLL_LOCKS())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "SCROLL LOCKS is not supported", getLineAndPos(ctx->SCROLL_LOCKS()));
	if (ctx->OPTIMISTIC())
		throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "OPTIMISTIC is not supported", getLineAndPos(ctx->OPTIMISTIC()));

	return option;
}

static PLtsql_stmt *
makeSpStatement(const std::string& name_str, TSqlParser::Execute_statement_argContext *sp_args, int lineno, int return_code_dno)
{
	Assert(!name_str.empty());

	if (!sp_args)
		throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

	std::vector<tsql_exec_param *> params;

	PLtsql_stmt_exec_sp *result = (PLtsql_stmt_exec_sp *) makeNode(PLtsql_stmt_exec_sp);
	result->cmd_type = PLTSQL_STMT_EXEC_SP;
	result->lineno = lineno;
	result->return_code_dno = return_code_dno;
	result->paramno = 0;
	result->params = NIL;

	makeSpParams(sp_args, params);
	size_t paramno = params.size();

	if (string_matches(name_str.c_str(), "sp_cursor"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSOR;
		if (paramno < 4)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);
		result->opt1 = getNthParamExpr(params, 2);
		result->opt2 = getNthParamExpr(params, 3);
		result->opt3 = getNthParamExpr(params, 4);

		for (size_t i = 4; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else if (string_matches(name_str.c_str(), "sp_cursorclose"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSORCLOSE;
		if (paramno != 1)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);
	}
	else if (string_matches(name_str.c_str(), "sp_cursorexecute"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSOREXECUTE;
		if (paramno < 2)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);
		check_param_type(params[1], true, INT4OID, "cursor");
		result->cursor_handleno = params[1]->varno;
		result->opt1 = getNthParamExpr(params, 3);
		result->opt2 = getNthParamExpr(params, 4);
		result->opt3 = getNthParamExpr(params, 5);
		for (size_t i = 5; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else if (string_matches(name_str.c_str(), "sp_cursorfetch"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSORFETCH;
		if (paramno < 1 || paramno > 4)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);
		result->opt1 = getNthParamExpr(params, 2);
		result->opt2 = getNthParamExpr(params, 3);
		result->opt3 = getNthParamExpr(params, 4);
	}
	else if (string_matches(name_str.c_str(), "sp_cursoropen"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSOROPEN;
		if (paramno < 2)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		check_param_type(params[0], true, INT4OID, "cursor");
		result->cursor_handleno = params[0]->varno;
		result->query = getNthParamExpr(params, 2);
		result->opt1 = getNthParamExpr(params, 3);
		result->opt2 = getNthParamExpr(params, 4);
		result->opt3 = getNthParamExpr(params, 5);
		result->param_def = getNthParamExpr(params, 6);
		for (size_t i = 6; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else if (string_matches(name_str.c_str(), "sp_cursoroption"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSOROPTION;
		if (paramno != 3)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);
		result->opt1 = getNthParamExpr(params, 2);
		result->opt2 = getNthParamExpr(params, 3);
	}
	else if (string_matches(name_str.c_str(), "sp_cursorprepare"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSORPREPARE;
		if (paramno < 4 || paramno > 6)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		check_param_type(params[0], true, INT4OID, "prepared_handle");
		result->prepared_handleno = params[0]->varno;
		result->param_def = getNthParamExpr(params, 2);
		result->query = getNthParamExpr(params, 3);
		result->opt3 = getNthParamExpr(params, 4);
		result->opt1 = getNthParamExpr(params, 5);
		result->opt2 = getNthParamExpr(params, 6);
	}
	else if (string_matches(name_str.c_str(), "sp_cursorprepexec"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSORPREPEXEC;
		if (paramno < 5)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		check_param_type(params[0], true, INT4OID, "prepared_handle");
		result->prepared_handleno = params[0]->varno;
		check_param_type(params[1], true, INT4OID, "cursor");
		result->cursor_handleno = params[1]->varno;
		result->param_def = getNthParamExpr(params, 3);
		result->query = getNthParamExpr(params, 4);
		result->opt1 = getNthParamExpr(params, 5);
		result->opt2 = getNthParamExpr(params, 6);
		result->opt3 = getNthParamExpr(params, 7);
		for (size_t i = 7; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else if (string_matches(name_str.c_str(), "sp_cursorunprepare"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_CURSORUNPREPARE;
		if (paramno != 1)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);
	}
	else if (string_matches(name_str.c_str(), "sp_execute"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_EXECUTE;
		if (paramno < 1)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->handle = getNthParamExpr(params, 1);

		for (size_t i = 1; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else if (string_matches(name_str.c_str(), "sp_executesql"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_EXECUTESQL;
		if (paramno < 1)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		result->query = getNthParamExpr(params, 1);
		result->param_def = getNthParamExpr(params, 2);

		for (size_t i = 2; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else if (string_matches(name_str.c_str(), "sp_prepexec"))
	{
		result->sp_type_code = PLTSQL_EXEC_SP_PREPEXEC;
		if (paramno < 3)
			throw PGErrorWrapperException(ERROR, ERRCODE_INVALID_PARAMETER_VALUE, format_errmsg("%s procedure was called with an incorrect number of parameters", name_str.c_str()), getLineAndPos(sp_args));

		check_param_type(params[0], true, INT4OID, "prepared_handle");
		result->prepared_handleno = params[0]->varno;
		result->param_def = getNthParamExpr(params, 2);
		result->query = getNthParamExpr(params, 3);

		for (size_t i = 3; i < paramno; i++)
		{
			result->params = lappend(result->params, params[i]);
			result->paramno++;
		}
	}
	else
		Assert(0);

	return (PLtsql_stmt *) result;
}

static void
makeSpParams(TSqlParser::Execute_statement_argContext *ctx, std::vector<tsql_exec_param *> &params)
{
	tsql_exec_param *p;
	if (ctx->execute_statement_arg_unnamed())
	{
		p = makeSpParam(ctx->execute_statement_arg_unnamed());
		params.push_back(p);
		if (ctx->execute_statement_arg())
			makeSpParams(ctx->execute_statement_arg(), params);
	}
	else
	{
		for (auto arg : ctx->execute_statement_arg_named())
		{
			p = makeSpParam(arg);
			params.push_back(p);
		}
	}
}

static tsql_exec_param *
makeSpParam(TSqlParser::Execute_statement_arg_namedContext *ctx)
{
	TSqlParser::Execute_parameterContext *exec_param = ctx->execute_parameter();
	Assert(exec_param && ctx->local_id());

	tsql_exec_param *p = (tsql_exec_param *) makeNode(tsql_exec_param);
	std::string targetText = ::getFullText(ctx->local_id());
	p->name = pstrdup(targetText.c_str());
	p->varno = -1;
	p->mode = FUNC_PARAM_IN;

	if (exec_param->local_id() && (exec_param->OUTPUT() || exec_param->OUT()))
	{
		auto *localID = exec_param->local_id()->LOCAL_ID();
		p->varno = getVarno(localID);
		p->expr = makeTsqlExpr(::getFullText(localID), true);
		p->mode = FUNC_PARAM_INOUT;
	}
	else
	{
		p->expr = makeTsqlExpr(exec_param, true);
	}

	return p;
}

static tsql_exec_param *
makeSpParam(TSqlParser::Execute_statement_arg_unnamedContext *ctx)
{
	TSqlParser::Execute_parameterContext *exec_param = ctx->execute_parameter();
	Assert(exec_param);

	tsql_exec_param *p = (tsql_exec_param *) makeNode(tsql_exec_param);
	p->name = NULL;
	p->varno = -1;
	p->mode = FUNC_PARAM_IN;

	if (exec_param->local_id() && (exec_param->OUTPUT() || exec_param->OUT()))
	{
		auto *localID = exec_param->local_id()->LOCAL_ID();
		p->varno = getVarno(localID);
		p->expr = makeTsqlExpr(::getFullText(localID), true);
		p->mode = FUNC_PARAM_INOUT;
	}
	else
	{
		p->expr = makeTsqlExpr(exec_param, true);
	}

	return p;
}

static int
getVarno(tree::TerminalNode *localID)
{
	int dno = -1;
	std::string targetText = getFullText(localID);
	const char *nameLookup = downcase_truncate_identifier(targetText.c_str(), targetText.length(), true);
	PLtsql_nsitem *nse = pltsql_ns_lookup(pltsql_ns_top(), false, nameLookup, nullptr, nullptr, nullptr);

	if (nse)
		dno = nse->itemno;
	else
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("\"%s\" is not a known variable", targetText.c_str()), getLineAndPos(localID));

	return dno;
}

static int
check_assignable(tree::TerminalNode *localID)
{
	int dno = getVarno(localID);

	PLtsql_datum *datum = pltsql_Datums[dno];
	// FIXME: may need to check other datum types
	if (datum->dtype == PLTSQL_DTYPE_TBL)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("unrecognized dtype: %d", datum->dtype), getLineAndPos(localID));
	return dno;
}

static void
check_dup_declare(const char *name)
{
	if (pltsql_ns_lookup(pltsql_ns_top(), true, name, NULL, NULL, NULL) != NULL) 
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, "duplicate declaration", 0, 0);
}

static bool
is_sp_proc(const std::string& func_proc_name)
{
	const char *name_str = func_proc_name.c_str();
	return string_matches(name_str, "sp_cursor") ||
		string_matches(name_str, "sp_cursoropen") ||
		string_matches(name_str, "sp_cursorprepare") ||
		string_matches(name_str, "sp_cursorexecute") ||
		string_matches(name_str, "sp_cursorprepexec") ||
		string_matches(name_str, "sp_cursorunprepare") ||
		string_matches(name_str, "sp_cursorfetch") ||
		string_matches(name_str, "sp_cursoroption") ||
		string_matches(name_str, "sp_cursorclose") ||
		string_matches(name_str, "sp_executesql") ||
		string_matches(name_str, "sp_execute") ||
		string_matches(name_str, "sp_prepexec");
}

static bool
string_matches(const char *str, const char *pattern)
{
	if (pg_strcasecmp(str, pattern) == 0)
		return true;
	else
		return false;
}

static void
check_param_type(tsql_exec_param *param, bool is_output, Oid typoid, const char *param_str)
{
	if (is_output && param->mode != FUNC_PARAM_INOUT)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("%s param is not specified as OUTPUT", param_str), 0, 0);
	PLtsql_datum *datum = pltsql_Datums[param->varno];
	if (typoid != InvalidOid && datum->dtype != PLTSQL_DTYPE_VAR)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("invalid %s param", param_str), 0, 0);
	PLtsql_var *var = (PLtsql_var *) datum;
	if (typoid != InvalidOid && var->datatype->typoid != typoid)
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("invalid %s param datatype", param_str), 0, 0);
}

static PLtsql_expr*
getNthParamExpr(std::vector<tsql_exec_param *> &params, size_t n)
{
	if (n <= params.size())
		return params[n - 1]->expr;
	else
		return NULL;
}

static const char*
rewrite_assign_operator(tree::TerminalNode *aop)
{
	/* rewrite assign-operator to normal operator. simply remove '='. */
	std::string aop_str = ::getFullText(aop);
	Assert(aop_str.length() == 2);
	Assert(aop_str[1] == '=');

	switch (aop_str[0])
	{
		case '+': return "+";   /* addition */
		case '-': return "-";   /* subtraction */
		case '/': return "/";   /* division */
		case '*': return "*";   /* multiplication */
		case '%': return "%";   /* modulus */
		case '|': return "|";   /* bitwise OR */
		case '&': return "&";   /* bitwise AND */
		case '^': return "^";   /* bitwise XOR - we don't need to replace with PG '#' since we override it to XOR in tsql-dialect is ON */
		default: Assert(0);
	}
	return NULL; /* to avoid compiler warning */
}

TSqlParser::Query_specificationContext *
get_query_specification(TSqlParser::Select_statementContext* sctx)
{
	Assert(sctx);
	Assert(sctx->query_expression());
	TSqlParser::Query_expressionContext *qectx = sctx->query_expression();
	TSqlParser::Query_specificationContext *qctx = qectx->query_specification();
	while (!qctx)
	{
		/* query expression should be surrounded by bracket */
		Assert(qectx->LR_BRACKET());
		qectx = qectx->query_expression();
		Assert(qectx);

		if (qectx->query_specification())
			qctx = qectx->query_specification();
	}
	return qctx;
}

bool
is_top_level_query_specification(TSqlParser::Query_specificationContext *ctx)
{
	/*
	 * In ANTLR T-SQL grammar, top-level SELECT statement is represented as select_statement_standalone.
	 * subquery, derived table, CTE can contain query specification via SELECT statement but it is just a select_statement not via select_statement_standalone.
	 * To figure out the query-specification is corresponding to top-level SELECT statement,
	 * iterate its ancestors and check if encountering subquery, derived_table or common_table_expression.
	 * if it is query specification in top-level statement, it will never meet those grammar element.
	 */
	Assert(ctx);

	auto pctx = ctx->parent;
	while (pctx)
	{
		if (dynamic_cast<TSqlParser::Derived_tableContext *>(pctx) ||
		    dynamic_cast<TSqlParser::SubqueryContext *>(pctx) ||
		    dynamic_cast<TSqlParser::Common_table_expressionContext *>(pctx) ||
		    dynamic_cast<TSqlParser::Declare_xmlnamespaces_statementContext *>(pctx)) // not supported in BBF. excluding it from top-level select statement just in case.
			return false;

		pctx = pctx->parent;
	}
	return true;
}

static bool
is_quotation_needed_for_column_alias(TSqlParser::Column_aliasContext *ctx)
{
	if (ctx->id())
	{
		if (ctx->id()->DOUBLE_QUOTE_ID())
			return false;
		else if (ctx->id()->SQUARE_BRACKET_ID())
			return false;
		return true;
	}
	else // string literal
		return false;
}

static bool
is_compiling_create_function()
{
	if (!pltsql_curr_compile)
		return false;
	if (pltsql_curr_compile->fn_oid == InvalidOid)
		return false;
	if (pltsql_curr_compile->fn_prokind != PROKIND_FUNCTION)
		return false;
	if (pltsql_curr_compile->fn_is_trigger != PLTSQL_NOT_TRIGGER) /* except trigger */
		return false;
	return true;
}

/* if no rewriting necessary, return empty string */
template<class T>
std::string
rewrite_information_schema_to_information_schema_tsql(T ctx, GetCtxFunc<T> getSchema)
{
	auto schema = getSchema(ctx);
	if (!schema)
		return "";
	else if (string_matches(stripQuoteFromId(ctx->schema).c_str(), "information_schema"))
		return "information_schema_tsql";
	else
		return "";
}

/* if no rewriting necessary, return empty string */
template<class T>
std::string
rewrite_object_name_with_omitted_db_and_schema_name(T ctx, GetCtxFunc<T> getDatabase, GetCtxFunc<T> getSchema, GetCtxFunc<T> getObject)
{
	auto schema = getSchema(ctx);
	std::string objName = "";
	bool schema_is_dbo_or_sys = false;
	bool catalog_need_sys_schema = false;
	bool must_rewrite = false; // Handles case of .dbname..sometable for a non-catalog table

	if (getObject != nullptr)
	{
		std::string objNameStripped = "";
		std::string schemaNameStripped = "";
		size_t schemaNameLen;
		objName = ::getFullText(getObject(ctx));
		objNameStripped = stripQuoteFromId(objName);
		schemaNameStripped = stripQuoteFromId(::getFullText(schema));
		schemaNameLen = schemaNameStripped.length();
		schema_is_dbo_or_sys = ((schemaNameLen == 3) && (pg_strncasecmp(schemaNameStripped.c_str(), "dbo", schemaNameLen) == 0)) ||
		                       ((schemaNameLen == 3) && (pg_strncasecmp(schemaNameStripped.c_str(), "sys", schemaNameLen) == 0)) ||
		                       (!schema);
		bool classic_catalog = is_classic_catalog(objNameStripped.c_str());

		// Only need to rewrite with 'sys' schema when it's a classic-style catalog AND is currently
		// using 'dbo' schema.
		// Some cases with 'sys' schema also need to be rewritten (eg. '.master.sys.syslogins')
		catalog_need_sys_schema = classic_catalog && schema_is_dbo_or_sys;

		// Pass the flag to set the 'sys' schema in the final PLtsql_stmt_execsql struct
		if (catalog_need_sys_schema)
			setSysSchema = true;
	}

	if (ctx->DOT().size() == 1)
	{
		// dbo.object -> sys.object for classic catalogs
		// .object -> sys.object for classic catalogs
		if (catalog_need_sys_schema)
			return "sys." + objName;

		// .object -> object : executing user's default schema will be applied at run time
		else if (!schema)
			return objName;
		else
			// no rewrite needed
			return "";
	}
	if (ctx->DOT().size() >= 2)
	{
		std::string name = ::getFullText(ctx);
		if (ctx->DOT().size() == 3)
		{
			// We can assume servername is null (because tsqlCommonMutator::exitFull_object_name handles that case)
			// so we can remove the first leading dot. The remaining name should be handled the same way as with two dots.
			name = name.substr(1);
			must_rewrite = true;  // Make sure to rewrite because we stripped off the initial dot
		}

		auto database = getDatabase(ctx);

		// ..object -> object
		if (!database && !schema)
			// ..object -> object : executing user's default schema will be applied at run time
			return name.substr(2);

		// db..object -> db.dbo.object --> though this should really use the defualt schema instead of dbo
		// db..object -> db.sys.object for classic catalogs
		else if (database && !schema)
		{
			// To be fixed: for non-catalogs, this needs to use the executing user's default schema, which may not be 'dbo' (can be determined only at execution time)
			return ::getFullText(database) + "." + (catalog_need_sys_schema ? "sys" : "dbo") + "." +  objName;
		}

		// .schema.object -> schema.object
		else if (!database && schema)
		{
			// .dbo.object -> sys.object for classic catalogs
			if (catalog_need_sys_schema)
				return "sys." + objName;
			else
				// remove the leading dot
				return name.substr(1);
		}

		// database.dbo.object -> database.sys.object for classic catalogs
		else if (database && catalog_need_sys_schema)
		{
			return ::getFullText(database) + ".sys." + objName;
		}
		else if (must_rewrite)
			return name;
		else
			// no rewrite needed
			return "";
	}

	// no rewrite needed
	return "";
}

/* if no rewriting necessary, return empty string */
template<class T>
std::string
rewrite_column_name_with_omitted_schema_name(T ctx, GetCtxFunc<T> getSchema, GetCtxFunc<T> getTableName)
{
	// Other than object name, the following cases are not valid.
	// 1) .column
	// 1) ..column
	// 2) schema..column
	// Let them as it is so that backend parser will throw a syntax error

	if (ctx->DOT().size() >= 2)
	{
		std::string name = ::getFullText(ctx);
		if (ctx->DOT().size() == 3)
		{
			// we can assume servername is null because unsupported-feature error should be thrown
			// so we can remove the first leading dot. the remaining name should be handled with the same with two dots case
			name = name.substr(1);
		}

		auto schema = getSchema(ctx);
		auto tablename = getTableName(ctx);

		if (!schema && tablename)
			return name.substr(1);
	}
	return "";
}

/*
 * In this function we Rewrite the Query for STRING_AGG function as follows
 * Query: STRING_AGG '(' expr=expression ',' separator=expression ')' WITHIN GROUP '(' order_by_clause ')'
 * will be rewritten to 
 * Query: sys.STRING_AGG '(' expr=expression ',' separator=expression order_by_clause ')'
 */
static void
rewrite_string_agg_query(TSqlParser::STRING_AGGContext *ctx)
{
	if (ctx->WITHIN() && ctx->order_by_clause())
	{
		/* remove block (RR_BRACKET WITHIN GROUP LR_BRACKET) */
		rewritten_query_fragment.emplace(std::make_pair(ctx->RR_BRACKET()[0]->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->RR_BRACKET()[0]), "")));
		rewritten_query_fragment.emplace(std::make_pair(ctx->WITHIN()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->WITHIN()), "")));
		rewritten_query_fragment.emplace(std::make_pair(ctx->GROUP()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->GROUP()), "")));
		rewritten_query_fragment.emplace(std::make_pair(ctx->LR_BRACKET()[1]->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->LR_BRACKET()[1]), "")));
	}

	if (ctx->STRING_AGG())
	{
		size_t startPosition = ctx->STRING_AGG()->getSymbol()->getStartIndex();
		rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair("", "sys.")));
	}
}

/*
 * In this function we Rewrite the Query for Trim function as follows
 * TRIM '(' expression from expression ')' -> sys.TRIM '(' expression , expression ')'
 */
static void
rewrite_function_trim_to_sys_trim(TSqlParser::TRIMContext *ctx)
{
	if (ctx->trim_from())
	{
		rewritten_query_fragment.emplace(std::make_pair(ctx->trim_from()->start->getStartIndex(), std::make_pair(::getFullText(ctx->trim_from()), " , ")));
	}
	rewritten_query_fragment.emplace(std::make_pair(ctx->TRIM()->getSymbol()->getStartIndex(), std::make_pair(::getFullText(ctx->TRIM()), "sys.trim")));
}

/*
 * Helper function to extract the typename from the second argument of XML VALUE function
 * and validate it. If the type is invalid, we throw an error.
 * If valid, we return the typename string without quotes.
 */
static std::string
extract_xml_value_typearg(TSqlParser::ExpressionContext *expression)
{
	std::string arg_str = ::getFullText(expression);
	std::string typename_arg;
	PLtsql_type *type;

	typename_arg = arg_str.substr(1, arg_str.size() - 2);
	type = parse_datatype(typename_arg.c_str(), 0);

	if (is_xml_value_typearg_valid(type->typoid))
	{
		throw PGErrorWrapperException(ERROR, ERRCODE_DATATYPE_MISMATCH, format_errmsg("The data type '%s' used in the VALUE method is invalid.", typename_arg.c_str()), getLineAndPos(expression));
	}

	return typename_arg;
}

/*
 * True if s is a plain numeric literal (e.g. 100, 100.5, .5, 1e3, 1.5E-2).
 * Used to distinguish a decimal threshold like 100.5 from a property access
 * like @var.STX, both of which contain a '.'.
 */
static bool
is_numeric_literal(const std::string &s)
{
	if (s.empty())
		return false;

	size_t i = 0;
	if (s[i] == '+' || s[i] == '-')
		++i;

	bool seen_digit = false;
	bool seen_dot = false;
	for (; i < s.size(); ++i)
	{
		char c = s[i];
		if (c >= '0' && c <= '9')
		{
			seen_digit = true;
		}
		else if (c == '.' && !seen_dot)
		{
			seen_dot = true;
		}
		else if ((c == 'e' || c == 'E') && seen_digit)
		{
			++i;
			if (i < s.size() && (s[i] == '+' || s[i] == '-'))
				++i;
			bool seen_exp_digit = false;
			for (; i < s.size(); ++i)
			{
				if (s[i] >= '0' && s[i] <= '9')
					seen_exp_digit = true;
				else
					return false;
			}
			return seen_exp_digit;
		}
		else
		{
			return false;
		}
	}
	return seen_digit;
}

/* Find the comparison operator and threshold value around an STDistance call (e.g. `< 100`). */
template<class T>
static bool
extract_distance_predicate_info(T ctx, std::string &comp_operator, std::string &comp_value, bool &dist_on_lhs_out)
{
	auto *parent = dynamic_cast<antlr4::ParserRuleContext *>(ctx->parent);
	while (parent)
	{
		auto *pred = dynamic_cast<TSqlParser::PredicateContext *>(parent);
		if (pred)
		{
			if (pred->comparison_operator() && pred->expression().size() == 2)
			{
				std::string op = ::getFullText(pred->comparison_operator());
				auto *lhs = pred->expression().front();
				auto *rhs = pred->expression().back();

				/*
				 * Figure out which side of the comparison the STDistance call
				 * is on, so the caller can decide whether pre-filter injection
				 * is safe for this predicate shape.
				 */
				size_t ctx_start = ctx->start->getStartIndex();
				bool dist_on_lhs = (ctx_start >= lhs->start->getStartIndex() && ctx_start <= lhs->stop->getStopIndex());

				if (dist_on_lhs && (op == "<" || op == "<="))
				{
					comp_operator = op;
					comp_value = ::getFullText(rhs);
					/*
					 * Reject property access like @var.STX, but allow decimal
					 * literals like 100.5.
					 *
					 * The threshold is later textually duplicated into the
					 * ST_Expand prefilter and the STDistance recheck; volatile
					 * thresholds (random(), nextval(), VOLATILE UDFs, subqueries)
					 * are rejected at injection time by is_deterministic_threshold()
					 * so the two copies cannot diverge and drop rows. Deterministic
					 * arithmetic such as `(2 * @f)` remains eligible.
					 */
					if (comp_value.find('.') != std::string::npos && !is_numeric_literal(comp_value))
						return false;
					/* The STDistance call must be the LHS operand directly (modulo
					 * grouping parens), not wrapped in CAST(...) / ABS(...) / "+ 0" /
					 * COALESCE(...) / a CASE — a wrapper makes the && prefilter useless
					 * and often a type error. */
					if (!operand_is_spatial_method(lhs, dynamic_cast<antlr4::ParserRuleContext *>(ctx)))
						return false;
					dist_on_lhs_out = true;
					return true;
				}

				if (!dist_on_lhs && (op == ">" || op == ">="))
				{
					comp_operator = (op == ">") ? "<" : "<=";
					comp_value = ::getFullText(lhs);
					/* Same property-access guard as the dist-on-lhs branch; volatile
					 * thresholds are rejected later by is_deterministic_threshold(). */
					if (comp_value.find('.') != std::string::npos && !is_numeric_literal(comp_value))
						return false;
					/* Reversed form (threshold > col.STDistance(...)): the STDistance
					 * call must be the RHS operand directly (modulo parens), same
					 * wrapper guard as the dist-on-lhs branch. */
					if (!operand_is_spatial_method(rhs, dynamic_cast<antlr4::ParserRuleContext *>(ctx)))
						return false;
					dist_on_lhs_out = false;
					return true;
				}
			}
			return false;
		}

		/* Stop climbing if we leave the predicate area */
		if (dynamic_cast<TSqlParser::Search_conditionContext *>(parent))
			return false;

		parent = dynamic_cast<antlr4::ParserRuleContext *>(parent->parent);
	}
	return false;
}


/* Slice the first method argument out of the already-rewritten expression. */
static std::string
slice_first_arg_from_rewritten_expr(antlr4::ParserRuleContext *first_expr_node,
									const std::string &expr,
									int ctx_start,
									int offset1,
									const std::vector<std::pair<int, int>> &arg_offset_list)
{
	int first_arg_start_abs = first_expr_node->start->getStartIndex();
	int first_arg_stop_abs = first_expr_node->stop->getStopIndex();

	int start_off = 0;
	int end_off = 0;
	for (auto &p : arg_offset_list)
	{
		if (p.first < first_arg_start_abs) start_off += p.second;
		if (p.first < first_arg_stop_abs)  end_off   += p.second;
	}

	int start_in_expr = first_arg_start_abs - ctx_start + offset1 + start_off;
	int end_in_expr   = first_arg_stop_abs  - ctx_start + offset1 + end_off;

	if (start_in_expr >= 0
		&& end_in_expr >= start_in_expr
		&& (size_t)end_in_expr < expr.size())
		return expr.substr(start_in_expr, end_in_expr - start_in_expr + 1);

	return "";
}

/*
 * Add a cheap bounding-box check (&&) before the spatial predicate so the GiST index can be used.
 *
 * Only the && term is parenthesized — NOT the whole expression. The comparison
 * operator and RHS (e.g. "= 1") are appended by the surrounding predicate context
 * after this fragment, so wrapping the whole thing would attach "= 1" to the AND
 * expression (boolean = 1 type error). Wrapping just the && term is precedence-safe.
 */
static std::string
maybe_inject_spatial_bbox_filter(const std::string &spatial_func_name, const std::string &col_ref, const std::string &first_arg, const std::string &rewritten_call)
{
	/* Only these methods benefit from && pre-filtering */
	if (pg_strcasecmp(spatial_func_name.c_str(), "STIntersects") != 0 &&
		pg_strcasecmp(spatial_func_name.c_str(), "STContains") != 0 &&
		pg_strcasecmp(spatial_func_name.c_str(), "STWithin") != 0 &&
		pg_strcasecmp(spatial_func_name.c_str(), "STOverlaps") != 0 &&
		pg_strcasecmp(spatial_func_name.c_str(), "STTouches") != 0 &&
		pg_strcasecmp(spatial_func_name.c_str(), "STEquals") != 0 &&
		pg_strcasecmp(spatial_func_name.c_str(), "STCrosses") != 0)
	{
		return rewritten_call;
	}

	if (first_arg.empty())
		return rewritten_call;

	return "(" + col_ref + " OPERATOR(sys.&&) " + first_arg + ") AND " + rewritten_call;
}

/*
 * A single T-SQL LOCAL_ID token: '@' followed by one or more identifier chars.
 * Used to gate the @-prefix quoting below — compound expressions like
 * "@var + 1" or "@@SPID" would otherwise be wrapped into a malformed quoted
 * identifier ("@var + 1") and fail at execution time. For anything that is
 * not a plain LOCAL_ID, the safe fallback is to skip the prefilter entirely.
 */
static bool
is_single_local_id_token(const std::string &s)
{
	if (s.size() < 2 || s.front() != '@')
		return false;
	for (size_t i = 1; i < s.size(); ++i)
	{
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (!std::isalnum(c) && c != '_')
			return false;
	}
	return true;
}

/*
 * The distance threshold text is duplicated into both the ST_Expand prefilter
 * and the STDistance recheck. That is only safe when the expression evaluates
 * identically each time it runs. A scalar SQL expression is non-deterministic
 * only via a volatile function call (random(), nextval(), a VOLATILE UDF) or a
 * subquery, or a T-SQL session global (@@ROWCOUNT, @@SPID, ...); literals,
 * @vars, and arithmetic over them are deterministic and safe to duplicate. We
 * therefore reject any threshold that contains a function call (an identifier
 * immediately followed by '('), a SELECT subquery, or an @@-global, and fall
 * back to the un-prefiltered predicate — which is exactly the (correct,
 * un-accelerated) plan PostgreSQL would choose for a volatile threshold anyway.
 *
 * Conservative by design: a STABLE/IMMUTABLE UDF would be safe to duplicate,
 * but volatility cannot be determined from the parse text, so all name(...)
 * calls are rejected. This trades a missed optimization (never correctness) for
 * the safe ones.
 */
static bool
is_deterministic_threshold(const std::string &s)
{
	/*
	 * Reject T-SQL session globals (@@ROWCOUNT, @@SPID, @@IDENTITY, @@ERROR).
	 * These are non-deterministic, use the @@name syntax (no parens, so the
	 * function-call check below misses them), and reflect prior-statement state
	 * that can differ between the two duplicated copies.
	 */
	if (s.find("@@") != std::string::npos)
		return false;

	/* Reject a SELECT subquery (case-insensitive whole-word match). */
	for (size_t i = 0; i + 6 <= s.size(); ++i)
	{
		if (pg_strncasecmp(s.c_str() + i, "select", 6) == 0)
		{
			unsigned char before = (i == 0) ? ' ' : static_cast<unsigned char>(s[i - 1]);
			unsigned char after  = (i + 6 < s.size()) ? static_cast<unsigned char>(s[i + 6]) : ' ';
			if (!std::isalnum(before) && before != '_' &&
				!std::isalnum(after)  && after  != '_')
				return false;
		}
	}

	/* Reject a function call: an identifier character run ending at '(' . */
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] != '(')
			continue;
		/* Skip whitespace immediately before '(' . */
		size_t j = i;
		while (j > 0 && std::isspace(static_cast<unsigned char>(s[j - 1])))
			--j;
		/* If the char before that is an identifier char, this '(' is a call. */
		if (j > 0)
		{
			unsigned char prev = static_cast<unsigned char>(s[j - 1]);
			if (std::isalnum(prev) || prev == '_')
				return false;
		}
	}

	return true;
}

/*
 * Add a bounding-box check using ST_Expand so the GiST index can filter by distance.
 *
 * Known limitation (TODO: BABEL-6465 — to be addressed in a follow-up PR): for sys.GEOGRAPHY columns,
 * STDistance returns meters but sys.ST_Expand(geography, ...) is currently bound
 * to the cartesian LWGEOM_expand which treats the distance as degrees. The bbox
 * prefilter is always correct (no false negatives, since the original predicate
 * is retained as a recheck) but is extremely unselective for geography — it
 * expands by N degrees instead of N meters, producing a bbox far larger than
 * needed. Geography distance prefilter should either skip injection or rebind
 * to a geodetic expander for meaningful selectivity.
 */
static std::string
maybe_inject_spatial_distance_filter(const std::string &col_ref, const std::string &first_arg, const std::string &distance_value, const std::string &rewritten_call)
{
	/*
	 * The threshold is textually duplicated below; skip the prefilter when it is
	 * non-deterministic (volatile function call or subquery), else the two copies
	 * could differ per row and silently drop matching rows.
	 */
	if (!is_deterministic_threshold(distance_value))
		return rewritten_call;

	std::string quoted_distance = distance_value;
	if (!distance_value.empty() && distance_value.front() == '@')
	{
		if (!is_single_local_id_token(distance_value))
			return rewritten_call;
		quoted_distance = "\"" + distance_value + "\"";
	}

	/* Parenthesize only the && term; the comparison op/RHS is appended by the
	 * surrounding predicate, so a full wrap would mis-bind it (see bbox filter note).
	 * Result: (col OPERATOR(sys.&&) sys.ST_Expand(arg, CAST(d AS float8))) AND rewritten_call
	 * (the trailing ")))" closes CAST, ST_Expand, and the && wrap respectively). */
	return "(" + col_ref + " OPERATOR(sys.&&) sys.ST_Expand(" + first_arg + ", " + "CAST(" + quoted_distance + " AS float8))) AND " + rewritten_call;
}


/*
 * Shared distance-prefilter dispatcher used by both rewrite_dot_func_ref_args_query_helper
 * and rewrite_function_call_dot_func_ref_args. Verifies the predicate is
 * STDistance(...) op threshold and delegates to maybe_inject_spatial_distance_filter.
 */
template<class T>
static std::string
maybe_inject_spatial_distance_filter_for_ctx(T ctx, const std::string &spatial_func_name, const std::string &col_ref, const std::string &first_arg, const std::string &rewritten_call)
{
	if (pg_strcasecmp(spatial_func_name.c_str(), "STDistance") != 0)
		return rewritten_call;

	if (first_arg.empty())
		return rewritten_call;

	std::string comp_operator;
	std::string comp_value;
	bool dist_on_lhs = false;

	if (!extract_distance_predicate_info(ctx, comp_operator, comp_value, dist_on_lhs)
		|| !dist_on_lhs)
		return rewritten_call;

	return maybe_inject_spatial_distance_filter(col_ref, first_arg, comp_value, rewritten_call);
}

/*
 * True iff the comparison operand `operand` IS EXACTLY the spatial method call
 * `ctx` — same start and stop — so the method is the bare comparison operand and
 * nothing wraps it.
 *
 * The prefilter injection is textual: it emits "(col && arg) AND <method> " in
 * place of the method and relies on the comparison ("= 1" / "< thr") following
 * immediately. Any wrapper around the method breaks that assumption:
 *   - a transforming wrapper (CAST(...), col.STFn(...) + 0, COALESCE(...), CASE)
 *     makes the method a scalar argument — injection is useless and a type error;
 *   - even redundant grouping parens, e.g. (col.STFn(...)) = 1, move the "= 1"
 *     outside the parens, so the injected "(col && arg) AND STFn(...)" is left as
 *     a bare boolean-AND-bit inside the parens and fails to type-check.
 * In all those cases we must NOT inject; requiring an exact span match rejects
 * them and the bare predicate runs correctly (just without the index push-down).
 */
static bool
operand_is_spatial_method(antlr4::ParserRuleContext *operand, antlr4::ParserRuleContext *ctx)
{
	return operand->start->getStartIndex() == ctx->start->getStartIndex() &&
		   operand->stop->getStopIndex()  == ctx->stop->getStopIndex();
}

/*
 * Check if the spatial call is in a `col.STFn(...) = 1` predicate (only this
 * form gets index optimization).
 *
 * Known limitation: the reversed form `1 = col.STFn(...)` is NOT detected here
 * and falls back to a sequential scan. Both forms return identical results, so
 * this is a missed optimization, not a correctness issue. Users migrating
 * legacy T-SQL that writes the literal on the LHS may notice the perf gap;
 * rewriting the predicate as `col.STFn(...) = 1` restores the index push-down.
 * Tracked in BABEL-6665.
 */
template<class T>
static bool
is_spatial_predicate_eq_one(T ctx)
{
	auto *parent = dynamic_cast<antlr4::ParserRuleContext *>(ctx->parent);
	while (parent)
	{
		auto *pred = dynamic_cast<TSqlParser::PredicateContext *>(parent);
		if (pred)
		{
			if (pred->comparison_operator() && pred->expression().size() == 2)
			{
				std::string op = ::getFullText(pred->comparison_operator());
				if (op != "=")
					return false;

				auto *lhs = pred->expression().front();
				auto *rhs = pred->expression().back();

				/*
				 * The spatial method must be the LHS operand DIRECTLY, not
				 * transformed by a wrapper — CAST(...), col.STFn(...) + 0, ABS(...),
				 * COALESCE(...), a CASE, or even redundant grouping parens (which push
				 * the "= 1" outside them). A wrapper makes the method a scalar argument,
				 * not the comparison operand: injecting && there is useless (not
				 * sargable) and a type error ("argument of AND must be type boolean").
				 */
				if (!operand_is_spatial_method(lhs, dynamic_cast<antlr4::ParserRuleContext *>(ctx)))
					return false;

				std::string rhs_str = ::getFullText(rhs);
				size_t first = rhs_str.find_first_not_of(" \t\n\r\f\v");
				if (first == std::string::npos)
					return false;
				size_t last = rhs_str.find_last_not_of(" \t\n\r\f\v");
				rhs_str = rhs_str.substr(first, last - first + 1);

				return rhs_str == "1";
			}
			return false;
		}

		/* Stop climbing if we leave the predicate area */
		if (dynamic_cast<TSqlParser::Search_conditionContext *>(parent))
			return false;

		parent = dynamic_cast<antlr4::ParserRuleContext *>(parent->parent);
	}
	return false;
}

template<class T>
static bool
is_spatial_predicate_negated(T ctx)
{
	auto *parent = dynamic_cast<antlr4::ParserRuleContext *>(ctx->parent);
	while (parent)
	{
		/* Stop at the innermost predicate_br and inspect only its NOT list. */
		auto *pred_br = dynamic_cast<TSqlParser::Predicate_brContext *>(parent);
		if (pred_br)
			return !pred_br->NOT().empty();

		/* Stop climbing if we leave the predicate area */
		if (dynamic_cast<TSqlParser::Search_conditionContext *>(parent))
			return false;

		parent = dynamic_cast<antlr4::ParserRuleContext *>(parent->parent);
	}
	return false;
}

/*
 * Check if a parse tree node is inside a predicate context
 * (WHERE, JOIN ON, HAVING) where injecting && is safe.
 */
template<class T>
static bool
is_in_spatial_predicate_context(T ctx)
{
	auto *parent = dynamic_cast<antlr4::ParserRuleContext *>(ctx->parent);
	while (parent)
	{
		/*
		 * Scalar / conditional wrapper between the method and its predicate: the
		 * method is being consumed as an argument, not used as a boolean operand.
		 * Covers IIF, simple CASE (CASE <expr> WHEN ...), and the whole CASE-like
		 * function family (COALESCE, ISNULL, NULLIF, CHOOSE, ...). Reached before
		 * the enclosing search_condition
		 */
		if (dynamic_cast<TSqlParser::Function_callContext *>(parent) ||
			dynamic_cast<TSqlParser::Built_in_functionsContext *>(parent) ||
			dynamic_cast<TSqlParser::Case_expressionContext *>(parent))
			return false;

		if (auto *sc = dynamic_cast<TSqlParser::Search_conditionContext *>(parent))
		{
			/*
			 * A search_condition that is itself the argument of a conditional —
			 * a searched CASE branch (CASE WHEN <sc> ...) or an IIF(<sc>, ...) —
			 * is not index-sargable, so skip injection. A real WHERE / HAVING /
			 * JOIN ON / IF search_condition (parent is neither) is eligible.
			 */
			if (dynamic_cast<TSqlParser::Switch_search_condition_sectionContext *>(sc->parent) ||
				dynamic_cast<TSqlParser::IIFContext *>(sc->parent))
				return false;
			return true;
		}
		if (dynamic_cast<TSqlParser::Select_list_elemContext *>(parent) ||
			dynamic_cast<TSqlParser::Expression_listContext *>(parent) ||
			dynamic_cast<TSqlParser::Declare_localContext *>(parent) ||
			dynamic_cast<TSqlParser::Set_statementContext *>(parent) ||
			dynamic_cast<TSqlParser::Print_statementContext *>(parent) ||
			dynamic_cast<TSqlParser::Update_elemContext *>(parent) ||
			dynamic_cast<TSqlParser::Insert_statementContext *>(parent) ||
			dynamic_cast<TSqlParser::Return_statementContext *>(parent) ||
			dynamic_cast<TSqlParser::Create_or_alter_procedureContext *>(parent) ||
			dynamic_cast<TSqlParser::Create_or_alter_functionContext *>(parent))
			return false;
		parent = dynamic_cast<antlr4::ParserRuleContext *>(parent->parent);
	}
	return false;
}

/*
 * In this helper function we Rewrite the Query for XML and Geospatial Handling
 * For Func_Ref Functions with args (such as EXIST(arg), STDistance(arg)) : ColRef.Func_name(arg_list)  ->  Func_name(arg_list, ColRef)
 * 
 * Exception: For XML Value function rewriting will happen as follows
 *   ColRef.VALUE(xpath, 'typename')  -> convert(typename, bbf_xmlvalue(xpath, 'typename', ColRef))
 */
template<class T>
void
rewrite_dot_func_ref_args_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t start_index, size_t arg_list_start_index, size_t arg_list_stop_index)
{
	std::vector<size_t> keysToRemove;
	std::string ctx_str = ::getFullText(ctx);
	ctx_str = ctx_str.substr(0, method->stop->getStopIndex() - ctx->start->getStartIndex() + 1);
	int func_call_len = (int)start_index - ctx->start->getStartIndex();
	int method_len = (int)method->stop->getStopIndex() - method->start->getStartIndex();
	std::string expr = "";
	int index = 0;
	int offset1 = 0;
	int offset2 = 0;
	std::vector<std::pair<int, int>> arg_offset_list;
	int local_id_end_offset = 0;
	std::string typename_arg;

	/*
	 * Extract typename from second argument of VALUE function which is 'typename',
	 * and also update the local_id_end_offset accordingly for VALUE function.
	 */
	if (method->xml_methods() && method->xml_methods()->xml_func_arg()->VALUE())
	{
		typename_arg = extract_xml_value_typearg(method->xml_methods()->expression_list()->expression()[1]);

		/*
		 * local_id_end_offset is going to increase by the length of string 'CAST('
		 */
		local_id_end_offset += fragment_CAST_prefix.length();
	}

	/* writing the previously rewritten XML and/or Geospatial context */
	handleRewrittenDotContext(
			ctx_str, ctx->start->getStartIndex(), method->stop->getStopIndex(), start_index,
			true, false, /* conditionally execute the block inside handleRewrittenDotContext() */
			rewritten_query_fragment, arg_offset_list, keysToRemove, expr, index, offset1, offset2);

	/* quoting local_id here so as to remove possibility of multiple rewrites in a single context */
	for (const auto &entry : local_id_positions)
	{
		if(entry.first >= ctx->start->getStartIndex() && entry.first <= start_index)
		{
			std::vector<std::pair<int, int>> arg_offset_list_empty; // not used but required for call below

			/* Here we are quoting local_id which are before the function name */
			int offset_added = handleLocalIdQuoted(
										entry.first, entry.second, ctx->start->getStartIndex(), start_index,
										(offset1 - (int)ctx->start->getStartIndex()),
										arg_offset_list_empty, keysToRemove, expr);
			offset1 += offset_added;
		}
		else if(entry.first >= arg_list_start_index && entry.first <= arg_list_stop_index)
		{
			/* Here we are quoting local_id which are within the argument list of the function */
			int offset_added = handleLocalIdQuoted(
										entry.first, entry.second, arg_list_start_index, arg_list_stop_index,
										(offset1 + local_id_end_offset - (int)ctx->start->getStartIndex()),
										arg_offset_list, keysToRemove, expr);
			offset2 += offset_added;
			local_id_end_offset += offset_added;
			/* Record local_id quoting delta so first_arg slicing below (spatial prefilter) sees it. */
			if (offset_added > 0)
				arg_offset_list.push_back(std::make_pair((int)entry.first, offset_added));
		}
	}
	for (const auto &key : keysToRemove) local_id_positions.erase(key);
	keysToRemove.clear();

	std::string rewritten_exp = expr.substr((int)method->start->getStartIndex() - ctx->start->getStartIndex() + offset1, method_len + offset2) + "," + expr.substr(0, func_call_len + offset1 + 1) + ")";

	/* If XML namespace context is active, inject namespace array as extra argument */
	if (method->xml_methods())
	{
		std::set<std::string> declared;
		std::string ns_array = xml_method_namespace_array(method, &declared);

		check_xml_method_prefixes(method->xml_methods()->xml_func_arg(),
								  method->xml_methods()->expression_list(),
								  declared);
		/* Insert namespace array before the closing ')' */
		if (!ns_array.empty())
			rewritten_exp = rewritten_exp.substr(0, rewritten_exp.size() - 1) +
				"," + ns_array + ")";
	}

	if (method->xml_methods() && method->xml_methods()->xml_func_arg()->VALUE())
	{
		rewritten_exp = fragment_CAST_prefix + rewritten_exp + " as " + typename_arg + ")";
	}

	/* Inject spatial pre-filters (bbox / distance) for predicates like
	 * col.STIntersects(...) = 1 or col.STDistance(...) < threshold.
	 */
	if (method->spatial_methods()
		&& method->spatial_methods()->geospatial_func_arg()
		&& method->spatial_methods()->expression_list()
		&& !method->spatial_methods()->expression_list()->expression().empty()
		&& is_in_spatial_predicate_context(ctx)
		&& !is_spatial_predicate_negated(ctx))
	{
		std::string spatial_func_name = ::getFullText(method->spatial_methods()->geospatial_func_arg());
		std::string col_ref = expr.substr(0, func_call_len + offset1 + 1);

		std::string first_arg = slice_first_arg_from_rewritten_expr(
			method->spatial_methods()->expression_list()->expression().front(),
			expr, ctx->start->getStartIndex(), offset1, arg_offset_list);

		if (is_spatial_predicate_eq_one(ctx))
			rewritten_exp = maybe_inject_spatial_bbox_filter(spatial_func_name, col_ref, first_arg, rewritten_exp);

		rewritten_exp = maybe_inject_spatial_distance_filter_for_ctx(
			ctx, spatial_func_name, col_ref, first_arg, rewritten_exp);
	}

	rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(ctx_str.c_str(), rewritten_exp.c_str())));
}

///////////////////////////////////////////////////////////////////////////////
// Spatial Query Helper
////////////////////////////////////////////////////////////////////////////////

/*
 * In this helper function we Rewrite the Query for Geospatial Handling
 * For Col_Ref Functions (such as STX, STY, Lat, Long) : ColRef.Func_name  ->  (ColRef).Func_name
 */
template<class T>
void
rewrite_geospatial_col_ref_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t geospatial_start_index)
{
	std::string ctx_str = ::getFullText(ctx);
	ctx_str = ctx_str.substr(0, method->stop->getStopIndex() - ctx->start->getStartIndex() + 1);
	int func_call_len = (int)geospatial_start_index - ctx->start->getStartIndex();
	int method_len = (int)method->stop->getStopIndex() - method->start->getStartIndex();
	std::string expr = "";
	int offset1 = 0;

	handleGeospatialContextLocalId(ctx, ctx_str, method, geospatial_start_index, offset1, expr);

	std::string rewritten_exp = "(" + expr.substr(0, func_call_len + offset1 + 1) + ")." + expr.substr((int)method->start->getStartIndex() - ctx->start->getStartIndex() + offset1, method_len + 1);
	rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(ctx_str.c_str(), rewritten_exp.c_str())));
}

/*
 * In this helper function we Rewrite the Query for Geospatial Handling
 * For Func_Ref Functions with no args (such as STAsText(), STAsBinary()) : ColRef.Func_name()  ->  Func_name(ColRef)
 */
template<class T>
void
rewrite_geospatial_func_ref_no_arg_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t geospatial_start_index)
{
	std::string ctx_str = ::getFullText(ctx);
	ctx_str = ctx_str.substr(0, method->stop->getStopIndex() - ctx->start->getStartIndex() + 1);
	int func_call_len = (int)geospatial_start_index - ctx->start->getStartIndex();
	int method_len = (int)method->stop->getStopIndex() - method->start->getStartIndex();
	std::string expr = "";
	int offset1 = 0;

	handleGeospatialContextLocalId(ctx, ctx_str, method, geospatial_start_index, offset1, expr);

	std::string rewritten_exp = expr.substr((int)method->start->getStartIndex() - ctx->start->getStartIndex() + offset1, method_len) + expr.substr(0, func_call_len + offset1 + 1) + ")";
	rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(ctx_str.c_str(), rewritten_exp.c_str())));
}

/*
 * In this helper function we Rewrite the Query for Geospatial Handling
 * For Col_Ref Functions (such as STX, STY, Lat, Long) : ColRef.Func_name  ->  (ColRef).Func_name
 * For Func_Ref Functions (such as STAsText, STAsBinary, STDistance) : ColRef.Func_name (arg_list)  ->  Func_name (arg_list, ColRef)
 */
template<class T>
void
rewrite_geospatial_query_helper(T ctx, TSqlParser::Method_callContext *method, size_t geospatial_start_index)
{
	/* Check whether it is a Col_Ref Function or a Func_Ref Function */
	if(method->spatial_methods()->geospatial_col() && !method->spatial_methods()->LR_BRACKET() ) 
		rewrite_geospatial_col_ref_query_helper(ctx, method, geospatial_start_index);
	else if(method->spatial_methods()->geospatial_func_no_arg() && !method->spatial_methods()->expression_list() ) 
		rewrite_geospatial_func_ref_no_arg_query_helper(ctx, method, geospatial_start_index);
	else if(method->spatial_methods()->geospatial_func_arg() && method->spatial_methods()->expression_list() ) 
		rewrite_dot_func_ref_args_query_helper(ctx, method, geospatial_start_index, method->spatial_methods()->expression_list()->start->getStartIndex(), method->spatial_methods()->expression_list()->stop->getStopIndex());
}

///////////////////////////////////////////////////////////////////////////////
// End of Spatial Query Helper
////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
// Spatial Query Helper for Function Calls
////////////////////////////////////////////////////////////////////////////////

/*
 * In this helper function we Rewrite the Query for Geospatial Handling
 * This implementation is different for Function_Call Rule
 * For Func_Ref Functions with no args (such as STAsText(), STAsBinary()) : ColRef.Func_name()  ->  Func_name(ColRef)
 */
template<class T>
void
rewrite_function_call_geospatial_func_ref_no_arg(T ctx)
{
	std::vector<size_t> keysToRemove;
	std::string func_ctx = ::getFullText(ctx);

	std::string arg_ctx = "";
	int index = (int) ctx->spatial_proc_name_server_database_schema()->stop->getStopIndex() - ctx->spatial_proc_name_server_database_schema()->start->getStartIndex() + 1; 
	int length = (int) ctx->stop->getStopIndex() - ctx->spatial_proc_name_server_database_schema()->stop->getStopIndex() - 1; 

	/* rewriting the query as: table.col.STAsText() -> STAsText(table.col) */
	if (ctx->spatial_proc_name_server_database_schema()->table) arg_ctx += stripQuoteFromId(ctx->spatial_proc_name_server_database_schema()->table) + ".";
	arg_ctx += stripQuoteFromId(ctx->spatial_proc_name_server_database_schema()->column);
	std::string rewritten_func = ::getFullText(ctx->spatial_proc_name_server_database_schema()->geospatial_func_no_arg()) + func_ctx.substr(index, length) + arg_ctx + ")";
	rewritten_query_fragment.emplace(std::make_pair(ctx->spatial_proc_name_server_database_schema()->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_func.c_str())));
}

///////////////////////////////////////////////////////////////////////////////
// End of Spatial Query Helper for Function Calls 
////////////////////////////////////////////////////////////////////////////////

/*
 * In this helper function we rewrite the Query for Dot Function Handling
 * This implementation is different for Function_Call Rule
 * For Func_Ref Functions with args (such as EXIST(arg), STDistance(arg)) : ColRef.Func_name(arg_list)  ->  Func_name(arg_list, ColRef)
 *
 * Exception: For XML Value function rewriting will happen as follows
 *   ColRef.VALUE(xpath, 'typename')  -> convert(typename, bbf_xmlvalue(xpath, 'typename', ColRef))
 */
template<class T>
void
rewrite_function_call_dot_func_ref_args(T ctx)
{
	std::vector<size_t> keysToRemove;
	std::string func_ctx = ::getFullText(ctx);
	size_t col_stop_index, func_start_index, arg_list_start_index, arg_list_stop_index;

	if (ctx->spatial_proc_name_server_database_schema())
	{
		col_stop_index = ctx->spatial_proc_name_server_database_schema()->column->stop->getStopIndex();
		func_start_index = ctx->spatial_proc_name_server_database_schema()->geospatial_func_arg()->start->getStartIndex();
		arg_list_start_index = ctx->function_arg_list()->start->getStartIndex();
		arg_list_stop_index = ctx->function_arg_list()->stop->getStopIndex();
	}
	else if (ctx->xml_proc_name_table_column())
	{
		col_stop_index = ctx->xml_proc_name_table_column()->column->stop->getStopIndex();
		func_start_index = ctx->xml_proc_name_table_column()->xml_func_arg()->start->getStartIndex();
		arg_list_start_index = ctx->expression_list()->start->getStartIndex();
		arg_list_stop_index = ctx->expression_list()->stop->getStopIndex();
	}
	else
	{
		/* rewrite only in case of xml and spatial function */
		return;
	}

	int col_len = (int)col_stop_index - ctx->start->getStartIndex();
	int method_len = (int)ctx->stop->getStopIndex() - func_start_index;
	std::string expr = "";
	int index = 0;
	int offset1 = 0;
	int offset2 = 0;
	std::vector<std::pair<int, int>> arg_offset_list;
	int local_id_end_offset = 0;
	std::string typename_arg = "";

	/*
	 * Extract typename from second argument of VALUE function which is 'typename',
	 * and also update the local_id_end_offset accordingly for VALUE function.
	 */
	if (ctx->xml_proc_name_table_column() &&  ctx->xml_proc_name_table_column()->xml_func_arg()->VALUE())
	{
		typename_arg = extract_xml_value_typearg(ctx->expression_list()->expression()[1]);

		/*
		 * local_id_end_offset is going to increase by the length of string 'CAST('
		 */
		local_id_end_offset += fragment_CAST_prefix.length();
	}

	/* writing the previously rewritten Dot Function context */
	handleRewrittenDotContext(
			func_ctx, ctx->start->getStartIndex(), ctx->stop->getStopIndex(), col_stop_index,
			true, true, /* always execute the block inside handleRewrittenDotContext() */
			rewritten_query_fragment, arg_offset_list, keysToRemove, expr, index, offset1, offset2);

	/* quoting local_id here so as to remove possibility of multiple rewrites in a single context */
	for (const auto &entry : local_id_positions)
	{
		/* Here we are quoting local_id which are within the argument list of the function */
		int offset_added = handleLocalIdQuoted(
									entry.first, entry.second, arg_list_start_index, arg_list_stop_index,
									(offset1 + local_id_end_offset - (int)ctx->start->getStartIndex()),
									arg_offset_list, keysToRemove, expr);
		offset2 += offset_added;
		local_id_end_offset += offset_added;
		/* Record local_id quoting delta so first_arg slicing below (spatial prefilter) sees it. */
		if (offset_added > 0)
			arg_offset_list.push_back(std::make_pair((int)entry.first, offset_added));
	}
	for (const auto &key : keysToRemove) local_id_positions.erase(key);
	keysToRemove.clear();
	/*
	 * Rewriting the query as: table.col.Func_name(arg) -> Func_name(arg, table.col)
	 */
	std::string rewritten_func = expr.substr((int)func_start_index - ctx->start->getStartIndex() + offset1, method_len + offset2) + "," + expr.substr(0, col_len + offset1 + 1) + ")";

	/* If XML namespace context is active, inject namespace array as extra argument */
	if (ctx->xml_proc_name_table_column())
	{
		std::set<std::string> declared;
		std::string ns_array = xml_method_namespace_array(ctx, &declared);

		check_xml_method_prefixes(
			ctx->xml_proc_name_table_column()->xml_func_arg(),
			ctx->expression_list(), declared);
		if (!ns_array.empty())
			rewritten_func =
				rewritten_func.substr(0, rewritten_func.size() - 1) + "," +
				ns_array + ")";
	}

	if (ctx->xml_proc_name_table_column() &&  ctx->xml_proc_name_table_column()->xml_func_arg()->VALUE())
	{
		rewritten_func = fragment_CAST_prefix + rewritten_func + " as " + typename_arg + ")";
	}

	/* Inject spatial pre-filters (bbox / distance) for predicates like
	 * col.STIntersects(...) = 1 or col.STDistance(...) < threshold.
	 */
	if (ctx->spatial_proc_name_server_database_schema()
		&& ctx->spatial_proc_name_server_database_schema()->geospatial_func_arg()
		&& ctx->function_arg_list()
		&& !ctx->function_arg_list()->expression().empty()
		&& is_in_spatial_predicate_context(ctx)
		&& !is_spatial_predicate_negated(ctx))
	{
		std::string spatial_func_name = ::getFullText(ctx->spatial_proc_name_server_database_schema()->geospatial_func_arg());
		std::string col_ref = expr.substr(0, col_len + offset1 + 1);

		std::string first_arg = slice_first_arg_from_rewritten_expr(
			ctx->function_arg_list()->expression().front(),
			expr, ctx->start->getStartIndex(), offset1, arg_offset_list);

		if (is_spatial_predicate_eq_one(ctx))
			rewritten_func = maybe_inject_spatial_bbox_filter(spatial_func_name, col_ref, first_arg, rewritten_func);

		rewritten_func = maybe_inject_spatial_distance_filter_for_ctx(
			ctx, spatial_func_name, col_ref, first_arg, rewritten_func);
	}

	rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_func.c_str())));
}

/* handle rewriting and local_id quoting for geospatial cases */
template<class T>
static void
handleGeospatialContextLocalId(T ctx, const std::string ctx_str, TSqlParser::Method_callContext *method, const size_t geospatial_start_index, int &offset1, std::string &expr)
{
	std::vector<size_t> keysToRemove;
	int index = 0;
	int offset2_not_used = 0;	/* not used, needed for call below */
	std::vector<std::pair<int, int>> arg_offset_list_not_used; /* not used, needed for call below */

	/* writing the previously rewritten Geospatial context */
	handleRewrittenDotContext(
			ctx_str, ctx->start->getStartIndex(), method->stop->getStopIndex(), geospatial_start_index,
			false, false, /* never execute the block inside handleRewrittenDotContext() */
			rewritten_query_fragment, arg_offset_list_not_used, keysToRemove, expr, index, offset1, offset2_not_used);

	/* quoting local_id here so as to remove possibility of multiple rewrites in a single context */
	for (const auto &entry : local_id_positions)
	{
		std::vector<std::pair<int, int>> arg_offset_list_empty; // not used but required for call below

		/* Here we are quoting local_id which are before the function name */
		int offset_added = handleLocalIdQuoted(
									entry.first, entry.second, ctx->start->getStartIndex(), geospatial_start_index,
									(offset1 - (int)ctx->start->getStartIndex()),
									arg_offset_list_empty, keysToRemove, expr);
		offset1 += offset_added;
	}
	for (const auto &key : keysToRemove) local_id_positions.erase(key);
	keysToRemove.clear();
}

/* Generic function for quoting local_id */
static int
handleLocalIdQuoted(const size_t entry_first, const std::string entry_second,
					const size_t lower_bound, const size_t upper_bound,
					const int local_index_offset,
					const std::vector<std::pair<int, int>> arg_offset_list,
					std::vector<size_t> &keysToRemove,
					std::string &expr)
{
	int offset_added = 0;

	if (entry_first >= lower_bound && entry_first <= upper_bound)
	{
		int local_index = (int)entry_first + local_index_offset;
		for (size_t i = 0; i < arg_offset_list.size(); i++)
		{
			if ((size_t)arg_offset_list[i].first < entry_first) local_index += arg_offset_list[i].second;
		}
		if (expr.substr(local_index, entry_second.size()) == entry_second)
		{
			keysToRemove.push_back(entry_first);
			expr = expr.substr(0, local_index) + "\"" + entry_second + "\"" + expr.substr(local_index + entry_second.size());
			offset_added += 2;  // two quotes are added, so two extra positions need to be accounted for
		}
	}
	return offset_added;
}

/* handle previously rewritten XML / Geospatial / dot-function context */
static void
handleRewrittenDotContext(
					const std::string str, const size_t lower_bound, const size_t upper_bound,
					const size_t lower_bound_2, const bool exec_block_never, const bool exec_block_always,
					std::map<size_t, pair<std::string, std::string>> &rewritten_query_fragment,
					std::vector<std::pair<int, int>> &arg_offset_list,
					std::vector<size_t> &keysToRemove,
					std::string &expr, int &index, int &offset1, int &offset2)
{
	bool additional_condition = false;

	for (auto &entry : rewritten_query_fragment)
	{
		if (exec_block_never && !exec_block_always)
		{
			/* only eval this condition in case we are called for the case that the block may need to be executed */
			additional_condition = (entry.first > lower_bound_2 && entry.first <= upper_bound);
		}

		if(entry.first >= lower_bound && entry.first <= upper_bound)
		{
			expr += str.substr(index, (int)entry.first - lower_bound - index) + entry.second.second;
			index = (int)entry.first - lower_bound + entry.second.first.size();
			keysToRemove.push_back(entry.first);
			if(entry.first <= lower_bound_2) offset1 += (int)entry.second.second.size() - entry.second.first.size();

			/*
			 * The following is ugly: we have three highly identical copies of this code, but they differ in
			 * whether the block below will be executed: (always | never | depending on condition)
			 * To make this work, we pass two boolean flags into this call.
			 * (With hindsight, perhaps this could have been written differently altogether, but it's
			 * too tricky to fully rewrite it now)
			 */
			else if (exec_block_never && (exec_block_always || additional_condition))
			{
				offset2 += (int)entry.second.second.size() - entry.second.first.size();
				/* storing these values in a list so that we could correctly calculate the offset for local_id argument rewrites */
				arg_offset_list.push_back(std::make_pair((int)entry.first, (int)entry.second.second.size() - entry.second.first.size()));
			}
		}
	}

	for (const auto &key : keysToRemove) rewritten_query_fragment.erase(key);
	keysToRemove.clear();
	expr += str.substr(index);
}

static void
handleGeospatialFunctionsInFunctionCall(TSqlParser::Function_callContext *ctx)
{
	/* Handles rewrite of geospatial function calls */
	if (ctx->spatial_proc_name_server_database_schema())
	{
		if (ctx->spatial_proc_name_server_database_schema()->schema) throw PGErrorWrapperException(ERROR, ERRCODE_FEATURE_NOT_SUPPORTED, "Remote procedure/function reference with 4-part object name is not currently supported in Babelfish", getLineAndPos(ctx));

		/* This if-elseIf clause rewrites the query in case of geospatial function calls */
		if (ctx->spatial_proc_name_server_database_schema()->geospatial_func_arg() && ctx->function_arg_list())
			rewrite_function_call_dot_func_ref_args(ctx);
		else if (ctx->spatial_proc_name_server_database_schema()->geospatial_func_no_arg() && !ctx->function_arg_list())
			rewrite_function_call_geospatial_func_ref_no_arg(ctx);
	}
}

static void
validateXMLFunctionArgs(TSqlParser::Xml_func_argContext *xml_func, TSqlParser::Expression_listContext *expr_list)
{
    /* NB: T-SQL requires the XML method names to be in lowercase, but this is not enforced in Babelfish */
    
	/* XML .exist() function requires only 1 argument */
	if (xml_func->EXIST() && (expr_list == NULL || expr_list->expression().size() != 1))
		throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_FUNCTION, "The exist function requires 1 argument(s).", getLineAndPos(xml_func));

	/* XML .value() function requires only 2 argument */
	if (xml_func->VALUE() && (expr_list == NULL || expr_list->expression().size() != 2))
		throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_FUNCTION, "The value function requires 2 argument(s).", getLineAndPos(xml_func));

	/* XML .query() function requires only 1 argument */
	if (xml_func->QUERY() && (expr_list == NULL || expr_list->expression().size() != 1))
		throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_FUNCTION, "The query function requires 1 argument(s).", getLineAndPos(xml_func));

	/* Only string literal is allowed as XPath argument for XML Functions */
	if (expr_list)
	{
		std::vector<TSqlParser::ExpressionContext *> expression_list = expr_list->expression();
		for (size_t i = 0; i < expression_list.size(); ++i)
		{
			TSqlParser::ExpressionContext *expr = expression_list[i];
			if (!(dynamic_cast<TSqlParser::Constant_exprContext*>(expr) && static_cast<TSqlParser::Constant_exprContext*>(expr)->constant()->char_string()))
				throw PGErrorWrapperException(ERROR,
						ERRCODE_INVALID_PARAMETER_VALUE,
						format_errmsg("The argument %d of the XML data type method \"%s\" must be a string literal.",
										(i+1), ::getFullText(xml_func).c_str()),
						getLineAndPos(expr));
		}
	}
}

static void
validateXMLNodeFunctionArg(TSqlParser::Xml_nodes_methodContext *ctx)
{
    /* NB: T-SQL requires the XML method names to be in lowercase, but this is not enforced in Babelfish */
		
	/* XML .nodes() function requires only 1 argument */
	if ((ctx->expression_list() != NULL) || (ctx->expression() == NULL && ctx->char_string() == NULL))
		throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_FUNCTION, "The nodes function requires 1 argument(s).", getLineAndPos(ctx));

	/* XML .nodes() can be prefixed by 'table.column.' or 'column.' but not with a more extended name */
	if (ctx->full_column_name() != NULL)
	{
		std::string full_column_name_str = ::getFullText(ctx->full_column_name());
		if ((ctx->full_column_name()->DOT().size() > 1) || (!full_column_name_str.empty() && full_column_name_str.front() == '.'))
			throw PGErrorWrapperException(ERROR, ERRCODE_UNDEFINED_FUNCTION, "The nodes function can be qualified by 'table.column.' or 'column.'", getLineAndPos(ctx));
	}

	/* Only string literal is allowed as XPath argument for XML Functions. 
	 * We can detect this directly from the grammar as the argument must be char_string
	 */
	if (ctx->expression())
	{
		/* The argument is not a char_string */
		throw PGErrorWrapperException(ERROR, 
				ERRCODE_INVALID_PARAMETER_VALUE, 
				format_errmsg("The argument %d of the XML data type method \"%s\" must be a string literal.",
								1, "nodes"), 
				getLineAndPos(ctx->expression()));
	}
}

static void
handleXMLFunctionsInFunctionCall(TSqlParser::Function_callContext *ctx)
{
	/* Handles rewrite of xml function calls */
	if (ctx->xml_proc_name_table_column())
	{
		/* validate the xml method arguments before rewriting */
		validateXMLFunctionArgs(ctx->xml_proc_name_table_column()->xml_func_arg(), ctx->expression_list());

		rewrite_function_call_dot_func_ref_args(ctx);
	}
}

static void 
handleClrUdtFuncCall(TSqlParser::Clr_udt_func_callContext *ctx)
{
	/* checking if CLR_UDT types */
	if(ctx != NULL && !ctx->DOT().empty())
	{
		std::vector<TSqlParser::Method_callContext *> method_calls = ctx->method_call();
		for (size_t i = 0; i < method_calls.size(); ++i)
		{
			TSqlParser::Method_callContext *method = method_calls[i];
			size_t ind = -1;
			if (i == 0)
			{
				if(ctx->local_id()) ind = ctx->local_id()->stop->getStopIndex();
				else if(ctx->subquery()) ind = ctx->subquery()->stop->getStopIndex();
				else if(ctx->function_call()) ind = ctx->function_call()->stop->getStopIndex();
				else if(ctx->RR_BRACKET()) ind = ctx->RR_BRACKET()->getSymbol()->getStopIndex();
				else if(ctx->datatype_coloncolon_methods()) ind = ctx->datatype_coloncolon_methods()->stop->getStopIndex();
			}
			else ind = method_calls[i-1]->stop->getStopIndex();

			/* rewriting the query in case of geospatial function calls */
			if (method->spatial_methods())
			{
				rewrite_geospatial_query_helper(ctx, method, ind);
			}

			/* rewriting the query in case of xml function calls */
			if (method->xml_methods())
			{
				/* validate the xml method arguments before rewriting */
				validateXMLFunctionArgs(method->xml_methods()->xml_func_arg(), method->xml_methods()->expression_list());

				size_t expr_list_start_index = method->xml_methods()->expression_list()->start->getStartIndex();
				size_t expr_list_stop_index = method->xml_methods()->expression_list()->stop->getStopIndex();
				rewrite_dot_func_ref_args_query_helper(ctx, method, ind, expr_list_start_index, expr_list_stop_index);
			}
		}
	}
}

static void
handleFullColumnNameCtx(TSqlParser::Full_column_nameContext *ctx)
{
	GetCtxFunc<TSqlParser::Full_column_nameContext *> getSchema = [](TSqlParser::Full_column_nameContext *o) { return o->schema; };
	GetCtxFunc<TSqlParser::Full_column_nameContext *> getTablename = [](TSqlParser::Full_column_nameContext *o) { return o->tablename; };

	std::string func_name;
	/* Handles rewrite of geospatial query */
	if(ctx->column_name) func_name = stripQuoteFromId(ctx->column_name);
	else if (ctx->geospatial_col())
	{
		/* Throwing error similar to TSQL as we do not allow 4-Part name for geospatial function calls */
		if(ctx->schema) throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("The multi-part identifier \"%s\" could not be bound.", ::getFullText(ctx).c_str()), getLineAndPos(ctx));

		/* Rewriting the query as: table.col.STX -> (table.col).STX */
		std::string ctx_str = ::getFullText(ctx);
		std::string rewritten_func_name = "(" + ctx_str.substr(0, ctx->column->stop->getStopIndex() - ctx->start->getStartIndex() + 1) + ")." + ctx_str.substr(ctx->geospatial_col()->start->getStartIndex() - ctx->start->getStartIndex());
		rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(ctx_str, rewritten_func_name.c_str())));
	}

	std::string rewritten_name = rewrite_column_name_with_omitted_schema_name(ctx, getSchema, getTablename);
	std::string rewritten_schema_name = rewrite_information_schema_to_information_schema_tsql(ctx, getSchema);
	if (!rewritten_name.empty())
		rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(::getFullText(ctx), rewritten_name)));
	if (pltsql_enable_tsql_information_schema && !rewritten_schema_name.empty())
		rewritten_query_fragment.emplace(std::make_pair(ctx->schema->start->getStartIndex(), std::make_pair(::getFullText(ctx->schema), rewritten_schema_name)));

	if (does_object_name_need_delimiter(ctx->tablename))
		rewritten_query_fragment.emplace(std::make_pair(ctx->tablename->start->getStartIndex(), std::make_pair(::getFullText(ctx->tablename), delimit_identifier(ctx->tablename))));

	// qualified identifier doesn't need delimiter
	if (ctx->DOT().empty() && does_object_name_need_delimiter(ctx->column_name))
		rewritten_query_fragment.emplace(std::make_pair(ctx->column_name->start->getStartIndex(), std::make_pair(::getFullText(ctx->column_name), delimit_identifier(ctx->column_name))));
}

static bool
does_object_name_need_delimiter(TSqlParser::IdContext *id)
{
	if (!id)
		return false;

	if (!id->ID() && !id->keyword())
		return false; // already delimited

	std::string id_str = ::getFullText(id);
	for (size_t i=0; i<get_num_column_names_to_be_delimited(); ++i)
	{
		const char *keyword = column_names_to_be_delimited[i];
		if (pg_strcasecmp(keyword, id_str.c_str()) == 0)
			return true;
	}
	for (size_t i=0; i<get_num_pg_reserved_keywords_to_be_delimited(); ++i)
	{
		const char *keyword = pg_reserved_keywords_to_be_delimited[i];
		if (pg_strcasecmp(keyword, id_str.c_str()) == 0)
			return true;
	}
	return false;
}

static std::string
delimit_identifier(TSqlParser::IdContext *id)
{
	return std::string("[") + ::getFullText(id) + "]";
}

/**
 * Checks if the number of format specifiers in the message
 * is exceeding the limit i.e 20
 * The logic to check number of format specifier is based on 
 * the prepare_format_string function in string.c file
 **/
static bool 
does_msg_exceeds_params_limit(const std::string& msg)
{
	//end is at msg.length() - 1 since we dont count '%' as a param if it is the last character
	int paramCount = 0, end = msg.length() - 1, idx = 0;

	while(idx < end)
	{
		if(msg[idx++] == '%'){
			paramCount++;
		}
	}

	return paramCount > RAISE_ERROR_PARAMS_LIMIT;
}

// getIDName() - returns the name found in one of the given TerminalNodes
//
//	We expect one non-null pointer and two null pointers.  The first (dq)
//  will be non-null if we are working with a DOUBLE_QUOTE_ID() - we
//  strip off the double-quotes and return the result.  The second (sb)
//  will be non-null if we are working with a SQUARE_BRACKET_ID() - we
//  strip off the square brackets and return the result.  The last (id)
//  will be non-null if we are working on an ID() - we just return the
//  name itself.
static std::string
getIDName(TerminalNode *dq, TerminalNode *sb, TerminalNode *id)
{
	Assert(dq || sb || id);

	if (dq)
	{
		std::string name{dq->getSymbol()->getText()};
		Assert(name.front() == '"');
		Assert(name.back() == '"');

		name = name.substr(1, name.size() - 2);

		return name;
	}
	else if (sb)
	{
		std::string name{sb->getSymbol()->getText()};
		Assert(name.front() == '[');
		Assert(name.back() == ']');

		name = name.substr(1, name.size() - 2);

		return name;
	}
	else
	{
		return std::string(id->getSymbol()->getText());
	}
}

// rewriteDoubleQuotedString() - change double-quoted string to single-quoted
// A double-quoted string must be changed to a single-quoted string
// since PG accepts only single quotes as string delimiters. This requires:
// - change the enclosing quotes to single quotes
// - escape any single quotes in the string by doubling them
// - unescape any double quotes
std::string 
rewriteDoubleQuotedString(const std::string strDoubleQuoted)
{
	std::string str = strDoubleQuoted;

	Assert(str.front() == '"');
	Assert(str.back() == '"');

	// For any embedded single-quotes, these must be escaped by doubling them
	for (size_t i = str.find("\'", 1);  // start at pos 1: char 0 has the enclosing quote
		i != std::string::npos;   
		i = str.find("\'", i + 2) )
	{
		str.replace(i, 1, "''");	    // Change single quote to 2 single-quotes
	}

	// Now change the enclosing quotes, i.e. from "foo" to 'foo'
	// Must do this after embedded single-quote handling above
	str.front() = '\'';
	str.back() = '\'';

	// For any embedded double-quotes, these must be un-escaped by removing one of the two
	for (size_t i = str.find("\"\"", 1);  // Start at pos 1: char 0 has the enclosing quote
		i != std::string::npos; 
		i = str.find("\"\"", i + 1) )
	{
		str.replace(i, 2, "\"");	     // Remove one of the double quotes
	}

	return str;
}

// Escape double quotes by doubling them
std::string 
escapeDoubleQuotes(const std::string strWithDoubleQuote)
{
	std::string quote = "\"";
	std::string str = strWithDoubleQuote;

	// If the string contains embedded quotes, these must be escaped by doubling them
	for (size_t i = str.find(quote, 1);  // Start at pos 1: char 0 has the enclosing delimiter
		i != std::string::npos;   
		i = str.find(quote, i + 2) )
	{
		str.replace(i, 1, quote+quote);	 // Change quote to 2 quotes
	}

	return str;
}

PLtsql_stmt *
makeChangeDbOwnerStatement(TSqlParser::Alter_authorizationContext *ctx)
{
	PLtsql_stmt_change_dbowner *result = makeNode(PLtsql_stmt_change_dbowner);

	result->cmd_type = PLTSQL_STMT_CHANGE_DBOWNER;
	result->lineno = getLineNo(ctx);

	// 'table' represents the actual database name in the grammar
	std::string db_name_str = stripQuoteFromId(ctx->entity_name()->table);
	result->db_name = pstrdup(downcase_truncate_identifier(db_name_str.c_str(), db_name_str.length(), true));

	// Login name for the new owner
	std::string new_owner_name_str = stripQuoteFromId(ctx->authorization_grantee()->id());
	result->new_owner_name = pstrdup(downcase_truncate_identifier(new_owner_name_str.c_str(), new_owner_name_str.length(), true));

	return (PLtsql_stmt *) result;
}

static PLtsql_stmt *
makeAlterDatabaseStatement(TSqlParser::Alter_databaseContext *ctx)
{
	PLtsql_stmt_alter_db *result = makeNode(PLtsql_stmt_alter_db);

	result->cmd_type = PLTSQL_STMT_ALTER_DB;
	result->lineno = getLineNo(ctx);

	std::string old_db_name_str = stripQuoteFromId(ctx->database);
	std::string new_old_name_str = stripQuoteFromId(ctx->new_name);

	result->old_db_name = pstrdup(downcase_truncate_identifier(old_db_name_str.c_str(), old_db_name_str.length(), true));
	result->new_db_name = pstrdup(downcase_truncate_identifier(new_old_name_str.c_str(), new_old_name_str.length(), true));
	/* Preserve the user-typed new name (case/length) for the orig_name column. */
	result->orig_new_db_name = pstrdup(new_old_name_str.c_str());

	return (PLtsql_stmt *) result;
}

// Look for '<number>E' : T-SQL allows the exponent to be omitted (defaults to 0), but PG raises an error 
// The REAL token is generated by the lexer; check the actual string to see if this is REAL notation
// Notes: 
//  * the mantissa may also start with a '.', i.e. '.5e'
//  * the exponent may just be a + or - sign (means '0'; 1e+ ==> 1e0 )
void
handleFloatWithoutExponent(TSqlParser::ConstantContext *ctx) 
{
	std::string str = getFullText(ctx);

	// Check for case where exponent is only a sign: 2E+ , 2E-
	if ((str.back() == '+') || (str.back() == '-'))
	{
		// remove terminating sign
		str.pop_back();

		if ((str.back() == 'E') || (str.back() == 'e'))
		{
			// ends in 'E+' or 'E-', continue below
		}
		else 
		{
			// Whatever it is, it's not the notation we're looking for 
			return;
		}
	}

	if ((str.back() == 'E') || (str.back() == 'e'))
	{
		// remove terminating E
		str.pop_back();

		if ((str.front() == '+') || (str.front() == '-'))
		{
			 // remove leading sign
			 str.erase(0,1);
		}

		// Now check if this is a valid number. Note that it may start or end with '.' 
		// but in both cases it must have at least one digit as well.  
		size_t dot = str.find(".");
		if (dot != std::string::npos)
		{
			 // remove the dot
			 str.erase(dot,1);
		}
    
		// What we have left now should be all digits
		bool is_number = true;
		if (str.length() == 0) 
		{
			is_number = false;
		}
		else
    	{
			for(size_t i = 0; i < str.length(); i++) 
			{
			    if (!isdigit(str[i])) 
			    {
			    	is_number = false;
			    	break;
			    }
			}
		}

		if (is_number)
		{
			// Rewrite the exponent by adding a '0'
			std::string str1 = getFullText(ctx);
			size_t startPosition = ctx->start->getStartIndex();
			if (in_execute_body_batch_parameter) startPosition += fragment_EXEC_prefix.length(); // add length of prefix prepended internally for execute_body_batch
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(str1, str1+"0")));
		}
	}
	return;
}

static void 
handleTableConstraintWithoutComma(TSqlParser::Column_def_table_constraintsContext *ctx)
{
	/*
	 * It is not documented but it seems T-SQL allows that column-definition is followed by table-constraint without COMMA.
	 * PG backend parser will throw a syntax error when this kind of query is inputted.
	 * It is not easy to add a rule accepting this syntax to backend parser because of many shift/reduce conflicts.
	 * To handle this case, add a compensation COMMA between column-definition and table-constraint here.
	 *
	 * This handling should be only applied to table-constraint following column-definition. Other cases (such as two column definitions without comma) should still throw a syntax error.
	 */
	ParseTree* prev_child = nullptr;
	for (ParseTree* child : ctx->children)
	{
		TSqlParser::Column_def_table_constraintContext* cdtctx = dynamic_cast<TSqlParser::Column_def_table_constraintContext*>(child);
		if (cdtctx && cdtctx->table_constraint())
		{
			TSqlParser::Column_def_table_constraintContext* prev_cdtctx = (prev_child ? dynamic_cast<TSqlParser::Column_def_table_constraintContext*>(prev_child) : nullptr);
			if (prev_cdtctx && prev_cdtctx->column_definition())
			{
				rewritten_query_fragment.emplace(std::make_pair(cdtctx->start->getStartIndex(), std::make_pair("", ","))); // add comma
			}
		}
		prev_child = child;
	}
	return;
}

static void
handleBitNotOperator(TSqlParser::Unary_op_exprContext *ctx)
{
	// For the bit negation unary operator ('~') always add a space ahead of it as there may be a '+' or '-' preceding it (but we cannot immediately tell from
	// the current context). Also add a space behind it, depending on whether specific characters follow directly without an intervening space.
	if (ctx->BIT_NOT())
	{
		std::string op   = getFullText(ctx->BIT_NOT()); // this is a bit redundant since it can only be '~', but keeping the same style as other rewrites
		std::string expr = getFullText(ctx->expression());
		std::string endSpace = "";
		if ((expr.front() == '+') || (expr.front() == '-') || (expr.front() == '@')) endSpace = " ";
		size_t startPosition = ctx->BIT_NOT()->getSymbol()->getStartIndex();
		rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(op, " "+op+endSpace)));
	}
	return;
}

static void
handleBitOperators(TSqlParser::Plus_minus_bit_exprContext *ctx)
{
	// For the bit operators AND, OR , XOR ('&', '|', '^') add a space behind it, depending on whether specific characters follow directly without an intervening space.
	if (ctx->BIT_AND() || ctx->BIT_OR() || ctx->BIT_XOR())
	{
		Assert(ctx->expression(1));
		std::string expr = getFullText(ctx->expression(1));
		if ((expr.front() = '+') || (expr.front() = '-') || (expr.front() = '@')) 
		{
			std::string op = getFullText(ctx->op);
			size_t startPosition = ctx->op->getStartIndex();
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(op, op+" ")));
		}
	}
	return;
}

static void
handleModuloOperator(TSqlParser::Mult_div_percent_exprContext *ctx)
{
	// For the modulo operator ('%') add a space behind it, depending on whether specific characters follow directly without an intervening space.
	if (ctx->PERCENT_SIGN())
	{
		Assert(ctx->expression(1));
		std::string expr = getFullText(ctx->expression(1));
		if ((expr.front() == '+') || (expr.front() == '-') || (expr.front() == '@')) 
		{
			std::string op = getFullText(ctx->PERCENT_SIGN()); // this is a bit redundant since it can only be '%', but keeping the same style as other rewrites
			size_t startPosition = ctx->PERCENT_SIGN()->getSymbol()->getStartIndex();
			rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(op, op+" ")));
		}
	}
	return;
}

void handleAtAtVarInPredicate(TSqlParser::PredicateContext *ctx)
{
	// For comparison operators directly followed by an '@@' variable, insert a space 
	// to avoid these being parsed incorrectly by PG; this applies to these following 
	// character sequences: =@@, >@@, <@@ as well as !=@ (single-@ variable)
	// Note: this issue does occur for assignments like 'SET @v=@@spid' or column aliases like 'SELECT a=@@spid'
	// Note: parameter defaults and named parameters are handled separately

	if ((ctx->comparison_operator()) && (ctx->expression().size() > 1))
	{
		std::string op = getFullText(ctx->comparison_operator());
		if ((op.back() == '=') || 
		    (op.back() == '>') || 
		    (op.back() == '<'))
		{
			// The operator must be followed immediately by the variable without any character in between
			Assert(ctx->expression(1));
			size_t startPosition = ctx->expression(1)->start->getStartIndex();
			if ((startPosition - ctx->comparison_operator()->stop->getStopIndex()) == 1)
			{
				std::string var = getFullText(ctx->expression(1));
				// The subsequent expression must be a variable starting with '@@'
				if (var.front() == '@') 
				{
					if ((var.at(1) == '@') || (pg_strncasecmp(op.c_str(), "!=", 2) == 0))
					{
						// Insert a space before the variable name
						rewritten_query_fragment.emplace(std::make_pair(startPosition, std::make_pair(var, " "+var)));
					}
				}
			}
		}
	}
	return;
}

static void
handleOrderByOffsetFetch(TSqlParser::Order_by_clauseContext *ctx)
{
	// Add brackets around the expressions for OFFSET..ROWS and FETCH..ROWS

	if (ctx->offset_exp) 
	{
		// Do not rewrite the entire expression since that will break the logic in the mutator when there is something inside the
		// expression that also needs rewriting (like a local variable @p which needs to be rewritten as "@p").
		// Instead, insert an opening and closing bracket in the right places.
		// Also, do not add a rewrite at the start position of the expression since there may be an '@' for a local var
		// at that position and the rewrite to double-quote the variable will be lost as a result.
		rewritten_query_fragment.emplace(std::make_pair((ctx->offset_exp->start->getStartIndex() - 1), std::make_pair("", " (")));
		rewritten_query_fragment.emplace(std::make_pair((ctx->offset_exp->stop->getStopIndex() + 1), std::make_pair("", ") ")));
	}

	if (ctx->fetch_exp) 
	{
		// See comment for offset_exp above.
		rewritten_query_fragment.emplace(std::make_pair((ctx->fetch_exp->start->getStartIndex() - 1), std::make_pair("", " (")));
		rewritten_query_fragment.emplace(std::make_pair((ctx->fetch_exp->stop->getStopIndex() + 1), std::make_pair("", ") ")));
	}

	return;
}

// Determine if a variable name contains a hash or starts with @@: these need special handling 
// since the PG backend isn't able to process these names otherwise.
// For predefined global @@variables, these should not be delimited as the backend handles these already.
static bool 
isAtAtUserVarName(const std::string name)
{
	if (name.length() >= 3)
	{
		if (name.front() == '@')
		{
			if (
				(name.find_first_of("#") != std::string::npos) ||
				(name[1] == '@')
			   )
			   {
					if (name.find_first_not_of("@#$_0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") == std::string::npos)
					{
						if (!is_tsql_atatglobalvar(name.c_str()))
						{
				 		  	return true;
				 		}
					}
			}
		}
	}
	return false;
}

// Check for same variable name as above, but delimited
static bool 
isDelimitedAtAtUserVarName(const std::string name)
{
	// Check for delimiters. Both square brackets and double quotes are used as delimiters for variable names.
	if (((name.front() == '[') && (name.back() == ']')) || ((name.front() == '"') && (name.back() == '"')))
	{
		if (isAtAtUserVarName(name.substr(1,name.length()-2)))
   		{
 		  	return true;
		}
	}
	return false;
}

// Set up rewrites for variables names containing a hash or starting with @@
static void
handleLocal_id(TSqlParser::Local_idContext *ctx, bool inSqlObject)
{
	std::string local_id = ::getFullText(ctx);

	// Don't do anything for a predefined T-SQL global @@variable
	if (!isAtAtUserVarName(local_id))
	{
		return;
	}

	// When this is for a table variable declaration, do not add delimiters at this point since internally the nestlevel will be attached first
	Assert(ctx->parent);
	auto parentCtx = ctx->parent;
	if (dynamic_cast<TSqlParser::Declare_statementContext *>(parentCtx))
	{
		TSqlParser::Declare_statementContext *declareCtx = static_cast<TSqlParser::Declare_statementContext *>(parentCtx);
		if (declareCtx->table_type_definition() != nullptr)
		{
			return;
		}
	}

	// For some cases, an @@var or @var# name should not be delimited when it is referenced inside a procedure or trigger, 
	// as it will be delimited once the body is executed.
	if (inSqlObject)
	{
		if (dynamic_cast<TSqlParser::Execute_statement_arg_namedContext *>(parentCtx))
		{
			return;
		}
		if (dynamic_cast<TSqlParser::Execute_parameterContext *>(parentCtx))
		{
			return;
		}
		if (dynamic_cast<TSqlParser::Execute_var_stringContext *>(parentCtx))
		{
			return;
		}
		if (dynamic_cast<TSqlParser::Raiseerror_msgContext *>(parentCtx))
		{
			return;
		}
		if (dynamic_cast<TSqlParser::Transaction_statementContext *>(parentCtx))
		{
			return;
		}
		if (dynamic_cast<TSqlParser::Constant_LOCAL_IDContext *>(parentCtx))
		{
			Assert(parentCtx->parent);
			if (dynamic_cast<TSqlParser::Raiseerror_statementContext *>(parentCtx->parent))
			{
				return;
			}
		}
	}

	// Delimit a variable by rewriting. 
	// Using double quotes causes SELECT @@V to generate '@@V' as the result, so using square brackets instead.
	rewritten_query_fragment.emplace(std::make_pair(ctx->start->getStartIndex(), std::make_pair(local_id, "[" + local_id + "]")));
}

// Delimit a variable name directly (rather than by rewriting) 
static std::string 
delimitIfAtAtUserVarName(const std::string name)
{
	std::string str = name;
	if (isAtAtUserVarName(name))
	{
		str = "[" + str + "]";
	}
	return str;
}

// Intercept declarations of reserved names for @@ global variables
static void
CheckDeclareAtAtGlobalVarName(const std::string name, int lineNr)
{
	// @@PGERROR is a special case since that would be valid outside the Babelfish context
	if (pg_strcasecmp(name.c_str(), "@@PGERROR") == 0)
	{
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("Incorrect syntax near '%s': this is a reserved variable name in Babelfish.", name.c_str()), lineNr, 0);
	}

	if (is_tsql_atatglobalvar(name.c_str()))
	{
		throw PGErrorWrapperException(ERROR, ERRCODE_SYNTAX_ERROR, format_errmsg("Incorrect syntax near '%s'.", name.c_str()), lineNr, 0);
	}
}

/*
 * Retrieves the token from a Function_optionContext.
 * Note: All function options (EXECUTE AS, INLINE, SCHEMABINDING) are currently ignored during parsing time.
 * This function is used to identify which option is present for potential future implementation.
 *
 * @param o The Function_optionContext to examine
 * @return The corresponding terminal node, or nullptr if no valid option is found
 */
static antlr4::tree::TerminalNode *
getTokenFromFunctionOption(TSqlParser::Function_optionContext* o) {
	if (o->execute_as_clause())
		return o->execute_as_clause()->CALLER();
	if (o->inline_clause())
		return o->inline_clause()->INLINE();
	if (o->SCHEMABINDING())
		return o->SCHEMABINDING();
	return nullptr;
}

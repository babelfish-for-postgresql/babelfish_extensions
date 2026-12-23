#include "postgres.h"

#include "fmgr.h"
#include "numeric.h"
#include "utils/date.h"

/*
 * Casting float < -1.0 to unsigned integer could cause issues on ARM.
 *
 * For instance:
 *     auto fvalue = -176.0;
 *     auto tvalue = static_cast<uint16_t>(fvalue);
 *     On Intel, tvalue = 65360 which is correct.
 *     On ARM, tvalue = 0 which is wrong.
 *
 * Hence the compiler flag -Wfloat-conversion has been added to BBF Makefiles
 * to guard the codebase from this bug.
 *
 * However, float-conversion is not too granular enough because it also
 * flags things like float8 to float4 conversion or conversions where the
 * original value is always greater than or equal to zero.
 * For code that are being flagged but are not really an issue, we can suppress
 * the compilation error by surrounding them with _Pragma().
 */
#define BBF_Pragma_IgnoreFloatConversionWarning_Push \
    _Pragma("GCC diagnostic push") \
    _Pragma("GCC diagnostic ignored \"-Wfloat-conversion\"")

#define BBF_Pragma_IgnoreFloatConversionWarning_Pop \
    _Pragma("GCC diagnostic pop")

typedef enum TdsAtAtVarType 
{
  RCOUNT_TYPE, 
  ERR_TYPE, 
  TRANCOUNT_TYPE
} TdsAtAtVarType;

typedef struct common_utility_plugin
{
	/* Function pointers set up by the plugin */
	bytea	   *(*convertVarcharToSQLVariantByteA) (VarChar *vch, Oid coll);
	bytea	   *(*convertIntToSQLVariantByteA) (int ret);
	void	   *(*tsql_varchar_input) (const char *s, size_t len, int32 atttypmod);
	void	   *(*tsql_bpchar_input) (const char *s, size_t len, int32 atttypmod);
	bool		(*is_tsql_sysname_datatype) (Oid oid);
	bool		(*is_tsql_bpchar_datatype) (Oid oid);
	bool		(*is_tsql_nchar_datatype) (Oid oid);
	bool		(*is_tsql_varchar_datatype) (Oid oid);
	bool		(*is_tsql_nvarchar_datatype) (Oid oid);
	bool		(*is_tsql_text_datatype) (Oid oid);
	bool		(*is_tsql_ntext_datatype) (Oid oid);
	bool		(*is_tsql_image_datatype) (Oid oid);
	bool		(*is_tsql_binary_datatype) (Oid oid);
	bool		(*is_tsql_sys_binary_datatype) (Oid oid);
	bool		(*is_tsql_sys_varbinary_datatype) (Oid oid);
	bool		(*is_tsql_varbinary_datatype) (Oid oid);
	bool		(*is_tsql_geography_datatype) (Oid oid);
	bool		(*is_tsql_geometry_datatype) (Oid oid);
	bool		(*is_tsql_timestamp_datatype) (Oid oid);
	bool		(*is_tsql_datetime2_datatype) (Oid oid);
	bool		(*is_tsql_smalldatetime_datatype) (Oid oid);
	bool		(*is_tsql_datetimeoffset_datatype) (Oid oid);
	bool		(*is_tsql_decimal_datatype) (Oid oid);
	bool		(*is_tsql_fixeddecimal_datatype) (Oid oid);
	bool		(*is_tsql_bit_datatype) (Oid oid);
	bool		(*is_tsql_sqlvariant_datatype) (Oid oid);
	bool		(*is_tsql_rowversion_or_timestamp_datatype) (Oid oid);
	bool		(*is_tsql_tinyint_datatype) (Oid oid);
	bool		(*is_tsql_money_datatype) (Oid oid);
	bool		(*is_tsql_smallmoney_datatype) (Oid oid);
	bool		(*is_tsql_vector_datatype) (Oid oid);
	bool		(*is_tsql_sparsevec_datatype) (Oid oid);
	bool		(*is_tsql_halfvec_datatype) (Oid oid);
	bool 		(*isEmptyOrWhitespace) (const char *str);

	/* FIX ME: Remove is_tsql_int_datatype and is_tsql_bigint_datatype once BABEL-5955 is fixed */
	bool		(*is_tsql_int_datatype) (Oid oid);
	bool		(*is_tsql_bigint_datatype) (Oid oid);
	
	Datum		(*datetime_in_str) (char *str, Node *escontext);
	Datum		(*datetime2sqlvariant) (PG_FUNCTION_ARGS);
	Datum		(*timestamptz_datetimeoffset) (PG_FUNCTION_ARGS);
	Datum		(*timestamptz_datetime2) (PG_FUNCTION_ARGS);
	Datum		(*timestamptz_datetime) (PG_FUNCTION_ARGS);
	Datum		(*datetimeoffset_timestamp) (PG_FUNCTION_ARGS);
	Datum		(*tinyint2sqlvariant) (PG_FUNCTION_ARGS);
	Datum		(*translate_pg_type_to_tsql) (PG_FUNCTION_ARGS);
	Oid		(*get_tsql_datatype_oid) (char *type_name);
	void		(*TdsGetPGbaseType) (uint8 variantBaseType, int *pgBaseType, int tempLen,
									 int *dataLen, int *variantHeaderLen);
	void		(*TdsSetMetaData) (bytea *result, int pgBaseType, int scale,
								   int precision, int maxLen);
	int			(*TdsPGbaseType) (bytea *vlena);
	void		(*TdsGetMetaData) (bytea *result, int pgBaseType, int *scale,
								   int *precision, int *maxLen);
	void		(*TdsGetVariantBaseType) (int pgBaseType, int *variantBaseType,
										  bool *isBaseNum, bool *isBaseChar,
										  bool *isBaseDec, bool *isBaseBin,
										  bool *isBaseDate, int *variantHeaderLen);
	Oid			(*lookup_tsql_datatype_oid) (const char *typestr);
	const char	   	*(*resolve_pg_type_to_tsql) (Oid oid);
	int32_t		(*GetUTF8CodePoint) (const unsigned char *in, int len, int *consumed_p);
	int			(*TsqlUTF8LengthInUTF16) (const void *vin, int len);
	void		(*TsqlUTF8toUTF16StringInfo) (StringInfo utf16_data, const void *data, size_t len);
	int32_t		(*tsql_numeric_get_typmod) (Numeric num);
	DateADT		(*initializeToDefaultDate) (void);
	TimeADT		(*initializeToDefaultTime) (int32 typmod);
	Timestamp	(*roundoff_datetime) (Timestamp timestamp);
	void		(*UpdateToNextDayHelper) (struct pg_tm *tm);
	void 		(*handle_type_and_collation) (struct Node *node, Oid typid, Oid collationid);
	const char *(*find_numeric_date) (const char *str, int ndigits[3]);
	char	   *(*expand_ymd_year) (char *str);
	Datum       (*bytea_from_geometry) (PG_FUNCTION_ARGS);
	Datum       (*bytea_from_geography) (PG_FUNCTION_ARGS);
	Datum       (*geometry_from_bytea) (PG_FUNCTION_ARGS);
	Datum       (*geography_from_bytea) (PG_FUNCTION_ARGS);

	/* True while SET DATEFORMAT ymd is in effect, set by babelfishpg_tsql */
	bool		dateformat_is_ymd;
} common_utility_plugin;

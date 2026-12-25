/*-------------------------------------------------------------------------
 *
 * tdsresponse.c
 *	  TDS Listener functions for sending a TDS response
 *
 * Portions Copyright (c) 2020, AWS
 * Portions Copyright (c) 1996-2018, PostgreSQL Global Development Group
 * Portions Copyright (c) 1994, Regents of the University of California
 *
 *
 * IDENTIFICATION
 *	  contrib/babelfishpg_tds/src/backend/tds/tdsresponse.c
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"
#include "varatt.h"

#include "access/htup_details.h"	/* for GETSTRUCT() to extract tuple data */
#include "access/printtup.h"	/* for SetRemoteDestReceiverParams() */
#include "access/xact.h"		/* for IsTransactionOrTransactionBlock() */
#include "access/genam.h"
#include "access/heapam.h"
#include "catalog/indexing.h"
#include "catalog/pg_proc.h"
#include "catalog/pg_type.h"
#include "catalog/pg_cast.h"
#include "catalog/pg_namespace.h"
#include "catalog/pg_operator.h"
#include "miscadmin.h"
#include "nodes/makefuncs.h"
#include "nodes/pathnodes.h"
#include "parser/parse_coerce.h"
#include "parser/parse_type.h"
#include "parser/parsetree.h"
#include "nodes/plannodes.h"
#include "nodes/nodeFuncs.h"
#include "utils/builtins.h"
#include "mb/pg_wchar.h"
#include "utils/fmgroids.h"
#include "utils/lsyscache.h"
#include "utils/syscache.h"
#include "utils/memdebug.h"
#include "utils/numeric.h"
#include "utils/portal.h"
#include "utils/rel.h"
#include "utils/syscache.h"

#include "src/include/tds_instr.h"
#include "src/include/tds_int.h"
#include "src/include/tds_protocol.h"
#include "src/include/tds_request.h"
#include "src/include/tds_response.h"
#include "src/include/tds_timestamp.h"
#include "src/include/guc.h"

/* Declared length of string expressions (see TdsVarcharTypmodWalk) */
static int	TdsGetGenericTypmod(Node *expr);
static int	TdsVarcharTypmodWalk(Plan *plan, Node *expr, int depth);

#define SP_FLAGS_WITHRECOMP			0x01
#define SP_FLAGS_NOMETADATA			0x02
#define	SP_FLAGS_REUSEMETADATA		0x04

/* ColInfo token flags */
#define COLUMN_STATUS_EXPRESSION		0x04
#define COLUMN_STATUS_KEY				0x08
#define COLUMN_STATUS_HIDDEN			0x10
#define COLUMN_STATUS_DIFFERENT_NAME	0x20

/* two possible values of rowstat column */
#define SP_CURSOR_FETCH_SUCCEEDED		0x0001
#define SP_CURSOR_FETCH_MISSING			0x0002

#define Max(x, y)				((x) > (y) ? (x) : (y))
#define Min(x, y)				((x) < (y) ? (x) : (y))
#define ROWVERSION_SIZE 8
#define VARBINARY_MAX_SCALE 8000

/*
 * Maximum length, in UTF-16 code units, that the single-byte COLMETADATA
 * ColName / BaseColName length field can carry. A T-SQL identifier is at most
 * 128 characters, so 128 code units is the semantic bound and also stays well
 * within the 255 the length byte can physically represent.
 */
#define TDS_MAXCHAR_IN_COLMETADATA_NAME 128

/*
 * Local structures and functions copied from printtup.c
 */
typedef struct
{								/* Per-attribute information */
	Oid			typoutput;		/* Oid for the type's text output fn */
	Oid			typsend;		/* Oid for the type's binary output fn */
	bool		typisvarlena;	/* is it varlena (ie possibly toastable)? */
	int16		format;			/* format code for this column */
	FmgrInfo	finfo;			/* Precomputed call info for output fn */
} PrinttupAttrInfo;

typedef struct
{
	DestReceiver pub;			/* publicly-known function pointers */
	Portal		portal;			/* the Portal we are printing from */
	bool		sendDescrip;	/* send RowDescription at startup? */
	TupleDesc	attrinfo;		/* The attr info we are set up for */
	int			nattrs;
	PrinttupAttrInfo *myinfo;	/* Cached info about each attr */
	StringInfoData buf;			/* output buffer (*not* in tmpcontext) */
	MemoryContext tmpcontext;	/* Memory context for per-row workspace */
} DR_printtup;

typedef struct TdsExecutionStateData
{
	int			current_stack;
	int			error_stack_offset;
	int			cur_error_number;
	int			cur_error_severity;
	int			cur_error_state;
} TdsExecutionStateData;

typedef TdsExecutionStateData *TdsExecutionState;

/* Local variables */
static bool TdsHavePendingDone = false;
static bool TdsPendingDoneNocount;
static uint8_t TdsPendingDoneToken;
static uint16_t TdsPendingDoneStatus;
static uint16_t TdsPendingDoneCurCmd;
static uint64_t TdsPendingDoneRowCnt;
static TdsExecutionState tds_estate = NULL;

/*
 * This denotes whether we've sent an error token and the next done token
 * should have the error flag marked.
 */
static bool markErrorFlag = false;

static TdsColumnMetaData *colMetaData = NULL;
static List *relMetaDataInfoList = NULL;

static Oid sys_vector_oid = InvalidOid;
static Oid sys_sparsevec_oid = InvalidOid;
static Oid sys_halfvec_oid = InvalidOid;

static void FillTabNameWithNumParts(StringInfo buf, uint8 numParts, TdsRelationMetaDataInfo relMetaDataInfo);
static void FillTabNameWithoutNumParts(StringInfo buf, uint8 numParts, TdsRelationMetaDataInfo relMetaDataInfo);
static void SetTdsEstateErrorData(void);
static void ResetTdsEstateErrorData(void);
static void SetAttributesForColmetada(TdsColumnMetaData *col);
static bool is_this_a_vector_datatype(Oid oid);

static inline void
SendPendingDone(bool more)
{
	/*
	 * If this is the last token, there better be at least one pending done
	 * token to send.  We also call this function after sending the prelogin
	 * response although we don't have any done token to send.  So just do
	 * this check once protocol code is initialized.
	 */
	Assert(!TdsRequestCtrl || more || TdsHavePendingDone);

	/*
	 * If this is the last token, then the done token should be either DONE or
	 * DONEPROC.
	 */
	Assert(!TdsRequestCtrl || more ||
		   (TdsPendingDoneToken == TDS_TOKEN_DONEPROC ||
			TdsPendingDoneToken == TDS_TOKEN_DONE));

	if (TdsHavePendingDone)
	{
		uint32_t	tdsVersion = GetClientTDSVersion();

		TdsHavePendingDone = false;

		/* In NOCOUNT=ON mode we need to suppress the DONE_COUNT */
		if (TdsPendingDoneNocount)
			TdsPendingDoneStatus &= ~TDS_DONE_COUNT;

		/* If done token follows error token then suppress DONE_COUNT */
		if (TdsPendingDoneStatus & TDS_DONE_ERROR)
			TdsPendingDoneStatus &= ~TDS_DONE_COUNT;

		if (more)
		{
			/* Suppress non-SELECT DONEINPROC while NOCOUNT=ON */
			if (TdsPendingDoneNocount &&
				TdsPendingDoneToken == TDS_TOKEN_DONEINPROC &&
				TdsPendingDoneCurCmd != TDS_CMD_SELECT)
			{
				return;
			}

			TdsPendingDoneStatus |= TDS_DONE_MORE;
		}

		/* extra handling if this follows an error token */
		if (tds_estate && (TdsPendingDoneStatus & TDS_DONE_ERROR))
		{
			/* TODO: If we've saved the error command type, send the same. */

			/*
			 * If we're sending a done token that follows an error token, then
			 * we must clear the error stack offset.  Because, after that
			 * we'll be back to normal execution.
			 */
			tds_estate->error_stack_offset = 0;

			/*
			 * If a statement throws an error, the row count should be always
			 * 0.
			 */
			Assert(TdsPendingDoneRowCnt == 0);
		}

		TDS_DEBUG(TDS_DEBUG3, "SendPendingDone: putbytes");
		TdsPutbytes(&TdsPendingDoneToken, sizeof(TdsPendingDoneToken));
		TdsPutbytes(&TdsPendingDoneStatus, sizeof(TdsPendingDoneStatus));
		TdsPutbytes(&TdsPendingDoneCurCmd, sizeof(TdsPendingDoneCurCmd));

		/*
		 * For Client TDS Version less than or equal to 7.1 Done Row Count is
		 * of 4 bytes and for TDS versions higher than 7.1 it is of 8 bytes.
		 */
		if (tdsVersion <= TDS_VERSION_7_1_1)
		{
			uint32_t	TdsPendingDoneRowCnt_32;

			if (TdsPendingDoneRowCnt > PG_UINT32_MAX)
				ereport(FATAL, (errmsg("Row Count execeeds UINT32_MAX")));
			else
				TdsPendingDoneRowCnt_32 = (int32_t) TdsPendingDoneRowCnt;
			TdsPutbytes(&TdsPendingDoneRowCnt_32, sizeof(TdsPendingDoneRowCnt_32));
		}
		else
			TdsPutbytes(&TdsPendingDoneRowCnt, sizeof(TdsPendingDoneRowCnt));
	}
}

/*
 * Given a relation, fetch the attributes number which are part of the primary
 * key on this table.
 */
static AttrNumber *
getPkeyAttnames(Relation rel, int16 *indnkeyatts)
{
	Relation	indexRelation;
	ScanKeyData skey;
	SysScanDesc scan;
	HeapTuple	indexTuple;
	int			i;
	AttrNumber *result = NULL;

	/* initialize indnkeyatts to 0 in case no primary key exists */
	*indnkeyatts = 0;

	/* Prepare to scan pg_index for entries having indrelid = this rel. */
	indexRelation = table_open(IndexRelationId, AccessShareLock);
	ScanKeyInit(&skey,
				Anum_pg_index_indrelid,
				BTEqualStrategyNumber, F_OIDEQ,
				ObjectIdGetDatum(RelationGetRelid(rel)));

	scan = systable_beginscan(indexRelation, IndexIndrelidIndexId, true,
							  NULL, 1, &skey);

	while (HeapTupleIsValid(indexTuple = systable_getnext(scan)))
	{
		Form_pg_index index = (Form_pg_index) GETSTRUCT(indexTuple);

		/* we're only interested if it is the primary key */
		if (index->indisprimary)
		{
			*indnkeyatts = index->indnkeyatts;
			if (*indnkeyatts > 0)
			{
				result = (AttrNumber *) palloc(*indnkeyatts * sizeof(AttrNumber));

				for (i = 0; i < *indnkeyatts; i++)
					result[i] = (AttrNumber) DatumGetInt16(index->indkey.values[i]);
			}
			break;
		}
	}

	systable_endscan(scan);
	table_close(indexRelation, AccessShareLock);

	return result;
}

/*
 * Fill Table Name With NumParts, a multi-part table name, which was introduced in
 * TDS 7.2 for Column Metadata Token and introduced in TDS 7.1 revision 1 for TableName Token.
 */
static void
FillTabNameWithNumParts(StringInfo buf, uint8 numParts, TdsRelationMetaDataInfo relMetaDataInfo)
{
	StringInfoData tempBuf;

	initStringInfo(&tempBuf);

	/*
	 * XXX: In case a multi-part table name is used in the query, we should
	 * send the same fully qualified name here in multiple parts.  For
	 * example, if the following format is used in query: select * from t1; we
	 * should send only part with partname 't1'.  However, if the following
	 * format is used: select * from [dbo].[t1]; we should send two parts with
	 * partname 'dbo' and 't1';
	 *
	 * In order to get this information, we definitely need some parser
	 * support. Probably, we can save this information in portal while parsing
	 * the table names.
	 *
	 * For now, always send it in two parts namespace.table name and hope that
	 * client won't complain about the same.
	 */

	appendBinaryStringInfo(buf, (char *) &numParts, sizeof(numParts));
	while (numParts-- > 0)
	{
		uint16_t	partNameLen;
		char	   *partName = relMetaDataInfo->partName[numParts];

		resetStringInfo(&tempBuf);
		TdsUTF8toUTF16StringInfo(&tempBuf, partName, strlen(partName));

		partNameLen = htoLE16((uint16_t) pg_mbstrlen(partName));
		appendBinaryStringInfo(buf, (char *) &partNameLen, sizeof(partNameLen));
		appendBinaryStringInfo(buf, tempBuf.data, tempBuf.len);
	}

	pfree(tempBuf.data);
}

/*
 * Fill Table Name Without NumParts, a single-part table name, for Protocol versions below
 * TDS 7.2 for Column Metadata Token and below TDS 7.1 revision 1 for TableName Token.
 */
static void
FillTabNameWithoutNumParts(StringInfo buf, uint8 numParts, TdsRelationMetaDataInfo relMetaDataInfo)
{
	uint16_t	TableNameLen = 0;
	StringInfoData tempBuf;
	char	   *tableName = "";

	initStringInfo(&tempBuf);

	/*
	 * NumParts and PartName are not included in the response for TDS protocol
	 * versions lower than 7.1 revision (including TDS 7.1 revision 1 in case
	 * of ColumnMetadata Token). If the Table Name is in parts then we create
	 * a single string and convert it to UTF16 before putting it on the wire.
	 * For example for a table dbo.t1 we should send one single tableName as
	 * dbo.t1
	 */

	while (numParts-- > 0)
		tableName = psprintf("%s.%s", tableName, relMetaDataInfo->partName[numParts]);

	if (strlen(tableName))
		tableName++;			/* skip the first '.' */
	TableNameLen += htoLE16((uint16_t) pg_mbstrlen(tableName));

	TdsUTF8toUTF16StringInfo(&tempBuf, tableName, strlen(tableName));
	appendBinaryStringInfo(buf, (char *) &TableNameLen, sizeof(TableNameLen));
	appendBinaryStringInfo(buf, tempBuf.data, tempBuf.len);

	pfree(tempBuf.data);
}

/*
 * Get the lookup info that TdsPrintTup() needs.
 * Code is copied from backend/access/common/printtup.c
 */
static void
PrintTupPrepareInfo(DR_printtup *myState, TupleDesc typeinfo, int numAttrs)
{
	int16	   *formats = myState->portal->formats;
	int			i;

	/* get rid of any old data */
	if (myState->myinfo)
		pfree(myState->myinfo);
	myState->myinfo = NULL;

	myState->attrinfo = typeinfo;
	myState->nattrs = numAttrs;
	if (numAttrs <= 0)
		return;

	myState->myinfo = (PrinttupAttrInfo *)
		palloc0(numAttrs * sizeof(PrinttupAttrInfo));

	for (i = 0; i < numAttrs; i++)
	{
		PrinttupAttrInfo *thisState = myState->myinfo + i;
		int16		format = (formats ? formats[i] : 0);
		Form_pg_attribute attr = TupleDescAttr(typeinfo, i);

		thisState->format = format;
		if (format == 0)
		{
			getTypeOutputInfo(attr->atttypid,
							  &thisState->typoutput,
							  &thisState->typisvarlena);
			fmgr_info(thisState->typoutput, &thisState->finfo);
		}
		else if (format == 1)
		{
			getTypeBinaryOutputInfo(attr->atttypid,
									&thisState->typsend,
									&thisState->typisvarlena);
			fmgr_info(thisState->typsend, &thisState->finfo);
		}
		else
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("unsupported format code: %d", format)));
	}
}

/* look for a typmod to return from a varbinary expression */
static int32
resolve_varbinary_typmod_from_exp(Node *expr)
{
	int32 actual_size = 0;

	if (expr == NULL)
		return -1;

	switch (nodeTag(expr))
	{
		case T_Const:
		{
			/*
			 * Generate the typmod from hex const input because typmod won't be
			 * specified.
			 */
			Const	   *con = (Const *) expr;
			if (!con->constisnull)
			{
				bytea	   *source = (bytea *) con->constvalue;
				actual_size = VARSIZE_ANY_EXHDR(source);
				
				/* if the actual size is greater than 8000, it should be varbinary(max) case as we have set a limit on scale */
				if (actual_size > VARBINARY_MAX_SCALE)
					return -1;
	
				return VARSIZE_ANY(source);
			}
			else
				return -1;
		}
		case T_FuncExpr:
		{
			FuncExpr   *func = (FuncExpr *) expr;
			Oid			func_oid = InvalidOid;
			int			rettypmod = -1;

			/* Be smart about length-coercion functions... */
			if (exprIsLengthCoercion(expr, &rettypmod))
				return rettypmod;

			/*
			 * Look up the return type typmod from a persistent store
			 * using the function oid.
			 */
			func_oid = func->funcid;
			Assert(func_oid != InvalidOid);

			if (func->funcresulttype != VOIDOID)
				rettypmod = pltsql_plugin_handler_ptr->pltsql_read_numeric_typmod(func_oid,
																				  func->args == NIL ? 0 : func->args->length,
																				  func->funcresulttype);
			return rettypmod;
		}
		/* TODO handle more Expr types if needed */
		default:
			return -1;
	}
}

void
InitTDSResponse(void)
{
	tds_estate = palloc(sizeof(TdsExecutionStateData));
	tds_estate->current_stack = 0;
	tds_estate->error_stack_offset = 0;
	tds_estate->cur_error_number = -1;
	tds_estate->cur_error_severity = -1;
	tds_estate->cur_error_state = -1;
}

void
TdsResponseReset(void)
{
	tds_estate = NULL;
}

/*
 * MakeEmptyParameterToken - prepare an empty parameter token
 *
 * In this function, we prepare a parameter token corresponding to the
 * caller provided pg_type.oid and corresponding atttypmod and attcollation.
 * Additionally, we assign NULL as value to the parameter.
 */
ParameterToken
MakeEmptyParameterToken(char *name, int atttypid, int32 atttypmod, int attcollation)
{
	ParameterToken temp = palloc0(sizeof(ParameterTokenData));
	TdsIoFunctionInfo finfo;
	TdsColumnMetaData *col;
	Oid			serverCollationOid;
	uint32_t	tdsVersion = GetClientTDSVersion();

	coll_info_t cinfo = TdsLookupCollationTableCallback(InvalidOid);

	serverCollationOid = cinfo.oid;
	if (unlikely(serverCollationOid == InvalidOid))
		elog(FATAL, "Oid of default collation is not valid, This might mean that value of server_collation_name GUC is invalid");

	initStringInfo(&(temp->paramMeta.colName));
	appendStringInfo(&(temp->paramMeta.colName), "%s", name);

	col = &(temp->paramMeta);
	finfo = TdsLookupTypeFunctionsByOid(atttypid, &atttypmod);
	SetParamMetadataCommonInfo(col, finfo);

	temp->paramOrdinal = -1;
	temp->len = -1;
	temp->maxLen = -1;
	temp->isNull = true;

	switch (finfo->sendFuncId)
	{
			/* TODO  boolean is equivalent to TSQL BIT type */
		case TDS_SEND_BIT:
			SetColMetadataForFixedType(col, TDS_TYPE_BIT, TDS_MAXLEN_BIT);
			temp->maxLen = 1;
			break;
		case TDS_SEND_TINYINT:
			SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_TINYINT);
			temp->maxLen = 1;
			break;
		case TDS_SEND_SMALLINT:
			SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_SMALLINT);
			temp->maxLen = 2;
			break;
		case TDS_SEND_INTEGER:
			SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_INT);
			temp->maxLen = 4;
			break;
		case TDS_SEND_BIGINT:
			SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_BIGINT);
			temp->maxLen = 8;
			break;
		case TDS_SEND_FLOAT4:
			SetColMetadataForFixedType(col, TDS_TYPE_FLOAT, TDS_MAXLEN_FLOAT4);
			temp->maxLen = 4;
			break;
		case TDS_SEND_FLOAT8:
			SetColMetadataForFixedType(col, TDS_TYPE_FLOAT, TDS_MAXLEN_FLOAT8);
			temp->maxLen = 8;
			break;
		case TDS_SEND_CHAR:
			SetColMetadataForCharTypeHelper(col, TDS_TYPE_CHAR,
											attcollation, (atttypmod - 4));
			/* if attypmod is -1, consider the datatype as CHAR(MAX) */
			if (atttypmod == -1)
				temp->maxLen = 0xFFFF;
			break;
		case TDS_SEND_NCHAR:
			SetColMetadataForCharTypeHelper(col, TDS_TYPE_NCHAR,
											attcollation, (atttypmod - 4) * 2);
			/* if attypmod is -1, consider the datatype as NCHAR(MAX) */
			if (atttypmod == -1)
				temp->maxLen = 0xFFFF;
			break;
		case TDS_SEND_VARCHAR:
			/* If this is one of the vector datatypes we should adjust the typmod. */
			if (is_this_a_vector_datatype(col->pgTypeOid))
				atttypmod = -1;
			SetColMetadataForCharTypeHelper(col, TDS_TYPE_VARCHAR,
											attcollation, (atttypmod == -1) ?
											atttypmod : (atttypmod - 4));
			/* if attypmod is -1, consider the datatype as VARCHAR(MAX) */
			if (atttypmod == -1)
				temp->maxLen = 0xFFFF;
			break;
		case TDS_SEND_NVARCHAR:
			SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR,
											attcollation, (atttypmod == -1) ?
											atttypmod : (atttypmod - 4) * 2);
			/* if attypmod is -1, consider the datatype as NVARCHAR(MAX) */
			if (atttypmod == -1)
				temp->maxLen = 0xFFFF;
			break;
		case TDS_SEND_MONEY:
			SetColMetadataForFixedType(col, TDS_TYPE_MONEYN, TDS_MAXLEN_MONEY);
			temp->maxLen = 8;
			break;
		case TDS_SEND_SMALLMONEY:
			SetColMetadataForFixedType(col, TDS_TYPE_MONEYN, TDS_MAXLEN_SMALLMONEY);
			temp->maxLen = 4;
			break;
		case TDS_SEND_TEXT:
			SetColMetadataForTextTypeHelper(col, TDS_TYPE_TEXT,
											attcollation, (atttypmod - 4));
			break;
		case TDS_SEND_NTEXT:
			SetColMetadataForTextTypeHelper(col, TDS_TYPE_NTEXT,
											attcollation, (atttypmod - 4) * 2);
			break;
		case TDS_SEND_DATE:
			if (tdsVersion < TDS_VERSION_7_3_A)

				/*
				 * If client being connected is using TDS version lower than
				 * 7.3A then TSQL treats DATE as NVARCHAR. Max len here would
				 * be 20 ('YYYY-MM-DD'). and Making use of default collation
				 * Oid.
				 */
				SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 20);
			else
			{
				SetColMetadataForDateType(col, TDS_TYPE_DATE);
				temp->maxLen = 3;
			}
			break;
		case TDS_SEND_DATETIME:
			SetColMetadataForFixedType(col, TDS_TYPE_DATETIMEN, TDS_MAXLEN_DATETIME);
			temp->maxLen = 8;
			break;
		case TDS_SEND_NUMERIC:
			{
				uint8_t		precision = 18,
							scale = 0;

				/*
				 * Get the precision and scale out of the typmod value if
				 * typmod is valid Otherwise
				 * tds_default_numeric_precision/scale will be used.
				 */
				if (atttypmod > VARHDRSZ)
				{
					scale = (atttypmod - VARHDRSZ) & 0xffff;
					precision = ((atttypmod - VARHDRSZ) >> 16) & 0xffff;
				}
				else
				{
					precision = tds_default_numeric_precision;
					scale = tds_default_numeric_scale;
				}
				SetColMetadataForNumericType(col, TDS_TYPE_NUMERICN, 17, precision, scale);
				temp->maxLen = 17;
			}
			break;
		case TDS_SEND_SMALLDATETIME:
			SetColMetadataForFixedType(col, TDS_TYPE_DATETIMEN, TDS_MAXLEN_SMALLDATETIME);
			temp->maxLen = 4;
			break;
		case TDS_SEND_IMAGE:
			SetColMetadataForImageType(col, TDS_TYPE_IMAGE);
			break;
		case TDS_SEND_BINARY:
			SetColMetadataForBinaryType(col, TDS_TYPE_BINARY, atttypmod - 4);
			/* if attypmod is -1, consider the datatype as BINARY(MAX) */
			if (atttypmod == -1)
				temp->maxLen = 0xFFFF;
			break;
		case TDS_SEND_VARBINARY:

			/*
			 * Generate the typmod from hex const input because typmod won't
			 * be specified
			 */
			SetColMetadataForBinaryType(col, TDS_TYPE_VARBINARY, (atttypmod == -1) ?
										atttypmod : atttypmod - VARHDRSZ);
			/* if attypmod is -1, consider the datatype as VARBINARY(MAX) */
			if (atttypmod == -1)
				temp->maxLen = 0xFFFF;
			break;
		case TDS_SEND_UNIQUEIDENTIFIER:
			SetColMetadataForFixedType(col, TDS_TYPE_UNIQUEIDENTIFIER, TDS_MAXLEN_UNIQUEIDENTIFIER);
			temp->maxLen = 16;
			break;
		case TDS_SEND_TIME:
			if (tdsVersion < TDS_VERSION_7_3_A)

				/*
				 * If client being connected is using TDS version lower than
				 * 7.3A then TSQL treats TIME as NVARCHAR. Max len here would
				 * be 32 ('hh:mm:ss[.nnnnnnn]'). and Making use of default
				 * collation Oid.
				 */
				SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 32);
			else
			{
				/*
				 * if time data has no specific scale specified in the query,
				 * default scale to be considered is 7 always. However,
				 * setting default scale to 6 since postgres supports upto 6
				 * digits after decimal point
				 */
				if (atttypmod == -1)
					atttypmod = DATETIMEOFFSETMAXSCALE;
				SetColMetadataForTimeType(col, TDS_TYPE_TIME, atttypmod);
				temp->maxLen = 5;
			}
			break;
		case TDS_SEND_DATETIME2:
			if (tdsVersion < TDS_VERSION_7_3_A)

				/*
				 * If client being connected is using TDS version lower than
				 * 7.3A then TSQL treats DATETIME2 as NVARCHAR. Max len here
				 * would be 54('YYYY-MM-DD hh:mm:ss[.nnnnnnn]'). and Making
				 * use of default collation Oid.
				 */
				SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 54);
			else
			{
				/*
				 * if Datetime2 data has no specific scale specified in the
				 * query, default scale to be considered is 7 always. However,
				 * setting default scale to 6 since postgres supports upto 6
				 * digits after decimal point
				 */
				if (atttypmod == -1)
					atttypmod = DATETIMEOFFSETMAXSCALE;
				SetColMetadataForTimeType(col, TDS_TYPE_DATETIME2, atttypmod);
				temp->maxLen = 8;
			}
			break;
		case TDS_SEND_XML:
			if (tdsVersion > TDS_VERSION_7_1_1)
				SetColMetadataForFixedType(col, TDS_TYPE_XML, 0);
			else

				/*
				 * If client being connected is using TDS version lower than
				 * or equal to 7.1 then TSQL treats XML as NText.
				 */
				SetColMetadataForTextTypeHelper(col, TDS_TYPE_NTEXT,
												attcollation, (atttypmod - 4) * 2);
			break;
		case TDS_SEND_SQLVARIANT:
			SetColMetadataForImageType(col, TDS_TYPE_SQLVARIANT);
			break;
		case TDS_SEND_DATETIMEOFFSET:
			if (tdsVersion < TDS_VERSION_7_3_A)

				/*
				 * If client being connected is using TDS version lower than
				 * 7.3A then TSQL treats DATETIMEOFFSET as NVARCHAR. Max len
				 * here would be 64('YYYY-MM-DD hh:mm:ss[.nnnnnnn]
				 * [+|-]hh:mm'). and Making use of default collation Oid.
				 */
				SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 64);
			else
			{
				if (atttypmod == -1)
					atttypmod = DATETIMEOFFSETMAXSCALE;
				SetColMetadataForTimeType(col, TDS_TYPE_DATETIMEOFFSET, atttypmod);
				temp->maxLen = 10;
			}
			break;

		case TDS_SEND_GEOGRAPHY:
		case TDS_SEND_GEOMETRY:
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("spatial type not supported as out parameter")));
			break;

		default:

			/*
			 * TODO: Need to create a mapping table for user defined data
			 * types and handle it here.
			 */
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("data type %d not supported as out parameter", atttypid)));
	}

	temp->type = col->metaEntry.type1.tdsTypeId;

	return temp;
}

/*
 * SendColumnMetadataToken - send the COLMETADATA token
 *
 * natts - number of attributes
 * sendRowStat - true if we need to send an additional ROWSTAT column, false
 * otherwise.
 * NB: The ROWSTAT columns (row status indicator) are sent as hidden columns,
 * at the end of each row with the column name ROWSTAT and data type INT4.  This
 * ROWSTAT column has one of the values - FETCH_SUCCEEDED or FETCH_MISSING.
 * Because the TDS protocol provides no way to send the trailing status column
 * without sending the previous columns, dummy data is sent for missing rows
 * (nullable fields set to null, fixed length fields set to 0, blank, or the
 * default for that column, as appropriate).
 */
void
SendColumnMetadataToken(int natts, bool sendRowStat)
{
	StringInfoData tempBuf;
	int			attno;
	char 		*db_name;						/* Store Current Database Name */
	
	uint32_t	tdsVersion = GetClientTDSVersion();

	/* Now send out the COLMETADATA token */
	TDS_DEBUG(TDS_DEBUG2, "SendColumnMetadataToken: token=0x%02x", TDS_TOKEN_COLMETADATA);
	TdsPutInt8(TDS_TOKEN_COLMETADATA);
	TdsPutInt16LE(sendRowStat ? natts + 1 : natts);

	initStringInfo(&tempBuf);

	for (attno = 0; attno < natts; attno++)
	{
		uint8		temp8;
		uint16		temp16;
		TdsColumnMetaData *col = &colMetaData[attno];

		/*
		 * Instead of hardcoding the userType to 0 at various strucutures
		 * inside col->metaEntry we can write 0x0000 (for versions lower than
		 * TDS 7.2) or 0x00000000 (for TDS 7.2 and higher) directly on the
		 * wire depending version;
		 *
		 * TODO: TDS doc mentions some non-zero values for timestamp and
		 * aliases NOTE: We have always sent UserType as 0 and clients have
		 * never complained about it.
		 */
		if (tdsVersion <= TDS_VERSION_7_1_1)
			TdsPutInt16LE(0);
		else
			TdsPutInt32LE(0);
		/* column meta */
		TdsPutbytes(&(col->metaEntry), col->metaLen);

		if (col->sendTableName)
		{
			uint8		numParts;

			if (col->relinfo != NULL)
			{
				numParts = 2;
				resetStringInfo(&tempBuf);

				/*
				 * In column Metatdata Token -- NumParts, a multi-part table
				 * name, was intoduced in TDS 7.2
				 */
				if (tdsVersion > TDS_VERSION_7_1_1)
					FillTabNameWithNumParts(&tempBuf, numParts, col->relinfo);
				else
					FillTabNameWithoutNumParts(&tempBuf, numParts, col->relinfo);
				TdsPutbytes(tempBuf.data, tempBuf.len);
			}
			else
			{
				/* Expression columns doesn't have table name */
				numParts = 1;

				/*
				 * In column Metatdata Token -- NumParts, a multi-part table
				 * name, was introduced in TDS 7.2
				 */
				if (tdsVersion > TDS_VERSION_7_1_1)
					TdsPutbytes(&numParts, sizeof(numParts));
				TdsPutInt16LE(0);
			}
		}

		/* For Spatial Types */
		/*
			* Check if it is spatial Data type
			* Send the Corresponding MetaData Columns
		*/			
		if (col->isSpatialType)
		{
			
			/* Current Database Name and Length are expected by the Driver */
			db_name = pltsql_plugin_handler_ptr->get_cur_db_name();
			temp8 = (uint8_t) pg_mbstrlen(db_name);
			resetStringInfo(&tempBuf);
			TdsUTF8toUTF16StringInfo(&tempBuf, db_name,
									strlen(db_name));
			TdsPutbytes(&temp8, sizeof(temp8));
			TdsPutbytes(tempBuf.data, tempBuf.len);

			/* Since Schema Name is always sys in Babelfish Server we can directly send it */
			temp8 = (uint8_t) pg_mbstrlen("sys");
			resetStringInfo(&tempBuf);
			TdsUTF8toUTF16StringInfo(&tempBuf, "sys",
									strlen("sys"));
			TdsPutbytes(&temp8, sizeof(temp8));
			TdsPutbytes(tempBuf.data, tempBuf.len);

			/* Type name and Length */
			temp8 = (uint8_t) pg_mbstrlen(col->typeName);
			resetStringInfo(&tempBuf);
			TdsUTF8toUTF16StringInfo(&tempBuf, col->typeName,
									strlen(col->typeName));
			TdsPutbytes(&temp8, sizeof(temp8));
			TdsPutbytes(tempBuf.data, tempBuf.len);

			/* assembly qualified name */
			temp16 = (uint16_t) pg_mbstrlen(col->assemblyName);
			resetStringInfo(&tempBuf);
			TdsUTF8toUTF16StringInfo(&tempBuf, col->assemblyName,
									strlen(col->assemblyName));
			TdsPutbytes(&temp16, sizeof(temp16));
			TdsPutbytes(tempBuf.data, tempBuf.len);
		}

		/*
		 * If it is an expression column, send "0" as the column len
		 *
		 * NOTE: Relaxing this condition to send "0" as the column len when
		 * column name is "?column?" (default column alias for columns with no
		 * name in engine)
		 *
		 * This is needed to send a column name for a column which is not part
		 * of a table but has an alias [BABEL-544]
		 *
		 */
		if (strcmp(col->colName.data, "?column?") == 0)
		{
			temp8 = 0;
			TdsPutbytes(&temp8, sizeof(temp8));
		}
		else
		{

			/* column length and name */
			resetStringInfo(&tempBuf);
			TdsUTF8toUTF16StringInfo(&tempBuf, col->colName.data,
									 col->colName.len);

			/*
			 * The COLMETADATA name length is a single byte counting UTF-16
			 * code units, not code points. TdsUTF8toUTF16StringInfo emits two
			 * bytes per code unit, so the unit count is tempBuf.len / 2.
			 * Supplementary characters (U+10000..U+10FFFF) are one code point
			 * but two code units, so a code-point count (pg_mbstrlen) would
			 * under-announce and desynchronize the stream. Clamp to what the
			 * uint8 field can represent, truncating the payload to match, so an
			 * over-long name can never wrap the length field.
			 */
			if (col->colName.len > 0)
			{
				uint32_t	units = tempBuf.len / 2;

				if (units > TDS_MAXCHAR_IN_COLMETADATA_NAME)
				{
					units = TDS_MAXCHAR_IN_COLMETADATA_NAME;
					tempBuf.len = units * 2;
				}
				temp8 = (uint8_t) units;
			}
			else
				temp8 = 0;

			TdsPutbytes(&temp8, sizeof(temp8));
			TdsPutbytes(tempBuf.data, tempBuf.len);
		}
	}

	if (sendRowStat)
	{
		/*
		 * XXX: Since the column information for a ROWSTAT column is fixed,
		 * the value (except the userType) is hard-coded for now.  Should this
		 * come from the engine? This is also sent for FOR BROWSE queries.
		 */
		char		arr[] = {
			0x00, 0x00, 0x38, 0x07, 0x52, 0x00, 0x4f, 0x00, 0x57,
			0x00, 0x53, 0x00, 0x54, 0x00, 0x41, 0x00, 0x54, 0x00
		};

		/*
		 * Instead of hardcoding the userType to 0 in the above array we can
		 * write 0x0000 (for versions lower than TDS 7.2) or 0x00000000 (for
		 * TDS 7.2 and higher) directly on the wire depending version;
		 */
		if (tdsVersion <= TDS_VERSION_7_1_1)
			TdsPutInt16LE(0);
		else
			TdsPutInt32LE(0);

		TdsPutbytes(arr, sizeof(arr));
	}

	pfree(tempBuf.data);
}

/*
 * SendTabNameToken - send the TABNAME token
 *
 * It sends all the table names corresponding the columns included in the target
 * list.  For expression columns, we don't send any table name.
 */
void
SendTabNameToken(void)
{
	StringInfoData buf;
	ListCell   *lc;
	uint32_t	tdsVersion = GetClientTDSVersion();

	if (relMetaDataInfoList == NIL)
		return;

	initStringInfo(&buf);

	foreach(lc, relMetaDataInfoList)
	{
		TdsRelationMetaDataInfo relMetaDataInfo = (TdsRelationMetaDataInfo) lfirst(lc);
		uint8		numParts = 2;

		/*
		 * In Table Name token -- NumParts, a multi-part table name, was
		 * intoduced in tds 7.1 revision 1.
		 */
		if (tdsVersion > TDS_VERSION_7_1)
			FillTabNameWithNumParts(&buf, numParts, relMetaDataInfo);
		else
			FillTabNameWithoutNumParts(&buf, numParts, relMetaDataInfo);
	}

	TDS_DEBUG(TDS_DEBUG2, "SendTabNameToken: token=0x%02x", TDS_TOKEN_TABNAME);
	TdsPutInt8(TDS_TOKEN_TABNAME);
	TdsPutInt16LE((uint16_t) buf.len);
	TdsPutbytes(buf.data, buf.len);
	pfree(buf.data);

	TDSInstrumentation(INSTR_TDS_TOKEN_TABNAME);
}

/*
 * SendColInfoToken - send the COLINFO token
 *
 * It sends some additional info for a column:
 * colNum - column number in the result set
 * tableNum - number of the base table that the column was derived from. The value
 * is 0 for expression column.
 * status - EXPRESSION (the column was the result of an expression)
 * 			KEY (the column is part of a key for the associated table and result set)
 * 			HIDDEN (the column was not requested, but was added because it was part
 * 					of a key for the associated table)
 * 			DIFFERENT_NAME (the column name is different than the requested column
 * 					name in the case of a column alias)
 * colName - The base column name. This only occurs if DIFFERENT_NAME is set in Status.
 */
void
SendColInfoToken(int natts, bool sendRowStat)
{
	StringInfoData buf;
	StringInfoData tempBuf;
	int			attno;

	TDS_DEBUG(TDS_DEBUG2, "SendColInfoToken: token=0x%02x", TDS_TOKEN_COLINFO);
	TdsPutInt8(TDS_TOKEN_COLINFO);
	initStringInfo(&buf);
	initStringInfo(&tempBuf);

	for (attno = 0; attno < natts; attno++)
	{
		TdsColumnMetaData *col = &colMetaData[attno];
		uint8		colNum,
					tableNum,
					status = 0;
		uint8		temp8;

		colNum = attno + 1;

		if (col->relOid == 0)
		{
			status |= COLUMN_STATUS_EXPRESSION;
			tableNum = 0;
		}
		else
		{
			status = 0;
			tableNum = col->relinfo->tableNum;

			resetStringInfo(&tempBuf);

			if (strcmp(col->baseColName, col->colName.data) != 0)
				status |= COLUMN_STATUS_DIFFERENT_NAME;

			{
				int			tempatt;

				for (tempatt = 0; tempatt < col->relinfo->numkeyattrs; tempatt++)
					if (col->attrNum == col->relinfo->keyattrs[tempatt])
						status |= COLUMN_STATUS_KEY;
			}
		}

		/* column num, table num, status */
		appendBinaryStringInfo(&buf, (const char *) &colNum, sizeof(colNum));
		appendBinaryStringInfo(&buf, (const char *) &tableNum, sizeof(tableNum));
		appendBinaryStringInfo(&buf, (const char *) &status, sizeof(status));

		if (status & COLUMN_STATUS_DIFFERENT_NAME)
		{
			uint32_t	units;

			Assert(col->baseColName != NULL);
			resetStringInfo(&tempBuf);
			TdsUTF8toUTF16StringInfo(&tempBuf, col->baseColName, strlen(col->baseColName));

			/*
			 * Announce the length in UTF-16 code units (tempBuf.len / 2), not
			 * code points, and clamp so an over-long or supplementary-character
			 * base column name can never wrap the single-byte length field.
			 */
			units = tempBuf.len / 2;
			if (units > TDS_MAXCHAR_IN_COLMETADATA_NAME)
			{
				units = TDS_MAXCHAR_IN_COLMETADATA_NAME;
				tempBuf.len = units * 2;
			}
			temp8 = (uint8_t) units;
			appendBinaryStringInfo(&buf, (const char *) &temp8, sizeof(uint8));
			appendBinaryStringInfo(&buf, tempBuf.data, tempBuf.len);
		}
	}

	if (sendRowStat)
	{
		uint8		colNum,
					tableNum,
					status = 0;

		colNum = natts + 1;
		tableNum = 0;
		status |= COLUMN_STATUS_EXPRESSION | COLUMN_STATUS_HIDDEN;

		/* column num, table num, status */
		appendBinaryStringInfo(&buf, (const char *) &colNum, sizeof(colNum));
		appendBinaryStringInfo(&buf, (const char *) &tableNum, sizeof(tableNum));
		appendBinaryStringInfo(&buf, (const char *) &status, sizeof(status));
	}

	TdsPutInt16LE((uint16_t) buf.len);
	TdsPutbytes(buf.data, buf.len);

	pfree(buf.data);
}


/*
 * Declared length of string expressions
 *
 * PostgreSQL does not keep a typmod for most string expressions (function
 * results, concatenation, literals, CASE, UNION branches, ...), so they reach
 * TDS with typmod -1 and would be announced as VARCHAR(MAX)/NVARCHAR(MAX).
 * T-SQL instead reports a bounded length for them. The helpers below derive
 * that length from the planned expression. Any shape that is not understood
 * returns -1, which keeps the MAX metadata.
 *
 * A derived length must be an upper bound of every value the column can
 * send, in the unit TDS uses for the column: bytes of the (single-byte) code
 * page for varchar, UTF-16 code units for nvarchar. Babelfish counts the
 * length of varchar(n)/nvarchar(n)/nchar(n) and the n of LEFT/SUBSTRING in
 * characters (code points), and a character outside the BMP takes two UTF-16
 * units, so for nvarchar such a length n is announced as 2n. String literals
 * are measured exactly.
 *
 * Only where T-SQL itself truncates the value to the type of the expression
 * (a scalar UDF declared RETURNS varchar(n), ISNULL(a, b) typed as a,
 * REPLACE on a non-MAX input) may the value be longer than the derived
 * length; the column is then clipped on send, as T-SQL does. That is allowed
 * only when such an expression is the whole column: inside another
 * expression (for example dbo.f() + 'x') the bound of the outer expression
 * would be wrong, so no length is derived. For every other derived length a
 * longer value is a bug in the rules and is reported as an error instead of
 * being clipped.
 */

/* OIDs resolved once per backend, see TdsSysNamespace() and TdsStringCap() */
static Oid	tds_sys_nspoid = InvalidOid;
static Oid	tds_sys_nvarchar_oid = InvalidOid;
static Oid	tds_sys_nchar_oid = InvalidOid;

/*
 * State of one derivation (TdsDerivedStringTypmod). The walk is not
 * reentrant: it does not run queries.
 */
static struct
{
	bool		utf16;			/* lengths in UTF-16 units (nvarchar) */
	bool		truncating;		/* the bound relies on T-SQL truncation */
	bool		bound_params;	/* request has bound RPC parameters */
}			tds_len;

/*
 * How the result length of a built-in string function is derived.
 */
typedef enum TdsStringLenRule
{
	TDS_LEN_FROM_ARG,			/* never longer than the first argument */
	TDS_LEN_LIMIT_2ND,			/* LEFT/RIGHT(s, n): first argument, at most n */
	TDS_LEN_LIMIT_3RD,			/* SUBSTRING(s, start, n): at most n */
	TDS_LEN_TRIM,				/* TRIM([chars FROM] s): s is the last argument */
	TDS_LEN_CONCAT_WRAPPER,		/* T-SQL '+': sum of the argument lengths */
	TDS_LEN_CONCAT,				/* CONCAT(...): sum of the argument lengths */
	TDS_LEN_ISNULL,				/* ISNULL(a, b): typed as a, b truncated */
	TDS_LEN_FIXED,				/* fixed length given in the table */
	TDS_LEN_REPLACE,			/* 8000/4000 unless the input is MAX, truncated */
	TDS_LEN_STUFF				/* STUFF(s, start, len, r): len(s) + len(r) */
}			TdsStringLenRule;

typedef struct TdsStringLenRuleEntry
{
	const char *funcname;
	TdsStringLenRule rule;
	int32		len;			/* only for TDS_LEN_FIXED */
}			TdsStringLenRuleEntry;

static const TdsStringLenRuleEntry tds_string_len_rules[] = {
	{"left", TDS_LEN_LIMIT_2ND, 0},
	{"right", TDS_LEN_LIMIT_2ND, 0},
	{"substring", TDS_LEN_LIMIT_3RD, 0},
	{"ltrim", TDS_LEN_FROM_ARG, 0},
	{"rtrim", TDS_LEN_FROM_ARG, 0},
	{"trim", TDS_LEN_TRIM, 0},
	{"reverse", TDS_LEN_FROM_ARG, 0},
	{"babelfish_concat_wrapper", TDS_LEN_CONCAT_WRAPPER, 0},
	{"babelfish_concat_wrapper_outer", TDS_LEN_CONCAT_WRAPPER, 0},
	{"concat", TDS_LEN_CONCAT, 0},
	{"isnull", TDS_LEN_ISNULL, 0},
	{"format", TDS_LEN_FIXED, 4000},	/* nvarchar(4000) */
	/* functions returning sysname */
	{"db_name", TDS_LEN_FIXED, 128},
	{"schema_name", TDS_LEN_FIXED, 128},
	{"object_name", TDS_LEN_FIXED, 128},
	{"user_name", TDS_LEN_FIXED, 128},
	{"suser_name", TDS_LEN_FIXED, 128},
	{"suser_sname", TDS_LEN_FIXED, 128},
	{"host_name", TDS_LEN_FIXED, 128},
	{"app_name", TDS_LEN_FIXED, 128},
	{"original_login", TDS_LEN_FIXED, 128},
	{"col_name", TDS_LEN_FIXED, 128},
	{"type_name", TDS_LEN_FIXED, 128},
	{"object_schema_name", TDS_LEN_FIXED, 128},
	{"replace", TDS_LEN_REPLACE, 0},
	{"stuff", TDS_LEN_STUFF, 0}
};

/*
 * TdsSysNamespace - OID of the sys schema, or InvalidOid if it does not
 * exist (yet).
 */
static Oid
TdsSysNamespace(void)
{
	if (!OidIsValid(tds_sys_nspoid))
		tds_sys_nspoid = get_namespace_oid("sys", true);
	return tds_sys_nspoid;
}

/*
 * TdsIsSystemNamespace - true for pg_catalog and sys, the schemas that hold
 * the built-in functions and operators whose length rules we know.
 */
static bool
TdsIsSystemNamespace(Oid nspoid)
{
	return nspoid == PG_CATALOG_NAMESPACE ||
		(OidIsValid(nspoid) && nspoid == TdsSysNamespace());
}

/*
 * TdsIsVarlenaString - true if the (base) type is a variable length string
 * type, such as varchar, nvarchar or text.
 */
static bool
TdsIsVarlenaString(Oid typid)
{
	Oid			base = getBaseType(typid);

	return OidIsValid(base) && TypeCategory(base) == TYPCATEGORY_STRING &&
		get_typlen(base) == -1;
}

/*
 * TdsStringCap - largest length T-SQL reports before switching to MAX:
 * 4000 for nvarchar/nchar, 8000 for the other string types.
 */
static int32
TdsStringCap(Oid typid)
{
	Oid			base = getBaseType(typid);

	if (!OidIsValid(tds_sys_nvarchar_oid) || !OidIsValid(tds_sys_nchar_oid))
	{
		Oid			nspoid = TdsSysNamespace();

		if (OidIsValid(nspoid))
		{
			tds_sys_nvarchar_oid =
				GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
								CStringGetDatum("nvarchar"),
								ObjectIdGetDatum(nspoid));
			tds_sys_nchar_oid =
				GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid,
								CStringGetDatum("nchar"),
								ObjectIdGetDatum(nspoid));
		}
	}

	/* sys.nvarchar and sys.nchar are domains: test the type itself too */
	if ((OidIsValid(typid) &&
		 (typid == tds_sys_nvarchar_oid || typid == tds_sys_nchar_oid)) ||
		(OidIsValid(base) &&
		 (base == tds_sys_nvarchar_oid || base == tds_sys_nchar_oid)))
		return 4000;
	return 8000;
}

/*
 * TdsUtf16Units - length of a UTF-8 string in UTF-16 code units, which is
 * what TDS counts: characters outside the BMP (e.g. emoji) take two units.
 */
static int32
TdsUtf16Units(const char *s)
{
	int32		n = 0;

	while (*s)
	{
		int			l = pg_utf_mblen((const unsigned char *) s);

		n += (l == 4) ? 2 : 1;
		s += l;
	}
	return n;
}

/*
 * TdsCharLength - typmod, in the unit of the current derivation, of a
 * Babelfish length of n characters (a typmod, or the n of LEFT/SUBSTRING):
 * n for varchar, 2n UTF-16 units for nvarchar. Returns -1 for n <= 0.
 */
static int32
TdsCharLength(int64 n)
{
	if (n <= 0 || n > PG_INT32_MAX / 4)
		return -1;
	return (int32) (tds_len.utf16 ? 2 * n : n) + VARHDRSZ;
}

/* the same for a typmod (length + VARHDRSZ) */
#define TdsCharTypmod(typmod) \
	((typmod) > VARHDRSZ ? TdsCharLength((int64) (typmod) - VARHDRSZ) : -1)

/*
 * TdsIsNullConst - true for a NULL literal, possibly wrapped in casts. In
 * T-SQL a NULL arm does not constrain the length of the result. Only cast
 * functions are looked through: an ordinary function can map a NULL input to
 * a non-NULL result.
 */
static bool
TdsIsNullConst(Node *n)
{
	while (n != NULL)
	{
		if (IsA(n, RelabelType))
			n = (Node *) ((RelabelType *) n)->arg;
		else if (IsA(n, CoerceViaIO))
			n = (Node *) ((CoerceViaIO *) n)->arg;
		else if (IsA(n, CollateExpr))
			n = (Node *) ((CollateExpr *) n)->arg;
		else if (IsA(n, FuncExpr) &&
				 (((FuncExpr *) n)->funcformat == COERCE_IMPLICIT_CAST ||
				  ((FuncExpr *) n)->funcformat == COERCE_EXPLICIT_CAST) &&
				 list_length(((FuncExpr *) n)->args) >= 1)
			n = (Node *) linitial(((FuncExpr *) n)->args);
		else
			break;
	}
	return n != NULL && IsA(n, Const) && ((Const *) n)->constisnull;
}

/*
 * TdsIsBuiltinConcatOp - true if the operator is a string concatenation
 * operator ("||" or "+") defined in pg_catalog or sys. A user-defined
 * operator with the same name has unknown semantics and is not trusted.
 */
static bool
TdsIsBuiltinConcatOp(Oid opno)
{
	HeapTuple	tup;
	Form_pg_operator oprform;
	bool		result;

	tup = SearchSysCache1(OPEROID, ObjectIdGetDatum(opno));
	if (!HeapTupleIsValid(tup))
		return false;
	oprform = (Form_pg_operator) GETSTRUCT(tup);
	result = (strcmp(NameStr(oprform->oprname), "||") == 0 ||
			  strcmp(NameStr(oprform->oprname), "+") == 0) &&
		TdsIsSystemNamespace(oprform->oprnamespace);
	ReleaseSysCache(tup);
	return result;
}

/*
 * TdsFindStringLenRule - length rule of a built-in string function, or NULL
 * if the function is unknown or not defined in pg_catalog/sys. Matching on
 * the name alone would apply the rules to user functions with the same name
 * (dbo.format, dbo.replace, ...).
 */
static const TdsStringLenRuleEntry *
TdsFindStringLenRule(Oid funcid)
{
	char	   *fname;
	const		TdsStringLenRuleEntry *found = NULL;
	int			i;

	if (!TdsIsSystemNamespace(get_func_namespace(funcid)))
		return NULL;
	fname = get_func_name(funcid);
	if (fname == NULL)
		return NULL;
	for (i = 0; i < lengthof(tds_string_len_rules); i++)
	{
		if (strcmp(fname, tds_string_len_rules[i].funcname) == 0)
		{
			found = &tds_string_len_rules[i];
			break;
		}
	}
	pfree(fname);
	return found;
}

/*
 * TdsBoundTypmod - typmod of a subexpression whose value must not exceed it:
 * a length that relies on T-SQL truncation (see the comment at the top) is
 * not accepted there.
 */
static int32
TdsBoundTypmod(Plan *plan, Node *expr, int depth)
{
	bool		saved = tds_len.truncating;
	int32		typmod;

	tds_len.truncating = false;
	typmod = TdsVarcharTypmodWalk(plan, expr, depth + 1);
	if (tds_len.truncating)
		typmod = -1;
	tds_len.truncating = saved;
	return typmod;
}

/*
 * TdsSumStringLengths - typmod of the concatenation of the given arguments:
 * the sum of their lengths, NULL literals ignored. Returns -1 (MAX) if any
 * argument is not a string of known length, if the sum exceeds the cap of the
 * result type, or if no argument has a length. The sum is computed in 64 bits so that many long
 * arguments cannot wrap around into a small, wrong length.
 */
static int32
TdsSumStringLengths(Plan *plan, List *args, Oid restype, int depth)
{
	ListCell   *lc;
	int64		len = 0;
	int32		cap = TdsStringCap(restype);

	foreach(lc, args)
	{
		Node	   *a = (Node *) lfirst(lc);
		int32		ta;

		/* a NULL literal adds nothing (CONCAT) or makes the result NULL */
		if (TdsIsNullConst(a))
			continue;
		if (!TdsIsVarlenaString(exprType(a)))
			return -1;
		ta = TdsBoundTypmod(plan, a, depth);
		if (ta <= VARHDRSZ)
			return -1;
		len += (int64) ta - VARHDRSZ;
		if (len > cap)
			return -1;
	}
	return (len > 0) ? (int32) len + VARHDRSZ : -1;
}

/*
 * TdsConstLengthArg - value of a constant integer length argument (LEFT(s, n),
 * SUBSTRING(s, start, n)), or -1 if it is not a usable constant.
 */
static int32
TdsConstLengthArg(Node *lenarg)
{
	Const	   *c;

	while (lenarg != NULL && IsA(lenarg, RelabelType))
		lenarg = (Node *) ((RelabelType *) lenarg)->arg;
	if (lenarg == NULL || !IsA(lenarg, Const) ||
		((Const *) lenarg)->constisnull)
		return -1;
	c = (Const *) lenarg;
	if (c->consttype == INT4OID)
		return DatumGetInt32(c->constvalue);
	if (c->consttype == INT2OID)
		return DatumGetInt16(c->constvalue);
	if (c->consttype == INT8OID && DatumGetInt64(c->constvalue) >= 0 &&
		DatumGetInt64(c->constvalue) < 8000)
		return (int32) DatumGetInt64(c->constvalue);
	return -1;
}

/*
 * TdsLimitedTypmod - LEFT/RIGHT/SUBSTRING: the length of the string argument,
 * or the constant count n of characters when that is smaller.
 */
static int32
TdsLimitedTypmod(Plan *plan, Node *str, Node *count, int depth)
{
	int32		typmod;
	int32		limit;

	if (!TdsIsVarlenaString(exprType(str)))
		return -1;
	typmod = TdsBoundTypmod(plan, str, depth);
	limit = TdsCharLength(TdsConstLengthArg(count));
	if (typmod > 0 && limit > 0 && limit < typmod)
		typmod = limit;
	return typmod;
}

/*
 * TdsFuncStringTypmod - typmod of a call to a string function, from the
 * declared UDF length (pg_proc.probin) or from the rules of the built-in
 * string functions.
 */
static int32
TdsFuncStringTypmod(Plan *plan, FuncExpr *fe, int depth)
{
	const		TdsStringLenRuleEntry *rule;
	Node	   *arg1;
	int32		typmod;

	/*
	 * Scalar UDF: the declared length is stored in pg_proc.probin. T-SQL
	 * truncates the returned value to it, PostgreSQL does not, so the
	 * column is clipped to that many characters.
	 */
	typmod = TdsGetGenericTypmod((Node *) fe);
	if (typmod == TSQLMaxTypmod)
		return -1;
	if (typmod > VARHDRSZ)
	{
		tds_len.truncating = true;
		return TdsCharTypmod(typmod);
	}

	rule = TdsFindStringLenRule(fe->funcid);
	if (rule != NULL && rule->rule == TDS_LEN_FIXED)
		return TdsCharLength(rule->len);	/* e.g. DB_NAME() has no argument */
	if (fe->args == NIL)
		return -1;
	arg1 = (Node *) linitial(fe->args);

	if (rule == NULL)
	{
		/* string -> text coercion keeps the length */
		if ((fe->funcformat == COERCE_IMPLICIT_CAST ||
			 fe->funcformat == COERCE_EXPLICIT_CAST) &&
			TdsIsSystemNamespace(get_func_namespace(fe->funcid)) &&
			TdsIsVarlenaString(exprType(arg1)) &&
			getBaseType(fe->funcresulttype) == TEXTOID)
			return TdsVarcharTypmodWalk(plan, arg1, depth + 1);
		return -1;
	}

	switch (rule->rule)
	{
		case TDS_LEN_FROM_ARG:
			/* LTRIM/RTRIM(s [, chars]), REVERSE(s) */
			if (!TdsIsVarlenaString(exprType(arg1)))
				return -1;
			return TdsBoundTypmod(plan, arg1, depth);
		case TDS_LEN_TRIM:
			{
				/* TRIM(chars FROM s) is rewritten to sys.trim(chars, s) */
				Node	   *str = (Node *) llast(fe->args);

				if (!TdsIsVarlenaString(exprType(str)))
					return -1;
				return TdsBoundTypmod(plan, str, depth);
			}
		case TDS_LEN_LIMIT_2ND:
			if (list_length(fe->args) != 2)
				return -1;
			return TdsLimitedTypmod(plan, arg1, (Node *) lsecond(fe->args),
									depth);
		case TDS_LEN_LIMIT_3RD:
			if (list_length(fe->args) != 3)
				return -1;
			return TdsLimitedTypmod(plan, arg1, (Node *) lthird(fe->args),
									depth);
		case TDS_LEN_CONCAT_WRAPPER:
			return TdsSumStringLengths(plan, fe->args, fe->funcresulttype,
									   depth);
		case TDS_LEN_CONCAT:
			{
				List	   *cargs = fe->args;

				/* sys.concat(VARIADIC varchar[]): one ArrayExpr argument */
				if (fe->funcvariadic && list_length(cargs) == 1 &&
					IsA(linitial(cargs), ArrayExpr))
					cargs = ((ArrayExpr *) linitial(cargs))->elements;
				return TdsSumStringLengths(plan, cargs, fe->funcresulttype,
										   depth);
			}
		case TDS_LEN_ISNULL:
			/* ISNULL(a, b): typed as a; T-SQL truncates a longer b */
			if (list_length(fe->args) != 2 ||
				!TdsIsVarlenaString(exprType(arg1)))
				return -1;
			typmod = TdsBoundTypmod(plan, arg1, depth);
			if (typmod > 0)
				tds_len.truncating = true;
			return typmod;
		case TDS_LEN_FIXED:
			break;				/* handled above */
		case TDS_LEN_REPLACE:
			/* non-MAX input: varchar(8000)/nvarchar(4000), truncated */
			if (!TdsIsVarlenaString(exprType(arg1)) ||
				TdsBoundTypmod(plan, arg1, depth) <= 0)
				return -1;
			tds_len.truncating = true;
			return TdsStringCap(fe->funcresulttype) + VARHDRSZ;
		case TDS_LEN_STUFF:

			/*
			 * STUFF(s, start, len, r): T-SQL reports varchar(8000) /
			 * nvarchar(4000) for non-MAX input. That holds the value only if
			 * s plus r fits in it; otherwise keep MAX.
			 */
			if (list_length(fe->args) != 4 ||
				TdsSumStringLengths(plan,
									list_make2(arg1, lfourth(fe->args)),
									fe->funcresulttype, depth) <= 0)
				return -1;
			return TdsStringCap(fe->funcresulttype) + VARHDRSZ;
	}
	return -1;
}

/*
 * TdsVarTypmod - typmod of a Var that refers to the output of a child plan
 * (OUTER_VAR/INNER_VAR, SubqueryScan, Append/MergeAppend branches).
 */
static int32
TdsVarTypmod(Plan *plan, Var *var, int depth)
{
	Plan	   *child;
	TargetEntry *tle;

	if (var->vartypmod == TSQLMaxTypmod)
		return -1;
	if (var->vartypmod > 0)
		return TdsCharTypmod(var->vartypmod);
	if (plan == NULL || var->varattno <= 0)
		return -1;

	if (IsA(plan, Append) || IsA(plan, MergeAppend))
	{
		/* UNION [ALL]: the longest branch; any unknown branch gives MAX */
		List	   *subs = IsA(plan, Append) ? ((Append *) plan)->appendplans
			: ((MergeAppend *) plan)->mergeplans;
		ListCell   *lc;
		int32		max_typmod = -1;

		if (subs == NIL)
			return -1;
		foreach(lc, subs)
		{
			Plan	   *sub = (Plan *) lfirst(lc);
			int32		t;

			tle = get_tle_by_resno(sub->targetlist, var->varattno);
			if (tle == NULL)
				return -1;
			if (TdsIsNullConst((Node *) tle->expr))
				continue;
			t = TdsBoundTypmod(sub, (Node *) tle->expr, depth);
			if (t <= 0)
				return -1;
			if (t > max_typmod)
				max_typmod = t;
		}
		return max_typmod;
	}

	if (var->varno == OUTER_VAR || var->varno == INNER_VAR)
		child = (var->varno == OUTER_VAR) ? outerPlan(plan) : innerPlan(plan);
	else if (IsA(plan, SubqueryScan) && !IS_SPECIAL_VARNO(var->varno))
		child = ((SubqueryScan *) plan)->subplan;
	else
		return -1;
	if (child == NULL)
		return -1;
	tle = get_tle_by_resno(child->targetlist, var->varattno);
	if (tle == NULL)
		return -1;
	return TdsVarcharTypmodWalk(child, (Node *) tle->expr, depth + 1);
}

/*
 * TdsMaxArmTypmod - CASE and COALESCE: the longest non-NULL arm. Any arm of
 * unknown length gives MAX.
 */
static int32
TdsMaxArmTypmod(Plan *plan, List *arms, int depth)
{
	ListCell   *lc;
	int32		max_typmod = -1;

	foreach(lc, arms)
	{
		Node	   *arm = (Node *) lfirst(lc);
		int32		typmod;

		if (arm == NULL || TdsIsNullConst(arm))
			continue;
		typmod = TdsBoundTypmod(plan, arm, depth);
		if (typmod <= 0)
			return -1;
		if (typmod > max_typmod)
			max_typmod = typmod;
	}
	return max_typmod;
}

/*
 * TdsConstStringTypmod - a string literal: T-SQL types 'abc' as varchar(3).
 *
 * When the request has bound RPC parameters (sp_executesql, sp_prepare /
 * sp_execute, cursors), a custom plan folds the parameter values into Const
 * nodes that cannot be told apart from literals. Their length would follow
 * the value and change between executions, so no length is derived from the
 * value then; a declared parameter length (consttypmod) is still used.
 */
static int32
TdsConstStringTypmod(Const *constant)
{
	Oid			basetype = getBaseType(constant->consttype);
	Oid			output_func;
	bool		is_varlena;
	char	   *literal;
	int32		len;

	if (constant->consttypmod == TSQLMaxTypmod)
		return -1;
	if (constant->constisnull ||
		!(constant->consttype == UNKNOWNOID ||
		  (TypeCategory(basetype) == TYPCATEGORY_STRING &&
		   get_typlen(basetype) == -1)))
		return constant->consttypmod > 0 ?
			TdsCharTypmod(constant->consttypmod) : -1;

	/*
	 * A value folded from a bound parameter can change between executions:
	 * only its declared length (if any) is used.
	 */
	if (tds_len.bound_params)
		return constant->consttypmod > 0 ?
			TdsCharTypmod(constant->consttypmod) : -1;

	getTypeOutputInfo(constant->consttype, &output_func, &is_varlena);
	literal = OidOutputFunctionCall(output_func, constant->constvalue);
	/* the literal is known exactly: UTF-16 units or characters */
	len = tds_len.utf16 ? TdsUtf16Units(literal) : pg_mbstrlen(literal);
	pfree(literal);

	/*
	 * A typed constant (CAST('abc' AS varchar(10)), or N'...' which Babelfish
	 * types with its length) reports its declared length, unless the value
	 * itself needs more UTF-16 units.
	 */
	if (constant->consttypmod > VARHDRSZ)
		len = Max(len, constant->consttypmod - VARHDRSZ);
	/* '' is reported as length 1, as in T-SQL */
	return Max(len, 1) + VARHDRSZ;
}

/*
 * TdsRequestHasBoundParams - true if the current TDS request is an RPC that
 * carries bound parameters, see TdsConstStringTypmod().
 */
static bool
TdsRequestHasBoundParams(void)
{
	TDSRequest	request;

	if (TdsRequestCtrl == NULL || TdsRequestCtrl->request == NULL)
		return false;
	request = TdsRequestCtrl->request;
	if (request->reqType != TDS_REQUEST_SP_NUMBER)
		return false;
	return ((TDSRequestSP) request)->spType != SP_CUSTOMTYPE &&
		((TDSRequestSP) request)->nTotalParams > 0;
}

/* argument of a CoerceViaIO node */
#define TdsCoerceViaIOArg(n) ((Node *) ((CoerceViaIO *) (n))->arg)

/*
 * TdsIsExplicitCastToMax - CAST(x AS varchar(max)) / nvarchar(max) / char
 * types without a length: an explicit cast to a string type other than text
 * that carries no typmod. T-SQL reports MAX for it. Casts to text are left
 * alone: Babelfish adds them itself, e.g. for the arguments of '+'.
 */
static bool
TdsIsExplicitCastToMax(Node *expr)
{
	Oid			restype;
	CoercionForm format;

	if (IsA(expr, RelabelType))
		format = ((RelabelType *) expr)->relabelformat;
	else if (IsA(expr, CoerceViaIO))
		format = ((CoerceViaIO *) expr)->coerceformat;
	else if (IsA(expr, FuncExpr))
		format = ((FuncExpr *) expr)->funcformat;
	else
		return false;
	if (format != COERCE_EXPLICIT_CAST || exprTypmod(expr) >= 0)
		return false;
	restype = getBaseType(exprType(expr));
	return restype != TEXTOID && TypeCategory(restype) == TYPCATEGORY_STRING;
}

/*
 * TdsVarcharTypmodWalk - typmod (derived length + VARHDRSZ) of a string
 * expression in the unit of the current derivation, or -1 if it cannot be
 * derived. Follows OUTER_VAR/INNER_VAR and SubqueryScan references down the
 * plan to the expression that produces the column. The recursion depth is
 * bounded. An explicit MAX anywhere on the way (CAST(x AS varchar(max)))
 * keeps MAX, as in T-SQL.
 */
static int
TdsVarcharTypmodWalk(Plan *plan, Node *expr, int depth)
{
	if (depth > 32)
		return -1;
	while (expr != NULL)
	{
		if (exprTypmod(expr) == TSQLMaxTypmod || TdsIsExplicitCastToMax(expr))
			return -1;
		if (IsA(expr, RelabelType))
			expr = (Node *) ((RelabelType *) expr)->arg;
		else if (IsA(expr, CoerceToDomain))
			expr = (Node *) ((CoerceToDomain *) expr)->arg;
		else if (IsA(expr, CollateExpr))
			expr = (Node *) ((CollateExpr *) expr)->arg;
		else if (IsA(expr, CoerceViaIO) &&
				 TdsIsVarlenaString(exprType(TdsCoerceViaIOArg(expr))))
			expr = TdsCoerceViaIOArg(expr);
		else
			break;
	}
	if (expr == NULL)
		return -1;

	/*
	 * ISNULL(a, b) is a CoalesceExpr marked tsql_is_null. Babelfish types it
	 * as a (exprTypmod gives the typmod of a), but does not truncate b, so
	 * that typmod is not a bound of the value: handle it as ISNULL.
	 */
	if (IsA(expr, CoalesceExpr) && ((CoalesceExpr *) expr)->tsql_is_null)
	{
		CoalesceExpr *isnull = (CoalesceExpr *) expr;
		int32		typmod;

		if (list_length(isnull->args) != 2)
			return -1;
		typmod = TdsBoundTypmod(plan, (Node *) linitial(isnull->args), depth);
		if (typmod > 0)
			tds_len.truncating = true;
		return typmod;
	}

	/* a constant is measured by TdsConstStringTypmod */
	if (exprTypmod(expr) > 0 && !IsA(expr, Const))
		return TdsCharTypmod(exprTypmod(expr));

	switch (nodeTag(expr))
	{
		case T_Aggref:
			{
				/* MIN/MAX(string): T-SQL keeps the argument length */
				Aggref	   *agg = (Aggref *) expr;
				TargetEntry *ate;
				char	   *aname;
				bool		minmax;

				if (list_length(agg->args) != 1 ||
					!TdsIsSystemNamespace(get_func_namespace(agg->aggfnoid)))
					return -1;
				aname = get_func_name(agg->aggfnoid);
				minmax = aname != NULL &&
					(strcmp(aname, "max") == 0 || strcmp(aname, "min") == 0);
				if (aname != NULL)
					pfree(aname);
				if (!minmax)
					return -1;
				ate = (TargetEntry *) linitial(agg->args);
				if (!TdsIsVarlenaString(exprType((Node *) ate->expr)))
					return -1;
				return TdsBoundTypmod(plan, (Node *) ate->expr, depth);
			}
		case T_NullIfExpr:
			{
				/* NULLIF(a, b) is typed as a, and its value is a or NULL */
				NullIfExpr *nullif = (NullIfExpr *) expr;

				if (list_length(nullif->args) != 2)
					return -1;
				return TdsVarcharTypmodWalk(plan,
											(Node *) linitial(nullif->args),
											depth + 1);
			}
		case T_OpExpr:
			{
				/* string concatenation: len(a) + len(b), above cap is MAX */
				OpExpr	   *op = (OpExpr *) expr;

				if (!TdsIsVarlenaString(op->opresulttype) ||
					list_length(op->args) != 2 ||
					!TdsIsBuiltinConcatOp(op->opno))
					return -1;
				return TdsSumStringLengths(plan, op->args, op->opresulttype,
										   depth);
			}
		case T_FuncExpr:
			if (TdsIsVarlenaString(((FuncExpr *) expr)->funcresulttype))
				return TdsFuncStringTypmod(plan, (FuncExpr *) expr, depth);
			if (TypeCategory(getBaseType(((FuncExpr *) expr)->funcresulttype)) ==
				TYPCATEGORY_STRING)
			{
				/* char/nchar UDF: declared length, truncated as in T-SQL */
				int32		typmod = TdsGetGenericTypmod(expr);

				if (typmod <= VARHDRSZ)
					return -1;
				tds_len.truncating = true;
				return TdsCharTypmod(typmod);
			}
			return -1;
		case T_CoalesceExpr:
			return TdsMaxArmTypmod(plan, ((CoalesceExpr *) expr)->args, depth);
		case T_CaseExpr:
			{
				CaseExpr   *cexpr = (CaseExpr *) expr;
				List	   *arms = NIL;
				ListCell   *lc;
				int32		typmod;

				foreach(lc, cexpr->args)
					arms = lappend(arms, ((CaseWhen *) lfirst(lc))->result);
				if (cexpr->defresult != NULL)
					arms = lappend(arms, cexpr->defresult);
				typmod = TdsMaxArmTypmod(plan, arms, depth);
				list_free(arms);
				return typmod;
			}
		case T_Const:
			return TdsConstStringTypmod((Const *) expr);
		case T_Var:
			return TdsVarTypmod(plan, (Var *) expr, depth);
		default:
			return -1;
	}
}

/*
 * TdsIsMultibyteCollation - true if varchar data in this collation is sent
 * in a client code page that can use more than one byte per character.
 * Derived lengths count characters, while varchar(n) is enforced in bytes of
 * that code page, so no length is derived for such columns.
 */
static bool
TdsIsMultibyteCollation(Oid collation)
{
	coll_info_t cinfo = TdsLookupCollationTableCallback(collation);
	int			enc;

	enc = (cinfo.oid == InvalidOid) ? TdsDefaultClientEncoding : cinfo.enc;

	return pg_encoding_max_length(enc) > 1;
}

/*
 * TdsDerivedStringTypmod - derived typmod for a varchar (cap 8000) or
 * nvarchar (cap 4000) result column whose typmod PostgreSQL did not keep, or
 * -1 to keep the MAX metadata. Only lengths between 1 and the cap are
 * accepted.
 *
 * When the length relies on T-SQL truncation, *clip_chars is set to the
 * number of characters the value is clipped to on send (0 otherwise). It is
 * counted in characters, as Babelfish counts the declared length, and the
 * announced nvarchar length (2 UTF-16 units per character) always holds the
 * clipped value: clipping never has to split, or drop, a character outside
 * the BMP.
 */
static int32
TdsDerivedStringTypmod(PlannedStmt *plannedstmt, Node *expr, int32 cap,
					   Oid collation, bool is_varchar, int32 *clip_chars)
{
	Plan	   *plan = plannedstmt ? plannedstmt->planTree : NULL;
	int32		typmod;
	int32		chars;

	*clip_chars = 0;
	if (is_varchar && TdsIsMultibyteCollation(collation))
		return -1;

	/*
	 * Do not use pltsql_resolve_numeric_typmod_from_exp here: it is numeric
	 * oriented and returns bogus lengths for string aggregates/UNION
	 * branches.
	 */
	tds_len.utf16 = !is_varchar;
	tds_len.truncating = false;
	tds_len.bound_params = TdsRequestHasBoundParams();
	typmod = TdsVarcharTypmodWalk(plan, expr, 0);
	if (typmod <= VARHDRSZ || typmod - VARHDRSZ > cap)
		return -1;
	if (!tds_len.truncating)
		return typmod;

	/* clip length, in characters */
	if (is_varchar)
		chars = typmod;
	else
	{
		tds_len.utf16 = false;
		tds_len.truncating = false;
		chars = TdsVarcharTypmodWalk(plan, expr, 0);
		if (chars <= VARHDRSZ || !tds_len.truncating)
			return -1;
	}
	*clip_chars = chars - VARHDRSZ;
	return typmod;
}

static
int
TdsGetGenericTypmod(Node *expr)
{
	int			rettypmod = -1;

	if (!expr)
		return rettypmod;

	switch (nodeTag(expr))
	{
		case T_FuncExpr:
			{
				FuncExpr   *func;
				Oid			func_oid = InvalidOid;

				func = (FuncExpr *) expr;

				/*
				 * Look up the return type typmod from a persistent store
				 * using function oid.
				 */
				func_oid = func->funcid;
				Assert(func_oid != InvalidOid);

				if (func->funcresulttype != VOIDOID)
					rettypmod = pltsql_plugin_handler_ptr->pltsql_get_generic_typmod(func_oid,
																					 func->args == NIL ? 0 : func->args->length, func->funcresulttype);
			}
			break;
		default:

			/*
			 * TODO: expectation is that apart from Func type expressions, we
			 * never get typmod = -1 when we reach TDS extension for
			 * CHAR/NCHAR datatypes. We should figure out a determinstic
			 * typmod for all other expression types inside the engine or
			 * babelfishpg_tsql extension.
			 */
			ereport(ERROR, (errcode(ERRCODE_DATA_EXCEPTION),
							errmsg("The string size for the given CHAR/NCHAR data is not defined. "
								   "Please use an explicit CAST or CONVERT to CHAR(n)/NCHAR(n)")));
			break;
	}

	return rettypmod;
}

/*
 * PrepareRowDescription - prepare the information needed to construct COLMETADATA
 * token, TABNAME token and COLINFO token.
 *
 * extendedInfo - 	If false, it doesn't collect the additional information needed
 * 					to construct the TABNAME token and COLINFO token.
 * fetchPkeys -		If true and extendedInfo is true, it fetches the primary keys
 * 					for a relation. (used for keyset and dynamic cursors)
 */
void
PrepareRowDescription(TupleDesc typeinfo, PlannedStmt *plannedstmt, List *targetlist,
					  int16 *formats, bool extendedInfo, bool fetchPkeys)
{
	int			natts = typeinfo->natts;
	int			attno;
	MemoryContext oldContext;
	ListCell   *tlist_item = list_head(targetlist);
	bool		sendTableName = false;
	uint8_t		precision = 18,
				scale = 0;

	relMetaDataInfoList = NIL;

	TdsErrorContext->err_text = "Preparing to Send Back the Tds response";

	SendPendingDone(true);

	/*
	 * The colMetaData is also used in the TdsPrintTup() callback below so we
	 * place it into the memory context that will be reset once per TCOP main
	 * loop iteration.
	 */
	oldContext = MemoryContextSwitchTo(MessageContext);
	colMetaData = palloc0(sizeof(TdsColumnMetaData) * natts);

	/*
	 * We collect all the information first so that we don't have to abort
	 * half way through the COLMETADATA tag in case of an error (like
	 * unsupported data type).
	 */
	for (attno = 0; attno < natts; attno++)
	{
		Oid			serverCollationOid;
		TdsIoFunctionInfo finfo;
		Form_pg_attribute att = TupleDescAttr(typeinfo, attno);
		Oid			atttypid = att->atttypid;
		int32		atttypmod = att->atttypmod;
		TdsColumnMetaData *col = &colMetaData[attno];
		uint32_t	tdsVersion = GetClientTDSVersion();
		TargetEntry *tle = NULL;
		coll_info_t cinfo = TdsLookupCollationTableCallback(InvalidOid);
		bool		explicit_max;	/* declared varchar(max)/nvarchar(max) */

		serverCollationOid = cinfo.oid;
		if (unlikely(serverCollationOid == InvalidOid))
			elog(FATAL, "Oid of default collation is not valid, This might mean that value of server_collation_name GUC is invalid");

		/*
		 * Get the IO function info from our type cache
		 */
		explicit_max = (atttypmod == TSQLMaxTypmod);
		if (explicit_max)
			atttypmod = -1;
		finfo = TdsLookupTypeFunctionsByOid(atttypid, &atttypmod);
		/* atttypid = getBaseTypeAndTypmod(atttypid, &atttypmod); */
#if 0
		{
			/* Test a reverse lookup */
			TdsIoFunctionInfo finfo2;
			int32_t		typeid = finfo->ttmtdstypeid;
			int32_t		typelen = finfo->ttmtdstypelen;

			elog(LOG, "found finfo for Oid %d: tdstype=%d tdstyplen=%d",
				 atttypid, typeid, typelen);
			if (!att->attbyval)
				typelen = 80;
			finfo2 = TdsLookupTypeFunctionsByTdsId(typeid, typelen);
			elog(LOG, "found reverse finfo for type %d,%d: Oid=%d",
				 typeid, typelen, finfo2->ttmtypeid);
		}
#endif

		/*
		 * Fill in column info that is common to all data types
		 */
		SetParamMetadataCommonInfo(col, finfo);
		initStringInfo(&(col->colName));

		/* Do we have a non-resjunk tlist item? */
		while (tlist_item &&
			   ((TargetEntry *) lfirst(tlist_item))->resjunk)
			tlist_item = lnext(targetlist, tlist_item);
		if (tlist_item)
		{
			tle = (TargetEntry *) lfirst(tlist_item);

			/* Prefer resorigname (full untruncated name) for TDS column display */
			if (tle->resorigname)
				appendStringInfoString(&col->colName, tle->resorigname);
			else
				appendStringInfoString(&col->colName, NameStr(att->attname));

			col->relOid = tle->resorigtbl;
			col->attrNum = tle->resorigcol;

			tlist_item = lnext(targetlist, tlist_item);
		}
		else
		{
			/* No tlist info available, fall back to attname */
			appendStringInfoString(&col->colName, NameStr(att->attname));
			col->relOid = 0;
			col->attrNum = 0;
		}

		SetAttributesForColmetada(col);

		switch (finfo->sendFuncId)
		{
				/*
				 * In case of Not NULL constraint on the column, send the
				 * variant type. This is only done for the Fixed length datat
				 * types except uniqueidentifier.
				 *
				 * TODO PG boolean is equivalent to TSQL BIT type
				 */
			case TDS_SEND_BIT:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_BIT, TDS_MAXLEN_BIT);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_BIT, TDS_MAXLEN_BIT);
				break;
			case TDS_SEND_TINYINT:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_TINYINT, TDS_MAXLEN_TINYINT);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_TINYINT);
				break;
			case TDS_SEND_SMALLINT:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_SMALLINT, TDS_MAXLEN_SMALLINT);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_SMALLINT);
				break;
			case TDS_SEND_INTEGER:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_INT, TDS_MAXLEN_INT);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_INT);
				break;
			case TDS_SEND_BIGINT:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_BIGINT, TDS_MAXLEN_BIGINT);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_INTEGER, TDS_MAXLEN_BIGINT);
				break;
			case TDS_SEND_FLOAT4:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_REAL, TDS_MAXLEN_FLOAT4);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_FLOAT, TDS_MAXLEN_FLOAT4);
				break;
			case TDS_SEND_FLOAT8:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_FLOAT, TDS_MAXLEN_FLOAT8);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_FLOAT, TDS_MAXLEN_FLOAT8);
				break;
			case TDS_SEND_CHAR:
				if (atttypmod == -1 && tle != NULL)
					atttypmod = TdsGetGenericTypmod((Node *) tle->expr);

				SetColMetadataForCharTypeHelper(col, TDS_TYPE_CHAR,
												att->attcollation, (atttypmod - 4));
				break;
			case TDS_SEND_NCHAR:
				if (atttypmod == -1 && tle != NULL)
					atttypmod = TdsGetGenericTypmod((Node *) tle->expr);

				SetColMetadataForCharTypeHelper(col, TDS_TYPE_NCHAR,
												att->attcollation, (atttypmod - 4) * 2);
				break;
			case TDS_SEND_VARCHAR:
				if (atttypmod == -1 && tle != NULL && !explicit_max)
				{
					atttypmod = TdsDerivedStringTypmod(plannedstmt,
													   (Node *) tle->expr,
													   8000, att->attcollation,
													   true,
													   &col->clipToChars);
					col->derivedMaxSize = (atttypmod != -1);
				}

				/* If this is one of the vector datatypes we should adjust the typmod. */
				if (is_this_a_vector_datatype(col->pgTypeOid))
				{
					atttypmod = -1;
					col->clipToChars = 0;
					col->derivedMaxSize = false;
				}

				SetColMetadataForCharTypeHelper(col, TDS_TYPE_VARCHAR,
												att->attcollation, (atttypmod == -1) ?
												atttypmod : (atttypmod - 4));
				break;
			case TDS_SEND_NVARCHAR:
				if (atttypmod == -1 && tle != NULL && !explicit_max)
				{
					atttypmod = TdsDerivedStringTypmod(plannedstmt,
													   (Node *) tle->expr,
													   4000, att->attcollation,
													   false,
													   &col->clipToChars);
					col->derivedMaxSize = (atttypmod != -1);
				}

				SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR,
												att->attcollation, (atttypmod == -1) ?
												atttypmod : (atttypmod - 4) * 2);
				break;
			case TDS_SEND_MONEY:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_MONEY, TDS_MAXLEN_MONEY);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_MONEYN, TDS_MAXLEN_MONEY);
				break;
			case TDS_SEND_SMALLMONEY:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_SMALLMONEY, TDS_MAXLEN_SMALLMONEY);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_MONEYN, TDS_MAXLEN_SMALLMONEY);
				break;
			case TDS_SEND_TEXT:
				SetColMetadataForTextTypeHelper(col, TDS_TYPE_TEXT,
												att->attcollation, (atttypmod - 4));
				sendTableName |= col->sendTableName;
				break;
			case TDS_SEND_NTEXT:
				SetColMetadataForTextTypeHelper(col, TDS_TYPE_NTEXT,
												att->attcollation, (atttypmod - 4) * 2);
				sendTableName |= col->sendTableName;
				break;
			case TDS_SEND_DATE:
				if (tdsVersion < TDS_VERSION_7_3_A)

					/*
					 * If client being connected is using TDS version lower
					 * than 7.3A then TSQL treats DATE as NVARCHAR. Max len
					 * here would be 20 ('YYYY-MM-DD').
					 */
					SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 20);
				else
					SetColMetadataForDateType(col, TDS_TYPE_DATE);
				break;
			case TDS_SEND_DATETIME:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_DATETIME, TDS_MAXLEN_DATETIME);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_DATETIMEN, TDS_MAXLEN_DATETIME);
				break;
			case TDS_SEND_NUMERIC:
				{
					/*
					 * Try to resolve the typmod from tle->expr when typmod is
					 * not specified TDS client requires a valid typmod other
					 * than -1.
					 */
					if (atttypmod == -1 && tle != NULL)
					{
						if (!plannedstmt || !plannedstmt->planTree)
						{
							ereport(ERROR,
									(errcode(ERRCODE_INTERNAL_ERROR),
									 errmsg("Internal error detected while calculating the precision of numeric expression"),
									 errhint("plannedstmt is NULL while calculating the precision of numeric expression when it contains outer var")));
						}
						atttypmod = pltsql_plugin_handler_ptr->pltsql_resolve_numeric_typmod_from_exp(plannedstmt->planTree, (Node *) tle->expr, NULL);
					}

					/*
					 * Get the precision and scale out of the typmod value if
					 * typmod is valid Otherwise
					 * tds_default_numeric_precision/scale will be used.
					 */
					if (atttypmod > VARHDRSZ)
					{
						scale = (atttypmod - VARHDRSZ) & 0xffff;
						precision = ((atttypmod - VARHDRSZ) >> 16) & 0xffff;
						if (precision > TDS_MAX_NUM_PRECISION)
						{
							ereport(ERROR, (errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
											errmsg("Arithmetic overflow error for data type numeric.")));
						}
					}
					else
					{
						precision = tds_default_numeric_precision;
						scale = tds_default_numeric_scale;
					}
					SetColMetadataForNumericType(col, TDS_TYPE_NUMERICN, 17, precision, scale);
				}
				break;
			case TDS_SEND_SMALLDATETIME:
				if (col->attNotNull)
					SetColMetadataForFixedType(col, VARIANT_TYPE_SMALLDATETIME, TDS_MAXLEN_SMALLDATETIME);
				else
					SetColMetadataForFixedType(col, TDS_TYPE_DATETIMEN, TDS_MAXLEN_SMALLDATETIME);
				break;
			case TDS_SEND_IMAGE:
				SetColMetadataForImageType(col, TDS_TYPE_IMAGE);
				sendTableName |= col->sendTableName;
				break;
			case TDS_SEND_BINARY:

				/*
				 * Explicitly set typemod for rowversion because typmod won't
				 * be specified
				 */
				if (finfo->ttmtdstypelen == ROWVERSION_SIZE)
					atttypmod = ROWVERSION_SIZE + VARHDRSZ;

				/*
				 * The default binary data length is 1 when maxLen isn't
				 * specified
				 */
				SetColMetadataForBinaryType(col, TDS_TYPE_BINARY, (atttypmod == -1) ?
											1 : atttypmod - VARHDRSZ);
				break;
			case TDS_SEND_VARBINARY:
				if (atttypmod == -1 && tle != NULL)
					atttypmod = resolve_varbinary_typmod_from_exp((Node *) tle->expr);
				SetColMetadataForBinaryType(col, TDS_TYPE_VARBINARY, (atttypmod == -1) ?
											atttypmod : atttypmod - VARHDRSZ);
				break;
			case TDS_SEND_UNIQUEIDENTIFIER:
				SetColMetadataForFixedType(col, TDS_TYPE_UNIQUEIDENTIFIER, TDS_MAXLEN_UNIQUEIDENTIFIER);
				break;
			case TDS_SEND_TIME:
				if (tdsVersion < TDS_VERSION_7_3_A)

					/*
					 * If client being connected is using TDS version lower
					 * than 7.3A then TSQL treats TIME as NVARCHAR. Max len
					 * here would be 32 ('hh:mm:ss[.nnnnnnn]'). and Making use
					 * of default collation Oid.
					 */
					SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 32);
				else
				{
					/*
					 * if time data has no specific scale specified in the
					 * query, default scale to be considered is 7 always.
					 * However, setting default scale to 6 since postgres
					 * supports upto 6 digits after decimal point
					 */
					if (atttypmod == -1)
						atttypmod = DATETIMEOFFSETMAXSCALE;
					SetColMetadataForTimeType(col, TDS_TYPE_TIME, atttypmod);
				}
				break;
			case TDS_SEND_DATETIME2:
				if (tdsVersion < TDS_VERSION_7_3_A)

					/*
					 * If client being connected is using TDS version lower
					 * than 7.3A then TSQL treats DATETIME2 as NVARCHAR. Max
					 * len here would be 54('YYYY-MM-DD hh:mm:ss[.nnnnnnn]').
					 * and Making use of default collation Oid.
					 */
					SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 54);
				else
				{
					/*
					 * if Datetime2 data has no specific scale specified in
					 * the query, default scale to be considered is 7 always.
					 * However, setting default scale to 6 since postgres
					 * supports upto 6 digits after decimal point
					 */
					if (atttypmod == -1)
						atttypmod = DATETIMEOFFSETMAXSCALE;
					SetColMetadataForTimeType(col, TDS_TYPE_DATETIME2, atttypmod);
				}
				break;
			case TDS_SEND_XML:
				if (tdsVersion > TDS_VERSION_7_1_1)
					SetColMetadataForFixedType(col, TDS_TYPE_XML, 0);
				else
				{
					/*
					 * If client being connected is using TDS version lower
					 * than or equal to 7.1 then TSQL treats XML as NText.
					 */
					SetColMetadataForTextTypeHelper(col, TDS_TYPE_NTEXT,
													att->attcollation, (atttypmod - 4) * 2);
					sendTableName |= col->sendTableName;
				}
				break;
			case TDS_SEND_SQLVARIANT:
				SetColMetadataForImageType(col, TDS_TYPE_SQLVARIANT);
				break;
			case TDS_SEND_DATETIMEOFFSET:
				if (tdsVersion < TDS_VERSION_7_3_A)

					/*
					 * If client being connected is using TDS version lower
					 * than 7.3A then TSQL treats DATETIMEOFFSET as NVARCHAR.
					 * Max len here would be 64('YYYY-MM-DD hh:mm:ss[.nnnnnnn]
					 * [+|-]hh:mm'). and Making use of default collation Oid.
					 */
					SetColMetadataForCharTypeHelper(col, TDS_TYPE_NVARCHAR, serverCollationOid, 64);
				else
				{
					if (atttypmod == -1)
						atttypmod = DATETIMEOFFSETMAXSCALE;
					SetColMetadataForTimeType(col, TDS_TYPE_DATETIMEOFFSET, atttypmod);
				}
				break;
			case TDS_SEND_GEOMETRY:
				SetColMetadataForGeometryType(col, TDS_TYPE_CLRUDT, TDS_MAXLEN_POINT, TDS_ASSEMBLY_TYPE_NAME_GEOMETRY, "geometry");
				break;
			case TDS_SEND_GEOGRAPHY:
				SetColMetadataForGeographyType(col, TDS_TYPE_CLRUDT, TDS_MAXLEN_POINT, TDS_ASSEMBLY_TYPE_NAME_GEOGRAPHY, "geography");
				break;
			default:

				/*
				 * TODO: Need to create a mapping table for user defined data
				 * types and handle it here.
				 */
				ereport(ERROR,
						(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
						 errmsg("data type %d not supported yet", atttypid)));
		}
	}

	MemoryContextSwitchTo(oldContext);

	if (extendedInfo || sendTableName)
	{
		uint8		tableNum = 0;

		oldContext = MemoryContextSwitchTo(MessageContext);
		relMetaDataInfoList = NULL;

		for (attno = 0; attno < natts; attno++)
		{
			TdsColumnMetaData *col = &colMetaData[attno];
			ListCell   *lc;
			bool		found = false;

			if (col->relOid == 0)
			{
				col->baseColName = NULL;
				col->relinfo = NULL;
				continue;
			}

			/* fetch the actual column name */
			col->baseColName = get_attname(col->relOid, col->attrNum, false);

			/* look for a relation entry match */
			foreach(lc, relMetaDataInfoList)
			{
				TdsRelationMetaDataInfo relMetaDataInfo = (TdsRelationMetaDataInfo) lfirst(lc);
				Oid			relOid = relMetaDataInfo->relOid;

				if (relOid == col->relOid)
				{
					found = true;
					col->relinfo = relMetaDataInfo;
					break;
				}
			}

			/* if not found, add one */
			if (!found)
			{
				Relation	rel;
				TdsRelationMetaDataInfo relMetaDataInfo;
				char	   *physical_schema_name;

				relMetaDataInfo = (TdsRelationMetaDataInfo) palloc0(sizeof(TdsRelationMetaDataInfoData));
				tableNum++;

				relMetaDataInfo->relOid = col->relOid;
				relMetaDataInfo->tableNum = tableNum;

				rel = relation_open(col->relOid, AccessShareLock);

				/* fetch the primary key attributes if needed */
				if (fetchPkeys)
					relMetaDataInfo->keyattrs = getPkeyAttnames(rel, &relMetaDataInfo->numkeyattrs);
				else
				{
					relMetaDataInfo->keyattrs = NULL;
					relMetaDataInfo->numkeyattrs = 0;
				}

				/* fetch the relation name, schema name */
				relMetaDataInfo->partName[0] = RelationGetRelationName(rel);
				physical_schema_name = get_namespace_name(RelationGetNamespace(rel));

				/*
				 * Here, we are assuming that we must have received a valid
				 * schema name from the engine. So first try to find the
				 * logical schema name corresponding to received physical
				 * schema name. If we could not find the logical schema name
				 * then we can say that received schema name is shared schema
				 * and we do not have to translate it to logical schema name.
				 */
				if (pltsql_plugin_handler_ptr &&
					pltsql_plugin_handler_ptr->pltsql_get_logical_schema_name && physical_schema_name != NULL)
					relMetaDataInfo->partName[1] = (char *) pltsql_plugin_handler_ptr->pltsql_get_logical_schema_name(physical_schema_name, true);

				/*
				 * If we could not find logical schema name then send physical
				 * schema name only assuming its shared schema.
				 */
				if (relMetaDataInfo->partName[1] == NULL)
				{
					if (physical_schema_name != NULL)
						relMetaDataInfo->partName[1] = pstrdup(physical_schema_name);
					else
						relMetaDataInfo->partName[1] = NULL;
				}
				
				if (physical_schema_name)
					pfree(physical_schema_name);

				relation_close(rel, AccessShareLock);

				relMetaDataInfoList = lappend(relMetaDataInfoList, relMetaDataInfo);
				col->relinfo = relMetaDataInfo;
			}
		}

		MemoryContextSwitchTo(oldContext);
	}
}

/*
 * SendReturnValueTokenInternal
 *
 * status - stored procedure (0x01) or UDF (0x02)
 * forceCoercion - true if it needs datatype coercion before sending the data
 */
void
SendReturnValueTokenInternal(ParameterToken token, uint8 status,
							 FmgrInfo *finfo, Datum datum, bool isNull,
							 bool forceCoercion)
{
	uint8		temp8;
	uint16		temp16;
	StringInfo	name;
	FmgrInfo	temp;
	uint32_t	tdsVersion = GetClientTDSVersion();

	SendPendingDone(true);

	/* token type */
	TDS_DEBUG(TDS_DEBUG2, "SendReturnValueTokenInternal: token=0x%02x", TDS_TOKEN_RETURNVALUE);
	temp8 = TDS_TOKEN_RETURNVALUE;
	TdsPutbytes(&temp8, sizeof(temp8));

	/* param ordinal */
	if (tdsVersion <= TDS_VERSION_7_1_1)

		/*
		 * "BY OBSERVATION" The param ordinal is set to 13 instead of starting
		 * from 0 for clients with TDS verstion lower than or equal to TDS 7.1
		 * revision 1;
		 *
		 * This isn't mentioned in any of the documentations and making this
		 * change is necessary Since without this change we get TDS Protocol
		 * error from the Driver for RPCs.
		 */
		temp16 = 13;			/* TODO: why 13? */
	else
		temp16 = token->paramOrdinal;
	TdsPutbytes(&temp16, sizeof(temp16));

	/* param name len and param name ((here column name is in UTF-8 format) */
	name = &(token->paramMeta.colName);
	if (name->len > 0)
	{
		StringInfoData tempName;

		initStringInfo(&tempName);
		TdsUTF8toUTF16StringInfo(&tempName, name->data, name->len);

		temp8 = (uint8_t) pg_mbstrlen(name->data);
		TdsPutbytes(&temp8, sizeof(temp8));
		TdsPutbytes(tempName.data, tempName.len);

		pfree(tempName.data);
	}
	else
	{
		temp8 = name->len;
		TdsPutbytes(&temp8, sizeof(temp8));
	}

	/* status */
	TdsPutbytes(&status, sizeof(status));

	/*
	 * Instead of hardcoding the userType to 0 at various strucutures inside
	 * col->metaEntry we can write 0x0000 (for versions lower than TDS 7.2) or
	 * 0x00000000 (for TDS 7.2 and higher) directly on the wire depending
	 * version;
	 *
	 * TODO: TDS doc mentions some non-zero values for timestamp and aliases
	 * NOTE: We have always sent UserType as 0 and clients have never
	 * complained about it.
	 */
	if (tdsVersion <= TDS_VERSION_7_1_1)
		TdsPutInt16LE(0);
	else
		TdsPutInt32LE(0);

	/* meta entries */
	TdsPutbytes(&(token->paramMeta.metaEntry), token->paramMeta.metaLen);

	if (isNull)
	{
		switch (token->paramMeta.metaEntry.type1.tdsTypeId)
		{
			case TDS_TYPE_TEXT:
			case TDS_TYPE_NTEXT:
			case TDS_TYPE_IMAGE:

				/*
				 * MS-TDS doc, section 2.2.4.2.1.3 - Null is represented by a
				 * length of -1 (0xFFFFFFFF).
				 */
				TdsPutUInt32LE(0xFFFFFFFF);
				break;
			case TDS_TYPE_CHAR:
			case TDS_TYPE_NCHAR:
			case TDS_TYPE_VARCHAR:
			case TDS_TYPE_NVARCHAR:
			case TDS_TYPE_BINARY:
			case TDS_TYPE_VARBINARY:
			case TDS_TYPE_XML:

				/*
				 * MS-TDS doc, section 2.2.4.2.1.3 - Null is represented by a
				 * length of -1 (0xFFFF).
				 */
				if (token->maxLen == 0xFFFF)
					TdsPutUInt64LE(PLP_NULL);
				else
					TdsPutUInt16LE(0xFFFF);
				break;
			default:

				/*
				 * MS-TDS doc, section 2.2.4.2.1.2 - Null is represented by a
				 * length of 0. (Fixed length datatypes)
				 */
				temp16 = 0;
				TdsPutbytes(&temp16, token->paramMeta.sizeLen);
				break;
		}

		/* we're done */
		return;
	}
	else if (forceCoercion)
	{
		int32		result = -1;
		Oid			castFuncOid = InvalidOid;
		CoercionPathType pathtype;

		/*
		 * In TDS, we should send the OUT parameters with the
		 * length/scale/precision specified by the caller.  In that case, we
		 * may need to do a self-casting. Here are the steps: 1. Find the
		 * self-cast function if it's available. 2. Call the typmodin function
		 * that returns the attypmod corresponding to the caller provided
		 * length/scale/precision. 3. Call the self-cast function to cast the
		 * datum with the above attypmod.
		 */

		/*
		 * Check if the type has a function for length/scale/precision
		 * coercion
		 */
		pathtype = find_typmod_coercion_function(token->paramMeta.pgTypeOid, &castFuncOid);

		/*
		 * If we found a function to perform the coercion, do it.  We don't
		 * support other types of coearcion, so just ignore it.
		 */
		if (pathtype == COERCION_PATH_FUNC)
			result = GetTypModForToken(token);

		/* If we found a valid attypmod, perform the casting. */
		if (result != -1)
		{
			datum = OidFunctionCall3(castFuncOid, datum,
									 Int32GetDatum(result),
									 BoolGetDatum(true));
		}
	}

	/* should in a transaction, because we'll do a catalog lookup */
	if (!finfo && IsTransactionState())
	{
		Oid			typoutputfunc;
		bool		typIsVarlena;

		Assert(token->paramMeta.pgTypeOid != InvalidOid);
		getTypeOutputInfo(token->paramMeta.pgTypeOid, &typoutputfunc, &typIsVarlena);
		fmgr_info(typoutputfunc, &temp);
		finfo = &temp;
	}

	/* send the data */
	(token->paramMeta.sendFunc) (finfo, datum, (void *) &token->paramMeta);
}

int
GetTypModForToken(ParameterToken token)
{
	int32		typmod = -1;
	Datum	   *datums = NULL;
	ArrayType  *arrtypmod = NULL;
	char	   *cstr = NULL;
	int			n;
	Oid			pgtypemodin;

	/*
	 * Forcing coercion needs catalog access.  Hence, we should be in a
	 * transaction.
	 */
	Assert(IsTransactionState());

	/*
	 * Prepare the argument for calling the typmodin function.  We need to
	 * pass the argument as an array.  Each type will have different number of
	 * elements in the array.
	 */
	n = 0;
	switch (token->paramMeta.metaEntry.type1.tdsTypeId)
	{
		case TDS_TYPE_CHAR:
		case TDS_TYPE_VARCHAR:
			/* We don't have to perform any length coercion for PLP data */
			if (token->maxLen == 0xFFFF)
				break;

			/* it only consists of the maxlen */
			datums = (Datum *) palloc(1 * sizeof(Datum));

			cstr = psprintf("%ld", (long) token->paramMeta.metaEntry.type2.maxSize);
			datums[n++] = CStringGetDatum(cstr);
			break;
		case TDS_TYPE_NCHAR:
		case TDS_TYPE_NVARCHAR:
			/* We don't have to perform any length coercion for PLP data */
			if (token->maxLen == 0xFFFF)
				break;

			/* it only consists of the maxlen */
			datums = (Datum *) palloc(1 * sizeof(Datum));

			cstr = psprintf("%ld", (long) token->paramMeta.metaEntry.type2.maxSize / 2);
			datums[n++] = CStringGetDatum(cstr);
			break;
		case TDS_TYPE_DECIMALN:
		case TDS_TYPE_NUMERICN:
			/* it consists of scale and precision */
			datums = (Datum *) palloc(2 * sizeof(Datum));

			cstr = psprintf("%ld", (long) token->paramMeta.metaEntry.type5.precision);
			datums[n++] = CStringGetDatum(cstr);
			cstr = psprintf("%ld", (long) token->paramMeta.metaEntry.type5.scale);
			datums[n++] = CStringGetDatum(cstr);
			break;
		case TDS_TYPE_TIME:
		case TDS_TYPE_DATETIME2:
			/* it only consists of scale */
			datums = (Datum *) palloc(1 * sizeof(Datum));

			cstr = psprintf("%ld", (long) token->paramMeta.metaEntry.type6.scale);
			datums[n++] = CStringGetDatum(cstr);
			break;
		case TDS_TYPE_BINARY:
		case TDS_TYPE_VARBINARY:
			/* We don't have to perform any length coercion for PLP data */
			if (token->maxLen == 0xFFFF)
				break;

			/* it only consists of the maxlen */
			datums = (Datum *) palloc(1 * sizeof(Datum));
			cstr = psprintf("%ld", (long) token->paramMeta.metaEntry.type7.maxSize);
			datums[n++] = CStringGetDatum(cstr);
			break;
		case TDS_TYPE_IMAGE:
			ereport(ERROR, (errcode(ERRCODE_DATA_EXCEPTION),
							errmsg("Data type 0x22(Image) is a deprecated LOB.\
					Deprecated types are not supported as output parameters.")));
			break;
		default:
			break;
	}

	/* If we've prepared the argument, proceed. */
	if (datums)
	{
		/* hardwired knowledge about cstring's representation details here */
		arrtypmod = construct_array(datums, n, CSTRINGOID,
									-2, false, 'c');

		pgtypemodin = get_typmodin(token->paramMeta.pgTypeOid);
		typmod = DatumGetInt32(OidFunctionCall1(pgtypemodin,
												PointerGetDatum(arrtypmod)));

		/* be tidy */
		pfree(datums);
		pfree(arrtypmod);
	}

	return typmod;
}

void
TdsSendEnvChange(int envid, const char *new_val, const char *old_val)
{
	StringInfoData newUtf16;
	StringInfoData oldUtf16;
	int16_t		totalLen;
	uint8		temp8;

	initStringInfo(&newUtf16);
	initStringInfo(&oldUtf16);

	SendPendingDone(true);

	if (new_val)
		TdsUTF8toUTF16StringInfo(&newUtf16, new_val, strlen(new_val));
	if (old_val)
		TdsUTF8toUTF16StringInfo(&oldUtf16, old_val, strlen(old_val));
	totalLen = 1				/* envid */
		+ 1						/* new len */
		+ newUtf16.len
		+ 1						/* old len */
		+ oldUtf16.len;

	TDS_DEBUG(TDS_DEBUG2, "TdsSendEnvChange: token=0x%02x", TDS_TOKEN_ENVCHANGE);
	temp8 = TDS_TOKEN_ENVCHANGE;
	TdsPutbytes(&temp8, sizeof(temp8));

	TdsPutbytes(&totalLen, sizeof(totalLen));
	TdsPutbytes(&envid, sizeof(temp8));

	if (new_val)
	{
		temp8 = newUtf16.len / 2;
		TdsPutbytes(&temp8, sizeof(temp8));
		TdsPutbytes(newUtf16.data, newUtf16.len);
	}
	else
	{
		temp8 = 0;
		TdsPutbytes(&temp8, sizeof(temp8));
	}

	if (old_val)
	{
		temp8 = oldUtf16.len / 2;
		TdsPutbytes(&temp8, sizeof(temp8));
		TdsPutbytes(oldUtf16.data, oldUtf16.len);
	}
	else
	{
		temp8 = 0;
		TdsPutbytes(&temp8, sizeof(temp8));
	}

	pfree(newUtf16.data);
	pfree(oldUtf16.data);
}

void
TdsSendEnvChangeBinary(int envid, void *new, int newNbytes,
					   void *old, int oldNbytes)
{
	int16_t		totalLen;
	uint8		temp8;

	SendPendingDone(true);

	totalLen = 1				/* envid */
		+ 1						/* new len */
		+ newNbytes
		+ 1						/* old len */
		+ oldNbytes;

	TDS_DEBUG(TDS_DEBUG2, "TdsSendEnvChangeBinary: token=0x%02x", TDS_TOKEN_ENVCHANGE);
	temp8 = TDS_TOKEN_ENVCHANGE;
	TdsPutbytes(&temp8, sizeof(temp8));

	TdsPutbytes(&totalLen, sizeof(totalLen));
	temp8 = envid;
	TdsPutbytes(&envid, sizeof(temp8));

	temp8 = newNbytes;
	TdsPutbytes(&temp8, sizeof(temp8));
	TdsPutbytes(new, newNbytes);

	temp8 = oldNbytes;
	TdsPutbytes(&temp8, sizeof(temp8));
	TdsPutbytes(old, oldNbytes);
}

void
TdsSendInfo(int number, int state, int class,
			char *message, int lineNo)
{
	TdsSendInfoOrError(TDS_TOKEN_INFO, number, state, class,
					   message,
					   "BABELFISH", /* TODO: where to get this? */
					   "",		/* TODO: where to get this? */
					   lineNo);
}

void
TdsSendError(int number, int state, int class,
			 char *message, int lineNo)
{
	/*
	 * If not already in RESPONSE mode, switch the TDS protocol to RESPONSE
	 * mode.
	 */
	TdsSetMessageType(TDS_RESPONSE);

	/*
	 * It is possible that we fail while trying to send a message to client
	 * (for example, because of encoding conversion failure). Therefore, we
	 * place a PG_TRY block here to handle those scenario.
	 */
	PG_TRY();
	{
		TdsSendInfoOrError(TDS_TOKEN_ERROR, number, state, class,
						   message,
						   "BABELFISH",
						   "",
						   lineNo);
	}
	PG_CATCH();
	{
		/* Send message to client that internal error occurred */
		TdsSendInfoOrError(TDS_TOKEN_ERROR, ERRCODE_PLTSQL_ERROR_NOT_MAPPED, 1, 16,
						   "internal error occurred",
						   "BABELFISH",
						   "",
						   lineNo);
		PG_RE_THROW();
	}
	PG_END_TRY();

	markErrorFlag = true;
}

void
TdsSendInfoOrError(int token, int number, int state, int class,
				   char *message, char *serverName, char *procName,
				   int lineNo)
{
	StringInfoData messageUtf16;
	StringInfoData serverNameUtf16;
	StringInfoData procNameUtf16;
	int			lineNoLen;
	int			messageLen = strlen(message);
	int			serverNameLen = strlen(serverName);
	int			procNameLen = strlen(procName);
	int16_t		messageLen_16;
	int32_t		number_32 = (int32_t) number;
	int32_t		lineNo_32 = (int32_t) lineNo;
	int16_t		totalLen;
	uint8		temp8;
	uint32_t	tdsVersion = GetClientTDSVersion();

	/*
	 * For Client TDS Version less than or equal to 7.1 Line Number is of 2
	 * bytes and for TDS versions higher than 7.1 it is of 4 bytes.
	 */
	if (tdsVersion <= TDS_VERSION_7_1_1)
		lineNoLen = sizeof(int16_t);
	else
		lineNoLen = sizeof(int32_t);

	initStringInfo(&messageUtf16);
	initStringInfo(&serverNameUtf16);
	initStringInfo(&procNameUtf16);

	TdsUTF8toUTF16StringInfo(&messageUtf16, message, messageLen);
	TdsUTF8toUTF16StringInfo(&serverNameUtf16, serverName, serverNameLen);
	TdsUTF8toUTF16StringInfo(&procNameUtf16, procName, procNameLen);

	messageLen_16 = messageUtf16.len / 2;

	SendPendingDone(true);

	totalLen = sizeof(number_32)	/* error number */
		+ 1						/* state */
		+ 1						/* class */
		+ sizeof(messageLen_16) /* message len */
		+ messageUtf16.len		/* message */
		+ 1						/* server_name_len */
		+ serverNameUtf16.len	/* server_name */
		+ 1						/* proc_name_len */
		+ procNameUtf16.len		/* proc_name */
		+ lineNoLen;			/* line_no */

	/* Send Info or Error Token. */
	TDS_DEBUG(TDS_DEBUG2, "TdsSendInfoOrError: token=0x%02x", token);
	temp8 = token;
	TdsPutbytes(&temp8, sizeof(temp8));
	TdsPutbytes(&totalLen, sizeof(totalLen));
	TdsPutbytes(&number_32, sizeof(number_32));

	temp8 = state;
	TdsPutbytes(&temp8, sizeof(temp8));

	temp8 = class;
	TdsPutbytes(&temp8, sizeof(temp8));

	TdsPutbytes(&messageLen_16, sizeof(messageLen_16));
	TdsPutbytes(messageUtf16.data, messageUtf16.len);

	temp8 = serverNameLen;
	TdsPutbytes(&temp8, sizeof(temp8));
	TdsPutbytes(serverNameUtf16.data, serverNameUtf16.len);

	temp8 = procNameLen;
	TdsPutbytes(&temp8, sizeof(temp8));
	TdsPutbytes(procNameUtf16.data, procNameUtf16.len);

	if (tdsVersion <= TDS_VERSION_7_1_1)
	{
		int16_t		lineNo_16;

		if (lineNo > PG_INT16_MAX)
			ereport(FATAL, (errmsg("Line Number execeeds INT16_MAX")));
		else
			lineNo_16 = (int16_t) lineNo;
		TdsPutbytes(&lineNo_16, lineNoLen);
	}
	else
		TdsPutbytes(&lineNo_32, lineNoLen);

	pfree(messageUtf16.data);
	pfree(serverNameUtf16.data);
	pfree(procNameUtf16.data);
}

void
TdsSendRowDescription(TupleDesc typeinfo, PlannedStmt *plannedstmt,
					  List *targetlist, int16 *formats)
{
	TDSRequest	request = TdsRequestCtrl->request;

	/* If we reach here, typeinfo should not be null. */
	Assert(typeinfo != NULL);

	/* Prepare the column metadata first */
	PrepareRowDescription(typeinfo, plannedstmt, targetlist, formats, true, true);

	/*
	 * If fNoMetadata flags is set in RPC header flag, the server doesn't need
	 * to send the metadata again for COLMETADATA token.  In that case the,
	 * the server sends only NoMetaData (0xFFFF) field in COLMETADATA token.
	 */
	if (request->reqType == TDS_REQUEST_SP_NUMBER)
	{
		TDSRequestSP req = (TDSRequestSP) request;

		/*
		 * Send Column Metadata for SP_PREPARE, SP_PREPEXEC, SP_EXECUTE and
		 * SP_EXECUTESQL even if the FLAG is set to true, since TSQL does the
		 * same.
		 */
		if ((req->spFlags & SP_FLAGS_NOMETADATA) && (req->spType != SP_PREPARE)
			&& (req->spType != SP_PREPEXEC) && (req->spType != SP_EXECUTE) && (req->spType != SP_EXECUTESQL))
		{
			TDS_DEBUG(TDS_DEBUG2, "SendColumnMetadataToken: token=0x%02x", TDS_TOKEN_COLMETADATA);
			TdsPutInt8(TDS_TOKEN_COLMETADATA);
			TdsPutInt8(0xFF);
			TdsPutInt8(0xFF);
			return;
		}
	}

	SendColumnMetadataToken(typeinfo->natts, false);
	if (relMetaDataInfoList != NIL && pltsql_plugin_handler_ptr &&
		pltsql_plugin_handler_ptr->pltsql_no_browsetable &&
		(*pltsql_plugin_handler_ptr->pltsql_no_browsetable))
    {
        SendColInfoToken(typeinfo->natts, false);
    }
}

bool
TdsPrintTup(TupleTableSlot *slot, DestReceiver *self)
{
	TupleDesc	typeinfo = slot->tts_tupleDescriptor;
	DR_printtup *myState = (DR_printtup *) self;
	MemoryContext oldContext;
	int			natts = typeinfo->natts;
	int			attno;
	uint8_t		rowToken;
	TDSRequest	request = TdsRequestCtrl->request;
	bool		sendRowStat = false;
	int			nullMapSize = 0;
	int			simpleRowSize = 0;
	uint32_t	tdsVersion = GetClientTDSVersion();
	uint8_t    *nullMap = NULL;

	TdsErrorContext->err_text = "Writing the Tds response to the socket";
	if (request->reqType == TDS_REQUEST_SP_NUMBER)
	{
		TDSRequestSP req = (TDSRequestSP) request;

		/* ROWSTAT token is sent for sp_cursorfetch */
		if (req->spType == SP_CURSORFETCH)
			sendRowStat = true;
	}

	/* Set or update my derived attribute info, if needed */
	if (myState->attrinfo != typeinfo || myState->nattrs != natts)
		PrintTupPrepareInfo(myState, typeinfo, natts);

	/* Make sure the tuple is fully deconstructed */
	slot_getallattrs(slot);

	/* Switch into per-row context so we can recover memory below */
	oldContext = MemoryContextSwitchTo(myState->tmpcontext);

	if (tdsVersion >= TDS_VERSION_7_3_B)
	{
		/*
		 * NBCROW token was introduced in TDS version 7.3B. Determine the row
		 * type we send. For rows that don't contain any NULL values in
		 * variable size columns (like NVARCHAR) we can send the simple ROW
		 * (0xD1) format. Rows that do (specifically
		 * NVARCHAR/VARCHAR/CHAR/NCHAR/BINARY datatypes) need to be sent as
		 * NBCROW (0xD2). Count the number of nullable columns and build the
		 * null bitmap just in case while we are at it.
		 */

		if (sendRowStat)
			/* Extra bit for the ROWSTAT column */
			nullMapSize = (natts + 1 + 7) >> 3;
		else
			nullMapSize = (natts + 7) >> 3;

		nullMap = palloc0(nullMapSize);
		MemSet(nullMap, 0, nullMapSize * sizeof(int8_t));
		for (attno = 0; attno < natts; attno++)
		{
			TdsColumnMetaData *col = &colMetaData[attno];

			if (col->metaEntry.type1.flags & TDS_COLMETA_NULLABLE)
			{
				if (slot->tts_isnull[attno])
				{
					nullMap[attno / 8] |= (0x01 << (attno & 0x07));
					switch (col->metaEntry.type1.tdsTypeId)
					{
						case TDS_TYPE_VARCHAR:
						case TDS_TYPE_NVARCHAR:
							if (col->metaEntry.type2.maxSize == 0xffff)

								/*
								 * To send NULL for VARCHAR(max) or
								 * NVARCHAR(max), we have to indicate it using
								 * 0xffffffffffffffff (PLP_NULL)
								 */
								simpleRowSize += 8;
							else

								/*
								 * For regular case of VARCHAR/NVARCHAR, we
								 * have to send 0xffff (CHARBIN_NULL) to
								 * indicate NULL
								 */
								simpleRowSize += 2;
							break;
						case TDS_TYPE_VARBINARY:
							if (col->metaEntry.type7.maxSize == 0xffff)

								/*
								 * To send NULL for VARBINARY(max),we have to
								 * indicate it using 0xffffffffffffffff
								 * (PLP_NULL)
								 */
								simpleRowSize += 8;
							else

								/*
								 * For regular case of VARBINARY,we have to
								 * send 0xffff (CHARBIN_NULL) to indicate NULL
								 */
								simpleRowSize += 2;
							break;
						case TDS_TYPE_CHAR:
						case TDS_TYPE_NCHAR:
						case TDS_TYPE_BINARY:

							/*
							 * For these datatypes, we need to send 0xffff
							 * (CHARBIN_NULL) to indicate NULL
							 */
							simpleRowSize += 2;
							break;
						case TDS_TYPE_XML:
							/*
							 * To send NULL,we have to
							 * indicate it using 0xffffffffffffffff
							 * (PLP_NULL)
							 */
							simpleRowSize += 8;
							break;
						case TDS_TYPE_SQLVARIANT:

							/*
							 * For sql_variant, we need to send 0x00000000 to
							 * indicate NULL
							 */
							simpleRowSize += 4;
							break;
						default:

							/*
							 * for other datatypes, we need to send 0x00 (1
							 * byte) only
							 */
							simpleRowSize += 1;
							break;
					}
				}
			}
		}

		if (nullMapSize <= simpleRowSize)
		{
			rowToken = TDS_TOKEN_NBCROW;
		}
		else
		{
			rowToken = TDS_TOKEN_ROW;
		}
	}
	else

		/*
		 * ROW is only token to send data for TDS version lower or equal to
		 * 7.3A.
		 */
		rowToken = TDS_TOKEN_ROW;
	/* Send the row token and the NULL bitmap if it is NBCROW */
	TDS_DEBUG(TDS_DEBUG2, "rowToken = 0x%02x", rowToken);
	TdsPutbytes(&rowToken, sizeof(rowToken));

	if (rowToken == TDS_TOKEN_NBCROW)
	{
		TdsPutbytes(nullMap, nullMapSize);
		TDSInstrumentation(INSTR_TDS_TOKEN_NBCROW);
	}

	if (nullMap != NULL)
		pfree(nullMap);

	/* And finally send the actual column values */
	for (attno = 0; attno < natts; attno++)
	{
		PrinttupAttrInfo *thisState;
		Datum		attr;
		TdsColumnMetaData *col = &colMetaData[attno];

		if (slot->tts_isnull[attno])
		{
			/* Handle NULL values */
			/*
			 * when NBCROW token is used, all NULL values are sent using NULL
			 * bitmap only
			 */
			if (rowToken == TDS_TOKEN_ROW)
			{
				switch (col->metaEntry.type1.tdsTypeId)
				{
					case TDS_TYPE_VARCHAR:
					case TDS_TYPE_NVARCHAR:
						if (col->metaEntry.type2.maxSize == 0xffff)

							/*
							 * To send NULL for VARCHAR(max) or NVARCHAR(max),
							 * we have to indicate it using 0xffffffffffffffff
							 * (PLP_NULL)
							 */
							TdsPutUInt64LE(0xffffffffffffffff);
						else

							/*
							 * For regular case of VARCHAR/NVARCHAR, we have
							 * to send 0xffff (CHARBIN_NULL) to indicate NULL
							 */
							TdsPutInt16LE(0xffff);
						break;
					case TDS_TYPE_VARBINARY:
						if (col->metaEntry.type7.maxSize == 0xffff)

							/*
							 * To send NULL for VARBINARY(max),we have to
							 * indicate it using 0xffffffffffffffff (PLP_NULL)
							 */
							TdsPutUInt64LE(0xffffffffffffffff);
						else

							/*
							 * For regular case of VARBINARY,we have to send
							 * 0xffff (CHARBIN_NULL) to indicate NULL
							 */
							TdsPutInt16LE(0xffff);
						break;
					case TDS_TYPE_CHAR:
					case TDS_TYPE_NCHAR:
					case TDS_TYPE_BINARY:

						/*
						 * In case of TDS version lower than or equal to 7.3A,
						 * we need to send 0xffff (CHARBIN_NULL)
						 */
						TdsPutInt16LE(0xffff);
						break;
					case TDS_TYPE_XML:

						/*
						 * In case of TDS version lower than or equal to 7.3A,
						 * we need to send 0xffffffffffffffff (PLP_NULL)
						 */
						TdsPutUInt64LE(0xffffffffffffffff);
						break;
					case TDS_TYPE_SQLVARIANT:

						/*
						 * For sql_variant, we need to send 0x00000000 to
						 * indicate NULL
						 */
						TdsPutInt32LE(0);
						break;
					default:

						/*
						 * for these datatypes, we need to send 0x00 (1 byte)
						 * only
						 */
						TdsPutUInt8(0);
						break;
				}
			}
			continue;
		}

		thisState = myState->myinfo + attno;
		attr = slot->tts_values[attno];

		/*
		 * Here we catch undefined bytes in datums that are returned to the
		 * client without hitting disk; see comments at the related check in
		 * PageAddItem().  This test is most useful for uncompressed,
		 * non-external datums, but we're quite likely to see such here when
		 * testing new C functions.
		 */
		if (thisState->typisvarlena)
			VALGRIND_CHECK_MEM_IS_DEFINED(DatumGetPointer(attr),
										  VARSIZE_ANY(attr));

		/* Call the type specific output function */
		(col->sendFunc) (&thisState->finfo, attr, (void *) col);
	}

	/*
	 * For cursor fetch operation, we need to send the row status information.
	 * It can be either SP_CURSOR_FETCH_SUCCEEDED or SP_CURSOR_FETCH_MISSING.
	 * Since, we've reached here, we are definitely returning a tuple.  So, we
	 * should set the flag as succeeded.
	 *
	 * XXX: We need to figure out a way to set the flag
	 * SP_CURSOR_FETCH_MISSING when we can't fetch the underlying tuple.  It's
	 * only possible in case of sensitive cursors when the underlying tuple
	 * may have been deleted.  In that case, the tds protocol prepares a dummy
	 * row with the missing data (nullable fields set to null, fixed length
	 * fields set to 0, blank, or the default for that column, as appropriate)
	 * followed by SP_CURSOR_FETCH_MISSING as the value of ROWSTAT column.
	 */
	if (sendRowStat)
		(void) TdsPutInt32LE(SP_CURSOR_FETCH_SUCCEEDED);

	/* Return to caller's context, and flush row's temporary memory */
	MemoryContextSwitchTo(oldContext);
	MemoryContextReset(myState->tmpcontext);

	return true;
}

void
TdsPrintTupShutdown(void)
{
	pfree(colMetaData);
	colMetaData = NULL;
}

/* --------------------------------
 * TdsSendReturnStatus - send a return status token
 * --------------------------------
 */
void
TdsSendReturnStatus(int status)
{
	uint8		temp8;
	int32_t		tmp;

	TdsErrorContext->err_text = "Writing Return Status Token";
	SendPendingDone(true);

	TDS_DEBUG(TDS_DEBUG2, "TdsSendReturnStatus: token=0x%02x", TDS_TOKEN_RETURNSTATUS);
	temp8 = TDS_TOKEN_RETURNSTATUS;
	TdsPutbytes(&temp8, sizeof(temp8));

	tmp = htoLE32(status);
	TdsPutbytes(&status, sizeof(tmp));
}

/* --------------------------------
 * TdsSendDone - Queue a DONE message
 *
 * Since we don't know for sure if this is going to be the final DONE
 * message we only queue it at this point. The next time TdsPutbytes()
 * or TdsFlush is called we finalize the flags and send add it to
 * the output stream.
 * --------------------------------
 */
void
TdsSendDone(int token, int status, int curcmd, uint64_t nprocessed)
{
	bool		gucNocount = false;


	TdsErrorContext->err_text = "Writing Done Token";

	/* should be initialized already */
	Assert(pltsql_plugin_handler_ptr);
	if (pltsql_plugin_handler_ptr->pltsql_nocount_addr)
		gucNocount = *(pltsql_plugin_handler_ptr->pltsql_nocount_addr);

	if (TdsRequestCtrl)
		TdsRequestCtrl->isEmptyResponse = false;

	TDS_DEBUG(TDS_DEBUG2, "TdsSendDone: token=0x%02x, status=%d, curcmd=%d, "
			  "nprocessed=%lu nocount=%d",
			  token, status, curcmd, nprocessed, gucNocount);

	/*
	 * If we have a pending DONE token and encounter another one then the
	 * pending DONE is not the final one. Add the DONE_MORE flag and add it to
	 * the output buffer.
	 */
	SendPendingDone(true);

	/* Remember the DONE information as pending */
	TdsHavePendingDone = true;
	TdsPendingDoneNocount = gucNocount;
	TdsPendingDoneToken = token;
	TdsPendingDoneStatus = status;
	TdsPendingDoneCurCmd = curcmd;
	TdsPendingDoneRowCnt = nprocessed;

	if (markErrorFlag)
		TdsPendingDoneStatus |= TDS_DONE_ERROR;

	markErrorFlag = false;
}

int
TdsFlush(void)
{
	SendPendingDone(false);

	/* reset flags */
	markErrorFlag = false;

	/*
	 * The current execution stack must be zero.  Otherwise, some of our
	 * execution assumtion may have gone wrong.
	 */
	Assert(!tds_estate || tds_estate->current_stack == 0);

	/* reset error data */
	if (tds_estate)
		ResetTdsEstateErrorData();

	return TdsSocketFlush();
}

void
TDSStatementBeginCallback(PLtsql_execstate *estate, PLtsql_stmt *stmt)
{
	if (tds_estate == NULL)
		return;

	TDS_DEBUG(TDS_DEBUG3, "begin %d", tds_estate->current_stack);
	tds_estate->current_stack++;

	/* shouldn't have any un-handled error while begining the next statement */
	Assert(tds_estate->error_stack_offset == 0);

	if (stmt == NULL)
		return;

	/*
	 * TODO: It's possible that for some statements, we've to send a done toke
	 * when we start the command and another done token when we end the
	 * command. TRY..CATCH is one such example.  We can use this function to
	 * send the done token at the beginning of the command.
	 */
}

static void
StatementEnd_Internal(PLtsql_execstate *estate, PLtsql_stmt *stmt, bool error)
{
	int			token_type = TDS_TOKEN_DONEPROC;
	int			command_type = TDS_CMD_UNKNOWN;
	int			flags = 0;
	uint64_t	nprocessed = 0;
	bool		toplevel = false;
	bool		is_proc = false;
	bool		skip_done = false;
	bool		row_count_valid = false;

	tds_estate->current_stack--;
	TDS_DEBUG(TDS_DEBUG3, "end %d", tds_estate->current_stack);
	toplevel = (tds_estate->current_stack == 0);


	/*
	 * If we're ending a statement, that means we've already handled the
	 * error. In that case, just clear the error offset.
	 */
	tds_estate->error_stack_offset = 0;

	/*
	 * Return if we are inside a function. Continue if it's a trigger.
	 */
	if (estate && estate->func && estate->func->fn_oid != InvalidOid &&
		estate->func->fn_prokind == PROKIND_FUNCTION && estate->func->fn_is_trigger == PLTSQL_NOT_TRIGGER)
		return;

	if (stmt == NULL)
		return;

	/* TODO: handle all the cases */
	switch (stmt->cmd_type)
	{
		case PLTSQL_STMT_GOTO:
		case PLTSQL_STMT_RETURN:
			/* Used in inline table valued functions */
		case PLTSQL_STMT_RETURN_QUERY:
			/* Used in multi-statement table valued functions */
		case PLTSQL_STMT_DECL_TABLE:
		case PLTSQL_STMT_RETURN_TABLE:
			{
				/* Done token is not expected for these commands */
				skip_done = true;
			}
			break;
		case PLTSQL_STMT_ASSIGN:
		case PLTSQL_STMT_PUSH_RESULT:
			{
				command_type = TDS_CMD_SELECT;
				row_count_valid = true;
			}
			break;
		case PLTSQL_STMT_EXECSQL:
			{
				ListCell   *l;
				PLtsql_expr *expr = ((PLtsql_stmt_execsql *) stmt)->sqlstmt;

				/* True if this statement runs inside an INSERT EXEC. */
				bool insert_exec_active =
					pltsql_plugin_handler_ptr->pltsql_insert_exec_active &&
					pltsql_plugin_handler_ptr->pltsql_insert_exec_active();

				/*
				 * XXX: Once an error occurs, the expr and expr->plan may be
				 * freed.  In that case, we've to save the command type in
				 * PLtsql_stmt_execsql before the execution.
				 */
				if (expr && expr->plan)
				{
					foreach(l, SPI_plan_get_plan_sources(expr->plan))
					{
						CachedPlanSource *plansource = (CachedPlanSource *) lfirst(l);

						if (plansource->commandTag)
						{
							if (plansource->commandTag == CMDTAG_INSERT)
							{
								command_type = TDS_CMD_INSERT;

								/*
								 * row_count should be invalid if the INSERT
								 * is inside the procedure of an INSERT-EXEC,
								 * or if the INSERT itself is an INSERT-EXEC
								 * and it just returned error.
								 */
								row_count_valid = !insert_exec_active;
							}
							else if (plansource->commandTag == CMDTAG_UPDATE)
							{
								command_type = TDS_CMD_UPDATE;
								row_count_valid = !insert_exec_active;
							}
							else if (plansource->commandTag == CMDTAG_DELETE)
							{
								command_type = TDS_CMD_DELETE;
								row_count_valid = !insert_exec_active;
							}
							else if (plansource->commandTag == CMDTAG_MERGE)
							{
								command_type = TDS_CMD_MERGE;
								row_count_valid = !insert_exec_active;
							}

							/*
							 * [BABEL-2090] SELECT statement should show 'rows
							 * affected' count
							 */
							else if (plansource->commandTag == CMDTAG_SELECT)
							{
								if (toplevel &&
									!((PLtsql_stmt_execsql *) stmt)->need_to_push_result &&
									!((PLtsql_stmt_execsql *) stmt)->is_tsql_select_assign_stmt &&
									!((PLtsql_stmt_execsql *) stmt)->into)
									command_type = TDS_CMD_SELECTINTO;
								else
									command_type = TDS_CMD_SELECT;
								row_count_valid = !insert_exec_active;
							}
						}
					}
				}

				/*
				 * Done token is not expected for INSERT/UPDATE/DELETE
				 * statements on table variables in user-defined functions.
				 */
				if (((PLtsql_stmt_execsql *) stmt)->mod_stmt_tablevar &&
					estate->func->fn_prokind == PROKIND_FUNCTION &&
					estate->func->fn_is_trigger == PLTSQL_NOT_TRIGGER &&
					strcmp(estate->func->fn_signature, "inline_code_block") != 0)
					skip_done = true;
			}
			break;
		case PLTSQL_STMT_EXEC:
		case PLTSQL_STMT_EXEC_BATCH:
		case PLTSQL_STMT_EXEC_SP:
			{
				/* INSERT EXEC can target any of EXEC, EXEC_BATCH or EXEC_SP */
				void *insert_exec = NULL;

				is_proc = true;
				command_type = TDS_CMD_EXECUTE;

				switch (stmt->cmd_type)
				{
					case PLTSQL_STMT_EXEC:
						insert_exec = ((PLtsql_stmt_exec *) stmt)->insert_exec;
						break;
					case PLTSQL_STMT_EXEC_BATCH:
						insert_exec = ((PLtsql_stmt_exec_batch *) stmt)->insert_exec;
						break;
					case PLTSQL_STMT_EXEC_SP:
						insert_exec = ((PLtsql_stmt_exec_sp *) stmt)->insert_exec;
						break;
					default:
						break;
				}

				/*
				 * For INSERT EXEC, report the row count set in
				 * flush_insert_exec_temp_table(). Suppress it when an error is
				 * pending: the rows are rolled back, no count is sent to the
				 * client, and a counted DONE left pending here would otherwise
				 * carry a stale count into the following error DONE token.
				 */
				if (!markErrorFlag && insert_exec != NULL)
				{
					command_type = TDS_CMD_INSERT;
					row_count_valid = true;
				}
			}
			break;
		default:
			break;
	}

	/*
	 * XXX: For SP_CUSTOMTYPE, if we're done executing the top level stored
	 * procedure,  we need to send the return status and OUT parameters before
	 * the DONEPROC token.
	 */
	if (toplevel && is_proc)
	{
		TDSRequest	request = TdsRequestCtrl->request;

		if (request->reqType == TDS_REQUEST_SP_NUMBER)
		{
			TDSRequestSP req = (TDSRequestSP) request;

			if (req->spType == SP_CUSTOMTYPE)
				return;
		}
	}

	/*
	 * Send return status token if executed a procedure at top-level N.B. It's
	 * possible that the EXEC statement itself throws an error.  In that case,
	 * this token will follow an error token.  We should not send a return
	 * status in that case.
	 */
	if (!markErrorFlag && toplevel && is_proc)
	{
		if (stmt->cmd_type == PLTSQL_STMT_EXEC)
		{
			/*
			 * If we're returning from a TOP-level procedure, send the return
			 * status token.  It's possible that we've executed a scalar UDF
			 * with EXEC keyword.  In that case, we don't have to send the
			 * return status token.
			 */
			if (!((PLtsql_stmt_exec *) stmt)->is_scalar_func)
			{
				Assert(pltsql_plugin_handler_ptr->pltsql_read_proc_return_status != NULL);
				TdsSendReturnStatus(*(pltsql_plugin_handler_ptr->pltsql_read_proc_return_status));
			}
		}
		else
		{
			/*
			 * For EXEC batch, SP cursors and SP executeSQL, we just have to
			 * return 0 for a successful execution. Since, babelfishpg_tsql
			 * extension doesn't have return statement implementation for
			 * these cases, we've tosend it from here.
			 *
			 * TODO: Add this support in babelfishpg_tsql extension instead.
			 * In that case, we can remove this check.
			 */
			TdsSendReturnStatus(0);
		}
	}

	/*
	 * If we shouldn't send a done token for the current command, we can
	 * return from here.
	 */
	if (skip_done)
		return;

	/*
	 * If count is valid for this command, set the count and the corresponding
	 * flag.
	 */
	if (row_count_valid)
	{
		nprocessed = (error ? 0 : estate->eval_processed);
		flags |= TDS_DONE_COUNT;
	}

	if (toplevel && is_proc)
		token_type = TDS_TOKEN_DONEPROC;
	else if (toplevel)
		token_type = TDS_TOKEN_DONE;
	else
		token_type = TDS_TOKEN_DONEINPROC;

	if (toplevel)
		flags |= TDS_DONE_FINAL;
	else
		flags |= TDS_DONE_MORE;

	TdsSendDone(token_type, flags, command_type, nprocessed);
}

void
TDSStatementEndCallback(PLtsql_execstate *estate, PLtsql_stmt *stmt)
{
	if (tds_estate == NULL)
		return;

	StatementEnd_Internal(estate, stmt, false);
}

void
TDSStatementExceptionCallback(PLtsql_execstate *estate, PLtsql_stmt *stmt, bool terminate_batch)
{
	if (tds_estate == NULL)
		return;

	TDS_DEBUG(TDS_DEBUG3, "exception %d", tds_estate->current_stack);

	SetTdsEstateErrorData();

	/*
	 * If we're terminating the batch, then we should not send any done token
	 * from this level.  The done token will be sent from a higher level where
	 * the error got handled.
	 */
	if (terminate_batch)
	{
		if (tds_estate->error_stack_offset == 0)
		{
			/* TODO: save the command type */
		}

		tds_estate->current_stack--;
		tds_estate->error_stack_offset++;

		return;
	}

	StatementEnd_Internal(estate, stmt, true);

	/*
	 * TODO: We should add the current command in a queue.  In the current
	 * state, we don't know whether there is a TRY..CATCH in the upper level
	 * that catches this error.  In that case, we don't have to mark the error
	 * flag in the done token.  Once we have that information, we'll send done
	 * tokens for each entry in this queue and empty the queue.
	 */
}

/*
 * SendColumnMetadata - Api to Send the Column Metatadata,
 * used in sp_prepare and called from babelfishpg_tsql extension.
 */
void
SendColumnMetadata(TupleDesc typeinfo, List *targetlist, int16 *formats)
{
	/* This will only be used for sp_preapre request hence do not need to pass plannedstmt */
	TdsSendRowDescription(typeinfo, NULL, targetlist, formats);
	TdsPrintTupShutdown();
}

/*
 * Record error data in tds_estate
 */
static void
SetTdsEstateErrorData(void)
{
	int			number,
				severity,
				state;

	if (GetTdsEstateErrorData(&number, &severity, &state))
	{
		tds_estate->cur_error_number = number;
		tds_estate->cur_error_severity = severity;
		tds_estate->cur_error_state = state;
	}
}

/*
 * Reset error data in tds_estate
 */
static void
ResetTdsEstateErrorData(void)
{
	tds_estate->cur_error_number = -1;
	tds_estate->cur_error_severity = -1;
	tds_estate->cur_error_state = -1;
}

/*
 * Read error data in tds_estate
 */
bool
GetTdsEstateErrorData(int *number, int *severity, int *state)
{
	if (tds_estate != NULL &&
		tds_estate->cur_error_number != -1 &&
		tds_estate->cur_error_severity != -1 &&
		tds_estate->cur_error_state != -1)
	{
		if (number)
			*number = tds_estate->cur_error_number;
		if (severity)
			*severity = tds_estate->cur_error_severity;
		if (state)
			*state = tds_estate->cur_error_state;
		return true;
	}

	/*
	 * If tds_estate doesn't have valid error data, try to find it in
	 * exec_state_call_stack
	 */
	else
		return pltsql_plugin_handler_ptr->pltsql_get_errdata(number, severity, state);
}

/*
 */
static void
SetAttributesForColmetada(TdsColumnMetaData *col)
{
	HeapTuple	tp;
	Form_pg_attribute att_tup;

	/* Initialise to false if no valid heap tuple is found. */
	col->attNotNull = false;
	col->attidentity = false;
	col->attgenerated = false;

	/*
	 * Send the right column-metadata only for FMTONLY Statements. FIXME: We
	 * need to find a generic solution where we do not rely on the catalog for
	 * constraint information.
	 */
	if (pltsql_plugin_handler_ptr &&
		!(*pltsql_plugin_handler_ptr->pltsql_is_fmtonly_stmt))
		return;

	tp = SearchSysCache2(ATTNUM,
						 ObjectIdGetDatum(col->relOid),
						 Int16GetDatum(col->attrNum));

	if (HeapTupleIsValid(tp))
	{
		att_tup = (Form_pg_attribute) GETSTRUCT(tp);
		col->attNotNull = att_tup->attnotnull;
		if (att_tup->attgenerated != '\0')
			col->attgenerated = true;

		if (att_tup->attidentity != '\0')
			col->attidentity = true;

		ReleaseSysCache(tp);
	}
}

static bool
is_this_a_vector_datatype(Oid oid)
{
	Oid nspoid;

	if (sys_vector_oid == InvalidOid)
	{
		nspoid = get_namespace_oid("sys", true);
		if (nspoid == InvalidOid)
			return false;

		sys_vector_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid, CStringGetDatum("vector"), ObjectIdGetDatum(nspoid));
	}
	if (sys_vector_oid == oid)
		return true;

	if (sys_halfvec_oid == InvalidOid)
	{
		nspoid = get_namespace_oid("sys", true);
		if (nspoid == InvalidOid)
			return false;

		sys_halfvec_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid, CStringGetDatum("halfvec"), ObjectIdGetDatum(nspoid));
	}
	if (sys_halfvec_oid == oid)
		return true;

	if (sys_sparsevec_oid == InvalidOid)
	{
		nspoid = get_namespace_oid("sys", true);
		if (nspoid == InvalidOid)
			return false;

		sys_sparsevec_oid = GetSysCacheOid2(TYPENAMENSP, Anum_pg_type_oid, CStringGetDatum("sparsevec"), ObjectIdGetDatum(nspoid));
	}
	return sys_sparsevec_oid == oid;
}

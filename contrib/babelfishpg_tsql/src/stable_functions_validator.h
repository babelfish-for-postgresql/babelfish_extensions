/*-------------------------------------------------------------------------
 *
 * stable_functions_validator.h
 *	  Argument-dependent validators for whitelisted STABLE functions.
 *
 *-------------------------------------------------------------------------
 */
#ifndef STABLE_FUNCTIONS_VALIDATOR_H
#define STABLE_FUNCTIONS_VALIDATOR_H

#include "postgres.h"
#include "nodes/primnodes.h"

extern bool validate_convert_to_varchar(HeapTuple procTup, FuncExpr *f);

#endif							/* STABLE_FUNCTIONS_VALIDATOR_H */

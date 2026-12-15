/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * fields.c - Index field metadata helpers
 */
#include <postgres.h>

#include <access/genam.h>
#include <access/reloptions.h>
#include <catalog/namespace.h>
#include <catalog/pg_type.h>
#include <funcapi.h>
#include <nodes/makefuncs.h>
#include <tsearch/ts_utils.h>
#include <utils/builtins.h>
#include <utils/lsyscache.h>
#include <utils/regproc.h>
#include <utils/tuplestore.h>

#include "access/am.h"
#include "constants.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "types/array.h"

static void
tp_validate_field_input_type(Oid input_type)
{
	if (input_type == TEXTOID || input_type == VARCHAROID ||
		input_type == BPCHAROID || tp_is_text_array_type(input_type))
		return;

	ereport(ERROR,
			(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
			 errmsg("Tapir index can only be created on text, varchar, "
					"or char columns (or arrays thereof) "
					"(got type OID %u)",
					input_type)));
}

static Oid
tp_lookup_text_config_oid(const char *text_config_name)
{
	List *names;
	Oid	  text_config_oid;

	if (text_config_name == NULL)
		return InvalidOid;

	names			= stringToQualifiedNameList(text_config_name, NULL);
	text_config_oid = get_ts_config_oid(names, false);
	list_free(names);

	return text_config_oid;
}

static Oid
tp_index_default_text_config(Relation index)
{
	TpOptions *options = (TpOptions *)index->rd_options;
	char	  *text_config_name;

	if (options == NULL)
		return InvalidOid;

	text_config_name = GET_STRING_RELOPTION(options, text_config_offset);
	return tp_lookup_text_config_oid(text_config_name);
}

PG_FUNCTION_INFO_V1(tp_opclass_options);

Datum
tp_opclass_options(PG_FUNCTION_ARGS)
{
	local_relopts *relopts = (local_relopts *)PG_GETARG_POINTER(0);

	init_local_reloptions(relopts, sizeof(TpOpclassOptions));
	add_local_string_reloption(
			relopts,
			"text_config",
			"text search configuration for this index key",
			NULL,
			NULL,
			NULL,
			offsetof(TpOpclassOptions, text_config_offset));

	PG_RETURN_VOID();
}

uint16
tp_index_field_count(Relation index)
{
	uint16 field_count;

	if (!RelationIsValid(index) || index->rd_index == NULL)
		elog(ERROR, "invalid relation passed to tp_index_field_count");

	field_count = (uint16)index->rd_index->indnkeyatts;
	if (field_count == 0)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 indexes must define at least one key column")));

	if (field_count > INDEX_MAX_KEYS)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("bm25 indexes cannot use more than %d key columns",
						INDEX_MAX_KEYS)));

	return field_count;
}

bool
tp_index_uses_legacy_dense_stats(Relation index)
{
	TpIndexMetaPage metap;
	bool			legacy_dense;

	metap		 = tp_get_metapage(index);
	legacy_dense = (metap->capabilities & TP_METAPAGE_LEGACY_DENSE_STATS) != 0;
	pfree(metap);

	return legacy_dense;
}

Oid
tp_index_field_text_config(Relation index, AttrNumber index_attno)
{
	uint16			  field_count;
	TpOpclassOptions *opclass_options;
	char			 *text_config_name;
	Oid				  text_config_oid;

	field_count = tp_index_field_count(index);
	if (index_attno < 1 || index_attno > (AttrNumber)field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 field attno %d is out of range 1..%u",
						index_attno,
						field_count)));

	opclass_options = index->rd_opcoptions == NULL
							? NULL
							: (TpOpclassOptions *)
									  index->rd_opcoptions[index_attno - 1];
	if (opclass_options != NULL)
	{
		text_config_name =
				GET_STRING_RELOPTION(opclass_options, text_config_offset);
		text_config_oid = tp_lookup_text_config_oid(text_config_name);
		if (OidIsValid(text_config_oid))
			return text_config_oid;
	}

	text_config_oid = tp_index_default_text_config(index);
	if (OidIsValid(text_config_oid))
		return text_config_oid;

	ereport(ERROR,
			(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
			 errmsg("text_config parameter is required for bm25 indexes"),
			 errhint("Specify text_config when creating the index: "
					 "CREATE INDEX ... USING "
					 "bm25(column) WITH (text_config='english')")));
	pg_unreachable();
}

void
tp_index_load_fields(
		Relation index, TpFieldDescriptor descriptors[INDEX_MAX_KEYS])
{
	uint16 field_count = tp_index_field_count(index);
	uint16 i;

	memset(descriptors, 0, sizeof(*descriptors) * INDEX_MAX_KEYS);

	for (i = 0; i < field_count; i++)
	{
		Oid input_type = index->rd_opcintype[i];

		tp_validate_field_input_type(input_type);

		descriptors[i].input_type = input_type;
		descriptors[i].text_config_oid =
				tp_index_field_text_config(index, i + 1);
	}
}

Size
tp_field_major_offset(TpFieldId field_id, uint32 doc_id, uint32 num_docs)
{
	if (field_id == TP_FIELD_ID_INVALID)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 field identifier")));

	return ((Size)field_id * (Size)num_docs) + (Size)doc_id;
}

PG_FUNCTION_INFO_V1(bm25_test_metapage_fields);

Datum
bm25_test_metapage_fields(PG_FUNCTION_ARGS)
{
	ReturnSetInfo  *rsinfo	   = (ReturnSetInfo *)fcinfo->resultinfo;
	char		   *index_name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	Oid				index_oid;
	Relation		index_rel;
	TpIndexMetaPage metap;
	uint16			i;

	index_oid = tp_resolve_index_name_shared(index_name);
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("index \"%s\" not found", index_name)));

	InitMaterializedSRF(fcinfo, MAT_SRF_USE_EXPECTED_DESC);

	index_rel = index_open(index_oid, AccessShareLock);
	metap	  = tp_get_metapage(index_rel);

	for (i = 0; i < metap->field_count; i++)
	{
		Datum values[8];
		bool  nulls[8] = {false};
		char *input_type_name;
		char *text_config_name;

		input_type_name	 = format_type_be(metap->fields[i].input_type);
		text_config_name = DatumGetCString(DirectFunctionCall1(
				regconfigout,
				ObjectIdGetDatum(tp_resolve_index_text_config(
						index_rel, metap, i, false))));

		values[0] = Int32GetDatum((int32)metap->version);
		values[1] = Int32GetDatum((int32)metap->field_count);
		values[2] = BoolGetDatum(
				(metap->capabilities & TP_METAPAGE_LEGACY_DENSE_STATS) != 0);
		values[3] = Int32GetDatum((int32)i);
		values[4] = CStringGetTextDatum(input_type_name);
		values[5] = CStringGetTextDatum(text_config_name);
		values[6] = Int64GetDatum((int64)metap->field_stats[i].populated_docs);
		values[7] = Int64GetDatum((int64)metap->field_stats[i].total_tokens);

		tuplestore_putvalues(
				rsinfo->setResult, rsinfo->setDesc, values, nulls);
	}

	pfree(metap);
	index_close(index_rel, AccessShareLock);

	return (Datum)0;
}

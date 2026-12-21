/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * docmap.c - Document ID mapping implementation
 */
#include "postgres.h"
#include "segment/docmap.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"
#include "utils/hsearch.h"
#include "utils/memutils.h"

/* Initial capacity for document arrays */
#define DOCMAP_INITIAL_CAPACITY 1024

Size
tp_docmap_matrix_size(uint16 field_count, uint32 num_docs)
{
	uint64 bytes;

	if (!tp_fieldnorm_matrix_bytes(field_count, num_docs, &bytes))
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("bm25 fieldnorm matrix exceeds addressable size")));

	return (Size)bytes;
}

/*
 * Return a zeroed field-major matrix of new_cap documents holding each
 * field's first old_cap norms from old, which is freed.  old may be NULL.
 */
uint8 *
tp_docmap_matrix_grow(
		uint8 *old, uint16 field_count, uint32 old_cap, uint32 new_cap)
{
	uint8 *grown = palloc_extended(
			tp_docmap_matrix_size(field_count, new_cap),
			MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);

	if (old != NULL)
	{
		for (uint16 field_id = 0; field_id < field_count; field_id++)
			memcpy(grown + tp_field_major_offset(field_id, 0, new_cap),
				   old + tp_field_major_offset(field_id, 0, old_cap),
				   old_cap);
		pfree(old);
	}
	return grown;
}

static void
tp_docmap_grow_docs(TpDocMapBuilder *builder)
{
	uint32 new_capacity = tp_grow_capacity(
			builder->capacity, DOCMAP_INITIAL_CAPACITY, "documents");

	builder->fieldnorms = tp_docmap_matrix_grow(
			builder->fieldnorms,
			builder->field_count,
			builder->capacity,
			new_capacity);
	builder->capacity = new_capacity;
}

/*
 * Hash function for ItemPointerData keys
 */
static uint32
ctid_hash(const void *key, Size keysize)
{
	const ItemPointerData *ctid	  = (const ItemPointerData *)key;
	uint32				   block  = ItemPointerGetBlockNumber(ctid);
	uint16				   offset = ItemPointerGetOffsetNumber(ctid);

	(void)keysize; /* unused */

	return block ^ ((uint32)offset << 16) ^ offset;
}

/*
 * Comparison function for ItemPointerData keys
 */
static int
ctid_match(const void *key1, const void *key2, Size keysize)
{
	(void)keysize; /* unused */
	return ItemPointerCompare((ItemPointer)key1, (ItemPointer)key2);
}

TpDocMapBuilder *
tp_docmap_create(uint16 field_count)
{
	TpDocMapBuilder *builder;
	HASHCTL			 hash_ctl;

	if (field_count == 0 || field_count > INDEX_MAX_KEYS)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 field count %u", field_count)));

	builder = palloc0(sizeof(TpDocMapBuilder));

	memset(&hash_ctl, 0, sizeof(hash_ctl));
	hash_ctl.keysize   = sizeof(ItemPointerData);
	hash_ctl.entrysize = sizeof(TpDocMapEntry);
	hash_ctl.hash	   = ctid_hash;
	hash_ctl.match	   = ctid_match;
	hash_ctl.hcxt	   = CurrentMemoryContext;

	builder->ctid_to_id = hash_create(
			"DocMap CTID->ID",
			DOCMAP_INITIAL_CAPACITY,
			&hash_ctl,
			HASH_ELEM | HASH_FUNCTION | HASH_COMPARE | HASH_CONTEXT);

	builder->field_count = field_count;
	builder->field_stats = palloc0(field_count * sizeof(TpSegmentFieldStats));
	return builder;
}

uint32
tp_docmap_add(TpDocMapBuilder *builder, ItemPointer ctid)
{
	TpDocMapEntry *entry;
	bool		   found;

	Assert(!builder->finalized);

	if (builder->num_docs >= UINT32_MAX - 1)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("too many documents in segment (max %u)",
						UINT32_MAX - 1)));

	entry = (TpDocMapEntry *)
			hash_search(builder->ctid_to_id, ctid, HASH_ENTER, &found);

	if (found)
		return entry->doc_id;

	if (builder->num_docs >= builder->capacity)
		tp_docmap_grow_docs(builder);

	entry->doc_id = builder->num_docs;
	builder->num_docs++;

	return entry->doc_id;
}

void
tp_docmap_set_fieldnorm(
		TpDocMapBuilder *builder,
		uint32			 doc_id,
		TpFieldId		 field_id,
		uint32			 doc_length)
{
	uint8 encoded = encode_fieldnorm(doc_length);
	Size  offset;

	Assert(!builder->finalized);
	if (field_id >= builder->field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 field ID %u", field_id)));
	if (doc_id >= builder->capacity)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("document ID %u exceeds docmap capacity %u",
						doc_id,
						builder->capacity)));

	offset = tp_field_major_offset(field_id, doc_id, builder->capacity);
	builder->fieldnorms[offset] = encoded;
	if (doc_length > 0)
		builder->field_stats[field_id].populated_docs++;
	builder->field_stats[field_id].total_tokens += doc_length;
	builder->total_tokens += doc_length;
}

uint32
tp_docmap_lookup(TpDocMapBuilder *builder, ItemPointer ctid)
{
	TpDocMapEntry *entry;

	entry = (TpDocMapEntry *)
			hash_search(builder->ctid_to_id, ctid, HASH_FIND, NULL);

	if (entry == NULL)
		return UINT32_MAX;

	return entry->doc_id;
}

static int
docmap_entry_cmp_by_ctid(const void *a, const void *b)
{
	const TpDocMapEntry *ea = (const TpDocMapEntry *)a;
	const TpDocMapEntry *eb = (const TpDocMapEntry *)b;

	return ItemPointerCompare((ItemPointer)&ea->ctid, (ItemPointer)&eb->ctid);
}

void
tp_docmap_finalize(TpDocMapBuilder *builder)
{
	HASH_SEQ_STATUS scan;
	TpDocMapEntry  *entry;
	TpDocMapEntry  *entries;
	uint8		   *final_fieldnorms = NULL;
	uint32			i;
	uint16			field_id;

	Assert(!builder->finalized);

	if (builder->num_docs == 0)
	{
		builder->finalized = true;
		return;
	}

	entries = palloc_extended(
			sizeof(TpDocMapEntry) * builder->num_docs, MCXT_ALLOC_HUGE);
	i = 0;

	hash_seq_init(&scan, builder->ctid_to_id);
	while ((entry = (TpDocMapEntry *)hash_seq_search(&scan)) != NULL)
		entries[i++] = *entry;

	Assert(i == builder->num_docs);

	qsort(entries,
		  builder->num_docs,
		  sizeof(TpDocMapEntry),
		  docmap_entry_cmp_by_ctid);

	builder->ctid_pages = palloc_extended(
			sizeof(BlockNumber) * builder->num_docs, MCXT_ALLOC_HUGE);
	builder->ctid_offsets = palloc_extended(
			sizeof(OffsetNumber) * builder->num_docs, MCXT_ALLOC_HUGE);
	final_fieldnorms = palloc_extended(
			tp_docmap_matrix_size(builder->field_count, builder->num_docs),
			MCXT_ALLOC_HUGE | MCXT_ALLOC_ZERO);

	for (i = 0; i < builder->num_docs; i++)
	{
		TpDocMapEntry *hash_entry;
		uint32		   old_doc_id = entries[i].doc_id;

		builder->ctid_pages[i]	 = ItemPointerGetBlockNumber(&entries[i].ctid);
		builder->ctid_offsets[i] = ItemPointerGetOffsetNumber(
				&entries[i].ctid);

		for (field_id = 0; field_id < builder->field_count; field_id++)
		{
			final_fieldnorms[tp_field_major_offset(
					field_id, i, builder->num_docs)] =
					builder->fieldnorms[tp_field_major_offset(
							field_id, old_doc_id, builder->capacity)];
		}

		hash_entry = (TpDocMapEntry *)hash_search(
				builder->ctid_to_id, &entries[i].ctid, HASH_FIND, NULL);
		Assert(hash_entry != NULL);
		hash_entry->doc_id = i;
	}

	pfree(entries);
	pfree(builder->fieldnorms);
	builder->fieldnorms = final_fieldnorms;
	builder->capacity	= builder->num_docs;
	builder->finalized	= true;
}

void
tp_docmap_destroy(TpDocMapBuilder *builder)
{
	if (builder == NULL)
		return;

	if (builder->ctid_to_id)
		hash_destroy(builder->ctid_to_id);
	if (builder->ctid_pages)
		pfree(builder->ctid_pages);
	if (builder->ctid_offsets)
		pfree(builder->ctid_offsets);
	if (builder->fieldnorms)
		pfree(builder->fieldnorms);
	if (builder->field_stats)
		pfree(builder->field_stats);

	pfree(builder);
}

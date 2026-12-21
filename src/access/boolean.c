/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * Boolean query execution over BM25 posting lists.
 */
#include <postgres.h>

#include <access/relscan.h>
#include <miscadmin.h>
#include <tsearch/ts_cache.h>
#include <tsearch/ts_utils.h>
#include <utils/fmgrprotos.h>
#include <utils/hsearch.h>
#include <utils/memutils.h>

#include "access/am.h"
#include "access/boolean.h"
#include "index/resolve.h"
#include "memtable/chain_source.h"
#include "memtable/chain_walker.h"
#include "memtable/page.h"
#include "scoring/bmw.h"
#include "segment/alive_bitset.h"
#include "segment/graph_snapshot.h"
#include "segment/io.h"
#include "types/vector.h"

#define TP_BOOLEAN_MAX_PREFIX_ITERATORS 256

typedef struct TpBooleanTerm
{
	char *lexeme;
	int	  length;
} TpBooleanTerm;

typedef struct TpBooleanEvalState
{
	TSQuery		   query;
	TpBooleanTerm *terms;
	int			   term_count;
	int			   exact_operand_count;
	bool		   requires_recheck;

	/*
	 * Index key ordinal every term of this query is resolved against.
	 * Boolean-only scans evaluate one whole-index query and use ordinal
	 * zero, which is exactly what single-field indexes store.
	 */
	TpFieldId field_id;
} TpBooleanEvalState;

typedef enum TpBooleanCandidateKind
{
	TP_BOOLEAN_CANDIDATE_ALL,
	TP_BOOLEAN_CANDIDATE_TERM,
	TP_BOOLEAN_CANDIDATE_UNION,
	TP_BOOLEAN_CANDIDATE_PREFIX,
	TP_BOOLEAN_CANDIDATE_PREFIX_BITMAP,
} TpBooleanCandidateKind;

typedef struct TpBooleanPrefixHeapNode
{
	uint32 iterator_index;
	uint32 doc_id;
} TpBooleanPrefixHeapNode;

typedef struct TpBooleanCandidateStream
{
	TpBooleanCandidateKind kind;
	uint64				   estimate;
	bool exact; /* Satisfies the complete predicate, not a seed. */

	union
	{
		struct
		{
			uint32 next_doc_id;
			uint32 num_docs;
		} all;

		struct
		{
			TpSegmentPostingIterator iterator;
			bool					 initialized;
		} term;

		struct
		{
			struct TpBooleanCandidateStream *left;
			struct TpBooleanCandidateStream *right;
			uint32							 left_doc_id;
			uint32							 right_doc_id;
			bool							 left_loaded;
			bool							 right_loaded;
			bool							 left_valid;
			bool							 right_valid;
		} union_stream;

		struct
		{
			TpSegmentPostingIterator *iterators;
			TpBooleanPrefixHeapNode	 *heap;
			uint32					  iterator_count;
			uint32					  heap_size;
			bool					  initialized;
		} prefix;

		struct
		{
			uint8 *bits;
			uint32 next_doc_id;
			uint32 num_docs;
		} prefix_bitmap;
	} state;
} TpBooleanCandidateStream;

typedef struct TpBooleanTermCursor
{
	TpSegmentPostingIterator iterator;
	TpSegmentPosting		*posting;
	bool					 initialized;
	bool					 positioned;
} TpBooleanTermCursor;

typedef struct TpBooleanSegmentEval
{
	TpBooleanEvalState	*query;
	TpBooleanTermCursor *cursors;
	uint32				 doc_id;
} TpBooleanSegmentEval;

static List *tp_boolean_incomplete_warning_seen = NIL;

static void
tp_boolean_warn_if_incomplete(
		Relation index, TpIndexMetaPage metap, TSQuery query)
{
	Oid index_oid = RelationGetRelid(index);

	if ((metap->capabilities & TP_METAPAGE_ALL_DOCUMENTS_INDEXED) != 0 ||
		query->size == 0 || tsquery_requires_match(GETQUERY(query)) ||
		list_member_oid(tp_boolean_incomplete_warning_seen, index_oid))
		return;

	{
		MemoryContext old = MemoryContextSwitchTo(TopMemoryContext);

		tp_boolean_incomplete_warning_seen =
				lappend_oid(tp_boolean_incomplete_warning_seen, index_oid);
		MemoryContextSwitchTo(old);
	}

	ereport(WARNING,
			(errmsg("BM25 index \"%s\" may omit empty or stopword-only "
					"documents from this query",
					RelationGetRelationName(index)),
			 errhint("Run \"REINDEX INDEX %s;\" for complete results.",
					 RelationGetRelationName(index))));
}

/*
 * Each index key carries its own analyzer, so the document lexemes a
 * Boolean scan must match were produced by the *bound key's*
 * text_config, not by the index-level default.  Compare against the
 * persisted per-field descriptor; tp_get_metapage() normalizes legacy
 * single-field metapages into field zero, so this stays exact for
 * pre-v10 indexes too.
 */
static void
tp_boolean_check_config(
		Relation index, TpIndexMetaPage metap, TpFieldId field_id)
{
	Oid current_config = getTSCurrentConfig(true);
	Oid field_config;

	if (field_id >= metap->field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 field ordinal %u is out of range for an index "
						"with %u fields",
						field_id,
						metap->field_count)));

	field_config = tp_resolve_index_text_config(index, metap, field_id, false);

	if (field_config != current_config)
	{
		char *current_config_name = DatumGetCString(DirectFunctionCall1(
				regconfigout, ObjectIdGetDatum(current_config)));
		char *index_config_name	  = DatumGetCString(DirectFunctionCall1(
				  regconfigout, ObjectIdGetDatum(field_config)));

		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("BM25 index \"%s\" cannot evaluate text search "
						"configuration \"%s\"",
						RelationGetRelationName(index),
						current_config_name),
				 errdetail(
						 "The index uses text search configuration \"%s\".",
						 index_config_name),
				 errhint("Set default_text_search_config to match the index "
						 "or use a different index.")));
	}
}

static TpBooleanTerm *
tp_boolean_find_term(TpBooleanEvalState *state, const char *lexeme, int length)
{
	for (int i = 0; i < state->term_count; i++)
	{
		TpBooleanTerm *term = &state->terms[i];

		if (term->length == length &&
			memcmp(term->lexeme, lexeme, length) == 0)
			return term;
	}

	return NULL;
}

static TpBooleanEvalState
tp_boolean_extract_terms(TSQuery query)
{
	TpBooleanEvalState state;
	QueryItem		  *items	= GETQUERY(query);
	char			  *operands = GETOPERAND(query);

	memset(&state, 0, sizeof(state));
	state.query = query;
	/* Reject oversized lists before allocation and the O(N^2) dedup scan. */
	state.exact_operand_count = tp_boolean_query_exact_operand_count(query);
	if (state.exact_operand_count > TP_BOOLEAN_MAX_EXACT_OPERANDS)
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("BM25 Boolean queries support at most %d exact term "
						"operands",
						TP_BOOLEAN_MAX_EXACT_OPERANDS),
				 errdetail(
						 "Query contains %d exact term operands.",
						 state.exact_operand_count)));

	state.terms = palloc0(Max(query->size, 1) * sizeof(TpBooleanTerm));

	for (int i = 0; i < query->size; i++)
	{
		QueryItem *item = &items[i];

		if (item->type == QI_OPR)
		{
			if (item->qoperator.oper == OP_PHRASE)
				state.requires_recheck = true;
			continue;
		}

		if (item->type == QI_VAL)
		{
			QueryOperand  *operand = &item->qoperand;
			const char	  *lexeme  = operands + operand->distance;
			TpBooleanTerm *term;

			/*
			 * Segment postings do not retain lexeme weights, and prefix
			 * operands may expand to many terms. Treat these operands as
			 * unknown and let the heap recheck evaluate their exact
			 * semantics.
			 */
			if (operand->prefix || operand->weight != 0)
			{
				state.requires_recheck = true;
				continue;
			}

			if (tp_boolean_find_term(&state, lexeme, operand->length) != NULL)
				continue;

			term		 = &state.terms[state.term_count++];
			term->length = operand->length;
			term->lexeme = pnstrdup(lexeme, operand->length);
		}
	}

	return state;
}

int
tp_boolean_query_exact_operand_count(TSQuery query)
{
	QueryItem *items = GETQUERY(query);
	int		   count = 0;

	for (int i = 0; i < query->size; i++)
	{
		if (items[i].type == QI_VAL && !items[i].qoperand.prefix &&
			items[i].qoperand.weight == 0)
			count++;
	}

	return count;
}

typedef struct TpBooleanResultWriter
{
	TpBooleanEvalState *query;
	BufFile			   *file;
	int					count;
} TpBooleanResultWriter;

typedef struct TpBooleanMemtableEval
{
	TpBooleanEvalState *query;
	bool			   *term_present;
} TpBooleanMemtableEval;

static void
tp_boolean_write_result(TpBooleanResultWriter *writer, ItemPointer candidate)
{
	BufFileWrite(writer->file, candidate, sizeof(ItemPointerData));
	writer->count++;
}

static TSTernaryValue
tp_boolean_memtable_has_term(
		void *arg, QueryOperand *operand, ExecPhraseData *data)
{
	TpBooleanMemtableEval *eval = arg;
	const char	  *lexeme = GETOPERAND(eval->query->query) + operand->distance;
	TpBooleanTerm *term =
			tp_boolean_find_term(eval->query, lexeme, operand->length);

	if (operand->prefix || operand->weight != 0)
		return TS_MAYBE;

	Assert(term != NULL);
	if (!eval->term_present[term - eval->query->terms])
		return TS_NO;
	return data == NULL ? TS_YES : TS_MAYBE;
}

static void
tp_boolean_write_memtable_snapshot(
		Relation					   index,
		const TpMemtableChainSnapshot *snapshot,
		TpBooleanResultWriter		  *writer)
{
	TpBooleanEvalState	 *state = writer->query;
	TpBooleanMemtableEval eval	= {
			 .query = state,
	 };
	TpChainWalker	   *walker;
	TpChainWalkerRecord rec;
	MemoryContext		record_cxt;
	uint16				field_count;

	if (!BlockNumberIsValid(snapshot->head_blkno))
		return;

	field_count = tp_index_field_count(index);
	if (state->field_id >= field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 field ordinal %u is out of range for an index "
						"with %u fields",
						state->field_id,
						field_count)));

	eval.term_present = palloc0(Max(state->term_count, 1) * sizeof(bool));
	walker			  = tp_chain_walker_open_bounded(
			   index, snapshot, CurrentMemoryContext, true);

	/*
	 * One record's decoded field views (and any alignment copies the
	 * decoder makes) live only as long as that record is evaluated.
	 */
	record_cxt = AllocSetContextCreate(
			CurrentMemoryContext,
			"Tapir Boolean Memtable Record",
			ALLOCSET_SMALL_SIZES);

	while (tp_chain_walker_next(walker, &rec))
	{
		TpMemtableDocument		   document;
		const TpMemtableFieldView *field;
		MemoryContext			   old_context;

		CHECK_FOR_INTERRUPTS();
		memset(eval.term_present, 0, state->term_count * sizeof(bool));

		/*
		 * A memtable record is not a bare bm25vector: a multi-field
		 * record carries a fields header plus one vector per key.
		 * Decode through the shared decoder and evaluate only the key
		 * ordinal this scan is bound to.
		 */
		old_context = MemoryContextSwitchTo(record_cxt);
		tp_memtable_decode_document(&rec, field_count, record_cxt, &document);
		MemoryContextSwitchTo(old_context);

		field = &document.fields[state->field_id];

		/*
		 * A NULL, empty or stopword-only field stores no vector at
		 * all, so there is nothing to dereference and no term is
		 * present.  Negation still matches such a document.
		 */
		if (field->vector_len > 0)
		{
			TpVector	  *vec = (TpVector *)field->vector_bytes;
			TpVectorEntry *entry;

#ifdef USE_ASSERT_CHECKING
			tpvector_validate_v2_buffer(
					field->vector_bytes, field->vector_len);
#endif

			entry = get_tpvector_first_entry(vec);
			for (int i = 0; i < vec->entry_count; i++)
			{
				TpVectorEntryView view;
				TpBooleanTerm	 *term;

				entry = tpvector_entry_decode_advance(entry, &view);
				term  = tp_boolean_find_term(
						 state, view.lexeme, (int)view.lexeme_len);
				if (term != NULL)
					eval.term_present[term - state->terms] = true;
			}
		}

		if (TS_execute_ternary(
					GETQUERY(state->query),
					&eval,
					TS_EXEC_PHRASE_NO_POS,
					tp_boolean_memtable_has_term) != TS_NO)
			tp_boolean_write_result(writer, &rec.ctid);

		MemoryContextReset(record_cxt);
		if (rec.owns_vector)
			pfree((void *)rec.vector_bytes);
	}

	tp_chain_walker_close(walker);
	MemoryContextDelete(record_cxt);
	pfree(eval.term_present);
}

static TpBooleanCandidateStream *
tp_boolean_create_all_stream(TpSegmentReader *reader)
{
	TpBooleanCandidateStream *stream = palloc0(sizeof(*stream));

	stream->kind			   = TP_BOOLEAN_CANDIDATE_ALL;
	stream->estimate		   = reader->header->num_docs;
	stream->state.all.num_docs = reader->header->num_docs;
	return stream;
}

static void tp_boolean_free_candidate_stream(TpBooleanCandidateStream *stream);

static TpBooleanCandidateStream *
tp_boolean_create_union_stream(
		TpSegmentReader			 *reader,
		TpBooleanCandidateStream *left,
		TpBooleanCandidateStream *right)
{
	TpBooleanCandidateStream *stream = palloc0(sizeof(*stream));

	stream->kind  = TP_BOOLEAN_CANDIDATE_UNION;
	stream->exact = left->exact && right->exact;
	stream->estimate =
			Min((uint64)reader->header->num_docs,
				left->estimate + right->estimate);
	stream->state.union_stream.left	 = left;
	stream->state.union_stream.right = right;
	return stream;
}

static bool
tp_boolean_prefix_heap_less(
		const TpBooleanPrefixHeapNode *left,
		const TpBooleanPrefixHeapNode *right)
{
	return left->doc_id < right->doc_id ||
		   (left->doc_id == right->doc_id &&
			left->iterator_index < right->iterator_index);
}

static void
tp_boolean_prefix_heap_sift_down(
		TpBooleanPrefixHeapNode *heap, uint32 heap_size, uint32 parent)
{
	TpBooleanPrefixHeapNode node = heap[parent];

	while (parent < heap_size / 2)
	{
		uint32 child = parent * 2 + 1;

		if (child + 1 < heap_size &&
			tp_boolean_prefix_heap_less(&heap[child + 1], &heap[child]))
			child++;
		if (!tp_boolean_prefix_heap_less(&heap[child], &node))
			break;
		heap[parent] = heap[child];
		parent		 = child;
	}

	heap[parent] = node;
}

static void
tp_boolean_prefix_stream_init(TpBooleanCandidateStream *stream)
{
	for (uint32 i = 0; i < stream->state.prefix.iterator_count; i++)
	{
		TpSegmentPosting *posting;

		if (tp_segment_posting_iterator_next(
					&stream->state.prefix.iterators[i], &posting))
			stream->state.prefix.heap[stream->state.prefix.heap_size++] =
					(TpBooleanPrefixHeapNode){
							.iterator_index = i,
							.doc_id			= posting->doc_id,
					};
	}

	for (uint32 i = stream->state.prefix.heap_size / 2; i > 0; i--)
		tp_boolean_prefix_heap_sift_down(
				stream->state.prefix.heap,
				stream->state.prefix.heap_size,
				i - 1);

	stream->state.prefix.initialized = true;
}

static void
tp_boolean_prefix_stream_advance_root(TpBooleanCandidateStream *stream)
{
	TpBooleanPrefixHeapNode *heap = stream->state.prefix.heap;
	TpSegmentPosting		*posting;
	uint32					 iterator_index = heap[0].iterator_index;

	if (tp_segment_posting_iterator_next(
				&stream->state.prefix.iterators[iterator_index], &posting))
		heap[0].doc_id = posting->doc_id;
	else
		heap[0] = heap[--stream->state.prefix.heap_size];

	if (stream->state.prefix.heap_size > 0)
		tp_boolean_prefix_heap_sift_down(
				heap, stream->state.prefix.heap_size, 0);
}

static TpBooleanCandidateStream *
tp_boolean_create_prefix_stream(
		TpSegmentReader *reader,
		TpFieldId		 field_id,
		const char		*prefix,
		int				 prefix_length)
{
	TpSegmentPrefixCandidates candidates;
	TpBooleanCandidateStream *stream = palloc0(sizeof(*stream));

	tp_segment_prefix_candidates_init(
			reader,
			field_id,
			prefix,
			prefix_length,
			TP_BOOLEAN_MAX_PREFIX_ITERATORS,
			&candidates);
	stream->estimate = candidates.estimate;

	if (candidates.doc_bitmap != NULL)
	{
		stream->kind					 = TP_BOOLEAN_CANDIDATE_PREFIX_BITMAP;
		stream->state.prefix_bitmap.bits = candidates.doc_bitmap;
		stream->state.prefix_bitmap.num_docs = reader->header->num_docs;
		return stream;
	}

	if (candidates.iterator_count == 0)
	{
		stream->kind = TP_BOOLEAN_CANDIDATE_TERM;
		return stream;
	}

	stream->kind						= TP_BOOLEAN_CANDIDATE_PREFIX;
	stream->estimate					= candidates.estimate;
	stream->state.prefix.iterators		= candidates.iterators;
	stream->state.prefix.iterator_count = candidates.iterator_count;
	stream->state.prefix.heap =
			palloc_array(TpBooleanPrefixHeapNode, candidates.iterator_count);
	return stream;
}

static TpBooleanCandidateStream *
tp_boolean_create_candidate_stream(
		TpBooleanEvalState *state, TpSegmentReader *reader, QueryItem *item)
{
	TpBooleanCandidateStream *stream;

	if (item->type == QI_VAL)
	{
		QueryOperand *operand = &item->qoperand;
		const char	 *lexeme  = GETOPERAND(state->query) + operand->distance;

		if (operand->prefix)
			return tp_boolean_create_prefix_stream(
					reader, state->field_id, lexeme, operand->length);

		if (operand->weight != 0)
			return tp_boolean_create_all_stream(reader);

		stream		  = palloc0(sizeof(*stream));
		stream->kind  = TP_BOOLEAN_CANDIDATE_TERM;
		stream->exact = true;
		stream->state.term
				.initialized = tp_segment_posting_iterator_init_field(
				&stream->state.term.iterator, reader, state->field_id, lexeme);
		stream->state.term.iterator.force_copy = true;
		stream->estimate =
				stream->state.term.initialized
						? stream->state.term.iterator.dict_entry.doc_freq
						: 0;
		return stream;
	}

	if (item->type != QI_OPR)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("invalid item in BM25 Boolean query")));

	if (item->qoperator.oper == OP_NOT)
		return tp_boolean_create_all_stream(reader);

	{
		TpBooleanCandidateStream *right =
				tp_boolean_create_candidate_stream(state, reader, item + 1);
		TpBooleanCandidateStream *left = tp_boolean_create_candidate_stream(
				state, reader, item + item->qoperator.left);

		if (item->qoperator.oper == OP_AND ||
			item->qoperator.oper == OP_PHRASE)
		{
			if (left->estimate <= right->estimate)
			{
				tp_boolean_free_candidate_stream(right);
				left->exact = false;
				return left;
			}

			tp_boolean_free_candidate_stream(left);
			right->exact = false;
			return right;
		}

		if (item->qoperator.oper != OP_OR)
			ereport(ERROR,
					(errcode(ERRCODE_DATA_CORRUPTED),
					 errmsg("invalid operator in BM25 Boolean query")));

		return tp_boolean_create_union_stream(reader, left, right);
	}
}

static bool
tp_boolean_candidate_stream_next(
		TpBooleanCandidateStream *stream, uint32 *doc_id)
{
	switch (stream->kind)
	{
	case TP_BOOLEAN_CANDIDATE_ALL:
		if (stream->state.all.next_doc_id >= stream->state.all.num_docs)
			return false;
		*doc_id = stream->state.all.next_doc_id++;
		return true;

	case TP_BOOLEAN_CANDIDATE_TERM:
	{
		TpSegmentPosting *posting;

		if (!stream->state.term.initialized ||
			!tp_segment_posting_iterator_next(
					&stream->state.term.iterator, &posting))
			return false;
		*doc_id = posting->doc_id;
		return true;
	}

	case TP_BOOLEAN_CANDIDATE_UNION:
	{
		TpBooleanCandidateStream *left	= stream->state.union_stream.left;
		TpBooleanCandidateStream *right = stream->state.union_stream.right;

		if (!stream->state.union_stream.left_loaded)
		{
			stream->state.union_stream.left_valid =
					tp_boolean_candidate_stream_next(
							left, &stream->state.union_stream.left_doc_id);
			stream->state.union_stream.left_loaded = true;
		}
		if (!stream->state.union_stream.right_loaded)
		{
			stream->state.union_stream.right_valid =
					tp_boolean_candidate_stream_next(
							right, &stream->state.union_stream.right_doc_id);
			stream->state.union_stream.right_loaded = true;
		}

		if (!stream->state.union_stream.left_valid &&
			!stream->state.union_stream.right_valid)
			return false;

		if (!stream->state.union_stream.right_valid ||
			(stream->state.union_stream.left_valid &&
			 stream->state.union_stream.left_doc_id <=
					 stream->state.union_stream.right_doc_id))
			*doc_id = stream->state.union_stream.left_doc_id;
		else
			*doc_id = stream->state.union_stream.right_doc_id;

		if (stream->state.union_stream.left_valid &&
			stream->state.union_stream.left_doc_id == *doc_id)
			stream->state.union_stream.left_loaded = false;
		if (stream->state.union_stream.right_valid &&
			stream->state.union_stream.right_doc_id == *doc_id)
			stream->state.union_stream.right_loaded = false;
		return true;
	}

	case TP_BOOLEAN_CANDIDATE_PREFIX:
		if (!stream->state.prefix.initialized)
			tp_boolean_prefix_stream_init(stream);
		if (stream->state.prefix.heap_size == 0)
			return false;

		*doc_id = stream->state.prefix.heap[0].doc_id;
		do
		{
			tp_boolean_prefix_stream_advance_root(stream);
		} while (stream->state.prefix.heap_size > 0 &&
				 stream->state.prefix.heap[0].doc_id == *doc_id);
		return true;

	case TP_BOOLEAN_CANDIDATE_PREFIX_BITMAP:
		while (stream->state.prefix_bitmap.next_doc_id <
			   stream->state.prefix_bitmap.num_docs)
		{
			uint32 candidate = stream->state.prefix_bitmap.next_doc_id;
			uint8  byte = stream->state.prefix_bitmap.bits[candidate >> 3];

			if ((candidate & 7) == 0 && byte == 0)
			{
				stream->state.prefix_bitmap.next_doc_id += 8;
				continue;
			}

			stream->state.prefix_bitmap.next_doc_id++;
			if (byte & (1 << (candidate & 7)))
			{
				*doc_id = candidate;
				return true;
			}
		}
		return false;
	}

	pg_unreachable();
}

static void
tp_boolean_free_candidate_stream(TpBooleanCandidateStream *stream)
{
	if (stream == NULL)
		return;

	if (stream->kind == TP_BOOLEAN_CANDIDATE_TERM &&
		stream->state.term.initialized)
		tp_segment_posting_iterator_free(&stream->state.term.iterator);
	else if (stream->kind == TP_BOOLEAN_CANDIDATE_UNION)
	{
		tp_boolean_free_candidate_stream(stream->state.union_stream.left);
		tp_boolean_free_candidate_stream(stream->state.union_stream.right);
	}
	else if (stream->kind == TP_BOOLEAN_CANDIDATE_PREFIX)
	{
		for (uint32 i = 0; i < stream->state.prefix.iterator_count; i++)
			tp_segment_posting_iterator_free(
					&stream->state.prefix.iterators[i]);
		pfree(stream->state.prefix.iterators);
		pfree(stream->state.prefix.heap);
	}
	else if (stream->kind == TP_BOOLEAN_CANDIDATE_PREFIX_BITMAP)
		pfree(stream->state.prefix_bitmap.bits);

	pfree(stream);
}

static TSTernaryValue
tp_boolean_segment_has_term(
		void *arg, QueryOperand *operand, ExecPhraseData *data)
{
	TpBooleanSegmentEval *eval = arg;
	const char	  *lexeme = GETOPERAND(eval->query->query) + operand->distance;
	TpBooleanTerm *term =
			tp_boolean_find_term(eval->query, lexeme, operand->length);
	TpBooleanTermCursor *cursor;

	if (operand->prefix || operand->weight != 0)
		return TS_MAYBE;

	Assert(term != NULL);
	cursor = &eval->cursors[term - eval->query->terms];
	if (!cursor->initialized)
		return TS_NO;

	if (!cursor->positioned)
	{
		cursor->positioned = tp_segment_posting_iterator_seek(
				&cursor->iterator, eval->doc_id, &cursor->posting);
		if (!cursor->positioned)
			return TS_NO;
	}
	else if (cursor->posting->doc_id < eval->doc_id)
	{
		if (eval->doc_id > cursor->iterator.skip_entry.last_doc_id)
			cursor->positioned = tp_segment_posting_iterator_seek(
					&cursor->iterator, eval->doc_id, &cursor->posting);
		else
		{
			do
			{
				cursor->positioned = tp_segment_posting_iterator_next(
						&cursor->iterator, &cursor->posting);
			} while (cursor->positioned &&
					 cursor->posting->doc_id < eval->doc_id);
		}

		if (!cursor->positioned)
			return TS_NO;
	}

	if (cursor->posting->doc_id != eval->doc_id)
		return TS_NO;

	return data == NULL ? TS_YES : TS_MAYBE;
}

static bool
tp_boolean_segment_candidate_matches(
		TpBooleanEvalState *state, TpBooleanTermCursor *cursors, uint32 doc_id)
{
	TpBooleanSegmentEval eval = {
			.query	 = state,
			.cursors = cursors,
			.doc_id	 = doc_id,
	};

	return TS_execute_ternary(
				   GETQUERY(state->query),
				   &eval,
				   TS_EXEC_PHRASE_NO_POS,
				   tp_boolean_segment_has_term) != TS_NO;
}

typedef struct TpBooleanRankedFilter
{
	TpBooleanEvalState		  query;
	MemoryContext			  context;
	TpBooleanTermCursor		 *cursors;
	TpDataSource			 *source;
	TpPostingData			**postings;
	bool					 *term_present;
	TpBooleanCandidateStream *candidates;
	uint32					  candidate_doc_id;
	bool					  candidate_loaded;
} TpBooleanRankedFilter;

static int
tp_boolean_compare_ctids(const void *left, const void *right)
{
	return ItemPointerCompare((ItemPointer)left, (ItemPointer)right);
}

static bool
tp_boolean_ranked_memtable_matches(
		void *arg, TpDataSource *source, ItemPointer ctid)
{
	TpBooleanRankedFilter *filter = arg;
	TpBooleanEvalState	  *query  = &filter->query;
	TpBooleanMemtableEval  eval;

	if (filter->postings == NULL)
	{
		MemoryContext old = MemoryContextSwitchTo(filter->context);

		filter->source	 = source;
		filter->postings = palloc0(
				Max(query->term_count, 1) * sizeof(TpPostingData *));
		filter->term_present = palloc0(
				Max(query->term_count, 1) * sizeof(bool));
		for (int i = 0; i < query->term_count; i++)
		{
			TpPostingData *postings = tp_source_get_postings(
					source, query->field_id, query->terms[i].lexeme);

			/* These private copies are used only for CTID membership. */
			if (postings != NULL)
				qsort(postings->ctids,
					  postings->count,
					  sizeof(ItemPointerData),
					  tp_boolean_compare_ctids);
			filter->postings[i] = postings;
		}
		MemoryContextSwitchTo(old);
	}

	for (int i = 0; i < query->term_count; i++)
	{
		TpPostingData *postings = filter->postings[i];

		filter->term_present[i] = postings != NULL &&
								  bsearch(ctid,
										  postings->ctids,
										  postings->count,
										  sizeof(ItemPointerData),
										  tp_boolean_compare_ctids) != NULL;
	}
	eval.query		  = query;
	eval.term_present = filter->term_present;
	return TS_execute_ternary(
				   GETQUERY(query->query),
				   &eval,
				   TS_EXEC_PHRASE_NO_POS,
				   tp_boolean_memtable_has_term) != TS_NO;
}

static bool
tp_boolean_ranked_segment_matches(
		void *arg, TpSegmentReader *reader, uint32 doc_id)
{
	TpBooleanRankedFilter *filter = arg;
	TpBooleanEvalState	  *query  = &filter->query;

	if (filter->cursors == NULL)
	{
		MemoryContext old = MemoryContextSwitchTo(filter->context);

		filter->cursors = palloc0(
				Max(query->term_count, 1) * sizeof(TpBooleanTermCursor));
		for (int i = 0; i < query->term_count; i++)
		{
			TpBooleanTermCursor *cursor = &filter->cursors[i];

			cursor->initialized = tp_segment_posting_iterator_init(
					&cursor->iterator, reader, query->terms[i].lexeme);
			/* BMW already retains ranking iterators; do not retain locks. */
			cursor->iterator.force_copy = true;
		}
		MemoryContextSwitchTo(old);
	}
	return tp_boolean_segment_candidate_matches(
			query, filter->cursors, doc_id);
}

static bool
tp_boolean_ranked_segment_next(
		void *arg, TpSegmentReader *reader, uint32 minimum, uint32 *doc_id)
{
	TpBooleanRankedFilter *filter = arg;

	if (filter->candidates == NULL)
	{
		MemoryContext old		= MemoryContextSwitchTo(filter->context);
		uint32		  threshold = reader->header->num_docs / 100 +
						   (reader->header->num_docs % 100 != 0);

		filter->candidates = tp_boolean_create_candidate_stream(
				&filter->query, reader, GETQUERY(filter->query.query));
		MemoryContextSwitchTo(old);

		/* Dense filters retain BMW's score-based pruning. */
		if (filter->candidates->estimate > threshold)
		{
			tp_boolean_free_candidate_stream(filter->candidates);
			filter->candidates = NULL;
			return false;
		}
	}

	for (;;)
	{
		CHECK_FOR_INTERRUPTS();
		if (!filter->candidate_loaded || filter->candidate_doc_id < minimum)
		{
			filter->candidate_loaded = tp_boolean_candidate_stream_next(
					filter->candidates, &filter->candidate_doc_id);
			if (!filter->candidate_loaded)
			{
				*doc_id = UINT32_MAX;
				return true;
			}
			if (filter->candidate_doc_id < minimum)
				continue;
		}
		if (filter->candidates->exact ||
			tp_boolean_ranked_segment_matches(
					filter, reader, filter->candidate_doc_id))
		{
			*doc_id = filter->candidate_doc_id;
			return true;
		}
		filter->candidate_loaded = false;
	}
}

static void
tp_boolean_ranked_filter_reset(void *arg)
{
	TpBooleanRankedFilter *filter = arg;

	tp_boolean_free_candidate_stream(filter->candidates);
	filter->candidates		 = NULL;
	filter->candidate_loaded = false;
	if (filter->cursors != NULL)
	{
		for (int i = 0; i < filter->query.term_count; i++)
		{
			if (filter->cursors[i].initialized)
				tp_segment_posting_iterator_free(&filter->cursors[i].iterator);
		}
		pfree(filter->cursors);
		filter->cursors = NULL;
	}
	if (filter->postings != NULL)
	{
		for (int i = 0; i < filter->query.term_count; i++)
		{
			if (filter->postings[i] != NULL)
				tp_source_free_postings(filter->source, filter->postings[i]);
		}
		pfree(filter->postings);
		pfree(filter->term_present);
		filter->postings	 = NULL;
		filter->term_present = NULL;
		filter->source		 = NULL;
	}
}

typedef struct TpBooleanTermRequirement
{
	TpBooleanEvalState *query;
	TpBooleanTerm	   *term;
} TpBooleanTermRequirement;

static TSTernaryValue
tp_boolean_without_term(void *arg, QueryOperand *operand, ExecPhraseData *data)
{
	TpBooleanTermRequirement *requirement = arg;
	const char				 *lexeme = GETOPERAND(requirement->query->query) +
						 operand->distance;

	if (!operand->prefix && operand->length == requirement->term->length &&
		memcmp(lexeme, requirement->term->lexeme, operand->length) == 0)
		return TS_NO;
	return TS_MAYBE;
}

TpBMWFilter *
tp_ranked_boolean_filter_create(TSQuery query, bool *recheck)
{
	TpBMWFilter			  *predicate;
	TpBooleanRankedFilter *filter;
	const char			 **terms;
	bool				  *required;
	QueryItem			  *items = GETQUERY(query);

	/* Generic plans cannot validate runtime predicates during costing. */
	if (tp_boolean_query_exact_operand_count(query) >
		TP_BOOLEAN_MAX_EXACT_OPERANDS)
	{
		*recheck = true;
		return NULL;
	}

	predicate		= palloc0(sizeof(*predicate));
	filter			= palloc0(sizeof(*filter));
	filter->query	= tp_boolean_extract_terms(query);
	filter->context = CurrentMemoryContext;
	*recheck		= filter->query.requires_recheck;
	terms	 = palloc(Max(filter->query.term_count, 1) * sizeof(char *));
	required = palloc(Max(filter->query.term_count, 1) * sizeof(bool));
	for (int i = 0; i < filter->query.term_count; i++)
	{
		TpBooleanTermRequirement requirement = {
				.query = &filter->query,
				.term  = &filter->query.terms[i],
		};

		terms[i] = filter->query.terms[i].lexeme;
		/* A false predicate under absence proves the term is required. */
		required[i] = TS_execute_ternary(
							  GETQUERY(query),
							  &requirement,
							  TS_EXEC_PHRASE_NO_POS,
							  tp_boolean_without_term) == TS_NO;
	}
	predicate->terms			= terms;
	predicate->required			= required;
	predicate->term_count		= filter->query.term_count;
	predicate->state			= filter;
	predicate->memtable_matches = tp_boolean_ranked_memtable_matches;
	predicate->segment_matches	= tp_boolean_ranked_segment_matches;
	predicate->segment_next		= tp_boolean_ranked_segment_next;
	/* Prefix streams may enumerate all postings before density is known. */
	for (int i = 0; i < query->size; i++)
	{
		if (items[i].type == QI_VAL && items[i].qoperand.prefix)
		{
			predicate->segment_next = NULL;
			break;
		}
	}
	predicate->reset = tp_boolean_ranked_filter_reset;
	return predicate;
}

static void
tp_boolean_write_segment(
		TpSegmentReader *reader, TpBooleanResultWriter *writer)
{
	TpBooleanCandidateStream *stream = tp_boolean_create_candidate_stream(
			writer->query, reader, GETQUERY(writer->query->query));
	TpBooleanTermCursor *cursors = palloc0(
			writer->query->term_count * sizeof(*cursors));
	uint32 cache_threshold = reader->header->num_docs / 100 +
							 (reader->header->num_docs % 100 != 0);
	uint32 doc_id;

	if (stream->estimate >= cache_threshold)
		tp_segment_enable_ctid_lookup_cache(reader);

	for (int i = 0; !stream->exact && i < writer->query->term_count; i++)
	{
		cursors[i].initialized = tp_segment_posting_iterator_init_field(
				&cursors[i].iterator,
				reader,
				writer->query->field_id,
				writer->query->terms[i].lexeme);
		cursors[i].iterator.force_copy = true;
	}

	while (tp_boolean_candidate_stream_next(stream, &doc_id))
	{
		ItemPointerData ctid;

		CHECK_FOR_INTERRUPTS();

		if (!tp_segment_is_alive(reader, doc_id))
			continue;
		if (!stream->exact && !tp_boolean_segment_candidate_matches(
									  writer->query, cursors, doc_id))
			continue;

		tp_segment_lookup_ctid(reader, doc_id, &ctid);
		if (ItemPointerIsValid(&ctid))
			tp_boolean_write_result(writer, &ctid);
	}

	for (int i = 0; i < writer->query->term_count; i++)
	{
		if (cursors[i].initialized)
			tp_segment_posting_iterator_free(&cursors[i].iterator);
	}
	pfree(cursors);
	tp_boolean_free_candidate_stream(stream);
}

void
tp_boolean_rescan(
		IndexScanDesc scan, ScanKey keys, int nkeys, TpIndexMetaPage metap)
{
	TpScanOpaque  so = (TpScanOpaque)scan->opaque;
	MemoryContext old_context;

	if (nkeys != 1 || keys == NULL ||
		keys[0].sk_strategy != TSearchStrategyNumber)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("BM25 Boolean scans require exactly one @@ "
						"condition")));

	so->boolean_query	 = NULL;
	so->is_boolean_scan	 = scan->numberOfOrderBys == 0;
	so->boolean_recheck	 = false;
	so->boolean_field_id = 0;

	if (keys[0].sk_flags & SK_ISNULL)
		return;

	/*
	 * A multicolumn index answers `key @@ tsquery` from the postings of
	 * that key alone.  sk_attno is the 1-based index key ordinal, which
	 * is exactly the durable zero-based field identity plus one.
	 */
	if (keys[0].sk_attno < 1 ||
		keys[0].sk_attno > (AttrNumber)metap->field_count)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("bm25 field attno %d is out of range 1..%u",
						keys[0].sk_attno,
						metap->field_count)));
	so->boolean_field_id = (TpFieldId)(keys[0].sk_attno - 1);

	tp_boolean_check_config(scan->indexRelation, metap, so->boolean_field_id);

	old_context		  = MemoryContextSwitchTo(so->scan_context);
	so->boolean_query = DatumGetTSQueryCopy(keys[0].sk_argument);
	MemoryContextSwitchTo(old_context);

	tp_boolean_warn_if_incomplete(
			scan->indexRelation, metap, so->boolean_query);
}

bool
tp_boolean_execute(IndexScanDesc scan, TpLocalIndexState *index_state)
{
	TpScanOpaque			so = (TpScanOpaque)scan->opaque;
	MemoryContext			old_context;
	TpBooleanEvalState		state;
	TpIndexMetaPage			metap;
	TpSegmentGraphSnapshot *snapshot;
	TpBooleanResultWriter	writer;

	if (so->boolean_query == NULL || so->boolean_query->size == 0)
		return false;

	if (index_state->lock_held)
		ereport(ERROR,
				(errcode(ERRCODE_INTERNAL_ERROR),
				 errmsg("BM25 Boolean execution must acquire its own index "
						"lock")));

	old_context	   = MemoryContextSwitchTo(so->boolean_context);
	state		   = tp_boolean_extract_terms(so->boolean_query);
	state.field_id = so->boolean_field_id;
	/*
	 * NULL and empty documents are indistinguishable in the postings:
	 * both are stored with no terms.  A query that can be satisfied
	 * without matching any term (`!x`, `x | !y`) therefore produces
	 * candidates whose indexed key may be NULL, and SQL says
	 * `NULL @@ tsquery` is NULL rather than true.  Ask PostgreSQL to
	 * re-evaluate the original qual against the heap tuple: that keeps
	 * empty and stopword-only documents, which do match, and drops the
	 * NULL ones.  Candidate generation already enumerates the whole
	 * indexed document universe for exactly these queries, so a recheck
	 * can only remove rows and cannot introduce a false negative.
	 */
	so->boolean_recheck = state.requires_recheck ||
						  !tsquery_requires_match(GETQUERY(so->boolean_query));

	tp_acquire_index_lock(index_state, LW_SHARED);
	snapshot = tp_segment_graph_snapshot_create(scan->indexRelation);
	metap	 = &snapshot->metapage;
	tp_boolean_check_config(scan->indexRelation, metap, state.field_id);

	/*
	 * Spill or compaction can replace the captured chain and segment roots
	 * after the lock is released. Retired pages carry the publishing
	 * transaction's horizon, so VACUUM cannot recycle them while this scan's
	 * transaction snapshot can still reference them.
	 */
	tp_release_index_lock(index_state);

	writer.query = &state;
	writer.file	 = BufFileCreateTemp(false);
	writer.count = 0;

	tp_boolean_write_memtable_snapshot(
			scan->indexRelation, &snapshot->memtable, &writer);

	for (uint32 level = 0; level < TP_MAX_LEVELS; level++)
	{
		uint32			   root_count;
		const BlockNumber *roots =
				tp_segment_graph_snapshot_level(snapshot, level, &root_count);

		for (uint32 root_idx = 0; root_idx < root_count; root_idx++)
		{
			TpSegmentReader *reader = tp_segment_open_ex(
					scan->indexRelation, roots[root_idx], false);

			if (reader == NULL)
				ereport(ERROR,
						(errcode(ERRCODE_INDEX_CORRUPTED),
						 errmsg("could not open BM25 segment %u",
								roots[root_idx])));
			tp_boolean_write_segment(reader, &writer);
			tp_segment_close(reader);
		}
	}
	tp_segment_graph_snapshot_free(snapshot);

	so->boolean_results = writer.file;
	so->result_count	= writer.count;
	so->current_pos		= 0;
	if (BufFileSeek(writer.file, 0, 0, SEEK_SET) != 0)
		ereport(ERROR,
				(errcode_for_file_access(),
				 errmsg("could not rewind BM25 Boolean result file")));
	MemoryContextSwitchTo(old_context);

	return writer.count > 0;
}

bool
tp_boolean_next(IndexScanDesc scan)
{
	TpScanOpaque	so = (TpScanOpaque)scan->opaque;
	ItemPointerData ctid;
	size_t			bytes_read;

	Assert(so->boolean_results != NULL);

	bytes_read =
			BufFileRead(so->boolean_results, &ctid, sizeof(ItemPointerData));
	if (bytes_read == 0)
		return false;
	if (bytes_read != sizeof(ItemPointerData))
		ereport(ERROR,
				(errcode_for_file_access(),
				 errmsg("could not read BM25 Boolean result file")));

	scan->xs_heaptid = ctid;
	so->current_pos++;
	return true;
}

/*
 * ------------------------------------------------------------
 * Exact field-qualified Boolean filters
 * ------------------------------------------------------------
 *
 * These reuse the machinery above rather than adding a second
 * evaluator: term extraction, the ternary callbacks, the segment
 * cursors and the candidate streams are all shared with the
 * Boolean-only scan.  Only the two ways of answering "does this
 * document contain this term" differ by source, which they already did.
 */

/* One CTID's term membership inside one filter's field. */
typedef struct TpBooleanFilterSourceEntry
{
	ItemPointerData ctid;
	uint64			term_mask;
} TpBooleanFilterSourceEntry;

struct TpBooleanFilter
{
	TpBooleanEvalState state;
	bool			  *term_present; /* scratch for one candidate */

	/* Segment binding */
	TpSegmentReader			 *reader;
	TpBooleanTermCursor		 *cursors;
	TpBooleanCandidateStream *stream;
	uint32					  last_doc_id;
	bool					  has_last_doc_id;

	/* Memtable-source binding */
	HTAB		   *source_terms;
	HASH_SEQ_STATUS source_seq;
	bool			source_seq_active;
};

/*
 * A filter must answer YES or NO for every candidate, with no heap
 * recheck available: tp_boolean_extract_terms() already flags exactly
 * the operands that cannot be answered from postings alone.
 */
TpBooleanFilter *
tp_boolean_filter_create(TpFieldId field_id, TSQuery query)
{
	TpBooleanFilter *filter;

	if (query == NULL || query->size == 0)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("BM25 Boolean filter must not be empty")));

	filter				   = palloc0(sizeof(*filter));
	filter->state		   = tp_boolean_extract_terms(query);
	filter->state.field_id = field_id;

	if (filter->state.requires_recheck)
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("BM25 Boolean filter must be exact"),
				 errdetail(
						 "Prefix, phrase and weighted operands cannot be "
						 "answered from postings without a heap "
						 "recheck.")));

	/*
	 * A query that can be satisfied without matching any term (`!x`)
	 * would make the filter's candidate set the whole live document
	 * universe, which this path deliberately does not enumerate.
	 */
	if (!tsquery_requires_match(GETQUERY(query)))
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("BM25 Boolean filter must require a term match"),
				 errdetail(
						 "A filter that matches documents containing none "
						 "of its terms would have to enumerate every "
						 "indexed document.")));

	/* Term membership is carried in a uint64 mask per CTID. */
	Assert(filter->state.term_count <= TP_BOOLEAN_MAX_EXACT_OPERANDS);
	Assert(TP_BOOLEAN_MAX_EXACT_OPERANDS <= 64);

	filter->term_present = palloc0(
			Max(filter->state.term_count, 1) * sizeof(bool));
	return filter;
}

int
tp_boolean_filter_exact_operand_count(const TpBooleanFilter *filter)
{
	return filter->state.exact_operand_count;
}

void
tp_boolean_filter_free(TpBooleanFilter *filter)
{
	if (filter == NULL)
		return;

	tp_boolean_filter_close_segment(filter);
	tp_boolean_filter_close_source(filter);

	for (int i = 0; i < filter->state.term_count; i++)
		pfree(filter->state.terms[i].lexeme);
	pfree(filter->state.terms);
	pfree(filter->term_present);
	pfree(filter);
}

static void
tp_boolean_filter_init_cursors(TpBooleanFilter *filter)
{
	for (int i = 0; i < filter->state.term_count; i++)
	{
		filter->cursors[i].initialized =
				tp_segment_posting_iterator_init_field(
						&filter->cursors[i].iterator,
						filter->reader,
						filter->state.field_id,
						filter->state.terms[i].lexeme);
		filter->cursors[i].iterator.force_copy = true;
		filter->cursors[i].positioned		   = false;
		filter->cursors[i].posting			   = NULL;
	}

	filter->has_last_doc_id = false;
}

static void
tp_boolean_filter_free_cursors(TpBooleanFilter *filter)
{
	for (int i = 0; i < filter->state.term_count; i++)
	{
		if (filter->cursors[i].initialized)
			tp_segment_posting_iterator_free(&filter->cursors[i].iterator);
		filter->cursors[i].initialized = false;
	}
}

void
tp_boolean_filter_open_segment(
		TpBooleanFilter *filter, TpSegmentReader *reader)
{
	Assert(filter->reader == NULL);

	filter->reader	= reader;
	filter->cursors = palloc0(
			Max(filter->state.term_count, 1) * sizeof(*filter->cursors));
	tp_boolean_filter_init_cursors(filter);
}

void
tp_boolean_filter_close_segment(TpBooleanFilter *filter)
{
	if (filter->reader == NULL)
		return;

	tp_boolean_filter_free_cursors(filter);
	pfree(filter->cursors);
	filter->cursors = NULL;

	if (filter->stream != NULL)
	{
		tp_boolean_free_candidate_stream(filter->stream);
		filter->stream = NULL;
	}

	filter->reader			= NULL;
	filter->has_last_doc_id = false;
}

/*
 * Test one segment-local document.
 *
 * The shared term cursors only advance forward, which is what makes
 * them cheap, so a probe below the previous one restarts them.  Scoring
 * passes probe in ascending doc ID order and pay nothing; the
 * candidate-fill pass restarts per term and pays one dictionary lookup
 * per term per restart.
 */
bool
tp_boolean_filter_segment_matches(TpBooleanFilter *filter, uint32 doc_id)
{
	Assert(filter->reader != NULL);

	if (filter->has_last_doc_id && doc_id < filter->last_doc_id)
	{
		tp_boolean_filter_free_cursors(filter);
		tp_boolean_filter_init_cursors(filter);
	}

	filter->last_doc_id		= doc_id;
	filter->has_last_doc_id = true;

	/*
	 * TS_MAYBE is unreachable here: tp_boolean_filter_create() rejected
	 * every operand tp_boolean_segment_has_term() answers with MAYBE,
	 * and without a phrase operator TS_execute_ternary() never passes
	 * ExecPhraseData.
	 */
	return tp_boolean_segment_candidate_matches(
			&filter->state, filter->cursors, doc_id);
}

static void
tp_boolean_filter_ensure_stream(TpBooleanFilter *filter)
{
	Assert(filter->reader != NULL);

	if (filter->stream == NULL)
		filter->stream = tp_boolean_create_candidate_stream(
				&filter->state, filter->reader, GETQUERY(filter->state.query));
}

uint64
tp_boolean_filter_segment_estimate(TpBooleanFilter *filter)
{
	tp_boolean_filter_ensure_stream(filter);
	return filter->stream->estimate;
}

bool
tp_boolean_filter_segment_next(TpBooleanFilter *filter, uint32 *doc_id)
{
	tp_boolean_filter_ensure_stream(filter);
	return tp_boolean_candidate_stream_next(filter->stream, doc_id);
}

void
tp_boolean_filter_open_source(TpBooleanFilter *filter, TpDataSource *source)
{
	HASHCTL hash_ctl;

	Assert(filter->source_terms == NULL);

	if (source == NULL)
		return;

	memset(&hash_ctl, 0, sizeof(hash_ctl));
	hash_ctl.keysize	 = sizeof(ItemPointerData);
	hash_ctl.entrysize	 = sizeof(TpBooleanFilterSourceEntry);
	hash_ctl.hcxt		 = CurrentMemoryContext;
	filter->source_terms = hash_create(
			"BM25 Boolean Filter Terms",
			256,
			&hash_ctl,
			HASH_ELEM | HASH_BLOBS | HASH_CONTEXT);

	for (int i = 0; i < filter->state.term_count; i++)
	{
		TpPostingData *postings = tp_source_get_postings(
				source, filter->state.field_id, filter->state.terms[i].lexeme);

		if (postings == NULL)
			continue;

		for (int32 p = 0; p < postings->count; p++)
		{
			TpBooleanFilterSourceEntry *entry;
			bool						found;

			entry = hash_search(
					filter->source_terms,
					&postings->ctids[p],
					HASH_ENTER,
					&found);
			if (!found)
			{
				entry->ctid		 = postings->ctids[p];
				entry->term_mask = 0;
			}
			entry->term_mask |= UINT64CONST(1) << i;
		}

		tp_source_free_postings(source, postings);
	}
}

void
tp_boolean_filter_close_source(TpBooleanFilter *filter)
{
	if (filter->source_seq_active)
	{
		hash_seq_term(&filter->source_seq);
		filter->source_seq_active = false;
	}

	if (filter->source_terms != NULL)
	{
		hash_destroy(filter->source_terms);
		filter->source_terms = NULL;
	}
}

bool
tp_boolean_filter_source_matches(TpBooleanFilter *filter, ItemPointer ctid)
{
	TpBooleanFilterSourceEntry *entry;
	TpBooleanMemtableEval		eval = {
				  .query = &filter->state,
	  };
	uint64 term_mask = 0;

	if (filter->source_terms != NULL)
	{
		entry = hash_search(filter->source_terms, ctid, HASH_FIND, NULL);
		if (entry != NULL)
			term_mask = entry->term_mask;
	}

	for (int i = 0; i < filter->state.term_count; i++)
		filter->term_present[i] = ((term_mask >> i) & 1) != 0;
	eval.term_present = filter->term_present;

	/* See tp_boolean_filter_segment_matches() on why MAYBE cannot occur. */
	return TS_execute_ternary(
				   GETQUERY(filter->state.query),
				   &eval,
				   TS_EXEC_PHRASE_NO_POS,
				   tp_boolean_memtable_has_term) != TS_NO;
}

uint64
tp_boolean_filter_source_estimate(TpBooleanFilter *filter)
{
	return filter->source_terms != NULL
				 ? (uint64)hash_get_num_entries(filter->source_terms)
				 : 0;
}

void
tp_boolean_filter_source_rescan(TpBooleanFilter *filter)
{
	if (filter->source_seq_active)
	{
		hash_seq_term(&filter->source_seq);
		filter->source_seq_active = false;
	}

	if (filter->source_terms == NULL)
		return;

	hash_seq_init(&filter->source_seq, filter->source_terms);
	filter->source_seq_active = true;
}

bool
tp_boolean_filter_source_next(TpBooleanFilter *filter, ItemPointerData *ctid)
{
	TpBooleanFilterSourceEntry *entry;

	if (!filter->source_seq_active)
		return false;

	entry = hash_seq_search(&filter->source_seq);
	if (entry == NULL)
	{
		filter->source_seq_active = false;
		return false;
	}

	*ctid = entry->ctid;
	return true;
}

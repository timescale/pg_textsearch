/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 */
#pragma once

#include <postgres.h>

#include <access/genam.h>
#include <access/relscan.h>
#include <access/skey.h>
#include <storage/itemptr.h>
#include <tsearch/ts_type.h>

#include "index/fields.h"
#include "index/metapage.h"
#include "index/source.h"
#include "index/state.h"
#include "segment/io.h"

/*
 * Each exact operand can retain a candidate iterator, and each distinct exact
 * term can retain an evaluator cursor.  Prefix operands share this budget, as
 * each opens a bounded set of copying iterators or a document bitmap.  This
 * keeps the combined upper bound at 128, below PostgreSQL's 200 simultaneously
 * held LWLocks.
 *
 * ponytail: force-copy segment iterators if larger Boolean queries matter.
 */
#define TP_BOOLEAN_MAX_EXACT_OPERANDS 64

int tp_boolean_query_exact_operand_count(TSQuery query);

void tp_boolean_rescan(
		IndexScanDesc scan, ScanKey keys, int nkeys, TpIndexMetaPage metap);

bool tp_boolean_execute(IndexScanDesc scan, TpLocalIndexState *index_state);

bool tp_boolean_next(IndexScanDesc scan);

bool tp_boolean_query_implies_terms(
		TSQuery query, const char *const *terms, int term_count);

struct TpBMWFilter *tp_ranked_boolean_filter_create(
		TSQuery			   query,
		const char *const *ranking_terms,
		int				   ranking_term_count,
		TpFieldId		   field_id,
		uint16			   field_count,
		bool			  *recheck);

/*
 * ------------------------------------------------------------
 * Exact field-qualified Boolean filters
 * ------------------------------------------------------------
 *
 * One filter is one index key ordinal plus the caller's TSQuery, and it
 * answers a single question exactly: does this document satisfy that
 * query within that field?  The truth authority stays PostgreSQL's
 * TS_execute_ternary(), and term presence is answered from the same
 * posting iterators (segments) and the same posting source (memtable)
 * the rest of the extension uses -- there is no second evaluator.
 *
 * Only shapes the evaluator answers EXACTLY are accepted.  Prefix,
 * phrase and weighted operands are lossy without a heap recheck, and a
 * query that requires no positive match (`!x`) would have to enumerate
 * the whole document universe, so tp_boolean_filter_create() rejects
 * both instead of filtering approximately.  Choosing a lossy fallback
 * is a planner decision and does not belong here.
 */
typedef struct TpBooleanFilter TpBooleanFilter;

/*
 * Build a filter for `field_id`, or raise ERRCODE_FEATURE_NOT_SUPPORTED
 * if the query is not exactly answerable.  `query` must stay valid for
 * the filter's lifetime.
 */
extern TpBooleanFilter			   *
tp_boolean_filter_create(TpFieldId field_id, TSQuery query);
extern void tp_boolean_filter_free(TpBooleanFilter *filter);
extern int
tp_boolean_filter_exact_operand_count(const TpBooleanFilter *filter);

/*
 * Segment binding.  Cursors live as long as the binding, so the caller
 * must close the filter before closing the reader.  Probes may arrive in
 * any order: a backward probe rewinds the cursors, because the shared
 * cursor advance is monotonic by design.
 */
extern void tp_boolean_filter_open_segment(
		TpBooleanFilter *filter, TpSegmentReader *reader);
extern bool
tp_boolean_filter_segment_matches(TpBooleanFilter *filter, uint32 doc_id);
extern void tp_boolean_filter_close_segment(TpBooleanFilter *filter);

/*
 * Candidate enumeration inside the bound segment: every document that
 * can satisfy this filter, in ascending segment-local doc ID order.
 * `estimate` is the stream's own cost estimate, so a caller intersecting
 * several filters can drive from the cheapest one.  Both create the
 * stream on first use.
 */
extern uint64 tp_boolean_filter_segment_estimate(TpBooleanFilter *filter);
extern bool
tp_boolean_filter_segment_next(TpBooleanFilter *filter, uint32 *doc_id);

/*
 * Memtable binding.  Term membership comes from the posting source, so
 * the same binding serves the on-disk chain and the in-memory cache.
 * The caller must close the filter before closing the source.
 */
extern void
tp_boolean_filter_open_source(TpBooleanFilter *filter, TpDataSource *source);
extern bool
tp_boolean_filter_source_matches(TpBooleanFilter *filter, ItemPointer ctid);
extern void tp_boolean_filter_close_source(TpBooleanFilter *filter);

/*
 * Candidate enumeration inside the bound source: every CTID that can
 * satisfy this filter, in unspecified order.  `estimate` is the number
 * of such CTIDs.  tp_boolean_filter_source_next() must be run to
 * exhaustion or abandoned only by closing the binding.
 */
extern uint64 tp_boolean_filter_source_estimate(TpBooleanFilter *filter);
extern void	  tp_boolean_filter_source_rescan(TpBooleanFilter *filter);
extern bool
tp_boolean_filter_source_next(TpBooleanFilter *filter, ItemPointerData *ctid);

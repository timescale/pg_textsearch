/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * am.h - BM25 access method shared definitions
 */
#pragma once

#include <postgres.h>

#include <access/amapi.h>
#include <access/reloptions.h>
#include <access/transam.h>
#include <nodes/bitmapset.h>
#include <storage/block.h>
#include <storage/buffile.h>
#include <storage/bufpage.h>
#include <tsearch/ts_type.h>

#include "index/fields.h"
#include "index/state.h"
#include "scoring/bmw.h"
#include "types/vector.h"

/*
 * BM25 scan opaque data - internal state for index scans
 */
typedef struct TpScanOpaqueData
{
	MemoryContext scan_context;	   /* Memory context for scan */
	MemoryContext scoring_context; /* Reset for each scoring execution */

	/* Query processing state */
	char		 *query_text;		/* Search query text */
	TpVector	 *query_vector;		/* Original query vector from ORDER BY */
	TpSearchQuery multifield_query; /* Typed v3 ORDER BY query */
	MemoryContext
			multifield_context; /* Decoded clauses and tokenizer scratch */
	bool	is_multifield_query;
	TSQuery boolean_query; /* Query from an ordinary @@ scan key */
	MemoryContext boolean_context;
	bool		  is_boolean_scan;
	bool		  boolean_recheck;
	bool		  boolean_row_recheck; /* current Boolean row needs recheck */
	bool		  orderby_is_null;
	TpFieldId	  boolean_field_id; /* index key ordinal the @@ key binds */
	BufFile		 *boolean_results;
	Oid			  index_oid; /* Index OID */

	/* Scan results state */
	ItemPointer result_ctids;			  /* Array of matching CTIDs */
	float4	   *result_scores;			  /* Array of BM25 scores */
	float8	   *multifield_result_scores; /* Typed v3 BM25 scores */
	int			result_count;			  /* Number of results */
	int			current_pos;			  /* Current position in results */
	bool		eof_reached;			  /* End of scan flag */

	/* LIMIT optimization */
	int limit;			  /* Query LIMIT value, -1 if none */
	int max_results_used; /* Internal limit used for current batch */

	/* CTIDs already emitted; used across limit-doubling re-execs. */
	struct HTAB *returned_ctids;

	/* Filter-only results at score 0.0, after every positive result. */
	struct TpZeroTail *zero_tail;
	bool			   emitting_zero_tail;
	bool			  *zero_tail_recheck; /* per tail row in result_ctids */

	/* Typed fields this scan has authorized, and for which user. */
	Bitmapset *authorized_fields;
	Oid		   authorized_user;
} TpScanOpaqueData;

typedef TpScanOpaqueData *TpScanOpaque;

/* Index options structure */
typedef struct TpOptions
{
	int32  vl_len_;			   /* varlena header (do not touch directly!) */
	int32  text_config_offset; /* offset to index-default text_config string */
	double k1;				   /* BM25 k1 parameter */
	double b;				   /* BM25 b parameter */
	int32  compaction_schedule_offset;
	int32  compaction_lineage_offset;
	int	   compaction; /* TpCompactionMode for this index */
} TpOptions;

/* Tapir-specific build phases for progress reporting */
#define TP_PHASE_LOADING	2
#define TP_PHASE_WRITING	3
#define TP_PHASE_COMPACTING 4

/* Progress reporting interval (tuples) */
#define TP_PROGRESS_REPORT_INTERVAL 1000

/* Forward declarations */
struct IndexInfo;
struct PlannerInfo;
struct IndexPath;
struct IndexVacuumInfo;
struct IndexBulkDeleteResult;
struct IndexBuildResult;
struct TpBuildContext;

/*
 * Shared utility functions
 */

/* Scan-local score for ORDER BY optimization */
bool tp_get_scan_score(FunctionCallInfo fcinfo, float8 *score);

/* Reject SQL spill or compaction calls made during a parallel operation */
void tp_check_compaction_parallel_mode(void);

/*
 * Access method handler
 */
PGDLLEXPORT Datum tp_handler(PG_FUNCTION_ARGS);

/*
 * Build utilities (am/build.c)
 */

/* Link a segment as the new L0 chain head; fold in ctx totals if given */
void tp_link_l0_chain_head(
		Relation					 index,
		BlockNumber					 segment_root,
		const struct TpBuildContext *ctx);

/* Truncate a contiguous EOF suffix already stamped recyclable */
void tp_truncate_dead_pages(Relation index);

/*
 * Build functions (am/build.c)
 */
struct IndexBuildResult		 *
tp_build(Relation heap, Relation index, struct IndexInfo *indexInfo);
void tp_buildempty(Relation index);
bool tp_insert(
		Relation		  index,
		Datum			 *values,
		bool			 *isnull,
		ItemPointer		  ht_ctid,
		Relation		  heapRel,
		IndexUniqueCheck  checkUnique,
		bool			  indexUnchanged,
		struct IndexInfo *indexInfo);

/* Shared document processing function */
bool tp_process_document_text(
		text			  *document_text,
		ItemPointer		   ctid,
		Oid				   text_config_oid,
		TpLocalIndexState *index_state,
		Relation		   index_rel,
		int32			  *doc_length_out);

/* Extract terms and frequencies from a TSVector */
int tp_extract_terms_from_tsvector(
		TSVector tsvector,
		char  ***terms_out,
		int32  **frequencies_out,
		int		*term_count_out);

/*
 * Tokenize a document into terms and frequencies. Handles documents whose
 * lexeme volume would otherwise exceed Postgres's tsvector 1 MB cap by
 * splitting on whitespace and merging per-chunk results.
 *
 * Output arrays are palloc'd in the current memory context. Returns
 * doc_length (sum of frequencies).
 */
int tp_tokenize_text(
		text   *document_text,
		Oid		text_config_oid,
		char ***terms_out,
		int32 **frequencies_out,
		int	   *term_count_out);

/*
 * Analyze each indexed key with its own descriptor's analyzer.  NULL keys
 * yield an empty field.  Allocates in the current memory context.
 */
struct TpAnalyzedField;
void tp_analyze_fields(
		const TpFieldDescriptor *descriptors,
		uint16					 field_count,
		const Datum				*values,
		const bool				*isnull,
		struct TpAnalyzedField	*fields);

/* Build progress tracking for partitioned tables */
void tp_build_progress_set_owner(const void *owner);
void tp_build_progress_begin(void);
void tp_build_progress_end(void);
void tp_build_progress_abort(void);

/*
 * Scan functions (am/scan.c)
 */
IndexScanDesc tp_beginscan(Relation index, int nkeys, int norderbys);
void		  tp_rescan(
				 IndexScanDesc scan,
				 ScanKey	   keys,
				 int		   nkeys,
				 ScanKey	   orderbys,
				 int		   norderbys);
void tp_endscan(IndexScanDesc scan);
bool tp_gettuple(IndexScanDesc scan, ScanDirection dir);

/*
 * Vacuum functions (am/vacuum.c)
 */
struct IndexBulkDeleteResult *tp_bulkdelete(
		struct IndexVacuumInfo		 *info,
		struct IndexBulkDeleteResult *stats,
		IndexBulkDeleteCallback		  callback,
		void						 *callback_state);
struct IndexBulkDeleteResult *tp_vacuumcleanup(
		struct IndexVacuumInfo *info, struct IndexBulkDeleteResult *stats);
char *tp_buildphasename(int64 phase);

/*
 * Spill a memtable to an L0 segment.  Skips when chain_page_count <
 * min_pages.  Acquires LW_EXCLUSIVE for spill durability, releases it,
 * then applies the index's compaction policy.
 */
void tp_spill_memtable_if_needed(
		Relation index, TpLocalIndexState *index_state, uint32 min_pages);
/*
 * Spill now but let the caller apply compaction after prerequisite work.
 * An empty chain is the postcondition, for callers whose correctness
 * depends on it: a level 0 with no room reports its capacity limit
 * instead of leaving records in the chain.  Returns whether a spill ran.
 */
bool tp_spill_memtable_if_needed_deferred(
		Relation index, TpLocalIndexState *index_state, uint32 min_pages);
/* Apply the index policy at a spill or VACUUM maintenance opportunity. */
void tp_apply_compaction_policy(
		TpLocalIndexState *index_state,
		Relation		   index_rel,
		bool			   maintenance_opportunity);

/* Shutdown cleanup spills durable state without starting maintenance. */
void tp_spill_memtable_without_compaction_if_needed(
		Relation index, TpLocalIndexState *index_state, uint32 min_pages);

/*
 * Recycle memtable pages stamped DEAD during spill: scan the index
 * main fork, tp_record_free_index_page when dead_fxid is older than
 * the global visibility horizon for heaprel.  Returns the number of
 * blocks freed.  Caller must hold the per-index maintenance object
 * lock to exclude force-merge truncation, but must not retain the
 * per-index LWLock across this full-fork scan.  Each freed page is
 * WAL-stamped recyclable before it returns to the FSM (same as
 * segment page free).
 */
int tp_reclaim_dead_memtable_pages(Relation indexrel, Relation heaprel);

/*
 * Compute the deferred-reclaim horizon as a FullTransactionId.
 * Pass the heap relation when available (vacuum) for a precise
 * horizon, or NULL (merge) for the most-conservative shared
 * horizon — NULL can only over-retain, never free too early.
 */
extern FullTransactionId tp_reclaim_horizon(Relation heaprel);

/*
 * Handler functions (am/handler.c)
 */
bytea *tp_options(Datum reloptions, bool validate);
bool   tp_validate(Oid opclassoid);

/* Relation options kind - initialized in mod.c */
extern relopt_kind tp_relopt_kind;

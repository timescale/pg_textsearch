/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * build_parallel.c - Parallel index build with leader-only merge
 *
 * Architecture:
 * - Phase 1: Each worker scans a heap partition, builds a local
 *   TpBuildContext, flushes L0 segments to BufFile. Workers
 *   report segment info (offsets and sizes).
 * - Barrier: Leader opens all worker BufFiles, performs a single
 *   N-way merge of ALL segments directly to paged storage.
 * - Leader links the single merged segment, updates metapage,
 *   then wakes workers to exit.
 */
#include <postgres.h>

#include <access/generic_xlog.h>
#include <access/heapam.h>
#include <access/htup_details.h>
#include <access/parallel.h>
#include <access/table.h>
#include <access/tableam.h>
#include <access/xact.h>
#include <catalog/index.h>
#include <commands/progress.h>
#include <common/int.h>
#include <executor/executor.h>
#include <miscadmin.h>
#include <nodes/execnodes.h>
#include <storage/buffile.h>
#include <storage/bufmgr.h>
#include <storage/condition_variable.h>
#include <tsearch/ts_type.h>
#include <utils/backend_progress.h>
#include <utils/builtins.h>
#include <utils/memutils.h>
#include <utils/rel.h>
#include <utils/wait_event.h>

#include "access/am.h"
#include "access/build_context.h"
#include "access/build_merge.h"
#include "access/build_parallel.h"
#include "constants.h"
#include "index/metapage.h"
#include "segment/io.h"
#include "segment/merge.h"
#include "segment/merge_internal.h"
#include "segment/pagemapper.h"
#include "segment/segment.h"
#include "types/array.h"

/* ----------------------------------------------------------------
 * Worker-local segment tracking
 * ----------------------------------------------------------------
 */

typedef struct WorkerSegmentEntry
{
	uint64 offset;	  /* BufFile offset */
	uint64 data_size; /* Segment bytes */
} WorkerSegmentEntry;

typedef struct WorkerSegmentTracker
{
	WorkerSegmentEntry *entries;
	uint32				count;
	uint32				capacity;
	uint64				buffile_end; /* logical end of BufFile */
} WorkerSegmentTracker;

static void
tracker_init(WorkerSegmentTracker *tracker)
{
	tracker->capacity	 = 32;
	tracker->count		 = 0;
	tracker->buffile_end = 0;
	tracker->entries = palloc(tracker->capacity * sizeof(WorkerSegmentEntry));
}

static void
tracker_add_segment(
		WorkerSegmentTracker *tracker, uint64 offset, uint64 data_size)
{
	if (tracker->count >= tracker->capacity)
	{
		tracker->capacity =
				tp_grow_capacity(tracker->capacity, 32, "worker segments");
		tracker->entries = repalloc(
				tracker->entries,
				mul_size(tracker->capacity, sizeof(WorkerSegmentEntry)));
	}
	tracker->entries[tracker->count].offset	   = offset;
	tracker->entries[tracker->count].data_size = data_size;
	tracker->count++;
}

static void
tracker_destroy(WorkerSegmentTracker *tracker)
{
	if (tracker->entries)
		pfree(tracker->entries);
}

/* ----------------------------------------------------------------
 * Shared memory estimation and initialization
 * ----------------------------------------------------------------
 */

Size
tp_parallel_build_estimate_shmem(
		Relation heap, Snapshot snapshot, int nworkers)
{
	Size size;

	(void)heap;
	(void)snapshot;

	/* Base shared structure (includes per-worker block ranges) */
	size = MAXALIGN(sizeof(TpParallelBuildShared));

	/* Per-worker result array */
	size = add_size(size, MAXALIGN(sizeof(TpParallelWorkerResult) * nworkers));

	return size;
}

static void
tp_init_parallel_shared(
		TpParallelBuildShared *shared,
		Relation			   heap,
		Relation			   index,
		double				   k1,
		double				   b,
		int					   nworkers)
{
	TpParallelWorkerResult *results;
	int						i;

	memset(shared, 0, sizeof(TpParallelBuildShared));

	/* Immutable configuration */
	shared->heaprelid  = RelationGetRelid(heap);
	shared->indexrelid = RelationGetRelid(index);
	shared->k1		   = k1;
	shared->b		   = b;
	shared->nworkers   = nworkers;

	/*
	 * Load field-aware configuration once in the leader; workers
	 * read it from shared memory instead of recomputing it from
	 * the index's opclass options.
	 */
	shared->field_count = tp_index_field_count(index);
	tp_index_load_fields(index, shared->field_descriptors);

	/* Coordination */
	ConditionVariableInit(&shared->all_done_cv);
	pg_atomic_init_u32(&shared->workers_done, 0);
	pg_atomic_init_u64(&shared->tuples_done, 0);

	/* TID range scan coordination */
	shared->nworkers_launched = 0;
	ConditionVariableInit(&shared->scan_cv);
	pg_atomic_init_u32(&shared->scan_ready, 0);

	/* Phase coordination */
	pg_atomic_init_u32(&shared->phase1_done, 0);
	ConditionVariableInit(&shared->phase2_cv);
	pg_atomic_init_u32(&shared->phase2_ready, 0);

	/* Initialize per-worker results */
	results = TpParallelWorkerResults(shared);
	for (i = 0; i < nworkers; i++)
		memset(&results[i], 0, sizeof(TpParallelWorkerResult));
}

/* ----------------------------------------------------------------
 * Worker entry point
 * ----------------------------------------------------------------
 */
PGDLLEXPORT void
tp_parallel_build_worker_main(dsm_segment *seg, shm_toc *toc)
{
	TpParallelBuildShared  *shared;
	TpParallelWorkerResult *my_result;
	Relation				heap;
	Relation				index;
	IndexInfo			   *indexInfo;
	EState				   *estate;
	ExprContext			   *econtext;
	Datum					idx_values[INDEX_MAX_KEYS];
	bool					idx_isnull[INDEX_MAX_KEYS];
	TableScanDesc			scan;
	Snapshot				snap;
	TupleTableSlot		   *slot;
	TpBuildContext		   *build_ctx;
	MemoryContext			build_tmpctx;
	MemoryContext			oldctx;
	Size					budget;
	int						worker_id;
	BufFile				   *buffile;
	char					file_name[64];
	WorkerSegmentTracker	tracker;
	BlockNumber				root_blkno = InvalidBlockNumber;
	OffsetNumber			root_offsets[MaxHeapTuplesPerPage];
	ItemPointerData			root_tid;

	/* Attach to shared memory */
	shared = (TpParallelBuildShared *)
			shm_toc_lookup(toc, TP_PARALLEL_KEY_SHARED, false);

	worker_id = ParallelWorkerNumber;
	my_result = &TpParallelWorkerResults(shared)[worker_id];

	/* Open heap and index relations */
	heap  = table_open(shared->heaprelid, AccessShareLock);
	index = index_open(shared->indexrelid, AccessExclusiveLock);

	/* Set up expression evaluation for index */
	indexInfo = BuildIndexInfo(index);
	estate	  = CreateExecutorState();
	econtext  = GetPerTupleExprContext(estate);

	if (indexInfo->ii_Predicate != NIL)
		indexInfo->ii_PredicateState =
				ExecPrepareQual(indexInfo->ii_Predicate, estate);

	/* Attach to SharedFileSet and create worker's BufFile */
	SharedFileSetAttach(&shared->fileset, seg);
	snprintf(file_name, sizeof(file_name), "tp_worker_%d", worker_id);
	buffile = BufFileCreateFileSet(&shared->fileset.fs, file_name);

	/* Wait interruptibly for the leader to publish per-worker ranges. */
	ConditionVariablePrepareToSleep(&shared->scan_cv);
	while (pg_atomic_read_u32(&shared->scan_ready) == 0)
		ConditionVariableSleep(&shared->scan_cv, PG_WAIT_EXTENSION);
	ConditionVariableCancelSleep();
	pg_read_barrier();

	/*
	 * Open a TID range scan limited to this worker's block range.
	 * Each worker scans a contiguous, non-overlapping range of
	 * heap blocks, ensuring disjoint CTIDs across workers.
	 */
	snap = GetTransactionSnapshot();
#if PG_VERSION_NUM >= 180000
	snap = RegisterSnapshot(snap);
#endif

	slot = table_slot_create(heap, NULL);
	{
		BlockNumber start_blk = shared->worker_start_block[worker_id];
		BlockNumber end_blk	  = shared->worker_end_block[worker_id];

		if (start_blk < end_blk)
		{
			ItemPointerData min_tid, max_tid;
			uint32			flags = SO_TYPE_TIDRANGESCAN | SO_ALLOW_PAGEMODE |
						   SO_ALLOW_STRAT;

			ItemPointerSet(&min_tid, start_blk, FirstOffsetNumber);
			ItemPointerSet(&max_tid, end_blk - 1, MaxOffsetNumber);
			/*
			 * table_beginscan_tidrange() omits SO_ALLOW_STRAT. These
			 * one-pass build scans should reuse a bulk-read ring instead
			 * of filling shared_buffers alongside the worker batches.
			 * Keep synchronized scanning disabled for disjoint ranges.
			 */
#if PG_VERSION_NUM >= 190000
			scan = table_beginscan_common(heap, snap, 0, NULL, NULL, flags, 0);
#else
			scan = heap->rd_tableam
						   ->scan_begin(heap, snap, 0, NULL, NULL, flags);
#endif
			heap->rd_tableam->scan_set_tidrange(scan, &min_tid, &max_tid);
		}
		else
		{
			/* Empty range: no blocks assigned to this worker */
			scan = NULL;
		}
	}

	/*
	 * The configured maintenance_work_mem is the total worker batch budget.
	 * Divide it by the workers PostgreSQL actually launched; never multiply
	 * a small setting through a per-worker floor.
	 */
	budget = (Size)maintenance_work_mem * 1024L / shared->nworkers_launched;

	/*
	 * Clamp to the arena's addressable capacity: with few workers
	 * launched, maintenance_work_mem / nworkers can still exceed the
	 * 4 GiB arena, so the worker would overrun instead of spilling
	 * (issue #433).
	 */
	budget = tp_arena_clamp_budget(budget);

	build_ctx = tp_build_context_create(budget, shared->field_count);
	build_ctx->account_full_allocation = true;
	{
		Size minimum_budget = tp_build_context_minimum_budget(build_ctx);

		if (budget < minimum_budget)
			ereport(ERROR,
					(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
					 errmsg("parallel index build memory budget is too small"),
					 errdetail(
							 "maintenance_work_mem provides %zu bytes per "
							 "worker for %d workers, but at least %zu bytes "
							 "are required for the initial batch.",
							 budget,
							 shared->nworkers_launched,
							 minimum_budget),
					 errhint("Increase maintenance_work_mem or reduce "
							 "max_parallel_maintenance_workers.")));
	}
	tracker_init(&tracker);

	build_tmpctx = AllocSetContextCreate(
			CurrentMemoryContext,
			"parallel build per-doc temp",
			ALLOCSET_DEFAULT_SIZES);

	/* Process tuples from this worker's block range */
	while (scan != NULL &&
		   table_scan_getnextslot_tidrange(scan, ForwardScanDirection, slot))
	{
		TpAnalyzedField fields[INDEX_MAX_KEYS];
		ItemPointer		ctid;

		econtext->ecxt_scantuple = slot;

		/*
		 * Check the partial index predicate before evaluating the index
		 * expression, as the serial build does, so rows the index excludes
		 * never run the expression.
		 */
		if (indexInfo->ii_Predicate != NIL &&
			!ExecQual(indexInfo->ii_PredicateState, econtext))
			goto next_tuple;

		/* Evaluate index expression (or extract plain column) */
		FormIndexDatum(indexInfo, slot, estate, idx_values, idx_isnull);

		if (shared->field_count == 1 && idx_isnull[0])
			goto next_tuple;

		ctid = &slot->tts_tid;

		if (!ItemPointerIsValid(ctid))
			goto next_tuple;

		/*
		 * Index entries must reference the ROOT of the HOT chain.
		 *
		 * table_scan_getnextslot_tidrange() hands us the TID of the live
		 * tuple, which for a HOT-updated row is a HEAP_ONLY_TUPLE.  An
		 * index entry pointing at such a line pointer cannot be followed:
		 * heap_hot_search_buffer() expects to start at a chain root, so
		 * index_fetch_heap() finds nothing and the row goes silently
		 * missing from index scans -- while a sequential scan or a TID
		 * scan still sees it.
		 *
		 * The serial build path does not have this problem because
		 * table_index_build_scan() -> heapam_index_build_range_scan()
		 * translates HOT chain members to their root using
		 * heap_get_root_tuples().  This path scans the heap itself and
		 * must do the same.
		 */
		{
			BlockNumber	 blkno	= ItemPointerGetBlockNumber(ctid);
			OffsetNumber offnum = ItemPointerGetOffsetNumber(ctid);

			if (blkno != root_blkno)
			{
				Buffer buf = ReadBuffer(heap, blkno);

				LockBuffer(buf, BUFFER_LOCK_SHARE);
				heap_get_root_tuples(BufferGetPage(buf), root_offsets);
				UnlockReleaseBuffer(buf);
				root_blkno = blkno;
			}

			root_tid = *ctid;
			if (offnum >= FirstOffsetNumber &&
				offnum <= MaxHeapTuplesPerPage &&
				OffsetNumberIsValid(root_offsets[offnum - 1]))
				ItemPointerSetOffsetNumber(
						&root_tid, root_offsets[offnum - 1]);
			ctid = &root_tid;
		}

		/*
		 * Switch to temporary context before text extraction
		 * so flatten allocations are freed per-document.
		 */
		oldctx = MemoryContextSwitchTo(build_tmpctx);

		tp_analyze_fields(
				shared->field_descriptors,
				shared->field_count,
				idx_values,
				idx_isnull,
				fields);

		MemoryContextSwitchTo(oldctx);

		tp_build_context_add_document(
				build_ctx, ctid, fields, shared->field_count);

		/* Reset per-doc context */
		MemoryContextReset(build_tmpctx);

		/* Budget-based flush to BufFile */
		if (tp_build_context_should_flush(build_ctx))
		{
			uint64 data_size;
			uint64 seg_offset;

			my_result->total_docs += build_ctx->num_docs;
			my_result->total_len += build_ctx->total_len;

			/* L0 segment starts at current end of BufFile */
			seg_offset = tracker.buffile_end;
			{
				int				fileno;
				TpBufFileOffset file_offset;

				tp_buffile_decompose_offset(seg_offset, &fileno, &file_offset);
				BufFileSeek(buffile, fileno, file_offset, SEEK_SET);
			}

			data_size = tp_write_segment_to_buffile(build_ctx, buffile);

			/* Track this L0 segment */
			tracker_add_segment(&tracker, seg_offset, data_size);
			tracker.buffile_end = seg_offset + data_size;

			tp_build_context_reset(build_ctx);
		}

	next_tuple:
		ResetExprContext(econtext);
		my_result->tuples_scanned++;

		if (my_result->tuples_scanned % TP_PROGRESS_REPORT_INTERVAL == 0)
		{
			pg_atomic_add_fetch_u64(
					&shared->tuples_done, TP_PROGRESS_REPORT_INTERVAL);
			CHECK_FOR_INTERRUPTS();
		}
	}

	/* Flush remaining data */
	if (build_ctx->num_docs > 0)
	{
		uint64 data_size;
		uint64 seg_offset;

		my_result->total_docs += build_ctx->num_docs;
		my_result->total_len += build_ctx->total_len;

		seg_offset = tracker.buffile_end;
		{
			int				fileno;
			TpBufFileOffset file_offset;

			tp_buffile_decompose_offset(seg_offset, &fileno, &file_offset);
			BufFileSeek(buffile, fileno, file_offset, SEEK_SET);
		}

		data_size = tp_write_segment_to_buffile(build_ctx, buffile);

		tracker_add_segment(&tracker, seg_offset, data_size);
		tracker.buffile_end = seg_offset + data_size;
	}

	/* Append the segment directory instead of bounding it by the DSM size. */
	{
		int				fileno;
		TpBufFileOffset file_offset;

		tp_buffile_decompose_offset(
				tracker.buffile_end, &fileno, &file_offset);
		if (BufFileSeek(buffile, fileno, file_offset, SEEK_SET) != 0)
			elog(ERROR, "could not seek parallel worker segment directory");
		BufFileWrite(
				buffile,
				tracker.entries,
				mul_size(tracker.count, sizeof(WorkerSegmentEntry)));
		my_result->segment_directory_offset = tracker.buffile_end;
		my_result->final_segment_count		= tracker.count;
	}

	/* Export BufFile so leader can reopen */
	BufFileExportFileSet(buffile);
	BufFileClose(buffile);

	/* Cleanup Phase 1 resources */
	FreeExecutorState(estate);
	tp_build_context_destroy(build_ctx);
	tracker_destroy(&tracker);
	MemoryContextDelete(build_tmpctx);

	if (scan != NULL)
		table_endscan(scan);
#if PG_VERSION_NUM >= 180000
	UnregisterSnapshot(snap);
#endif
	ExecDropSingleTupleTableSlot(slot);

	/* Signal Phase 1 done, wait for leader to finish merge */
	pg_atomic_fetch_add_u32(&shared->phase1_done, 1);
	ConditionVariableBroadcast(&shared->all_done_cv);

	ConditionVariablePrepareToSleep(&shared->phase2_cv);
	while (pg_atomic_read_u32(&shared->phase2_ready) == 0)
		ConditionVariableSleep(&shared->phase2_cv, PG_WAIT_EXTENSION);
	ConditionVariableCancelSleep();

	/* No Phase 2 work — leader did the merge. Just exit. */
	index_close(index, AccessExclusiveLock);
	table_close(heap, AccessShareLock);

	pg_atomic_fetch_add_u32(&shared->workers_done, 1);
	ConditionVariableSignal(&shared->all_done_cv);
}

/* ----------------------------------------------------------------
 * Leader: main parallel build entry point
 * ----------------------------------------------------------------
 */
IndexBuildResult *
tp_build_parallel(
		Relation   heap,
		Relation   index,
		IndexInfo *indexInfo,
		double	   k1,
		double	   b,
		int		   nworkers)
{
	IndexBuildResult	  *result;
	ParallelContext		  *pcxt;
	TpParallelBuildShared *shared;
	Snapshot			   snapshot;
	Size				   shmem_size;
	int					   launched;
	uint64				   total_docs = 0;
	uint64				   total_len  = 0;

	/* Workers reconstruct IndexInfo via BuildIndexInfo() */
	(void)indexInfo;

	/* Ensure reasonable number of workers */
	if (nworkers > TP_MAX_PARALLEL_WORKERS)
		nworkers = TP_MAX_PARALLEL_WORKERS;

	/* Report loading phase */
	pgstat_progress_update_param(
			PROGRESS_CREATEIDX_SUBPHASE, TP_PHASE_LOADING);

	/* Report estimated tuple count for progress tracking */
	{
		double reltuples  = heap->rd_rel->reltuples;
		int64  tuples_est = (reltuples > 0) ? (int64)reltuples : 0;

		pgstat_progress_update_param(
				PROGRESS_CREATEIDX_TUPLES_TOTAL, tuples_est);
	}

	/* Get snapshot for parallel scan */
	snapshot = GetTransactionSnapshot();
#if PG_VERSION_NUM >= 180000
	/* PG18: Must register the snapshot for index builds */
	snapshot = RegisterSnapshot(snapshot);
#endif

	/* Calculate shared memory size */
	shmem_size = tp_parallel_build_estimate_shmem(heap, snapshot, nworkers);

	/* Enter parallel mode and create context */
	EnterParallelMode();
	pcxt = CreateParallelContext(
			"pg_textsearch", "tp_parallel_build_worker_main", nworkers);

	/* Estimate and allocate shared memory */
	shm_toc_estimate_chunk(&pcxt->estimator, shmem_size);
	shm_toc_estimate_keys(&pcxt->estimator, 1);

	InitializeParallelDSM(pcxt);

	/* Allocate and initialize shared state */
	shared = (TpParallelBuildShared *)shm_toc_allocate(pcxt->toc, shmem_size);
	tp_init_parallel_shared(shared, heap, index, k1, b, nworkers);

	/* Initialize SharedFileSet for worker temp files */
	SharedFileSetInit(&shared->fileset, pcxt->seg);

	/* Insert shared state into TOC */
	shm_toc_insert(pcxt->toc, TP_PARALLEL_KEY_SHARED, shared);

	/* Launch workers */
	LaunchParallelWorkers(pcxt);
	launched = pcxt->nworkers_launched;

	if (launched == 0)
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_RESOURCES),
				 errmsg("parallel index build: could not launch "
						"any workers"),
				 errhint("Increase max_worker_processes or "
						 "reduce "
						 "max_parallel_maintenance_workers.")));

	/*
	 * Compute per-worker block ranges for disjoint TID scans.
	 * Must be done after launch so we know `launched`. Workers
	 * wait on scan_cv until ranges are set.
	 */
	{
		BlockNumber nblocks			  = RelationGetNumberOfBlocks(heap);
		BlockNumber blocks_per_worker = nblocks / launched;
		BlockNumber remainder		  = nblocks % launched;
		BlockNumber cursor			  = 0;
		int			i;

		for (i = 0; i < launched; i++)
		{
			BlockNumber count = blocks_per_worker +
								(i < (int)remainder ? 1 : 0);
			shared->worker_start_block[i] = cursor;
			shared->worker_end_block[i]	  = cursor + count;
			cursor += count;
		}
		shared->nworkers_launched = launched;
		pg_write_barrier();
		pg_atomic_write_u32(&shared->scan_ready, 1);
		ConditionVariableBroadcast(&shared->scan_cv);
	}

	ereport(NOTICE,
			(errmsg("parallel index build: launched %d of %d "
					"requested workers",
					launched,
					nworkers)));

	/*
	 * Phase 1 wait: wait for all workers to finish BufFile phase.
	 * Workers signal phase1_done and then block on phase2_cv.
	 */
	ConditionVariablePrepareToSleep(&shared->all_done_cv);
	while (pg_atomic_read_u32(&shared->phase1_done) < (uint32)launched)
	{
		pgstat_progress_update_param(
				PROGRESS_CREATEIDX_TUPLES_DONE,
				(int64)pg_atomic_read_u64(&shared->tuples_done));

		ConditionVariableTimedSleep(
				&shared->all_done_cv, 1000 /* ms */, PG_WAIT_EXTENSION);
	}
	ConditionVariableCancelSleep();

	/* Collect corpus stats from all workers */
	{
		TpParallelWorkerResult *results;
		int						i;

		results = TpParallelWorkerResults(shared);
		for (i = 0; i < launched; i++)
		{
			if (pg_add_u64_overflow(
						total_docs, results[i].total_docs, &total_docs))
				ereport(ERROR,
						(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
						 errmsg("pg_textsearch: document count overflow")));
			total_len += results[i].total_len;
		}
		if (!tp_document_count_fits(total_docs))
			ereport(ERROR,
					(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
					 errmsg("pg_textsearch: segment exceeds %u documents",
							TP_MAX_GROWABLE_CAPACITY)));
	}

	/* Report final tuple count */
	pgstat_progress_update_param(
			PROGRESS_CREATEIDX_TUPLES_DONE, (int64)total_docs);

	/* Report writing phase */
	pgstat_progress_update_param(
			PROGRESS_CREATEIDX_SUBPHASE, TP_PHASE_WRITING);

	/*
	 * Leader-only merge: open all worker BufFile segments and
	 * perform a single N-way merge directly to paged storage.
	 */
	{
		TpParallelWorkerResult *results = TpParallelWorkerResults(shared);
		BufFile				  **open_files;
		bool				   *file_opened;
		TpSegmentReader		  **readers;
		TpMergeSource		   *sources;
		uint32					total_segments = 0;
		uint32					num_sources	   = 0;
		int						w;
		uint32					i;
		MemoryContext			merge_ctx;
		MemoryContext			old_ctx;

		/* Count total segments across all workers */
		for (w = 0; w < launched; w++)
		{
			if (pg_add_u32_overflow(
						total_segments,
						results[w].final_segment_count,
						&total_segments))
				ereport(ERROR,
						(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
						 errmsg("parallel index build: segment count "
								"overflow")));
		}

		/* Open worker BufFiles and create segment readers */
		open_files	= palloc0(sizeof(BufFile *) * launched);
		file_opened = palloc0(sizeof(bool) * launched);
		readers = palloc0(mul_size(sizeof(TpSegmentReader *), total_segments));
		sources = palloc0(mul_size(sizeof(TpMergeSource), total_segments));

		{
			uint32 reader_idx = 0;

			for (w = 0; w < launched; w++)
			{
				uint32				s;
				char				fname[64];
				int					fileno;
				TpBufFileOffset		file_offset;
				Size				directory_size;
				WorkerSegmentEntry *segments;

				if (results[w].final_segment_count == 0)
					continue;

				snprintf(fname, sizeof(fname), "tp_worker_%d", w);
				open_files[w] = BufFileOpenFileSet(
						&shared->fileset.fs, fname, O_RDONLY, false);
				file_opened[w] = true;

				directory_size = mul_size(
						results[w].final_segment_count,
						sizeof(WorkerSegmentEntry));
				segments = palloc(directory_size);
				tp_buffile_decompose_offset(
						results[w].segment_directory_offset,
						&fileno,
						&file_offset);
				if (BufFileSeek(
							open_files[w], fileno, file_offset, SEEK_SET) != 0)
					elog(ERROR,
						 "could not seek parallel worker segment directory");
				BufFileReadExact(open_files[w], segments, directory_size);

				for (s = 0; s < results[w].final_segment_count; s++)
				{
					readers[reader_idx] = tp_segment_open_from_buffile(
							open_files[w], segments[s].offset);
					if (!readers[reader_idx])
					{
						reader_idx++;
						continue;
					}

					if (merge_source_init_from_reader(
								&sources[num_sources], readers[reader_idx]))
					{
						/*
						 * Source now owns this reader; clear
						 * slot so cleanup won't double-close.
						 */
						readers[reader_idx] = NULL;
						num_sources++;
					}
					reader_idx++;
				}
				pfree(segments);
			}
		}

		if (num_sources > 0)
		{
			TpMergeSink			sink;
			BlockNumber			segment_root;
			TpSegmentFieldStats merged_field_stats[INDEX_MAX_KEYS];

			merge_ctx = AllocSetContextCreate(
					CurrentMemoryContext,
					"Leader Merge",
					ALLOCSET_DEFAULT_SIZES);
			old_ctx = MemoryContextSwitchTo(merge_ctx);

			/* Write single merged segment to index pages */
			merge_sink_init_pages(&sink, index);
			if (sink.writer.pages_allocated == 0)
				elog(ERROR, "merge: failed to allocate segment pages");
			segment_root = sink.writer.pages[0];

			tp_write_parallel_build_merge(
					&sink,
					sources,
					num_sources,
					total_docs,
					total_len,
					merged_field_stats);

			MemoryContextSwitchTo(old_ctx);

			/*
			 * Flush dirty buffers before updating the metapage,
			 * ensuring merged segment data is durable first.
			 */
			FlushRelationBuffers(index);

			/*
			 * Link as L0 head in metapage.  The merged segment's
			 * per-field statistics keep the metapage's running
			 * per-field totals equal to what a serial multi-field
			 * build would have accumulated via
			 * tp_build_flush_and_link().
			 */
			{
				Buffer			  metabuf;
				GenericXLogState *state;
				Page			  metapage;
				TpIndexMetaPage	  metap;

				metabuf = ReadBuffer(index, TP_METAPAGE_BLKNO);
				LockBuffer(metabuf, BUFFER_LOCK_EXCLUSIVE);

				state	 = GenericXLogStart(index);
				metapage = GenericXLogRegisterBuffer(state, metabuf, 0);
				metap	 = (TpIndexMetaPage)PageGetContents(metapage);

				metap->level_heads[0]  = segment_root;
				metap->level_counts[0] = 1;
				metap->total_docs	   = total_docs;
				metap->total_len	   = total_len;
				memcpy(metap->field_stats,
					   merged_field_stats,
					   shared->field_count * sizeof(TpFieldStats));

				GenericXLogFinish(state);
				UnlockReleaseBuffer(metabuf);
			}

			if (sink.writer.pages)
				pfree(sink.writer.pages);
			if (sink.page_index_pages)
				pfree(sink.page_index_pages);

			MemoryContextDelete(merge_ctx);
		}
		else
		{
			/* No segments at all — just update metapage stats */
			Buffer			  metabuf;
			GenericXLogState *state;
			Page			  metapage;
			TpIndexMetaPage	  metap;

			metabuf = ReadBuffer(index, TP_METAPAGE_BLKNO);
			LockBuffer(metabuf, BUFFER_LOCK_EXCLUSIVE);

			state	 = GenericXLogStart(index);
			metapage = GenericXLogRegisterBuffer(state, metabuf, 0);
			metap	 = (TpIndexMetaPage)PageGetContents(metapage);

			metap->total_docs = total_docs;
			metap->total_len  = total_len;

			GenericXLogFinish(state);
			UnlockReleaseBuffer(metabuf);
		}

		/*
		 * Close merge sources.  merge_source_close() frees term
		 * data and closes the underlying reader, so we only need
		 * to close readers that were not successfully wrapped in
		 * a source (e.g. empty segments that were skipped).
		 */
		for (i = 0; i < num_sources; i++)
			merge_source_close(&sources[i]);

		for (i = 0; i < total_segments; i++)
		{
			if (readers[i])
				tp_segment_close(readers[i]);
		}
		for (w = 0; w < launched; w++)
		{
			if (file_opened[w])
				BufFileClose(open_files[w]);
		}

		pfree(readers);
		pfree(sources);
		pfree(open_files);
		pfree(file_opened);
	}

	/* Wake workers so they can exit */
	pg_atomic_write_u32(&shared->phase2_ready, 1);
	ConditionVariableBroadcast(&shared->phase2_cv);

	/* Wait for all workers to complete */
	ConditionVariablePrepareToSleep(&shared->all_done_cv);
	while (pg_atomic_read_u32(&shared->workers_done) < (uint32)launched)
	{
		ConditionVariableTimedSleep(
				&shared->all_done_cv, 1000 /* ms */, PG_WAIT_EXTENSION);
	}
	ConditionVariableCancelSleep();
	WaitForParallelWorkersToFinish(pcxt);

	/* Build result */
	result				 = palloc0(sizeof(IndexBuildResult));
	result->heap_tuples	 = (double)total_docs;
	result->index_tuples = (double)total_docs;

	/* Cleanup */
	DestroyParallelContext(pcxt);
	ExitParallelMode();
#if PG_VERSION_NUM >= 180000
	UnregisterSnapshot(snapshot);
#endif

	return result;
}

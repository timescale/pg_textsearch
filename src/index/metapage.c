/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * metapage.c - Index metapage operations
 *
 * Handles metapage initialization, reading, and management. The metapage
 * stores index configuration, statistics, and segment chain heads.
 */
#include <postgres.h>

#include <access/genam.h>
#include <access/generic_xlog.h>
#include <miscadmin.h>
#include <nodes/pg_list.h>
#include <storage/bufmgr.h>
#include <storage/bufpage.h>
#include <utils/builtins.h>
#include <utils/memutils.h>
#include <utils/rel.h>

#include "constants.h"
#include "debug/injection.h"
#include "index/fields.h"
#include "index/metapage.h"
#include "index/resolve.h"
#include "segment/segment.h"

static Size
tp_legacy_config_size(Page page)
{
	/* Only the named v9 variant logged a complete schema/name pair.
	 * Never promote unlogged bytes from the free-space hole. */
	TpIndexMetaPage metap = (TpIndexMetaPage)PageGetContents(page);

	if (metap->version == TP_METAPAGE_VERSION_V9 &&
		((PageHeader)page)->pd_lower >=
				SizeOfPageHeaderData + TP_INDEX_METAPAGE_DATA_SIZE_V9_NAMED)
		return TP_INDEX_METAPAGE_DATA_SIZE_V9_NAMED;
	return TP_INDEX_METAPAGE_DATA_SIZE_V9;
}

static void
tp_metapage_init_legacy_dense(Relation index, TpIndexMetaPage metap)
{
	/*
	 * Pre-v10 pages persist the analyzer OID; prefer it over the mutable
	 * reloption name so a renamed text search configuration still works.
	 */
	memset(metap->field_stats, 0, sizeof(metap->field_stats));
	if (OidIsValid(metap->text_config_oid))
	{
		memset(metap->fields, 0, sizeof(metap->fields));
		metap->fields[0].input_type = index->rd_opcintype[0];
	}
	else
		tp_index_load_fields(index, metap->fields);
	metap->field_count					 = 1;
	metap->_field_padding				 = 0;
	metap->fields[0].text_config_oid	 = metap->text_config_oid;
	metap->field_stats[0].populated_docs = metap->total_docs;
	metap->field_stats[0].total_tokens	 = metap->total_len;
	metap->capabilities |= TP_METAPAGE_LEGACY_DENSE_STATS;
}

/*
 * Initialize Tapir index metapage
 */
void
tp_init_metapage(Relation index, Page page)
{
	TpIndexMetaPage metap;
	PageHeader		phdr;
	uint16			field_count;
	int				i;

	/*
	 * Initialize page with no special space - metapage uses page content area
	 */
	PageInit(page, BLCKSZ, 0);
	metap = (TpIndexMetaPage)PageGetContents(page);

	metap->magic			   = TP_METAPAGE_MAGIC;
	metap->version			   = TP_METAPAGE_VERSION;
	metap->total_docs		   = 0;
	metap->_unused_total_terms = 0;
	metap->total_len		   = 0;
	metap->root_blkno		   = InvalidBlockNumber;
	metap->_unused_docid_page  = InvalidBlockNumber;

	/* Initialize hierarchical segment levels */
	for (i = 0; i < TP_MAX_LEVELS; i++)
	{
		metap->level_heads[i]  = InvalidBlockNumber;
		metap->level_counts[i] = 0;
	}

	/*
	 * Memtable v2 chain: explicitly InvalidBlockNumber (=
	 * 0xFFFFFFFF) — NOT zero, since block 0 is the metapage
	 * itself.  See TP_METAPAGE_VERSION in constants.h.
	 */
	metap->memtable_head_blkno = InvalidBlockNumber;
	metap->memtable_tail_blkno = InvalidBlockNumber;
	metap->pending_free_head   = InvalidBlockNumber;
	metap->capabilities		   = TP_METAPAGE_ALL_DOCUMENTS_INDEXED;
	field_count				   = tp_index_field_count(index);
	tp_index_load_fields(index, metap->fields);
	for (i = 0; i < field_count; i++)
		tp_text_config_qualified_name(
				metap->fields[i].text_config_oid,
				&metap->configs[i].schema,
				&metap->configs[i].name);
	metap->field_count	   = field_count;
	metap->_field_padding  = 0;
	metap->text_config_oid = metap->fields[0].text_config_oid;

	/* Update page header to reflect that we've used space for metapage */
	phdr		   = (PageHeader)page;
	phdr->pd_lower = SizeOfPageHeaderData + sizeof(TpIndexMetaPageData);
}

void
tp_check_level_count_increment(TpIndexMetaPage metap, uint32 level)
{
	Assert(metap != NULL);

	if (level >= TP_MAX_LEVELS)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("invalid bm25 segment level %u", level)));

	if (metap->level_counts[level] >= tp_injected_segment_count_limit())
		ereport(ERROR,
				(errcode(ERRCODE_PROGRAM_LIMIT_EXCEEDED),
				 errmsg("bm25 segment count limit reached at level %u",
						level)));
}

static void
tp_validate_metapage_version(Relation index, TpIndexMetaPage metap)
{
	/* Validate magic number */
	if (metap->magic != TP_METAPAGE_MAGIC)
		elog(ERROR,
			 "Tapir index metapage is corrupted for index \"%s\": expected "
			 "magic "
			 "0x%08X, found 0x%08X",
			 RelationGetRelationName(index),
			 TP_METAPAGE_MAGIC,
			 metap->magic);

	/*
	 * Check version compatibility.
	 *
	 * v10 appends field descriptors/statistics.  v9 appends capability
	 * flags.  v8 and v7 are read-compatible; v7 is the on-disk memtable
	 * redesign (issue #374), while v8 adds pending_free_head.  v6 is
	 * read-compatible (issue #383): the layout is byte-identical up
	 * through level_counts[]; v7 only appends memtable_head_blkno and
	 * memtable_tail_blkno.
	 *
	 * v6 with a non-Invalid _unused_docid_page (formerly
	 * first_docid_page) is also accepted here.  It indicates
	 * either (a) the operator called bm25_spill_index() before
	 * the binary swap and the pointer is stale bookkeeping, or
	 * (b) v1.2.x was SIGKILL'd with in-flight documents in the
	 * chain and those documents are now lost.  We cannot
	 * distinguish those cases from the on-disk bytes alone, so
	 * the upgrade helper emits a client-visible WARNING (once,
	 * on first write) and PRESERVES the pointer as a durable
	 * marker; the scan path re-surfaces it via
	 * tp_warn_if_pending_docid() until a REINDEX clears it.
	 * Operators who suspect lost documents should REINDEX.
	 *
	 * v5 and earlier are not read-compatible and require
	 * REINDEX as before.
	 */
	if (metap->version != TP_METAPAGE_VERSION &&
		metap->version != TP_METAPAGE_VERSION_V9 &&
		metap->version != TP_METAPAGE_VERSION_V8 &&
		metap->version != TP_METAPAGE_VERSION_V7 &&
		metap->version != TP_METAPAGE_VERSION_V6)
	{
		ereport(ERROR,
				(errcode(ERRCODE_FEATURE_NOT_SUPPORTED),
				 errmsg("incompatible pg_textsearch index version for "
						"\"%s\": found %u, expected %u",
						RelationGetRelationName(index),
						metap->version,
						TP_METAPAGE_VERSION),
				 errhint("This index was created by a previous release of "
						 "pg_textsearch and uses an incompatible on-disk "
						 "format.  Run REINDEX INDEX %s to rebuild it.",
						 RelationGetRelationName(index))));
	}
}

TpIndexMetaPage
tp_metapage_copy_from_page(Relation index, Page page)
{
	TpIndexMetaPage metap = (TpIndexMetaPage)PageGetContents(page);
	TpIndexMetaPage result;

	Assert(RelationIsValid(index));
	Assert(page != NULL);

	tp_validate_metapage_version(index, metap);

	/*
	 * Note: a v6 metapage with a non-Invalid _unused_docid_page
	 * is accepted here as well — the operator-visible WARNING
	 * fires once, from tp_metapage_upgrade_to_current() on the
	 * first write, at the point we upgrade the page and preserve
	 * the pointer as a durable marker.  See the rationale block
	 * in that function.  The scan path re-surfaces the marker via
	 * tp_warn_if_pending_docid(); this function stays silent
	 * because it is on the hot read path.
	 */

	/*
	 * Copy metapage data to avoid buffer issues.  On v6 we only
	 * copy the v6-sized prefix and then explicitly initialize
	 * the v7-new fields, since the on-disk bytes at those
	 * offsets are unrelated (PageInit zero-fill, NOT
	 * InvalidBlockNumber = 0xFFFFFFFF).
	 */
	result = palloc0(sizeof(TpIndexMetaPageData));
	if (metap->version == TP_METAPAGE_VERSION)
	{
		/*
		 * field_count indexes the fixed fields[]/field_stats[] arrays, and
		 * GenericXLog replays only up to pd_lower, so a page whose used area
		 * stops short of the struct has an unreliable tail.
		 */
		if (metap->field_count == 0 || metap->field_count > INDEX_MAX_KEYS)
			ereport(ERROR,
					(errcode(ERRCODE_INDEX_CORRUPTED),
					 errmsg("corrupt pg_textsearch metapage for \"%s\": %s",
							RelationGetRelationName(index),
							"field count is out of range")));
		if ((Size)((PageHeader)page)->pd_lower <
			SizeOfPageHeaderData + sizeof(TpIndexMetaPageData))
			ereport(ERROR,
					(errcode(ERRCODE_INDEX_CORRUPTED),
					 errmsg("corrupt pg_textsearch metapage for \"%s\": %s",
							RelationGetRelationName(index),
							"field descriptor and statistics arrays are "
							"truncated")));

		memcpy(result, metap, sizeof(TpIndexMetaPageData));
		/* Legacy query consumers also address persisted key ordinal zero. */
		result->text_config_oid = result->fields[0].text_config_oid;
	}
	else if (metap->version == TP_METAPAGE_VERSION_V9)
	{
		memcpy(result, metap, tp_legacy_config_size(page));
		tp_metapage_init_legacy_dense(index, result);
	}
	else if (metap->version == TP_METAPAGE_VERSION_V8)
	{
		memcpy(result, metap, TP_INDEX_METAPAGE_DATA_SIZE_V8);
		result->capabilities = 0;
		tp_metapage_init_legacy_dense(index, result);
	}
	else if (metap->version == TP_METAPAGE_VERSION_V7)
	{
		/* v7 has memtable head/tail but no pending_free_head. */
		memcpy(result, metap, TP_INDEX_METAPAGE_DATA_SIZE_V7);
		result->pending_free_head = InvalidBlockNumber;
		result->capabilities	  = 0;
		tp_metapage_init_legacy_dense(index, result);
	}
	else
	{
		Assert(metap->version == TP_METAPAGE_VERSION_V6);
		memcpy(result, metap, TP_INDEX_METAPAGE_DATA_SIZE_V6);
		result->memtable_head_blkno = InvalidBlockNumber;
		result->memtable_tail_blkno = InvalidBlockNumber;
		result->pending_free_head	= InvalidBlockNumber;
		result->capabilities		= 0;
		tp_metapage_init_legacy_dense(index, result);
	}

	return result;
}

/*
 * Get Tapir index metapage
 */
TpIndexMetaPage
tp_get_metapage(Relation index)
{
	Buffer			buf;
	Page			page;
	TpIndexMetaPage result;

	if (!RelationIsValid(index))
		elog(ERROR, "invalid relation passed to tp_get_metapage");

	buf = ReadBuffer(index, TP_METAPAGE_BLKNO);
	if (!BufferIsValid(buf))
		elog(ERROR,
			 "failed to read metapage buffer for BM25 index \"%s\"",
			 RelationGetRelationName(index));

	LockBuffer(buf, BUFFER_LOCK_SHARE);
	page   = BufferGetPage(buf);
	result = tp_metapage_copy_from_page(index, page);
	UnlockReleaseBuffer(buf);
	return result;
}

/*
 * Read memtable_head_blkno from a metapage buffer page in a
 * version-tolerant way (issue #383).  See header for contract.
 */
BlockNumber
tp_metapage_read_memtable_head(Page page)
{
	TpIndexMetaPage metap = (TpIndexMetaPage)PageGetContents(page);

	if (metap->version == TP_METAPAGE_VERSION_V6)
		return InvalidBlockNumber;

	return metap->memtable_head_blkno;
}

/*
 * Read memtable_tail_blkno from a metapage buffer page in a
 * version-tolerant way (issue #383).  See header for contract.
 */
BlockNumber
tp_metapage_read_memtable_tail(Page page)
{
	TpIndexMetaPage metap = (TpIndexMetaPage)PageGetContents(page);

	if (metap->version == TP_METAPAGE_VERSION_V6)
		return InvalidBlockNumber;

	return metap->memtable_tail_blkno;
}

/*
 * In-place upgrade of read-compatible metapages.  See header for
 * caller contract.  No-op when the page is already current.
 */
void
tp_metapage_upgrade_to_current(Relation index, Page page)
{
	TpIndexMetaPage metap;
	PageHeader		phdr;

	metap = (TpIndexMetaPage)PageGetContents(page);

	if (metap->version == TP_METAPAGE_VERSION)
		return;

	if (metap->version != TP_METAPAGE_VERSION_V6 &&
		metap->version != TP_METAPAGE_VERSION_V9 &&
		metap->version != TP_METAPAGE_VERSION_V7 &&
		metap->version != TP_METAPAGE_VERSION_V8)
		ereport(ERROR,
				(errcode(ERRCODE_DATA_CORRUPTED),
				 errmsg("pg_textsearch: cannot upgrade metapage "
						"with unknown version %u",
						metap->version),
				 errhint("Caller must validate the metapage version "
						 "via tp_get_metapage() before calling "
						 "tp_metapage_upgrade_to_current().")));

	/*
	 * v6 lacks the memtable chain fields and may carry a stale
	 * docid pointer; v7 already has the chain fields.  Only the
	 * v6 path initializes memtable head/tail and inspects the
	 * legacy docid pointer.
	 */
	if (metap->version == TP_METAPAGE_VERSION_V6)
	{
		BlockNumber orphan_docid_page = metap->_unused_docid_page;

		metap->memtable_head_blkno = InvalidBlockNumber;
		metap->memtable_tail_blkno = InvalidBlockNumber;

		if (BlockNumberIsValid(orphan_docid_page) && !RecoveryInProgress())
			ereport(WARNING,
					(errmsg("pg_textsearch: upgraded index \"%s\" "
							"from a pre-v1.3 on-disk format that may "
							"have held unspilled documents",
							RelationGetRelationName(index)),
					 errdetail(
							 "The pre-v1.3 docid chain (first page "
							 "%u) replayed in-flight documents from "
							 "the heap on restart; v1.3+ has no "
							 "equivalent, so any documents not "
							 "spilled before the binary swap are "
							 "absent from the index.",
							 orphan_docid_page),
					 errhint("Run \"REINDEX INDEX %s;\" to rebuild "
							 "from the table and clear this warning.",
							 RelationGetRelationName(index))));

		/*
		 * Preserve orphan_docid_page as a durable "results may be
		 * incomplete" marker.  It rides through v8 in the
		 * _unused_docid_page slot and is re-surfaced to clients on
		 * the scan path (at most once per session) by
		 * tp_warn_if_pending_docid() until a REINDEX rebuilds the
		 * index from the heap and clears it.  Do NOT reset it to
		 * InvalidBlockNumber here.
		 */
	}

	if (metap->version < TP_METAPAGE_VERSION_V8)
		metap->pending_free_head = InvalidBlockNumber;

	if (metap->version < TP_METAPAGE_VERSION_V9)
		metap->capabilities = 0;

	{
		Size prefix = tp_legacy_config_size(page);

		memset((char *)metap + prefix, 0, sizeof(*metap) - prefix);
	}
	tp_metapage_init_legacy_dense(index, metap);

	metap->version = TP_METAPAGE_VERSION;

	/*
	 * Bump pd_lower so every newly-included field is inside the
	 * "used" area; GenericXLog skips the [pd_lower, pd_upper) hole
	 * and would otherwise zero the new fields on replay.
	 */
	{
		Size current_pd_lower = SizeOfPageHeaderData +
								sizeof(TpIndexMetaPageData);
		phdr = (PageHeader)page;
		if (phdr->pd_lower < current_pd_lower)
			phdr->pd_lower = current_pd_lower;
	}
}

PG_FUNCTION_INFO_V1(tp_test_force_legacy_dense_v9);

Datum
tp_test_force_legacy_dense_v9(PG_FUNCTION_ARGS)
{
	char			 *index_name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	Oid				  index_oid;
	Relation		  index;
	Buffer			  buf;
	Page			  page;
	PageHeader		  phdr;
	GenericXLogState *state;
	TpIndexMetaPage	  metap;

	index_oid = tp_resolve_index_name_shared(index_name);
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("index \"%s\" not found", index_name)));

	index = index_open(index_oid, RowExclusiveLock);
	if (tp_index_field_count(index) != 1)
		ereport(ERROR,
				(errcode(ERRCODE_INVALID_PARAMETER_VALUE),
				 errmsg("legacy dense v9 fixture requires a single-key "
						"index")));

	buf = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);

	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buf, GENERIC_XLOG_FULL_IMAGE);
	metap = (TpIndexMetaPage)PageGetContents(page);
	phdr  = (PageHeader)page;

	if (metap->version != TP_METAPAGE_VERSION)
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("legacy dense v9 fixture requires a v%u metapage",
						TP_METAPAGE_VERSION)));

	memset(metap->fields, 0, sizeof(metap->fields));
	memset(metap->field_stats, 0, sizeof(metap->field_stats));
	metap->field_count	  = 0;
	metap->_field_padding = 0;
	metap->capabilities &= ~TP_METAPAGE_LEGACY_DENSE_STATS;
	metap->version = TP_METAPAGE_VERSION_V9;
	phdr->pd_lower = SizeOfPageHeaderData + TP_INDEX_METAPAGE_DATA_SIZE_V9;

	GenericXLogFinish(state);
	UnlockReleaseBuffer(buf);
	index_close(index, RowExclusiveLock);

	PG_RETURN_INT32(TP_METAPAGE_VERSION_V9);
}

/*
 * Replace the whole metapage image (contents plus pd_lower).
 *
 * Test-only.  The corruption fixture below writes states the production
 * writers never produce so the read path's fail-closed checks can be
 * proven from SQL, and then puts the original bytes back.  The restore
 * has to rewrite the full image, not just the corrupted scalars: a
 * write that lowers pd_lower makes GenericXLog treat the rest of the
 * page as a hole and zero it, which would otherwise drop the field
 * descriptors and statistics permanently.
 */
static void
tp_test_write_metapage_image(
		Relation index, const TpIndexMetaPageData *in, uint16 pd_lower)
{
	Buffer			  buf;
	Page			  page;
	GenericXLogState *state;

	buf = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);

	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buf, GENERIC_XLOG_FULL_IMAGE);

	memcpy(PageGetContents(page), in, sizeof(*in));
	((PageHeader)page)->pd_lower = pd_lower;

	GenericXLogFinish(state);
	UnlockReleaseBuffer(buf);
}

static void
tp_test_read_metapage(void *index)
{
	pfree(tp_get_metapage((Relation)index));
}

PG_FUNCTION_INFO_V1(bm25_test_metapage_corruption);

/*
 * Corrupt one piece of the v10 field metadata, confirm tp_get_metapage()
 * rejects the page with ERRCODE_INDEX_CORRUPTED, then restore the
 * original bytes so the index stays usable for the rest of the test.
 */
Datum
bm25_test_metapage_corruption(PG_FUNCTION_ARGS)
{
	char			   *index_name = text_to_cstring(PG_GETARG_TEXT_PP(0));
	char			   *case_name  = text_to_cstring(PG_GETARG_TEXT_PP(1));
	Oid					index_oid;
	Relation			index;
	TpIndexMetaPageData saved;
	TpIndexMetaPageData corrupt;
	uint16				saved_pd_lower;
	uint16				corrupt_pd_lower;
	char			   *result;
	Buffer				buf;
	Page				page;

	index_oid = tp_resolve_index_name_shared(index_name);
	if (!OidIsValid(index_oid))
		ereport(ERROR,
				(errcode(ERRCODE_UNDEFINED_OBJECT),
				 errmsg("index \"%s\" not found", index_name)));

	index = index_open(index_oid, RowExclusiveLock);

	buf = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buf, BUFFER_LOCK_SHARE);
	page = BufferGetPage(buf);
	memcpy(&saved, PageGetContents(page), sizeof(saved));
	saved_pd_lower = ((PageHeader)page)->pd_lower;
	UnlockReleaseBuffer(buf);

	if (saved.version != TP_METAPAGE_VERSION)
	{
		index_close(index, RowExclusiveLock);
		ereport(ERROR,
				(errcode(ERRCODE_OBJECT_NOT_IN_PREREQUISITE_STATE),
				 errmsg("metapage corruption fixture requires a v%u metapage",
						TP_METAPAGE_VERSION)));
	}

	memcpy(&corrupt, &saved, sizeof(corrupt));
	corrupt_pd_lower = saved_pd_lower;

	if (strcmp(case_name, "field_count_zero") == 0)
		corrupt.field_count = 0;
	else if (strcmp(case_name, "field_count_overflow") == 0)
		corrupt.field_count = (uint16)INDEX_MAX_KEYS + 1;
	else if (strcmp(case_name, "truncated_fields") == 0)
		corrupt_pd_lower = SizeOfPageHeaderData + sizeof(TpIndexMetaPageData) -
						   1;
	else
	{
		index_close(index, RowExclusiveLock);
		PG_RETURN_TEXT_P(cstring_to_text(psprintf(
				"FAIL: unknown metapage corruption case '%s'", case_name)));
	}

	tp_test_write_metapage_image(index, &corrupt, corrupt_pd_lower);

	result = tp_test_expect_sqlstate(
			tp_test_read_metapage, index, ERRCODE_INDEX_CORRUPTED);

	/* Restore the page before anything else can read it. */
	tp_test_write_metapage_image(index, &saved, saved_pd_lower);

	index_close(index, RowExclusiveLock);

	PG_RETURN_TEXT_P(cstring_to_text(result));
}

/*
 * Per-backend set of index OIDs already inspected for the
 * "results may be incomplete" marker this session.  Lives in
 * TopMemoryContext so it survives the transient scan contexts.  An OID
 * is recorded on the FIRST inspection regardless of outcome, so a
 * clean index costs at most one metapage read per session and a marked
 * index warns at most once -- neither floods a plan that reopens the
 * scan many times (e.g. the inner side of a nested loop).
 */
static List *tp_pending_docid_seen = NIL;

/*
 * tp_warn_if_pending_docid
 *
 * Read-path guard for the pre-v1.3 upgrade marker.  When a pre-v1.3
 * index was upgraded while it still carried unspilled documents,
 * tp_metapage_upgrade_to_current() preserves the legacy docid pointer
 * in _unused_docid_page as a durable "results may be incomplete"
 * marker.  This helper surfaces that marker to the client as a WARNING
 * on the scan path, so read-only workloads -- which never trigger the
 * write-path upgrade WARNING -- still learn that a REINDEX is needed.
 *
 * Inspects the metapage at most once per index per backend session
 * (see tp_pending_docid_seen).  Runs during recovery too: a hot
 * standby serving reads against an upgraded primary must still see the
 * advisory, even though the REINDEX that clears it has to run on the
 * primary.
 */
void
tp_warn_if_pending_docid(Relation index)
{
	Oid				index_oid = RelationGetRelid(index);
	TpIndexMetaPage metap;
	BlockNumber		marker;
	MemoryContext	old;

	if (list_member_oid(tp_pending_docid_seen, index_oid))
		return;

	metap  = tp_get_metapage(index);
	marker = metap->_unused_docid_page;
	pfree(metap);

	/*
	 * Record the index before (possibly) warning so a clean index is
	 * never re-read and a marked index warns only once this session.
	 */
	old					  = MemoryContextSwitchTo(TopMemoryContext);
	tp_pending_docid_seen = lappend_oid(tp_pending_docid_seen, index_oid);
	MemoryContextSwitchTo(old);

	if (!BlockNumberIsValid(marker))
		return;

	ereport(WARNING,
			(errmsg("pg_textsearch: index \"%s\" may return "
					"incomplete results after upgrade from a "
					"pre-v1.3 on-disk format",
					RelationGetRelationName(index)),
			 errhint("Some documents inserted before the "
					 "upgrade may be missing. Run \"REINDEX "
					 "INDEX %s;\" to rebuild from the table and "
					 "clear this warning.",
					 RelationGetRelationName(index))));
}

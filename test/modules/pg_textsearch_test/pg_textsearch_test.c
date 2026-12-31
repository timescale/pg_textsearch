#include <postgres.h>

#include <access/genam.h>
#include <access/generic_xlog.h>
#include <catalog/namespace.h>
#include <executor/spi.h>
#include <fmgr.h>
#include <miscadmin.h>
#include <nodes/primnodes.h>
#include <nodes/readfuncs.h>
#include <storage/bufmgr.h>
#include <storage/freespace.h>
#include <sys/mman.h>
#include <unistd.h>
#include <utils/builtins.h>
#include <utils/injection_point.h>
#include <utils/lsyscache.h>
#include <utils/plancache.h>
#include <varatt.h>

#include "constants.h"
#include "debug/injection.h"
#include "index/metapage.h"
#include "memtable/page.h"
#include "segment/format.h"
#include "segment/tombstone.h"
#include "types/query.h"

PG_MODULE_MAGIC;

PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_cancel);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_panic);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_worker_panic);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_dsm_failure);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_segment_limit);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_reclaim_horizon_hold);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_legacy_segment);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_v5_segment_total_len);
PG_FUNCTION_INFO_V1(pg_textsearch_test_attach_vacuum_total_len);
PG_FUNCTION_INFO_V1(pg_textsearch_test_set_tombstone_link);
PG_FUNCTION_INFO_V1(pg_textsearch_test_corrupt_segment);
PG_FUNCTION_INFO_V1(pg_textsearch_test_set_text_config);
PG_FUNCTION_INFO_V1(pg_textsearch_test_move_level);
PG_FUNCTION_INFO_V1(pg_textsearch_test_segment_data_page);
PG_FUNCTION_INFO_V1(pg_textsearch_test_retired_header);
PG_FUNCTION_INFO_V1(pg_textsearch_test_swap_page_prefix);
PG_FUNCTION_INFO_V1(pg_textsearch_test_page_free_space);
PG_FUNCTION_INFO_V1(pg_textsearch_test_interrupt_holdoff_count);

Datum
pg_textsearch_test_interrupt_holdoff_count(PG_FUNCTION_ARGS)
{
	PG_RETURN_INT64((int64)(uint32)InterruptHoldoffCount);
}

Datum
pg_textsearch_test_move_level(PG_FUNCTION_ARGS)
{
	Relation		  index;
	int				  from = PG_GETARG_INT32(1);
	int				  to   = PG_GETARG_INT32(2);
	Buffer			  buffers[MAX_GENERIC_XLOG_PAGES];
	uint32			  count;
	BlockNumber		  root;
	TpIndexMetaPage	  meta;
	GenericXLogState *state;
	Page			  copy;

	if (!superuser())
		elog(ERROR, "must be superuser to move test segments");
	if (from < 0 || from >= TP_MAX_LEVELS || to < 0 || to >= TP_MAX_LEVELS ||
		from == to)
		elog(ERROR, "invalid test levels");
	index	   = index_open(PG_GETARG_OID(0), AccessExclusiveLock);
	buffers[0] = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buffers[0], BUFFER_LOCK_EXCLUSIVE);
	meta = (TpIndexMetaPage)PageGetContents(BufferGetPage(buffers[0]));
	if (meta->magic != TP_METAPAGE_MAGIC ||
		meta->version != TP_METAPAGE_VERSION)
		elog(ERROR, "expected a current BM25 metapage");
	count = meta->level_counts[from];
	if (count == 0 || count >= MAX_GENERIC_XLOG_PAGES ||
		meta->level_counts[to] != 0)
		elog(ERROR, "expected a short source chain and empty destination");
	root = meta->level_heads[from];
	for (uint32 i = 1; i <= count; i++)
	{
		TpSegmentHeader *header;

		buffers[i] = ReadBuffer(index, root);
		LockBuffer(buffers[i], BUFFER_LOCK_EXCLUSIVE);
		header = (TpSegmentHeader *)PageGetContents(BufferGetPage(buffers[i]));
		if (header->magic != TP_SEGMENT_MAGIC ||
			header->version != TP_SEGMENT_FORMAT_VERSION ||
			header->level != (uint32)from)
			elog(ERROR, "expected a current segment on the source level");
		root = header->next_segment;
	}
	if (BlockNumberIsValid(root))
		elog(ERROR, "unexpected test segment chain tail");
	state					 = GenericXLogStart(index);
	copy					 = GenericXLogRegisterBuffer(state, buffers[0], 0);
	meta					 = (TpIndexMetaPage)PageGetContents(copy);
	meta->level_heads[to]	 = meta->level_heads[from];
	meta->level_counts[to]	 = meta->level_counts[from];
	meta->level_heads[from]	 = InvalidBlockNumber;
	meta->level_counts[from] = 0;
	for (uint32 i = 1; i <= count; i++)
	{
		copy = GenericXLogRegisterBuffer(state, buffers[i], 0);
		((TpSegmentHeader *)PageGetContents(copy))->level = (uint32)to;
	}
	GenericXLogFinish(state);
	for (uint32 i = 0; i <= count; i++)
		UnlockReleaseBuffer(buffers[i]);
	index_close(index, AccessExclusiveLock);
	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_set_text_config(PG_FUNCTION_ARGS)
{
	Oid				  index_oid	 = PG_GETARG_OID(0);
	Oid				  config_oid = PG_GETARG_OID(1);
	bool			  legacy	 = PG_GETARG_BOOL(2);
	Relation		  index;
	Buffer			  buffer;
	GenericXLogState *state;
	Page			  page;
	TpIndexMetaPage	  metap;

	if (!superuser())
		ereport(ERROR,
				(errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
				 errmsg("must be superuser to set test text configuration")));

	index  = index_open(index_oid, AccessExclusiveLock);
	buffer = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buffer, BUFFER_LOCK_EXCLUSIVE);
	metap = (TpIndexMetaPage)PageGetContents(BufferGetPage(buffer));
	if (metap->magic != TP_METAPAGE_MAGIC ||
		metap->version != TP_METAPAGE_VERSION)
		elog(ERROR, "expected a current BM25 metapage");

	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buffer, GENERIC_XLOG_FULL_IMAGE);
	metap = (TpIndexMetaPage)PageGetContents(page);
	metap->text_config_oid = config_oid;
	for (int i = 0; i < metap->field_count; i++)
		metap->fields[i].text_config_oid = config_oid;
	if (legacy)
	{
		if (metap->field_count != 1)
			elog(ERROR, "expected a single-key legacy index");
		memset(metap->configs, 0, sizeof(metap->configs));
	}
	GenericXLogFinish(state);

	UnlockReleaseBuffer(buffer);
	index_close(index, AccessExclusiveLock);
	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_set_tombstone_link(PG_FUNCTION_ARGS)
{
	Oid				  index_oid = PG_GETARG_OID(0);
	bool			  at_head	= PG_GETARG_BOOL(1);
	int64			  block		= PG_GETARG_INT64(2);
	Relation		  index;
	Buffer			  buf;
	Page			  page;
	TpIndexMetaPage	  metap;
	BlockNumber		  head;
	GenericXLogState *state;

	if (!superuser())
		elog(ERROR, "must be superuser to corrupt a tombstone link");
	if (block < 0 || block > MaxBlockNumber)
		elog(ERROR, "invalid test block number");

	index = index_open(index_oid, AccessExclusiveLock);
	buf	  = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
	metap = (TpIndexMetaPage)PageGetContents(BufferGetPage(buf));
	if (metap->magic != TP_METAPAGE_MAGIC ||
		metap->version != TP_METAPAGE_VERSION)
		elog(ERROR, "expected a current BM25 metapage");
	head = metap->pending_free_head;
	if (head == InvalidBlockNumber)
		elog(ERROR, "expected a nonempty tombstone chain");

	if (!at_head)
	{
		TpTombstonePage t;

		UnlockReleaseBuffer(buf);
		buf = ReadBuffer(index, head);
		LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
		t = tp_tombstone_page(BufferGetPage(buf));
		if (t->magic != TP_TOMBSTONE_MAGIC ||
			t->next_page != InvalidBlockNumber)
			elog(ERROR, "expected a single tombstone page");
	}

	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buf, GENERIC_XLOG_FULL_IMAGE);
	if (at_head)
		((TpIndexMetaPage)PageGetContents(page))->pending_free_head =
				(BlockNumber)block;
	else
		tp_tombstone_page(page)->next_page = (BlockNumber)block;
	GenericXLogFinish(state);
	UnlockReleaseBuffer(buf);
	index_close(index, AccessExclusiveLock);
	PG_RETURN_VOID();
}

/*
 * Corrupt the first level-0 segment: either add one to its header's page
 * count, so its page index ends early, or clear the magic of its first
 * page index page.
 */
Datum
pg_textsearch_test_corrupt_segment(PG_FUNCTION_ARGS)
{
	Oid				  index_oid	 = PG_GETARG_OID(0);
	bool			  page_count = PG_GETARG_BOOL(1);
	Relation		  index;
	Buffer			  buf;
	Page			  page;
	TpIndexMetaPage	  metap;
	TpSegmentHeader	 *header;
	BlockNumber		  root;
	BlockNumber		  page_index;
	GenericXLogState *state;

	if (!superuser())
		elog(ERROR, "must be superuser to corrupt a segment");

	index = index_open(index_oid, AccessExclusiveLock);
	buf	  = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buf, BUFFER_LOCK_SHARE);
	metap = (TpIndexMetaPage)PageGetContents(BufferGetPage(buf));
	if (metap->magic != TP_METAPAGE_MAGIC ||
		metap->version != TP_METAPAGE_VERSION)
		elog(ERROR, "expected a current BM25 metapage");
	root = metap->level_heads[0];
	UnlockReleaseBuffer(buf);
	if (root == InvalidBlockNumber)
		elog(ERROR, "expected a level-0 segment");

	buf = ReadBuffer(index, root);
	LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
	header = (TpSegmentHeader *)PageGetContents(BufferGetPage(buf));
	if (header->magic != TP_SEGMENT_MAGIC ||
		header->version != TP_SEGMENT_FORMAT_VERSION)
		elog(ERROR, "expected a current segment header");
	page_index = header->page_index;

	if (!page_count)
	{
		UnlockReleaseBuffer(buf);
		buf = ReadBuffer(index, page_index);
		LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
	}

	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buf, GENERIC_XLOG_FULL_IMAGE);
	if (page_count)
		((TpSegmentHeader *)PageGetContents(page))->num_pages++;
	else
		((TpPageIndexSpecial *)PageGetSpecialPointer(page))->magic = 0;
	GenericXLogFinish(state);
	UnlockReleaseBuffer(buf);
	index_close(index, AccessExclusiveLock);
	PG_RETURN_VOID();
}

/* Second page of the level-0 segment: the first page after its header. */
Datum
pg_textsearch_test_segment_data_page(PG_FUNCTION_ARGS)
{
	Relation		 index;
	Buffer			 buf;
	TpIndexMetaPage	 metap;
	TpSegmentHeader *header;
	BlockNumber		 root;
	BlockNumber		 page_index;
	BlockNumber		 result;

	if (!superuser())
		elog(ERROR, "must be superuser to inspect segment pages");

	index = index_open(PG_GETARG_OID(0), AccessShareLock);
	buf	  = ReadBuffer(index, TP_METAPAGE_BLKNO);
	LockBuffer(buf, BUFFER_LOCK_SHARE);
	metap = (TpIndexMetaPage)PageGetContents(BufferGetPage(buf));
	if (metap->magic != TP_METAPAGE_MAGIC ||
		metap->version != TP_METAPAGE_VERSION)
		elog(ERROR, "expected a current BM25 metapage");
	root = metap->level_heads[0];
	UnlockReleaseBuffer(buf);
	if (root == InvalidBlockNumber)
		elog(ERROR, "expected a level-0 segment");

	buf = ReadBuffer(index, root);
	LockBuffer(buf, BUFFER_LOCK_SHARE);
	header = (TpSegmentHeader *)PageGetContents(BufferGetPage(buf));
	if (header->magic != TP_SEGMENT_MAGIC ||
		header->version != TP_SEGMENT_FORMAT_VERSION || header->num_pages < 2)
		elog(ERROR, "expected a current multi-page segment");
	page_index = header->page_index;
	UnlockReleaseBuffer(buf);

	buf = ReadBuffer(index, page_index);
	LockBuffer(buf, BUFFER_LOCK_SHARE);
	result = ((BlockNumber *)((char *)BufferGetPage(buf) +
							  SizeOfPageHeaderData))[1];
	UnlockReleaseBuffer(buf);
	index_close(index, AccessShareLock);
	PG_RETURN_INT64((int64)result);
}

/* Contents prefix of a retired memtable page with an old horizon. */
Datum
pg_textsearch_test_retired_header(PG_FUNCTION_ARGS)
{
	bytea *result = palloc(VARHDRSZ + sizeof(TpMemtablePageHeader));
	TpMemtablePageHeader hdr;

	/* VARDATA is not aligned for the header; build it separately. */
	memset(&hdr, 0, sizeof(hdr));
	hdr.magic	   = TP_MEMTABLE_PAGE_MAGIC;
	hdr.version	   = TP_MEMTABLE_PAGE_VERSION;
	hdr.flags	   = TP_MEMTABLE_PAGE_FLAG_DEAD;
	hdr.next_block = InvalidBlockNumber;
	hdr.dead_fxid =
			FullTransactionIdFromEpochAndXid(0, FirstNormalTransactionId);
	SET_VARSIZE(result, VARHDRSZ + sizeof(TpMemtablePageHeader));
	memcpy(VARDATA(result), &hdr, sizeof(hdr));
	PG_RETURN_BYTEA_P(result);
}

/* Replace the start of a page's contents and return the previous bytes. */
Datum
pg_textsearch_test_swap_page_prefix(PG_FUNCTION_ARGS)
{
	BlockNumber		  blkno	 = (BlockNumber)PG_GETARG_INT64(1);
	bytea			 *prefix = PG_GETARG_BYTEA_PP(2);
	Size			  len	 = VARSIZE_ANY_EXHDR(prefix);
	bytea			 *old;
	Relation		  index;
	Buffer			  buf;
	GenericXLogState *state;
	Page			  page;

	if (!superuser())
		elog(ERROR, "must be superuser to modify index pages");
	if (len == 0 || len > BLCKSZ - MAXALIGN(SizeOfPageHeaderData))
		elog(ERROR, "invalid page prefix length");

	index = index_open(PG_GETARG_OID(0), AccessExclusiveLock);
	if (blkno == TP_METAPAGE_BLKNO ||
		blkno >= RelationGetNumberOfBlocks(index))
		elog(ERROR, "invalid index block %u", blkno);
	buf = ReadBuffer(index, blkno);
	LockBuffer(buf, BUFFER_LOCK_EXCLUSIVE);
	old = palloc(VARHDRSZ + len);
	SET_VARSIZE(old, VARHDRSZ + len);
	memcpy(VARDATA(old), PageGetContents(BufferGetPage(buf)), len);

	state = GenericXLogStart(index);
	page  = GenericXLogRegisterBuffer(state, buf, GENERIC_XLOG_FULL_IMAGE);
	memcpy(PageGetContents(page), VARDATA_ANY(prefix), len);
	GenericXLogFinish(state);
	UnlockReleaseBuffer(buf);
	index_close(index, AccessExclusiveLock);
	PG_RETURN_BYTEA_P(old);
}

Datum
pg_textsearch_test_page_free_space(PG_FUNCTION_ARGS)
{
	Relation index = index_open(PG_GETARG_OID(0), AccessShareLock);
	Size	 avail;

	avail = GetRecordedFreeSpace(index, (BlockNumber)PG_GETARG_INT64(1));
	index_close(index, AccessShareLock);
	PG_RETURN_INT32((int32)avail);
}

Datum
pg_textsearch_test_attach_cancel(PG_FUNCTION_ARGS)
{
	TpInjectionCondition condition = {.pid = MyProcPid};

	InjectionPointAttach(
			text_to_cstring(PG_GETARG_TEXT_PP(0)),
			"pg_textsearch",
			"tp_injection_cancel",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_panic(PG_FUNCTION_ARGS)
{
	TpInjectionCondition condition = {.pid = MyProcPid};
	const char			*point	   = TP_INJECTION_AFTER_SPILL_FINALIZE;

	if (!PG_ARGISNULL(0))
		point = text_to_cstring(PG_GETARG_TEXT_PP(0));

	InjectionPointAttach(
			point,
			"pg_textsearch",
			"tp_injection_panic",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_worker_panic(PG_FUNCTION_ARGS)
{
	TpInjectionCondition condition = {.pid = MyProcPid, .worker_only = true};
	const char			*point	   = TP_INJECTION_AFTER_SPILL_FINALIZE;

	if (!PG_ARGISNULL(0))
		point = text_to_cstring(PG_GETARG_TEXT_PP(0));

	InjectionPointAttach(
			point,
			"pg_textsearch",
			"tp_injection_panic",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_dsm_failure(PG_FUNCTION_ARGS)
{
	TpInjectionDsmFailure condition = {
			.pid		   = MyProcPid,
			.lose_resowner = PG_GETARG_BOOL(1),
	};

	InjectionPointAttach(
			text_to_cstring(PG_GETARG_TEXT_PP(0)),
			"pg_textsearch",
			"tp_injection_dsm_failure",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_segment_limit(PG_FUNCTION_ARGS)
{
	TpInjectionSegmentCountLimit condition =
			{.pid = MyProcPid, .limit = PG_GETARG_INT32(0)};

	if (condition.limit < 1 || condition.limit > PG_UINT16_MAX)
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("segment count limit must be between 1 and %u",
						PG_UINT16_MAX)));

	InjectionPointAttach(
			TP_INJECTION_SEGMENT_COUNT_LIMIT,
			"pg_textsearch",
			"tp_injection_segment_count_limit",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_reclaim_horizon_hold(PG_FUNCTION_ARGS)
{
	TpInjectionCondition condition = {.pid = MyProcPid};

	InjectionPointAttach(
			TP_INJECTION_RECLAIM_HORIZON,
			"pg_textsearch",
			"tp_injection_reclaim_horizon_hold",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

/* Return the hinted datum from the direct Limit -> IndexScan under test. */
static TpQuery *
test_plan_query(PlannedStmt *stmt)
{
	IndexScan *scan;
	OpExpr	  *op;
	Const	  *value;

	if (!IsA(stmt->planTree, Limit) ||
		!IsA(stmt->planTree->lefttree, IndexScan))
		elog(ERROR, "expected Limit over IndexScan");
	scan = (IndexScan *)stmt->planTree->lefttree;
	if (list_length(scan->indexorderby) != 1)
		elog(ERROR, "expected one index ordering expression");
	op = castNode(OpExpr, linitial(scan->indexorderby));
	if (list_length(op->args) != 2 || !IsA(lsecond(op->args), Const))
		elog(ERROR, "expected a query constant");
	value = castNode(Const, lsecond(op->args));
	if (value->constisnull || value->constbyval || value->constlen != -1)
		elog(ERROR, "expected a variable-length query constant");
	return (TpQuery *)DatumGetPointer(value->constvalue);
}

PG_FUNCTION_INFO_V1(pg_textsearch_test_query_hint_roundtrip);

Datum
pg_textsearch_test_query_hint_roundtrip(PG_FUNCTION_ARGS)
{
	char		   *sql		   = text_to_cstring(PG_GETARG_TEXT_PP(0));
	int64			expected_k = PG_GETARG_INT64(1);
	SPIPlanPtr		prepared;
	CachedPlan	   *cached;
	PlannedStmt	   *stmt;
	TpQuery		   *query;
	TpQuery		   *copied;
	TpQuery		   *restored;
	TpQuerySeedHint hint;
	TpQuerySeedHint canonical;
	Size			base;
	bool			valid;

	SPI_connect();
	prepared = SPI_prepare(sql, 0, NULL);
	if (prepared == NULL)
		elog(ERROR, "could not prepare hint test query");
	cached = SPI_plan_get_cached_plan(prepared);
	if (cached == NULL || list_length(cached->stmt_list) != 1)
		elog(ERROR, "expected one cached statement");
	stmt  = linitial_node(PlannedStmt, cached->stmt_list);
	query = test_plan_query(stmt);
	if (!(query->flags & TPQUERY_FLAG_SEED_HINT) ||
		VARSIZE(query) < offsetof(TpQuery, data) + sizeof(hint))
		elog(ERROR, "expected a complete seed hint");
	base = VARSIZE(query) - sizeof(hint);
	memcpy(&hint, (char *)query + base, sizeof(hint));
	memset(&canonical, 0, sizeof(canonical));
	canonical.magic		  = TPQUERY_SEED_HINT_MAGIC;
	canonical.k			  = expected_k;
	canonical.selectivity = hint.selectivity;

	copied	 = test_plan_query(copyObject(stmt));
	restored = test_plan_query(stringToNode(nodeToString(stmt)));
	valid	 = hint.selectivity > 0 && hint.selectivity < 1 &&
			memcmp(&hint, &canonical, sizeof(hint)) == 0 &&
			VARSIZE(query) == VARSIZE(copied) &&
			VARSIZE(query) == VARSIZE(restored) &&
			memcmp(query, copied, VARSIZE(query)) == 0 &&
			memcmp(query, restored, VARSIZE(query)) == 0;
	/* SPI_prepare produces an unsaved plan: no ResourceOwner reference. */
	ReleaseCachedPlan(cached, NULL);
	SPI_freeplan(prepared);
	SPI_finish();
	PG_RETURN_BOOL(valid);
}

PG_FUNCTION_INFO_V1(pg_textsearch_test_query_truncate);

/*
 * Give a BM25 query truncated to `size` bytes to its output function or,
 * with a third argument, to that function together with the intact value.
 * The copy ends where a PROT_NONE page begins, so a read past the datum
 * faults instead of silently seeing neighbouring memory.  Keeping int32
 * alignment leaves at most three readable slack bytes.
 */
Datum
pg_textsearch_test_query_truncate(PG_FUNCTION_ARGS)
{
	Oid				type = get_fn_expr_argtype(fcinfo->flinfo, 0);
	int32			size = PG_GETARG_INT32(1);
	Size			page = (Size)sysconf(_SC_PAGESIZE);
	struct varlena *query;
	char		   *map;
	struct varlena *copy;
	const char	   *out = NULL;
	Oid				output;
	bool			is_varlena;

	if (type != TypenameGetTypid("bm25query") &&
		type != TypenameGetTypid("bm25rowquery"))
		elog(ERROR, "expected a bm25query or bm25rowquery argument");
	query = PG_DETOAST_DATUM(PG_GETARG_DATUM(0));
	if (size < VARHDRSZ || size >= (int32)VARSIZE(query) ||
		TYPEALIGN(sizeof(int32), size) > page)
		elog(ERROR, "invalid test query truncation size");
	map =
			mmap(NULL,
				 2 * page,
				 PROT_READ | PROT_WRITE,
				 MAP_PRIVATE | MAP_ANONYMOUS,
				 -1,
				 0);
	if (map == MAP_FAILED)
		elog(ERROR, "could not map test pages: %m");
	if (mprotect(map + page, page, PROT_NONE) != 0)
	{
		munmap(map, 2 * page);
		elog(ERROR, "could not protect test guard page: %m");
	}
	copy = (struct varlena *)(map + page - TYPEALIGN(sizeof(int32), size));
	memcpy(copy, query, size);
	SET_VARSIZE(copy, size);
	PG_TRY();
	{
		if (PG_NARGS() > 2)
			out = DatumGetBool(OidFunctionCall2(
						  PG_GETARG_OID(2),
						  PointerGetDatum(copy),
						  PointerGetDatum(query)))
						? "true"
						: "false";
		else
		{
			getTypeOutputInfo(type, &output, &is_varlena);
			out = OidOutputFunctionCall(output, PointerGetDatum(copy));
		}
	}
	PG_FINALLY();
	{
		munmap(map, 2 * page);
	}
	PG_END_TRY();
	PG_RETURN_TEXT_P(cstring_to_text(out));
}

Datum
pg_textsearch_test_attach_legacy_segment(PG_FUNCTION_ARGS)
{
	int64				  total_tokens = PG_GETARG_INT64(0);
	TpInjectionTokenTotal condition;

	if (total_tokens < 0)
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("legacy segment token total must be nonnegative")));

	condition.pid		   = MyProcPid;
	condition.total_tokens = (uint64)total_tokens;
	InjectionPointAttach(
			TP_INJECTION_LEGACY_SEGMENT,
			"pg_textsearch",
			"tp_injection_legacy_segment",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_v5_segment_total_len(PG_FUNCTION_ARGS)
{
	int64				  total_tokens = PG_GETARG_INT64(0);
	TpInjectionTokenTotal condition;

	if (total_tokens < 0)
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("V5 segment token total must be nonnegative")));

	condition.pid		   = MyProcPid;
	condition.total_tokens = (uint64)total_tokens;
	InjectionPointAttach(
			TP_INJECTION_V5_SEGMENT_TOTAL_LEN,
			"pg_textsearch",
			"tp_injection_v5_segment_total_len",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

Datum
pg_textsearch_test_attach_vacuum_total_len(PG_FUNCTION_ARGS)
{
	int64				  total_tokens = PG_GETARG_INT64(0);
	TpInjectionTokenTotal condition;

	if (total_tokens < 0)
		ereport(ERROR,
				(errcode(ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE),
				 errmsg("VACUUM token total must be nonnegative")));

	condition.pid		   = MyProcPid;
	condition.total_tokens = (uint64)total_tokens;
	InjectionPointAttach(
			TP_INJECTION_VACUUM_TOTAL_LEN,
			"pg_textsearch",
			"tp_injection_vacuum_total_len",
			&condition,
			sizeof(condition));

	PG_RETURN_VOID();
}

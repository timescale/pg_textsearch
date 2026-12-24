/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * dictionary.h - Term dictionary for disk segments
 */
#pragma once

#include "index/fields.h"
#include "postgres.h"
#include "segment/format.h"
#include "storage/itemptr.h"

/* Forward declarations */
struct TpDataSource;
struct TpSegmentReader;
struct TpSegmentHeader;

typedef struct TpTermKey
{
	TpFieldId	field_id;
	uint16		_padding;
	const char *lexeme;
	uint32		lexeme_len;
} TpTermKey;

static inline TpTermKey
tp_term_key_make(TpFieldId field_id, const char *lexeme, uint32 lexeme_len)
{
	TpTermKey key = {field_id, 0, lexeme, lexeme_len};

	return key;
}

/*
 * Term info for building a segment dictionary.
 *
 * The ctids/freqs arrays are owned by the caller (typically the
 * caller's memory context, e.g. the chain source's private mcxt that
 * already holds the parallel ctid/freq arrays).  tp_write_segment
 * reads them directly; it does not free or take ownership.
 */
typedef struct TermInfo
{
	TpTermKey		 key;			 /* Field-qualified term key */
	ItemPointerData *ctids;			 /* Array of doc CTIDs (len = count) */
	int32			*freqs;			 /* Array of term freqs (len = count) */
	uint32			 count;			 /* Length of ctids/freqs */
	uint32			 doc_freq;		 /* Document frequency (used for IDF) */
	uint32			 dict_entry_idx; /* Index in dict_entries array */
} TermInfo;

/*
 * Free a TermInfo[] previously returned by a dictionary builder.
 *
 * Only the `term` strings are freed; the ctids/freqs arrays are
 * presumed to live in the source's memory context and are dropped
 * when that context is reset.
 */
extern void tp_free_dictionary(TermInfo *terms, uint32 num_terms);
extern int	tp_term_key_compare(const TpTermKey *left, const TpTermKey *right);

typedef struct TpDictCursor	 TpDictCursor;
typedef struct TpDictEncoder TpDictEncoder;

typedef struct TpDictSize
{
	uint64 index_bytes;
	uint64 text_bytes;
	uint64 field_prefix_bytes;
	uint64 metadata_bytes;
} TpDictSize;

typedef void (*TpDictWrite)(void *arg, const void *bytes, Size length);

extern TpDictEncoder *tp_dict_encoder_create(uint32 num_terms);
/* Resident terms can replay directly, preserving the index-first layout. */
extern TpDictEncoder *tp_dict_encoder_create_replay(uint32 num_terms);
extern void
tp_dict_encoder_replay(TpDictEncoder *encoder, TpDictWrite write, void *arg);
extern void tp_dict_encoder_add(
		TpDictEncoder	*encoder,
		const TpTermKey *key,
		uint32			 doc_freq,
		uint32			 emitted_skip_entries);
/* Completes output, closes any spool, and frees the encoder. */
extern uint64
tp_dict_encoder_finish(TpDictEncoder *encoder, TpDictWrite write, void *arg);
extern void tp_dict_validate_layout(const TpSegmentHeader *header);
/* Full V6 traversal validates all blocks and accounts their actual bytes. */
extern void tp_dict_measure(struct TpSegmentReader *reader, TpDictSize *size);

/* Returned lexemes are fresh palloc copies owned by the caller. */
extern bool tp_dict_lookup(
		struct TpSegmentReader *reader,
		TpFieldId				field_id,
		const char			   *lexeme,
		uint32					lexeme_len,
		uint32				   *ordinal_out,
		TpDictEntry			   *entry_out);
extern uint32 tp_dict_lower_bound(
		struct TpSegmentReader *reader,
		TpFieldId				field_id,
		const char			   *lexeme,
		uint32					lexeme_len);
extern char *tp_dict_key_at(
		struct TpSegmentReader *reader, uint32 ordinal, TpTermKey *key_out);
extern void tp_dict_entry_at(
		struct TpSegmentReader *reader,
		uint32					ordinal,
		TpDictEntry			   *entry_out);

/* Cursors belong to the context current at open; close before resetting it. */
extern TpDictCursor *
tp_dict_cursor_open(struct TpSegmentReader *reader, uint32 absolute_ordinal);
extern bool tp_dict_cursor_next(
		TpDictCursor *cursor, TpTermKey *key_out, TpDictEntry *entry_out);
/* Absolute ordinal of the last returned term, or the initial position. */
extern uint32 tp_dict_cursor_ordinal(TpDictCursor *cursor);
extern void	  tp_dict_cursor_close(TpDictCursor *cursor);

extern void
tp_segment_check_field_id(struct TpSegmentHeader *header, TpFieldId field_id);

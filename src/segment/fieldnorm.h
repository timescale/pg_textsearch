/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 *
 * fieldnorm.h - Document length quantization for BM25 scoring
 *
 * Uses Lucene's SmallFloat encoding scheme which maps document lengths
 * to a single byte (256 buckets). This reduces storage while maintaining
 * good BM25 ranking quality because:
 * - BM25 uses the ratio dl/avgdl, not absolute length
 * - Small errors become smaller in the ratio
 * - The b parameter (0.75) further dampens length's influence
 *
 * Key properties:
 * - Lengths 0-39 stored exactly (covers most short documents)
 * - Larger lengths use 4-bit mantissa (~6% relative error max)
 * - 256 buckets cover lengths from 0 to 2+ billion
 */
#pragma once

#include <common/int.h>

#include "postgres.h"

static inline bool
tp_fieldnorm_matrix_bytes(uint16 field_count, uint32 num_docs, uint64 *bytes)
{
	return !pg_mul_u64_overflow((uint64)field_count, (uint64)num_docs, bytes);
}

extern const uint32 FIELDNORM_DECODE_TABLE[256];
extern uint8		encode_fieldnorm(uint32 length);
extern uint32		decode_fieldnorm(uint8 norm_id);

/*
 * Quantize a raw token count through the stored fieldnorm encoding, so
 * memtable-resident and segment-resident documents of equal length
 * normalize identically.
 */
static inline uint32
tp_quantize_doc_length(int32 raw_length)
{
	if (raw_length <= 0)
		return 0;
	return decode_fieldnorm(encode_fieldnorm((uint32)raw_length));
}

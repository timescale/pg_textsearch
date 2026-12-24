/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 */
#pragma once

#include <postgres.h>

typedef enum TpVarintStatus
{
	TP_VARINT_OK,
	TP_VARINT_TRUNCATED,
	TP_VARINT_OVERFLOW
} TpVarintStatus;

static inline Size
tp_varint_encode(uint32 value, uint8 *out)
{
	Size length = 0;

	while (value >= 0x80)
	{
		out[length++] = (uint8)(value | 0x80);
		value >>= 7;
	}
	out[length++] = (uint8)value;
	return length;
}

static inline Size
tp_varint_size(uint32 value)
{
	Size length = 1;

	while (value >= 0x80)
	{
		value >>= 7;
		length++;
	}
	return length;
}

/* Callers choose their own error codes and canonical-encoding policy. */
static inline TpVarintStatus
tp_varint_decode(const uint8 **cursor, const uint8 *end, uint32 *out)
{
	const uint8 *position = *cursor;
	uint32		 value	  = 0;

	for (int byte = 0; byte < 5; byte++)
	{
		uint8 part;

		if (position >= end)
			return TP_VARINT_TRUNCATED;
		part = *position++;
		if (byte == 4 && part > 0x0f)
			return TP_VARINT_OVERFLOW;
		value |= (uint32)(part & 0x7f) << (byte * 7);
		if ((part & 0x80) == 0)
		{
			*cursor = position;
			*out	= value;
			return TP_VARINT_OK;
		}
	}
	return TP_VARINT_OVERFLOW;
}

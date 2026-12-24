#include <postgres.h>

#include <assert.h>

#include "index/fields.h"
#include "segment/alive_bitset.h"
#include "segment/fieldnorm.h"
#include "segment/io.h"
#include "varint.h"

typedef void (*SegmentReadFn)(TpSegmentReader *, uint64, void *, uint64);

_Static_assert(
		_Generic(&tp_segment_read, SegmentReadFn: 1, default: 0),
		"tp_segment_read length must hold 2^32 bytes");

int
main(void)
{
	uint64 max			= PG_UINT32_MAX;
	uint64 matrix_bytes = 0;

	assert(TP_SEGMENT_FORMAT_VERSION == 6);
	assert(!tp_dictionary_data_overflows(0, max + 1));
	assert(tp_dictionary_data_overflows(0, max + 2));
	assert(!tp_dictionary_data_overflows(max, 1));
	assert(tp_dictionary_data_overflows(max, 2));
	assert(tp_dictionary_data_overflows(max + 1, 1));
	assert(tp_dict_index_size(0) == 0);
	assert(tp_dict_index_size(63) == sizeof(TpDictBlockIndexEntry));
	assert(tp_dict_index_size(64) == sizeof(TpDictBlockIndexEntry));
	assert(tp_dict_index_size(65) == 2 * sizeof(TpDictBlockIndexEntry));
	assert(tp_dict_index_size(PG_UINT32_MAX) == UINT64CONST(1073741824));
	assert(tp_posting_block_count(0) == 0);
	assert(tp_posting_block_count(TP_BLOCK_SIZE) == 1);
	assert(tp_posting_block_count(TP_BLOCK_SIZE + 1) == 2);
	assert(tp_posting_block_count(PG_UINT32_MAX) ==
		   PG_UINT32_MAX / TP_BLOCK_SIZE + 1);
	assert(tp_alive_bitset_size(PG_UINT32_MAX - 7) == 536870911);
	assert(tp_alive_bitset_size(PG_UINT32_MAX - 1) == 536870912);
	assert(tp_alive_bitset_size(PG_UINT32_MAX) == 536870912);
	assert(tp_document_count_fits(TP_MAX_GROWABLE_CAPACITY));
	assert(!tp_document_count_fits((uint64)TP_MAX_GROWABLE_CAPACITY + 1));
	assert(tp_fieldnorm_matrix_bytes(2, 4, &matrix_bytes));
	assert(matrix_bytes == 8);
	assert(tp_fieldnorm_matrix_bytes(
			INDEX_MAX_KEYS, PG_UINT32_MAX, &matrix_bytes));
	assert(matrix_bytes == (uint64)INDEX_MAX_KEYS * PG_UINT32_MAX);

	{
		const uint32 values[] =
				{0,
				 1,
				 127,
				 128,
				 16383,
				 16384,
				 2097151,
				 2097152,
				 268435455,
				 268435456,
				 PG_UINT32_MAX};
		uint8  bytes[5];
		uint32 decoded;

		for (Size i = 0; i < lengthof(values); i++)
		{
			Size		 size	= tp_varint_encode(values[i], bytes);
			const uint8 *cursor = bytes;

			assert(size == tp_varint_size(values[i]));
			assert(tp_varint_decode(&cursor, bytes + size, &decoded) ==
				   TP_VARINT_OK);
			assert(decoded == values[i] && cursor == bytes + size);
			cursor = bytes;
			assert(tp_varint_decode(&cursor, bytes + size - 1, &decoded) ==
				   TP_VARINT_TRUNCATED);
		}
		memset(bytes, 0xff, sizeof(bytes));
		for (uint32 fifth = 16; fifth <= 255; fifth++)
		{
			const uint8 *cursor = bytes;

			bytes[4] = (uint8)fifth;
			assert(tp_varint_decode(
						   &cursor, bytes + sizeof(bytes), &decoded) ==
				   TP_VARINT_OVERFLOW);
		}
	}

	return 0;
}

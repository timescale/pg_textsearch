#!/usr/bin/env python3
#
# gen_bad_clause_bm25query.py -- emit malformed bm25query COPY BINARY rows
# for tpquery_recv() regression coverage.
#
# usage: gen_bad_clause_bm25query.py <case>
#        gen_bad_clause_bm25query.py version <n>
#        gen_bad_clause_bm25query.py flags <n>
#
# Cases:
#   past_end         clause table claims more data than the field provides
#   overlap          clause text ranges overlap
#   overlap_many     many large overlapping ranges must reject from headers
#   unterminated     clause text lacks the required trailing NUL
#   invalid_field_id field_id = UINT16_MAX
#   nan_weight       clause weight is not finite
#   negative_weight  clause weight is negative
#   trailing_bytes   extra bytes follow the declared payload
#   interior_nul     clause text contains a NUL before its terminator
#   invalid_encoding clause text is not valid in the server encoding
#   version <n>      a well-formed v2 body that declares format version <n>,
#                    so a missing version check would succeed rather than
#                    fail for an unrelated reason
#   flags <n>        a well-formed v3 body whose header flags byte is <n>
#
# v3 bodies name the index whose OID is in BM25_INDEX_OID (default 0); typed
# clauses are bound to an index, so set it to reach the checks after that.

import math
import os
import struct
import sys


def clause(field_id: int, weight: float, text_offset: int, text_len: int) -> bytes:
    return struct.pack(">HdII", field_id, weight, text_offset, text_len)


def copy_frame(value: bytes) -> bytes:
    sig = b"PGCOPY\n\xff\r\n\x00"
    flags = struct.pack(">I", 0)
    hdrext = struct.pack(">I", 0)
    ncols = struct.pack(">H", 2)
    id_col = struct.pack(">I", 4) + struct.pack(">i", 1)
    query_col = struct.pack(">I", len(value)) + value
    trailer = struct.pack(">h", -1)
    return sig + flags + hdrext + ncols + id_col + query_col + trailer


TEXT = b"alpha\x00beta\x00"
GOOD = [clause(0, 2.0, 0, 5), clause(1, 1.0, 6, 4)]


def payload(clauses=GOOD, text=TEXT, count=None) -> bytes:
    if count is None:
        count = len(clauses)
    return struct.pack(">HHI", count, 0, len(text)) + b"".join(clauses) + text


case = sys.argv[1]
header_flags = 1

if case == "version":
    # v2 layout: uint8 version, uint8 flags, int32 index_oid,
    # int32 query_text_len, char query_text[].
    query_text = b"alpha"
    value = struct.pack(">BBii", int(sys.argv[2]) & 0xFF, 0, 0, len(query_text))
    sys.stdout.buffer.write(copy_frame(value + query_text))
    sys.exit(0)

if case == "flags":
    header_flags = int(sys.argv[2]) & 0xFF
    body = payload()
elif case == "past_end":
    body = payload(GOOD[:1], count=2)
elif case == "overlap":
    body = payload([GOOD[0], clause(1, 1.0, 4, 4)])
elif case == "overlap_many":
    text = b"x" * 16384 + b"\x00"
    body = payload([clause(0, 1.0, 0, 16384)] * 65535, text)
elif case == "unterminated":
    body = payload(text=b"alphaxbeta\x00")
elif case == "invalid_field_id":
    body = payload([clause(65535, 2.0, 0, 5), GOOD[1]])
elif case == "nan_weight":
    body = payload([clause(0, math.nan, 0, 5), GOOD[1]])
elif case == "negative_weight":
    body = payload([clause(0, -1.0, 0, 5), GOOD[1]])
elif case == "trailing_bytes":
    body = payload() + b"\x00"
elif case in ("interior_nul", "invalid_encoding"):
    text = b"a\x00b\x00" if case == "interior_nul" else b"\xff\x00"
    body = payload([clause(0, 1.0, 0, len(text) - 1)], text)
else:
    raise SystemExit(f"unknown case: {case}")

# v3 header: version 3, flags (1 = explicit index by default), index_oid.
index_oid = int(os.environ.get("BM25_INDEX_OID", "0"))
sys.stdout.buffer.write(
    copy_frame(struct.pack(">BBI", 3, header_flags, index_oid) + body))

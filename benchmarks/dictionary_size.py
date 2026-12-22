#!/usr/bin/env python3
"""Compare dictionary byte counts from sorted field_id,lexeme,doc_freq CSV.

No database is needed. The implemented format uses 64-term blocks; other
block sizes and earlier V6 layouts are model comparisons, not settings.
Postings, skips, headers, field-start arrays and page overhead are excluded.
"""

import argparse
import csv
import json


def vint_size(value):
    if not 0 <= value <= 0xFFFFFFFF:
        raise ValueError("dictionary integers must fit uint32")
    return max(1, (value.bit_length() + 6) // 7)


def model(rows, block_sizes=(16, 32, 64, 128)):
    models = {
        size: {
            "index_bytes": 0,
            "text_suffix_bytes": 0,
            "field_prefix_bytes": 0,
            "metadata_varint_bytes": 0,
        }
        for size in block_sizes
    }
    previous = None
    terms = text_bytes = skips = 0
    for field, lexeme, df in rows:
        field, df = int(field), int(df)
        if not 0 <= field <= 0xFFFF:
            raise ValueError("field ID must fit uint16")
        text = lexeme.encode("utf-8")
        if b"\0" in text:
            raise ValueError("lexeme contains NUL")
        key = field.to_bytes(2, "big") + text
        if previous is not None and key <= previous:
            raise ValueError("input keys must be strictly byte ordered")
        df_size = vint_size(df)
        common = 0
        if previous is not None:
            for left, right in zip(previous, key):
                if left != right:
                    break
                common += 1
        for size, counts in models.items():
            if terms % size == 0:
                shared = 0
                counts["index_bytes"] += 16
            else:
                shared = common
            suffix_len = len(key) - shared
            counts["text_suffix_bytes"] += len(key) - max(shared, 2)
            counts["field_prefix_bytes"] += 2 - min(shared, 2)
            counts["metadata_varint_bytes"] += (
                vint_size(shared) + vint_size(suffix_len) + df_size
            )
        previous = key
        terms += 1
        text_bytes += len(text)
        skips += (df + 127) // 128

    for counts in models.values():
        counts["total_bytes"] = sum(counts.values())
    return {
        "terms": terms,
        "posting_skip_entries": skips,
        "interim_v6": {
            "text_bytes": text_bytes,
            "offset_index_bytes": 4 + 4 * terms,
            "string_metadata_bytes": 12 * terms,
            "fixed_entry_bytes": 16 * terms,
            "total_bytes": 4 + 32 * terms + text_bytes,
        },
        "field_ranges_v6": {
            "text_bytes": text_bytes,
            "offset_index_bytes": 4 + 4 * terms,
            "string_metadata_bytes": 8 * terms,
            "fixed_entry_bytes": 16 * terms,
            "total_bytes": 4 + 28 * terms + text_bytes,
        },
        "front_coded": models,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "csv",
        help="headerless UTF-8 CSV, sorted by field ID then lexeme bytes",
    )
    args = parser.parse_args()
    with open(args.csv, encoding="utf-8", newline="") as source:
        print(json.dumps(model(csv.reader(source)), indent=2))


if __name__ == "__main__":
    main()

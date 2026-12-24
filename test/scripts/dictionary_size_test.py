#!/usr/bin/env python3
"""Checks for the offline #139 byte model; no PostgreSQL required."""

import importlib.util
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "dictionary_size", ROOT / "benchmarks" / "dictionary_size.py"
)
DICTIONARY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(DICTIONARY)


class DictionarySizeTest(unittest.TestCase):
    def test_exact_bytes_and_field_boundary(self):
        result = DICTIONARY.model(
            [(0, "a", 0), (0, "ab", 128), (1, "ab", 129)]
        )
        # Keys: 0000a, shared=3+"b", shared=1+01ab.
        counts = result["front_coded"][64]
        self.assertEqual(
            counts,
            {
                "index_bytes": 16,
                "text_suffix_bytes": 4,
                "field_prefix_bytes": 3,
                "metadata_varint_bytes": 11,
                "total_bytes": 34,
            },
        )
        self.assertEqual(result["posting_skip_entries"], 3)
        self.assertEqual(result["interim_v6"]["total_bytes"], 105)
        self.assertEqual(
            result["field_ranges_v6"],
            {
                "text_bytes": 5,
                "offset_index_bytes": 16,
                "string_metadata_bytes": 24,
                "fixed_entry_bytes": 48,
                "total_bytes": 93,
            },
        )

    def test_block_reset_and_empty_dictionary(self):
        self.assertEqual(
            DICTIONARY.model([])["front_coded"][64]["total_bytes"], 0
        )
        rows = [(0, f"term{i:03}", 1) for i in range(65)]
        result = DICTIONARY.model(rows)["front_coded"][64]
        self.assertEqual(result["index_bytes"], 32)
        self.assertEqual(result["field_prefix_bytes"], 4)

    def test_utf8_prefix_is_bytes_not_characters(self):
        result = DICTIONARY.model([(0, "\u00e0", 1), (0, "\u00e1", 1)])
        self.assertEqual(
            result["front_coded"][64]["text_suffix_bytes"], 3
        )

    def test_invalid_export_is_rejected(self):
        for rows in (
            [(0, "b", 1), (0, "a", 1)],
            [(0, "a", 1), (0, "a", 2)],
            [(65536, "a", 1)],
            [(0, "a\0", 1)],
            [(0, "a", -1)],
            [(0, "a", 0x100000000)],
        ):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                DICTIONARY.model(rows)

    def test_uint32_varint_boundaries(self):
        for value, size in (
            (0, 1), (127, 1), (128, 2), (16383, 2), (16384, 3),
            (0xFFFFFFFF, 5),
        ):
            with self.subTest(value=value):
                self.assertEqual(DICTIONARY.vint_size(value), size)


if __name__ == "__main__":
    unittest.main()

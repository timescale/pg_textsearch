"""Adversarial checks for the trusted, data-only benchmark publisher."""

import copy
import hashlib
import io
import json
import unittest
import zipfile

from report_comparison import Request, read_archive
from test_benchmarks import arm


BASE, HEAD, HARNESS = "a" * 40, "b" * 40, "c" * 40


def source_run():
    return {"id": 100, "run_attempt": 1, "run_number": 10,
            "head_sha": HARNESS}


def documents(dataset="cranfield", size="10K"):
    large = dataset != "cranfield"
    base, head = arm(), arm()
    for result, sha in ((base, BASE), (head, HEAD)):
        result["sha"] = sha
        result["compatibility"].update(
            dataset=dataset, documents=10000 if large else 1400, protocol=2,
            settings={"pg_textsearch.compress_segments": "on"},
            hashes={"compare_cranfield.py": "d" * 64,
                    "compare_cranfield.sql": "e" * 64})
        if large:
            result["compatibility"]["requested_size"] = size
            result["compatibility"].update(
                corpus_bytes=1000, corpus_sha256="f" * 64)
            result["rankings"] = {
                str(i): {"expected": [-1.0], "actual": [-1.0],
                         "documents_match": True, "full_oracle": i < 8}
                for i in range(800)}
            result["samples"] = [
                {"total_ms": 100, "queries": 800, "results": 800}
                for _ in range(3)]
        else:
            for ranking in result["rankings"].values():
                ranking["full_oracle"] = True
    from compare_cranfield import compare
    return {
        "base/result.json": base, "head/result.json": head,
        "comparison.json": compare(base, head),
        "dataset.json": {"dataset": dataset,
                         "documents": 10000 if large else 1400,
                         **({"requested_size": size, "corpus_bytes": 1000,
                             "corpus_sha256": "f" * 64} if large else {})},
        "provenance.json": {
            "harness_sha": HARNESS, "run_attempt": "1",
            "run_url": "https://github.com/timescale/pg_textsearch/actions/runs/100"},
    }


def archive(files):
    dest = io.BytesIO()
    with zipfile.ZipFile(dest, "w", zipfile.ZIP_DEFLATED) as output:
        for path, value in files.items():
            output.writestr(path, value if isinstance(value, str)
                            else json.dumps(value))
    blob = dest.getvalue()
    return blob, "sha256:" + hashlib.sha256(blob).hexdigest()


class ArchiveTest(unittest.TestCase):
    def check(self, files=None, dataset="cranfield"):
        blob, digest = archive(files or documents(dataset))
        return read_archive(blob, digest, source_run(),
                            Request(dataset, "10K", BASE, HEAD), dataset, "10K")

    def test_complete_reports_recompute_for_both_protocols(self):
        for dataset in ("cranfield", "msmarco", "wikipedia"):
            with self.subTest(dataset=dataset):
                row = self.check(dataset=dataset)
                self.assertEqual(row["report"]["delta_pct"], 0)
                self.assertEqual(row["queries"], 225 if dataset == "cranfield"
                                 else 800)

    def test_rejects_mismatched_sha_partial_or_fabricated_results(self):
        for mutate in (
            lambda f: f["head/result.json"].update(sha=BASE),
            lambda f: f["provenance.json"].update(harness_sha=HEAD),
            lambda f: f["provenance.json"].update(run_attempt="2"),
            lambda f: f["dataset.json"].update(documents=1),
            lambda f: f["comparison.json"].update(head_median=0.1),
            lambda f: f["base/result.json"]["samples"].pop(),
            lambda f: f["base/result.json"]["rankings"].pop("1"),
            lambda f: f["head/result.json"]["rankings"]["1"].update(
                documents_match=False),
            lambda f: f.pop("provenance.json"),
        ):
            files = documents()
            mutate(files)
            with self.subTest(mutate=mutate), self.assertRaises(ValueError):
                self.check(files)

    def test_rejects_unsafe_zip_and_json_without_extracting(self):
        for name in ("../script.py", "/absolute", "base\\script.py"):
            files = documents()
            files[name] = "malicious"
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.check(files)
        for text in ('{"status":"complete","status":"complete"}',
                     '{"value":NaN}', '{"value":1e999}',
                     "[" * 30 + "0" + "]" * 30):
            files = documents()
            files["comparison.json"] = text
            with self.subTest(text=text), self.assertRaises(ValueError):
                self.check(files)
        blob, _ = archive(documents())
        with self.assertRaises(ValueError):
            read_archive(blob, "sha256:" + "0" * 64, source_run(),
                         Request("all", "100K", BASE, HEAD), "cranfield", "10K")

    def test_rejects_duplicate_members_and_archive_bombs(self):
        blob, _ = archive(documents())
        out = io.BytesIO(blob)
        with zipfile.ZipFile(out, "a") as z:
            z.writestr("comparison.json", "{}")
        blob = out.getvalue()
        with self.assertRaises(ValueError):
            read_archive(blob, "sha256:" + hashlib.sha256(blob).hexdigest(),
                         source_run(), Request("all", "100K", BASE, HEAD),
                         "cranfield", "10K")
        files = documents()
        files["huge.log"] = "x" * (65 * 1024 * 1024)
        with self.assertRaises(ValueError):
            self.check(files)

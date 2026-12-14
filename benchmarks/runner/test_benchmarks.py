"""Focused benchmark checks: python3 -m unittest discover -s benchmarks/runner."""

import copy
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from compare_cranfield import compare, validate_rankings

RUNNER = Path(__file__).resolve().parent


class MetricsTest(unittest.TestCase):
    def test_weighted_marker_does_not_hide_throughput(self):
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "results.log"
            output = Path(directory) / "metrics.json"
            log.write_text(
                " WEIGHTED_THROUGHPUT_RESULT: 4.29 ms/query\n"
                " Execution Time: 6.788 ms | THROUGHPUT_RESULT: "
                "800 queries in 5430.04 ms (avg 6.79 ms/query)\n"
            )
            subprocess.run(
                ["bash", str(RUNNER / "extract_metrics.sh"),
                 str(log), str(output), "msmarco"],
                check=True, stdout=subprocess.DEVNULL,
            )
            metrics = json.loads(output.read_text())["metrics"]
            self.assertEqual(metrics["throughput"]["num_queries"], 800)
            self.assertEqual(metrics["throughput"]["total_ms"], 5430.04)
            self.assertEqual(
                metrics["weighted_throughput"]["avg_ms_per_query"], 4.29
            )


def arm():
    return {
        "sha": "a" * 40,
        "compatibility": {"dataset_sha256": "abc", "pg_version": "17.11"},
        "rankings": {
            str(q): {"expected": [-2.0, -1.0], "actual": [-2.0, -1.0],
                     "documents_match": True}
            for q in [*range(1, 225), 365]
        },
        "samples": [
            {"total_ms": 225.0, "queries": 225, "results": 450},
            {"total_ms": 450.0, "queries": 225, "results": 450},
            {"total_ms": 675.0, "queries": 225, "results": 450},
        ],
    }


class ComparisonTest(unittest.TestCase):
    def test_bad_revision_retains_invalid_report_without_building(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "results"
            result = subprocess.run(
                [sys.executable, str(RUNNER / "compare_cranfield.py"),
                 "not-a-sha", "not-a-sha", "--output", str(output)],
                env=dict(os.environ, GITHUB_ACTIONS="true",
                         RUNNER_ENVIRONMENT="github-hosted",
                         GITHUB_STEP_SUMMARY=str(Path(directory) / "summary")),
                capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 1)
            report = json.loads((output / "comparison.json").read_text())
            self.assertEqual(report["status"], "invalid")
            self.assertIn("40-character", report["error"])
            self.assertIn("No valid performance comparison",
                          (output / "summary.md").read_text())
            self.assertFalse((output / "base").exists())

    def test_paired_deltas_and_tie_aware_reference(self):
        base = arm()
        head = copy.deepcopy(base)
        head["sha"] = "b" * 40
        head["samples"][1]["total_ms"] = 900
        self.assertEqual(compare(base, head)["delta_pct"], 50.0)
        self.assertEqual(compare(base, base)["delta_pct"], 0)

    def test_incomplete_or_incompatible_is_not_a_comparison(self):
        for mutation in (
            lambda x: x["samples"].pop(),
            lambda x: x["samples"][0].update(total_ms=float("nan")),
            lambda x: x["samples"][0].update(total_ms=0),
            lambda x: x["samples"][0].update(queries=0),
            lambda x: x["samples"][0].update(results=0),
            lambda x: x["compatibility"].update(dataset_sha256="changed"),
            lambda x: x["rankings"]["365"].update(actual=[]),
            lambda x: x["rankings"]["365"].update(documents_match=False),
            lambda x: x["rankings"]["365"].update(expected=[-3.0, -1.0],
                                                  actual=[-3.0, -1.0]),
        ):
            with self.subTest(mutation=mutation):
                head = arm()
                mutation(head)
                with self.assertRaises(ValueError):
                    compare(arm(), head)

    def test_oracle_rejects_empty_nonfinite_or_wrong_rankings(self):
        for scores in ([], [float("nan"), -1], [float("-inf"), -1],
                       [0, -1], [-4, -1]):
            with self.subTest(scores=scores):
                with self.assertRaises(ValueError):
                    validate_rankings({
                        "365": {"expected": [-2.0, -1.0], "actual": scores,
                                "documents_match": True}
                    })


if __name__ == "__main__":
    unittest.main()

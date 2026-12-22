"""Focused benchmark checks: python3 -m unittest discover -s benchmarks/runner."""

import copy
import gzip
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

from compare_cranfield import (
    compare, comparison_matrix, comparison_target, prepare_data, require_disk,
    validate_rankings, split_settings, command, monitor_resources,
)

RUNNER = Path(__file__).resolve().parent


class ResourceTest(unittest.TestCase):
    def test_command_records_duration_even_when_work_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "phase.log"
            with self.assertRaises(subprocess.CalledProcessError):
                command([sys.executable, "-c", "raise SystemExit(7)"], log)
            events = [json.loads(line) for line in log.read_text().splitlines()
                      if line.startswith('{"event":')]
            self.assertEqual([e["event"] for e in events],
                             ["command_start", "command_end"])
            self.assertGreater(events[1]["elapsed_seconds"], 0)
            self.assertIn("+00:00", events[0]["at"])

    @patch("subprocess.Popen")
    def test_sampler_exit_does_not_replace_comparison_outcome(self, popen):
        popen.return_value.poll.return_value = 7
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "resources.log"
            with monitor_resources(log):
                pass
            self.assertIn("warning: vmstat exited with status 7",
                          log.read_text())
            with self.assertRaisesRegex(RuntimeError, "build failed"):
                with monitor_resources(log):
                    raise RuntimeError("build failed")

    def test_live_resource_sampler_stops_and_keeps_interval_data(self):
        if not shutil.which("vmstat") or subprocess.run(
            ["vmstat", "-w", "-t", "-y", "1", "1"], capture_output=True
        ).returncode:
            self.skipTest("requires procps vmstat with -w -t -y")
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "resources.log"
            with monitor_resources(log) as process:
                # vmstat omits its since-boot row; wait for a real interval.
                time.sleep(6)
                self.assertIsNone(process.poll())
            self.assertIsNotNone(process.poll())
            lines = log.read_text().splitlines()
            self.assertTrue(any("swpd" in line and " wa " in line
                                for line in lines))
            self.assertTrue(any("UTC" in line for line in lines))
            self.assertRegex(lines[-1], r"\d{4}-\d\d-\d\d \d\d:\d\d:\d\d$")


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
    def test_multi_field_excludes_only_pinned_source_ordinals(self):
        from compare_multi_field import runner
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            corpus = root / "docs.tar"
            queries = root / "queries.tsv"
            queries.write_text("1\talpha\n")
            docs = [{"docid": str(i), "title": "alpha",
                     "body": "\0" if i in (2, 4) else "body"}
                    for i in range(1, 6)]
            payload = gzip.compress("\n".join(map(json.dumps, docs)).encode())
            with tarfile.open(corpus, "w") as archive:
                member = tarfile.TarInfo("docs.gz")
                member.size = len(payload)
                archive.addfile(member, io.BytesIO(payload))
            args = SimpleNamespace(
                corpus=corpus, queries=queries, output=root / "good",
                label="synthetic", limit=3, query_limit=1)
            runner().prepare(args, exclude_nul_ordinals=(2, 4))
            manifest = json.loads((args.output / "manifest.json").read_text())
            self.assertEqual(manifest["documents"], 3)
            self.assertEqual(manifest["excluded_nul_ordinals"], [2, 4])
            args.output = root / "bad"
            with self.assertRaisesRegex(ValueError, "NUL"):
                runner().prepare(args, exclude_nul_ordinals=(2,))

    def test_missing_row_api_stops_before_loading(self):
        from compare_multi_field import CORPUS, run
        command = Mock(return_value="")
        with self.assertRaisesRegex(ValueError, "base lacks the multi-field"):
            run(["psql"], {}, RUNNER, "base", command, CORPUS)
        self.assertEqual(command.call_count, 1)

    def test_multi_field_is_opt_in_and_never_resizes(self):
        for size in ("10K", "100K"):
            self.assertEqual(comparison_matrix("multi-field", size), {
                "include": [{"dataset": "multi-field", "size": size}]})
        for size in ("1M", "full"):
            with self.assertRaisesRegex(ValueError, "multi-field"):
                comparison_matrix("multi-field", size)

    def test_multi_field_requires_executed_ordered_scan(self):
        from compare_multi_field import execution_ms
        scan = {"Node Type": "Index Scan", "Index Name": "documents_bm25",
                "Relation Name": "documents",
                "Actual Loops": 1, "Order By": "title <@> bm25_query(...)",
                "Actual Rows": 10}
        root = {"Node Type": "Limit", "Plans": [scan], "Actual Loops": 1,
                "Actual Rows": 10}
        for ms in (0.001, 0.123, 1.001):
            plan = [{"Plan": root, "Execution Time": ms}]
            self.assertEqual(execution_ms(plan, 10), ms)
        for ms in (0, 1e-10, 0.1234, True):
            with self.subTest(ms=ms), self.assertRaises(ValueError):
                execution_ms([{"Plan": root, "Execution Time": ms}], 10)
        for change in ({"Actual Rows": 1}, {"Actual Loops": 0},
                       {"Actual Loops": True}):
            with self.subTest(root=change), self.assertRaises(ValueError):
                execution_ms([{"Plan": {**root, **change},
                               "Execution Time": 0.123}], 10)
        for change in ({"Index Name": "other"}, {"Actual Loops": 0},
                       {"Order By": ""}, {"Node Type": "Seq Scan"},
                       {"Relation Name": "other"}, {"Actual Rows": 9}):
            root["Plans"] = [{**scan, **change}]
            with self.subTest(scan=change), self.assertRaises(ValueError):
                execution_ms([{"Plan": root, "Execution Time": 0.123}], 10)

    def test_unfixed_extension_guc_changes_are_provenance_not_incompatibility(self):
        base, head = arm(), arm()
        settings = {"shared_buffers": "16384",
                    "pg_textsearch.compress_segments": "on",
                    "pg_textsearch.segments_per_level": "8"}
        changed = dict(settings, **{"pg_textsearch.segments_per_level": "16",
                                   "pg_textsearch.new_option": "on"})
        for result, values in ((base, settings), (head, changed)):
            pinned, observed = split_settings(values)
            result["compatibility"]["settings"] = pinned
            result["extension_settings"] = observed
        self.assertEqual(compare(base, head)["status"], "complete")
        self.assertNotEqual(base["extension_settings"],
                            head["extension_settings"])
        head["compatibility"]["settings"]["pg_textsearch.compress_segments"] = "off"
        with self.assertRaises(ValueError):
            compare(base, head)

    def test_default_matrix_uses_measured_routine_scale(self):
        expected = {"include": [
            {"dataset": "msmarco", "size": "1M"},
            {"dataset": "wikipedia", "size": "100K"},
        ]}
        self.assertEqual(comparison_matrix(), expected)
        self.assertEqual(comparison_matrix("all", "full"), expected)
        self.assertEqual(
            comparison_matrix("msmarco", "full"),
            {"include": [{"dataset": "msmarco", "size": "full"}]},
        )
        self.assertEqual(
            comparison_matrix("cranfield", "100K"),
            {"include": [{"dataset": "cranfield", "size": "100K"}]},
        )
        with self.assertRaises(ValueError):
            comparison_matrix("wikipedia", "1M")
        with self.assertRaises(ValueError):
            comparison_target("all", "100K")

    def test_explicit_larger_sizes(self):
        self.assertEqual(comparison_target("msmarco", "full"),
                         ("msmarco", 8841823))
        self.assertEqual(comparison_target("wikipedia", "10K"),
                         ("wikipedia", 10000))
        with self.assertRaisesRegex(ValueError, "1M"):
            comparison_target("wikipedia", "1M")
        with self.assertRaisesRegex(ValueError, "disk"):
            require_disk(Path.cwd(), 10**30)

    def test_infeasible_full_wikipedia_does_not_download_or_sample(self):
        with (tempfile.TemporaryDirectory() as directory,
              patch("compare_cranfield.shutil.disk_usage",
                    return_value=SimpleNamespace(free=30 * 1024**3)),
              patch("compare_cranfield.command") as run):
            with self.assertRaisesRegex(ValueError, str(160 * 1024**3)):
                prepare_data("wikipedia", "full", None, Path(directory))
            run.assert_not_called()

    def test_short_wikipedia_download_is_not_the_requested_size(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "runner").mkdir()
            dataset = root / "datasets" / "wikipedia"
            dataset.mkdir(parents=True)

            def download(*args, **kwargs):
                (dataset / "data").mkdir()
                (dataset / "data" / "wikipedia.tsv").write_text(
                    "1\tTitle\tFirst article\n2\tTitle\tSecond article\n"
                )

            with (patch("compare_cranfield.HERE", root / "runner"),
                  patch("compare_cranfield.shutil.disk_usage",
                        return_value=SimpleNamespace(free=200 * 1024**3)),
                  patch("compare_cranfield.command", side_effect=download)):
                with self.assertRaisesRegex(ValueError,
                                            "Requested 10000.*prepared 2"):
                    prepare_data("wikipedia", "10K", 10000, root)

    def test_large_protocol_allows_verified_empty_query_not_missing_query(self):
        base = arm()
        base["compatibility"]["dataset"] = "msmarco"
        base["rankings"] = {
            str(q): {"expected": [-2.0], "actual": [-2.0],
                     "documents_match": True, "full_oracle": q <= 8}
            for q in range(1, 801)
        }
        base["rankings"]["800"].update(expected=[], actual=[])
        for sample in base["samples"]:
            sample.update(queries=800, results=799)
        self.assertEqual(compare(base, copy.deepcopy(base))["delta_pct"], 0)
        head = copy.deepcopy(base)
        del head["rankings"]["800"]
        with self.assertRaises(ValueError):
            compare(base, head)
        head = copy.deepcopy(base)
        head["rankings"]["8"]["full_oracle"] = False
        with self.assertRaises(ValueError):
            compare(base, head)

    def test_bad_revision_retains_invalid_report_without_building(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "results"
            result = subprocess.run(
                [sys.executable, str(RUNNER / "compare_cranfield.py"),
                 "not-a-sha", "not-a-sha", "--dataset", "cranfield",
                 "--output", str(output)],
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

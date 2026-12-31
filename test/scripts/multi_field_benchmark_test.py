#!/usr/bin/env python3
"""Offline checks for the optional MS MARCO document converter."""

import csv
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
RUNNER = ROOT / "benchmarks/datasets/msmarco-v2/multi_field.py"


class MultiFieldBenchmarkTest(unittest.TestCase):
    def test_document_fields_prefix_and_provenance(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            corpus = root / "docs.tar"
            queries = root / "queries.tsv"
            # The two field clauses repeat this input in EXPLAIN, making
            # one plan exceed the CSV reader's default 128 KiB limit.
            queries.write_text(
                "1\talpha's title\n2\tbeta" + " the" * 36000 + "\n",
                encoding="utf-8",
            )
            documents = [
                {"docid": "d1", "title": 'a "title"\t', "body": "line\nbody"},
                {"docid": "d2", "title": "", "body": "beta"},
                {"pid": "not-a-document", "passage": "wrong corpus"},
            ]
            payload = gzip.compress("\n".join(
                json.dumps(doc) for doc in documents
            ).encode())
            with tarfile.open(corpus, "w") as archive:
                member = tarfile.TarInfo("msmarco_v2_doc/docs.json.gz")
                member.size = len(payload)
                archive.addfile(member, io.BytesIO(payload))
            command = [
                sys.executable, str(RUNNER), "prepare",
                "--corpus", str(corpus), "--queries", str(queries),
                "--label", "synthetic test, not MS MARCO measurements",
            ]
            output = root / "prepared"
            result = subprocess.run(
                command + ["--output", str(output), "--limit", "2"],
                capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            with (output / "documents.csv").open(
                newline="", encoding="utf-8"
            ) as f:
                self.assertEqual(list(csv.reader(f)), [
                    ["d1", 'a "title"\t', "line\nbody"], ["d2", "", "beta"],
                ])
            manifest = json.loads((output / "manifest.json").read_text())
            self.assertEqual(manifest["documents"], 2)
            self.assertEqual(manifest["selection"], "archive-order prefix")
            self.assertEqual(len(manifest["corpus_sha256"]), 64)
            self.assertIn("synthetic", manifest["label"])
            self.assertIn("documents.csv", manifest["sha256"])
            self.assertIn('"d2","","beta"', (
                output / "documents.csv"
            ).read_text(encoding="utf-8"))
            if os.environ.get("MULTI_FIELD_BENCHMARK_TEST"):
                run_output = root / "run"
                run_command = [
                    sys.executable, str(RUNNER), "run", "--data", str(output),
                    "--hardware", "synthetic check; not a benchmark",
                    "--extension-revision", os.environ.get(
                        "MULTI_FIELD_EXTENSION_REVISION", "unknown smoke build"
                    ),
                    "--repetitions", "2",
                ]
                result = subprocess.run(
                    run_command + ["--output", str(run_output)],
                    capture_output=True, text=True,
                )
                log = run_output / "psql.log"
                self.assertEqual(
                    result.returncode, 0, result.stderr +
                    (log.read_text() if log.exists() else "")
                )
                summary = json.loads((run_output / "summary.json").read_text())
                self.assertEqual(summary["status"], "ok")
                self.assertEqual(set(summary["queries"]), {"1", "2"})
                identity = summary["server_identity"]
                self.assertTrue(identity["database"] and identity["role"])
                if "PGDATABASE" in os.environ:
                    self.assertEqual(identity["database"],
                                     os.environ["PGDATABASE"])
                with (run_output / "results.csv").open(
                    newline="", encoding="utf-8"
                ) as results:
                    hits = {
                        row["query_id"]: [
                            hit["docid"] for hit in json.loads(row["hits"])
                        ] for row in csv.DictReader(results)
                    }
                self.assertEqual(hits, {"1": ["d1"], "2": ["d2"]})
                refused = root / "refused"
                result = subprocess.run(
                    run_command + ["--output", str(refused)],
                    capture_output=True, text=True,
                )
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(json.loads(
                    (refused / "summary.json").read_text()
                )["status"], "error")
                self.assertIn("already exists", (
                    refused / "psql.log"
                ).read_text())
            bad = root / "bad"
            result = subprocess.run(
                command + ["--output", str(bad), "--limit", "0"],
                capture_output=True, text=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("docid/title/body", result.stderr)
            self.assertFalse((bad / "manifest.json").exists())

    def test_negative_limits_fail_before_writing(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "output"
            result = subprocess.run([
                sys.executable, str(RUNNER), "prepare", "--corpus", "unused",
                "--queries", "unused", "--output", str(output),
                "--limit", "-1",
            ], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(output.exists())

    def test_run_requires_explicit_target_before_connecting(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            data = root / "data"
            data.mkdir()
            sha256 = {}
            for name, text in (("documents.csv", '"d1","t","b"\n'),
                               ("queries.csv", "1,t\n")):
                (data / name).write_bytes(text.encode())
                sha256[name] = hashlib.sha256(text.encode()).hexdigest()
            (data / "manifest.json").write_text(
                json.dumps({"queries": 1, "sha256": sha256}),
                encoding="utf-8")
            marker = root / "psql-invoked"
            psql = root / ("psql.cmd" if os.name == "nt" else "psql")
            psql.write_text(
                f'@echo %* > "{marker}"\n@exit /b 3\n' if os.name == "nt"
                else f'#!/bin/sh\necho "$@" > "{marker}"\nexit 3\n',
                encoding="utf-8")
            psql.chmod(0o755)
            command = [
                sys.executable, str(RUNNER), "run", "--data", str(data),
                "--hardware", "none", "--extension-revision", "none",
                "--psql", str(psql),
            ]
            env = {k: v for k, v in os.environ.items()
                   if k not in ("PGDATABASE", "PGSERVICE")}
            refused = root / "refused"
            result = subprocess.run(
                command + ["--output", str(refused)],
                capture_output=True, text=True, env=env)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("explicit target", result.stderr)
            self.assertFalse(refused.exists())
            self.assertFalse(marker.exists())
            if subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"],
                              capture_output=True).returncode:
                return
            # The target reaches psql, but neither source of connection
            # options belongs in the report or a process-error traceback.
            targeted = root / "targeted"
            result = subprocess.run(
                command + ["--output", str(targeted),
                           "--dbname", "dbname=cli_target"],
                capture_output=True, text=True,
                env={**env, "PGDATABASE": "dbname=env_target"})
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("-d dbname=cli_target", marker.read_text())
            report = (targeted / "summary.json").read_text()
            self.assertEqual(json.loads(report)["status"], "error")
            for target in ("cli_target", "env_target"):
                self.assertNotIn(target, report + result.stderr)
            marker.unlink()
            (data / "manifest.json").write_text('{"sha256": null}')
            malformed = root / "malformed"
            result = subprocess.run(
                command + ["--output", str(malformed), "--dbname", "unused"],
                capture_output=True, text=True, env=env)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists())
            self.assertEqual(json.loads(
                (malformed / "summary.json").read_text()
            )["status"], "error")


if __name__ == "__main__":
    unittest.main()

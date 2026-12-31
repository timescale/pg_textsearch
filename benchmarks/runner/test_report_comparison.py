"""Adversarial checks for the trusted, data-only benchmark publisher."""

import copy
import hashlib
import io
import json
import stat
import unittest
from unittest.mock import Mock, patch
import urllib.error
import warnings
import zipfile

import compare_multi_field as mf
from report_comparison import (BOT, MARKER, PREFIX, REPOSITORY, WORKFLOW,
                               GitHub, Request, publish, read_archive)
from test_benchmarks import arm


BASE, HEAD, HARNESS = "a" * 40, "b" * 40, "c" * 40
ORDER = "title <@> bm25_query(...)"
TEST_ORDERS = hashlib.sha256(json.dumps(sorted(
    (str(i), ORDER) for i in range(100))).encode()).hexdigest()


def source_run():
    return {"id": 100, "run_attempt": 1, "run_number": 10,
            "head_sha": HARNESS}


def documents(dataset="cranfield", size="10K"):
    large = dataset != "cranfield"
    count = ({"10K": 10000, "100K": 100000, "1M": 1000000,
              "full": 8841823}[size]
             if large else 1400)
    base, head = arm(), arm()
    for result, sha in ((base, BASE), (head, HEAD)):
        result["sha"] = sha
        result["compatibility"].update(
            dataset=dataset, documents=count, protocol=2,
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
    corpus = {"dataset": dataset, "documents": count,
              **({"requested_size": size, "corpus_bytes": 1000,
                  "corpus_sha256": "f" * 64} if large else {})}
    if dataset == "multi-field":
        corpus = mf.CORPORA[size].copy()
        for result in (base, head):
            result["compatibility"].update(**corpus, **mf.PROTOCOL)
            result["compatibility"]["pg_version"] = "PostgreSQL 17.11"
            result["compatibility"]["settings"] = mf.FIXED_SETTINGS.copy()
            result["compatibility"]["hashes"].update(
                {f.name: "d" * 64 for f in mf.FILES})
            result["binary_sha256"] = "a" * 64
            result["gold"] = "SQL gold and public multi-field ranking agree"
            result["rankings"] = {
                str(i): [{"docid": "abc", "score": -1}] for i in range(100)}
            scan = {"Node Type": "Index Scan", "Index Name": "documents_bm25",
                    "Relation Name": "documents", "Actual Loops": 1,
                    "Order By": ORDER,
                    "Actual Rows": 1}
            result["samples"] = {q: [
                [{"Plan": {"Node Type": "Limit", "Plans": [scan],
                           "Actual Loops": 1, "Actual Rows": 1},
                  "Execution Time": ms}] for ms in (1, 3, 2)]
                for q in result["rankings"]}
    from compare_cranfield import compare
    return {
        "base/result.json": base, "head/result.json": head,
        "comparison.json": compare(base, head),
        "dataset.json": corpus,
        "provenance.json": {
            "harness_sha": HARNESS, "run_attempt": "1",
            "cpu": "CPU", "machine": "Linux", "memory": "RAM", "image": "1",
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
    def check(self, files=None, dataset="cranfield", size="10K"):
        blob, digest = archive(files or documents(dataset, size))
        return read_archive(blob, digest, source_run(),
                            Request(dataset, size, BASE, HEAD), dataset, size)

    @patch.object(mf, "ORDERS_SHA", TEST_ORDERS)
    def test_multi_field_larger_scale_is_pinned_and_cannot_be_substituted(self):
        files = documents("multi-field", "100K")
        row = self.check(files, "multi-field", "100K")
        self.assertEqual(row["documents"], 100000)
        self.assertEqual(row["report"]["base_median"], 2)
        with self.assertRaises(ValueError):
            self.check(documents("multi-field"), "multi-field", "100K")
        for key in ("corpus_sha256", "excluded_nul_ordinals", "corpus_bytes"):
            bad = copy.deepcopy(files)
            bad["dataset.json"][key] = mf.CORPUS[key]
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.check(bad, "multi-field", "100K")

    def test_complete_reports_recompute_for_both_protocols(self):
        for dataset in ("cranfield", "msmarco", "wikipedia"):
            with self.subTest(dataset=dataset):
                row = self.check(dataset=dataset)
                self.assertEqual(row["report"]["delta_pct"], 0)
                self.assertEqual(row["queries"], 225 if dataset == "cranfield"
                                 else 800)

    @patch.object(mf, "ORDERS_SHA", TEST_ORDERS)
    def test_multi_field_requires_complete_settings_with_units(self):
        for name in ("work_mem", "server_encoding", "block_size",
                     "pg_textsearch.compress_segments"):
            files = documents("multi-field")
            for arm in ("base", "head"):
                identity = files[f"{arm}/result.json"]["compatibility"]
                del identity["settings"][name]
            with self.subTest(missing=name), self.assertRaises(ValueError):
                self.check(files, "multi-field")

        for name, value, base_unit, head_unit in (
            ("work_mem", "4096", "MB", "MB"),
            ("pg_textsearch.max_segment_size", "4095", "MB", "kB"),
        ):
            files = documents("multi-field")
            for arm, unit in (("base", base_unit), ("head", head_unit)):
                identity = files[f"{arm}/result.json"]["compatibility"]
                identity["settings"][name] = [value, unit]
            with self.subTest(units=name), self.assertRaises(ValueError):
                self.check(files, "multi-field")

    @patch.object(mf, "ORDERS_SHA", TEST_ORDERS)
    def test_multi_field_rechecks_plans_gold_inputs_hits_and_trial_means(self):
        files = documents("multi-field")
        self.assertEqual(self.check(files, "multi-field")["report"]
                         ["base_median"], 2)
        for mutate in (
            lambda f: f["dataset.json"].update(queries_sha256="a" * 64),
            lambda f: f["comparison.json"].update(delta_pct=30),
            lambda f: f["base/result.json"].update(gold="skipped"),
            lambda f: f["head/result.json"]["compatibility"].update(
                title_weight=1),
            lambda f: f["head/result.json"]["rankings"]["0"][0].update(
                docid="changed"),
            lambda f: f["base/result.json"]["samples"]["0"].pop(),
            lambda f: f["base/result.json"]["samples"]["0"][0][0]["Plan"]
                ["Plans"][0].update(**{"Actual Loops": 0}),
            lambda f: f["head/result.json"]["samples"]["0"][0][0]["Plan"]
                ["Plans"][0].update({"Order By": "bm25_query(title_only)"}),
            lambda f: f["head/result.json"]["samples"]["0"][0][0].update(
                **{"Execution Time": -1}),
        ):
            bad = copy.deepcopy(files)
            mutate(bad)
            with self.subTest(mutate=mutate), self.assertRaises(ValueError):
                self.check(bad, "multi-field")

    def test_rejects_mismatched_sha_partial_or_fabricated_results(self):
        for mutate in (
            lambda f: f["head/result.json"].update(sha=BASE),
            lambda f: f["provenance.json"].update(harness_sha=HEAD),
            lambda f: f["provenance.json"].update(run_attempt="2"),
            lambda f: f["dataset.json"].update(documents=1),
            lambda f: f["dataset.json"].update(documents=True),
            lambda f: f["base/result.json"]["samples"][0].update(
                total_ms=float("nan")),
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
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)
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

    def test_rejects_symlink_members(self):
        blob, _ = archive(documents())
        out = io.BytesIO(blob)
        with zipfile.ZipFile(out, "a") as z:
            link = zipfile.ZipInfo("summary.md")
            link.create_system = 3
            link.external_attr = (stat.S_IFLNK | 0o777) << 16
            z.writestr(link, "/etc/passwd")
        blob = out.getvalue()
        with self.assertRaises(ValueError):
            read_archive(blob, "sha256:" + hashlib.sha256(blob).hexdigest(),
                         source_run(), Request("all", "100K", BASE, HEAD),
                         "cranfield", "10K")

    def test_json_decompression_never_uses_an_unbounded_read(self):
        original = zipfile.ZipExtFile.read

        def bounded(stream, count=-1):
            self.assertGreater(count, 0)
            self.assertLessEqual(count, 8 * 1024 * 1024 + 1)
            return original(stream, count)

        with patch.object(zipfile.ZipExtFile, "read", bounded):
            self.check()


class FakeGitHub:
    def __init__(self, dataset="all", writable=True, size="10K"):
        import base64
        self.writable = writable
        self.workflow = b"name: Benchmarks\n"
        repo = {"id": 1, "full_name": REPOSITORY, "default_branch": "main"}
        self.run = {**source_run(), "repository": repo,
                    "head_repository": repo, "workflow_id": 42,
                    "head_branch": "harness", "event": "workflow_dispatch",
                    "path": WORKFLOW, "status": "completed",
                    "conclusion": "success",
                    "display_title": f"{PREFIX}{dataset} {size} {BASE} {HEAD}"}
        self.pr = {
            "number": 659, "state": "open", "merged_at": None,
            "head": {"sha": HEAD, "repo": repo},
            "base": {"sha": BASE, "repo": repo, "ref": "main"}}
        self.routes = {
            "": repo, "actions/runs/100": self.run,
            "actions/workflows/benchmark.yml": {
                "id": 42, "path": WORKFLOW, "name": "Benchmarks"},
            f"contents/{WORKFLOW}?ref={HARNESS}": {
                "encoding": "base64",
                "content": base64.b64encode(self.workflow).decode()},
            f"commits/{HEAD}/pulls": [self.pr],
            "pulls/659": self.pr, "branches/main": {"commit": {"sha": BASE}},
        }
        datasets = ("msmarco", "wikipedia") if dataset == "all" \
            else (dataset,)
        self.jobs = [
            {"name": name, "status": "completed", "conclusion": "success",
             "run_attempt": 1, "run_id": 100}
            for name in ("benchmark-checks", "plan-comparison",
                         *(f"compare ({d})" for d in datasets))]
        self.artifacts, self.blobs = [], {}
        for i, name in enumerate(datasets, 1):
            target_size = ({"msmarco": "1M", "wikipedia": "100K"}[name]
                           if dataset == "all" else size)
            files = documents(name, target_size)
            files["summary.md"] = "::error::DO NOT EXECUTE $(touch /tmp/bad)"
            blob, digest = archive(files)
            self.blobs[i] = blob
            self.artifacts.append({
                "id": i, "name": f"revision-comparison-{name}-100-1",
                "size_in_bytes": len(blob), "digest": digest, "expired": False,
                "workflow_run": {
                    "id": 100, "head_sha": HARNESS, "repository_id": 1,
                    "head_repository_id": 1, "head_branch": "harness"}})
        self.comments, self.writes = [], []
        self.after_write = self.after_download = lambda: None

    def get(self, path):
        if path.startswith("issues/comments/"):
            return copy.deepcopy(next(c for c in self.comments
                                      if path.endswith("/" + str(c["id"]))))
        return copy.deepcopy(self.routes[path])

    def pages(self, path, field=None):
        if path.endswith("/jobs"):
            return copy.deepcopy(self.jobs)
        if path.endswith("/artifacts"):
            return copy.deepcopy(self.artifacts)
        if path == "issues/659/comments":
            return copy.deepcopy(self.comments)
        return self.get(path)

    def download(self, artifact_id):
        self.after_download()
        return self.blobs[artifact_id]

    def write(self, method, path, payload):
        assert self.writable
        self.writes.append((method, path, payload))
        if method == "POST":
            self.comments.append({"id": 200, "user": BOT,
                                  "body": payload["body"]})
        else:
            next(c for c in self.comments if path.endswith("/" + str(c["id"]))
                 )["body"] = payload["body"]
        self.after_write()
        return copy.deepcopy(self.comments[-1])

    def event(self):
        return {"action": "completed", "repository": self.routes[""],
                "workflow_run": copy.deepcopy(self.run)}


class PublicationTest(unittest.TestCase):
    def publish(self, api):
        return publish(api, 100, api.workflow, event=api.event())

    @patch.object(mf, "ORDERS_SHA", TEST_ORDERS)
    def test_multi_field_uses_only_the_document_protocol(self):
        for size, count in (("10K", "10,000"), ("100K", "100,000")):
            body = self.publish(FakeGitHub("multi-field", size=size))
            self.assertIn("MS MARCO v2", body)
            self.assertIn("biased archive-order sample", body)
            self.assertIn(f"{count} | 100 |", body)
            self.assertIn("EXPLAIN ANALYZE", body)
            self.assertNotIn("800 queries", body)

    def test_create_update_and_idempotent_bot_only_comment(self):
        api = FakeGitHub()
        api.comments = [{"id": 199, "user": {"id": 1, "type": "User"},
                         "body": MARKER + " human copy"}]
        body = self.publish(api)
        self.assertIn("MS MARCO", body)
        self.assertIn("Wikipedia", body)
        self.assertNotIn("| Cranfield", body)
        self.assertIn("1,000,000", body)
        self.assertIn("100,000", body)
        self.assertNotIn("DO NOT EXECUTE", body)
        self.assertEqual(len(api.writes), 1)
        self.publish(api)
        self.assertEqual(len(api.writes), 1)
        api.comments[-1]["body"] = api.comments[-1]["body"].split("\n")[0]
        self.publish(api)
        self.assertEqual(api.writes[-1][0], "PATCH")
        self.assertEqual(api.comments[0]["body"], MARKER + " human copy")

    def test_single_workload_and_enforced_read_only_preview(self):
        api = FakeGitHub("msmarco", writable=False)
        self.assertIn("MS MARCO", publish(api, 100, api.workflow))
        self.assertEqual(api.writes, [])
        api = FakeGitHub()
        api.run["display_title"] = "Benchmarks"
        self.assertIsNone(self.publish(api))
        self.assertEqual(api.writes, [])

    def test_rejects_bad_workflow_event_run_or_current_pr(self):
        mutations = (
            lambda a: a.run.update(event="pull_request"),
            lambda a: a.run.update(workflow_id=43),
            lambda a: a.run.update(path=".github/workflows/evil.yml"),
            lambda a: a.run.update(conclusion="failure"),
            lambda a: a.run.update(head_repository={"full_name": "fork/repo"}),
            lambda a: a.routes[f"contents/{WORKFLOW}?ref={HARNESS}"].update(
                content="ZXZpbA=="),
            lambda a: a.pr["head"].update(sha=BASE),
            lambda a: a.pr["head"]["repo"].update(full_name="fork/repo"),
            lambda a: a.pr["base"].update(sha=HEAD),
            lambda a: a.pr.update(state="closed"),
            lambda a: a.routes["branches/main"]["commit"].update(sha=HEAD),
            lambda a: a.routes[f"commits/{HEAD}/pulls"].append(a.pr),
            lambda a: a.jobs.pop(),
            lambda a: a.jobs[0].update(conclusion="failure"),
            lambda a: a.artifacts.pop(),
            lambda a: a.artifacts.append(copy.deepcopy(a.artifacts[0])),
            lambda a: a.artifacts[0].update(expired=True),
            lambda a: a.artifacts[0]["workflow_run"].update(head_sha=HEAD),
            lambda a: a.run.update(display_title=PREFIX + "invalid"),
        )
        for mutate in mutations:
            api = FakeGitHub()
            mutate(api)
            with self.subTest(mutate=mutate), self.assertRaises(ValueError):
                self.publish(api)
            self.assertEqual(api.writes, [])

    def test_event_attempt_and_race_are_rechecked_before_writing(self):
        api = FakeGitHub()
        event = api.event()
        event["workflow_run"]["run_attempt"] = 2
        with self.assertRaises(ValueError):
            publish(api, 100, api.workflow, event=event)
        api = FakeGitHub()
        api.after_download = lambda: api.pr["head"].update(sha=BASE)
        with self.assertRaises(ValueError):
            self.publish(api)
        self.assertEqual(api.writes, [])

    def test_does_not_replace_newer_or_ambiguous_bot_comments(self):
        for marker in (f"{MARKER} run=101 number=11 attempt=1 -->\nnewer",
                       f"{MARKER} run=100 number=10 attempt=2 -->\nrerun"):
            api = FakeGitHub()
            api.comments = [{"id": 200, "user": BOT, "body": marker}]
            self.assertIsNone(self.publish(api))
            self.assertEqual(api.writes, [])
        for comments in (
            [{"id": 200, "user": BOT, "body": MARKER + " malformed"}],
            [{"id": 200, "user": BOT,
              "body": f"{MARKER} run=99 number=9 attempt=1 -->\nold"}] * 2,
        ):
            api = FakeGitHub()
            api.comments = comments
            with self.assertRaises(ValueError):
                self.publish(api)
            self.assertEqual(api.writes, [])

    def test_withdraws_measurements_if_pr_changes_during_write(self):
        api = FakeGitHub()
        api.after_write = lambda: api.pr["head"].update(sha=BASE)
        self.publish(api)
        self.assertEqual(len(api.writes), 2)
        self.assertIn("withdrawn", api.comments[-1]["body"])
        self.assertNotIn("| Cranfield", api.comments[-1]["body"])


class TransportTest(unittest.TestCase):
    def test_artifact_redirect_never_receives_api_token(self):
        api = GitHub.__new__(GitHub)
        api.writable, api.token, api.opener = False, "test-only", Mock()
        api.opener.open.side_effect = [
            urllib.error.HTTPError(
                "https://api.github.com", 302, "Found",
                {"Location": "https://results.blob.core.windows.net/signed"},
                None),
            io.BytesIO(b"archive"),
        ]
        self.assertEqual(api.download(1), b"archive")
        first, second = [c.args[0] for c in api.opener.open.call_args_list]
        self.assertEqual(first.get_header("Authorization"), "Bearer test-only")
        self.assertIsNone(second.get_header("Authorization"))
        with self.assertRaises(ValueError):
            api.write("POST", "issues/659/comments", {"body": "not allowed"})
        self.assertEqual(api.opener.open.call_count, 2)

    def test_rejects_non_blob_redirect_before_following(self):
        api = GitHub.__new__(GitHub)
        api.writable, api.token, api.opener = False, "test-only", Mock()
        api.opener.open.side_effect = urllib.error.HTTPError(
            "https://api.github.com", 302, "Found",
            {"Location": "https://attacker.example/token"}, None)
        with self.assertRaises(ValueError):
            api.download(1)
        self.assertEqual(api.opener.open.call_count, 1)

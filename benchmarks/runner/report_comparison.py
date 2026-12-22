#!/usr/bin/env python3
"""Trusted default-branch publisher; artifacts are data, never executable."""

import argparse
import base64
from dataclasses import dataclass
import hashlib
import io
import json
import math
import os
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request
import zipfile

from compare_cranfield import compare, comparison_matrix, comparison_target
import compare_multi_field as mf


REPOSITORY = "timescale/pg_textsearch"
WORKFLOW = ".github/workflows/benchmark.yml"
PREFIX = "bm25-compare:v1 "
MARKER = "<!-- pgts-benchmark-comparison:v1"
BOT = {"id": 41898282, "login": "github-actions[bot]", "type": "Bot"}
LIMIT = 8 * 1024 * 1024
SHA = re.compile(r"[0-9a-f]{40}")
HASH = re.compile(r"[0-9a-f]{64}")


@dataclass(frozen=True)
class Request:
    dataset: str
    size: str
    base: str
    head: str


def require(condition, message="Invalid benchmark publication data"):
    if not condition:
        raise ValueError(message)


def integer(value):
    require(type(value) is int and 0 < value < 10**20)
    return value


def strict_json(data):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result)
            result[key] = value
        return result

    def bounded(value, depth=0):
        require(depth < 12)
        if isinstance(value, dict):
            require(len(value) <= 2000)
            for key, child in value.items():
                require(isinstance(key, str) and len(key) <= 256)
                bounded(child, depth + 1)
        elif isinstance(value, list):
            require(len(value) <= 2000)
            for child in value:
                bounded(child, depth + 1)
        elif isinstance(value, str):
            require(len(value) <= 16384)
        elif type(value) in (float, int):
            require(math.isfinite(value) and abs(value) <= 1e100)

    require(len(data) <= LIMIT)
    result = json.loads(data, object_pairs_hook=unique)
    bounded(result)
    return result


def publication_request(title):
    if not title.startswith(PREFIX):
        return None
    match = re.fullmatch(
        re.escape(PREFIX) + r"(all|cranfield|msmarco|wikipedia|multi-field) "
        r"(10K|100K|1M|full) ([0-9a-f]{40}) ([0-9a-f]{40})", title)
    require(match is not None)
    request = Request(*match.groups())
    comparison_matrix(request.dataset, request.size)
    return request


def read_archive(blob, digest, run, request, dataset, size):
    try:
        require(len(blob) <= LIMIT)
        require(digest == "sha256:" + hashlib.sha256(blob).hexdigest())
        with zipfile.ZipFile(io.BytesIO(blob)) as archive:
            infos = archive.infolist()
            require(len(infos) <= 64)
            require(sum(i.file_size for i in infos) <= 64 * 1024 * 1024)
            names = set()
            for info in infos:
                path = PurePosixPath(info.filename)
                require(info.filename not in names)
                names.add(info.filename)
                require(re.fullmatch(r"[A-Za-z0-9._/-]{1,200}",
                                     info.filename) is not None)
                require(not path.is_absolute() and ".." not in path.parts
                        and "\\" not in info.filename
                        and str(path) == info.filename.rstrip("/"))
                require(not stat.S_ISLNK(info.external_attr >> 16)
                        and not info.flag_bits & 1)

            def read(name):
                require(name in names)
                require(archive.getinfo(name).file_size <= LIMIT)
                with archive.open(name) as stream:
                    return strict_json(stream.read(LIMIT + 1))

            base, head = read("base/result.json"), read("head/result.json")
            published = read("comparison.json")
            corpus, provenance = read("dataset.json"), read("provenance.json")
        _, expected = comparison_target(dataset, size)
        documents = corpus["documents"]
        require(type(documents) is int and 0 < documents <= 100_000_000)
        require(expected is None or documents == expected)
        require(corpus["dataset"] == dataset)
        if dataset != "cranfield":
            require(corpus["requested_size"] == size)
            integer(corpus["corpus_bytes"])
            require(HASH.fullmatch(corpus["corpus_sha256"]) is not None)
        require(provenance["harness_sha"] == run["head_sha"])
        require(provenance["run_attempt"] == str(run["run_attempt"]))
        require(provenance["run_url"] ==
                f"https://github.com/{REPOSITORY}/actions/runs/{run['id']}")
        queries = 225 if dataset == "cranfield" else 800
        multi = dataset == "multi-field"
        if multi:
            require(corpus == mf.CORPUS)
            queries = integer(corpus["queries"])
            for key in ("cpu", "machine", "memory", "image"):
                require(isinstance(provenance[key], str) and provenance[key])
        for arm, sha in ((base, request.base), (head, request.head)):
            require(arm["sha"] == sha)
            identity = arm["compatibility"]
            require(identity["protocol"] == (3 if multi else 2))
            for key in ("dataset", "documents"):
                require(identity[key] == corpus[key])
            if dataset != "cranfield":
                for key in ("requested_size", "corpus_bytes", "corpus_sha256"):
                    require(identity[key] == corpus[key])
            require(identity["settings"]["pg_textsearch.compress_segments"]
                    == "on")
            require(all(isinstance(value, str) and HASH.fullmatch(value)
                        for value in identity["hashes"].values()))
            require("compare_cranfield.py" in identity["hashes"])
            if multi:
                require(HASH.fullmatch(arm["binary_sha256"]) is not None)
                require(isinstance(identity["pg_version"], str)
                        and identity["pg_version"].startswith("PostgreSQL 17."))
                require(all(isinstance(v, str)
                            for v in identity["settings"].values()))
                require(identity["settings"]["jit"] == "off"
                        and identity["settings"]["enable_seqscan"] == "off"
                        and identity["settings"]["shared_buffers"] == "16384"
                        and identity["settings"]["maintenance_work_mem"] == "65536"
                        and identity["settings"]["max_parallel_maintenance_workers"]
                        == "0")
                require(all(f.name in identity["hashes"] for f in mf.FILES))
                continue  # compare() checks every executed plan and warmup.
            require("compare_cranfield.sql" in identity["hashes"])
            require(sum(r["full_oracle"] is True
                        for r in arm["rankings"].values()) ==
                    (225 if dataset == "cranfield" else 8))
            for ranking in arm["rankings"].values():
                require(type(ranking["full_oracle"]) is bool
                        and len(ranking["actual"]) <= 10
                        and len(ranking["expected"]) <= 10)
            for sample in arm["samples"]:
                require(type(sample["total_ms"]) in (int, float)
                        and 0.000001 <= sample["total_ms"] <= 4_500_000)
        report = compare(base, head)
        require(report == published)
        require(all(type(report[k]) in (int, float)
                    and math.isfinite(report[k])
                    for k in ("base_median", "head_median", "delta_pct")))
        return {"dataset": dataset, "documents": documents, "queries": queries,
                "report": report}
    except (ValueError, KeyError, TypeError, AttributeError, IndexError,
            UnicodeError, RecursionError,
            OverflowError, zipfile.BadZipFile):
        # Do not echo attacker-controlled query IDs or JSON into workflow logs.
        raise ValueError("Invalid comparison artifact") from None


def owned(comment):
    return all(comment.get("user", {}).get(k) == v for k, v in BOT.items())


def render(run, request, rows):
    marker = (f"{MARKER} run={run['id']} number={run['run_number']} "
              f"attempt={run['run_attempt']} -->")
    labels = {"cranfield": "Cranfield", "msmarco": "MS MARCO",
              "multi-field": "MS MARCO v2 title/body",
              "wikipedia": "Wikipedia"}
    lines = [
        marker, "### Benchmark comparison", "",
        f"Base `{request.base}` to candidate `{request.head}`.",
        f"[Run {run['id']}, attempt {run['run_attempt']}]"
        f"(https://github.com/{REPOSITORY}/actions/runs/{run['id']})"
        f" · harness `{run['head_sha']}`.", "",
        "| Workload | Documents | Queries | Base ms/query | "
        "Candidate ms/query | Change |",
        "|---|---:|---:|---:|---:|---:|",
    ]
    for row in rows:
        report = row["report"]
        lines.append(
            f"| {labels[row['dataset']]} | {row['documents']:,} | "
            f"{row['queries']} | {report['base_median']:.6f} | "
            f"{report['head_median']:.6f} | {report['delta_pct']:+.2f}% |")
    lines.extend([
        "", "Lower is faster. Isolated base then candidate on the same "
        "runner per workload.",
        mf.DESCRIPTION if request.dataset == "multi-field" else
        "Median of three warm server-side query loops. "
        "Correctness: all 225 Cranfield queries use standalone top-10 oracles. "
        "Larger workloads use eight full-corpus oracles, standalone score "
        "checks for returned documents and all-query base/candidate parity; "
        "not exhaustive standalone top-K validation of all 800 queries.",
        "Self-reported benchmark evidence, not independent attestation or a "
        "speedup/regression verdict. One build per arm, fixed arm order and "
        "uncalibrated machine noise. Workloads have different semantics.",
        "Only these exact revisions are covered; later commits are not. "
        "Raw samples, settings, corpus hashes and diagnostics are in the "
        "run's artifacts.",
    ])
    return "\n".join(lines) + "\n"


def publish(api, run_id, trusted_workflow, *, event=None):
    integer(run_id)
    run_path = f"actions/runs/{run_id}"
    run = api.get(run_path)
    request = publication_request(run["display_title"])
    if request is None:
        return None
    require(not api.writable or event is not None)
    repo = api.get("")
    require(repo["full_name"] == REPOSITORY and repo["default_branch"] == "main")
    workflow = api.get("actions/workflows/benchmark.yml")
    require(workflow["path"] == WORKFLOW and workflow["name"] == "Benchmarks")
    require(run["id"] == run_id and run["workflow_id"] == workflow["id"]
            and run["path"] == WORKFLOW and run["event"] == "workflow_dispatch"
            and run["status"] == "completed" and run["conclusion"] == "success")
    integer(run["run_attempt"])
    integer(run["run_number"])
    require(SHA.fullmatch(run["head_sha"]) is not None)

    def upstream(repository):
        return (isinstance(repository, dict)
                and repository.get("id") == repo["id"]
                and repository.get("full_name") == REPOSITORY)

    require(upstream(run["repository"]) and upstream(run["head_repository"]))
    if event is not None:
        require(event["action"] == "completed" and upstream(event["repository"]))
        require(all(event["workflow_run"][key] == run[key] for key in
                    ("id", "run_attempt", "head_sha", "workflow_id")))
    source = api.get(f"contents/{WORKFLOW}?ref={run['head_sha']}")
    require(source["encoding"] == "base64")
    source_bytes = base64.b64decode(
        "".join(source["content"].splitlines()), validate=True)
    require(source_bytes.replace(b"\r\n", b"\n") ==
            trusted_workflow.replace(b"\r\n", b"\n"),
            "Source workflow differs from trusted workflow; dispatch from main")
    candidates = [
        pr for pr in api.pages(f"commits/{request.head}/pulls")
        if pr["state"] == "open" and pr["head"]["sha"] == request.head
        and upstream(pr["head"]["repo"]) and upstream(pr["base"]["repo"])
        and pr["base"]["ref"] == repo["default_branch"]]
    require(len(candidates) == 1, "Expected exactly one current upstream PR")
    number = integer(candidates[0]["number"])
    branch = urllib.parse.quote(repo["default_branch"], safe="")

    def current():
        latest = api.get(run_path)
        require(all(latest[key] == run[key] for key in
                    ("id", "run_attempt", "head_sha", "workflow_id",
                     "status", "conclusion", "display_title")),
                "Source run changed or was rerun")
        pr = api.get(f"pulls/{number}")
        require(pr["number"] == number and pr["state"] == "open"
                and pr["merged_at"] is None
                and upstream(pr["head"]["repo"])
                and upstream(pr["base"]["repo"])
                and pr["head"]["sha"] == request.head
                and pr["base"]["sha"] == request.base
                and pr["base"]["ref"] == repo["default_branch"]
                and api.get(f"branches/{branch}")["commit"]["sha"] == request.base,
                "Comparison no longer matches the current PR head and base")

    current()
    matrix = comparison_matrix(request.dataset, request.size)["include"]
    expected_jobs = {"benchmark-checks", "plan-comparison",
                     *(f"compare ({r['dataset']})" for r in matrix)}
    jobs = api.pages(
        f"{run_path}/attempts/{run['run_attempt']}/jobs", "jobs")
    selected = [j for j in jobs if j["name"] in expected_jobs
                or j["name"].startswith("compare (")]
    require(len(selected) == len(expected_jobs)
            and {j["name"] for j in selected} == expected_jobs)
    require(all(j["status"] == "completed" and j["conclusion"] == "success"
                and j["run_attempt"] == run["run_attempt"]
                and j["run_id"] == run_id for j in selected))
    expected = {
        f"revision-comparison-{r['dataset']}-{run_id}-{run['run_attempt']}": r
        for r in matrix}
    artifacts = {}
    for artifact in api.pages(f"{run_path}/artifacts", "artifacts"):
        name = artifact["name"]
        if name not in expected:
            previous = re.fullmatch(
                r"revision-comparison-(cranfield|msmarco|wikipedia|multi-field)"
                rf"-{run_id}-([1-9][0-9]*)", name)
            require(previous is not None
                    and 0 < int(previous[2]) < run["run_attempt"])
            continue  # Retained artifacts from earlier attempts are not read.
        require(name not in artifacts and artifact["expired"] is False)
        require(integer(artifact["size_in_bytes"]) <= LIMIT)
        identity = artifact["workflow_run"]
        require(identity["id"] == run_id and identity["head_sha"] == run["head_sha"]
                and identity["repository_id"] == repo["id"]
                and identity["head_repository_id"] == repo["id"]
                and identity["head_branch"] == run["head_branch"])
        artifacts[name] = artifact
    require(artifacts.keys() == expected.keys(), "Missing comparison artifacts")
    rows = []
    for name, workload in expected.items():
        artifact = artifacts[name]
        rows.append(read_archive(
            api.download(integer(artifact["id"])), artifact["digest"], run,
            request, workload["dataset"], workload["size"]))
    body = render(run, request, rows)
    if not api.writable:
        current()
        return body


    comments = [c for c in api.pages(f"issues/{number}/comments")
                if owned(c) and c["body"].startswith(MARKER)]
    require(len(comments) <= 1, "Multiple bot benchmark comments; refusing edit")
    comment = comments[0] if comments else None
    if comment:
        match = re.fullmatch(
            re.escape(MARKER) + r" run=([1-9][0-9]*) number=([1-9][0-9]*) "
            r"attempt=([1-9][0-9]*) -->", comment["body"].splitlines()[0])
        require(match is not None, "Malformed bot comment; refusing edit")
        old_id, old_number, old_attempt = map(int, match.groups())
        require(old_number != run["run_number"] or old_id == run_id)
        if (old_number, old_attempt) > (run["run_number"], run["run_attempt"]):
            return None
        path = f"issues/comments/{integer(comment['id'])}"
        fresh = api.get(path)
        require(owned(fresh) and fresh["body"] == comment["body"])
        if fresh["body"] == body:
            current()
            return body
    else:
        path = f"issues/{number}/comments"
    current()
    result = api.write("PATCH" if comment else "POST", path, {"body": body})
    require(owned(result) and result["body"] == body)
    try:
        current()
    except ValueError:
        path = f"issues/comments/{integer(result['id'])}"
        fresh = api.get(path)
        require(owned(fresh) and fresh["body"] == body)
        withdrawn = body.splitlines()[0] + (
            "\nMeasurements withdrawn: the source run or current PR/base "
            "changed during publication. Dispatch a fresh comparison.\n")
        api.write("PATCH", path, {"body": withdrawn})
        return withdrawn
    return body


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class GitHub:
    def __init__(self, *, writable=False):
        self.writable = writable
        self.token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")
        if not self.token:
            self.token = subprocess.run(
                ["gh", "auth", "token", "--hostname", "github.com"],
                check=True, capture_output=True, text=True).stdout.strip()
        require(bool(self.token), "GitHub authentication is required")
        self.opener = urllib.request.build_opener(NoRedirect())

    def open(self, path, method="GET", payload=None):
        require(method == "GET" or self.writable,
                "Writes are disabled in read-only preview")
        request = urllib.request.Request(
            f"https://api.github.com/repos/{REPOSITORY}"
            + ("/" + path if path else ""),
            data=json.dumps(payload).encode() if payload is not None else None,
            method=method, headers={
                "Authorization": "Bearer " + self.token,
                "Accept": "application/vnd.github+json",
                "X-GitHub-Api-Version": "2022-11-28",
                "Content-Type": "application/json",
                "User-Agent": "pg-textsearch-benchmark-reporter"})
        return self.opener.open(request, timeout=30)

    def request(self, path, method="GET", payload=None):
        with self.open(path, method, payload) as response:
            data = response.read(LIMIT + 1)
        require(len(data) <= LIMIT, "GitHub API response exceeds size limit")
        return json.loads(data)

    def get(self, path):
        return self.request(path)

    def write(self, method, path, payload):
        require(self.writable and method in ("POST", "PATCH"),
                "Writes are disabled in read-only preview")
        return self.request(path, method, payload)

    def pages(self, path, field=None):
        result = []
        for page in range(1, 11):
            data = self.get(path + ("&" if "?" in path else "?")
                            + f"per_page=100&page={page}")
            values = data[field] if field else data
            require(isinstance(values, list))
            result.extend(values)
            if len(values) < 100:
                return result
        raise ValueError("GitHub pagination limit exceeded; refusing partial data")

    def download(self, artifact_id):
        try:
            with self.open(f"actions/artifacts/{artifact_id}/zip"):
                raise ValueError("Expected GitHub's signed artifact redirect")
        except urllib.error.HTTPError as error:
            require(error.code == 302, "GitHub artifact download failed")
            location = error.headers["Location"]
        url = urllib.parse.urlsplit(location)
        require(url.scheme == "https" and url.username is None
                and url.password is None and url.port in (None, 443)
                and url.hostname is not None
                and (url.hostname.endswith(".blob.core.windows.net")
                     or url.hostname.endswith(".actions.githubusercontent.com")),
                "Unexpected artifact download host")
        # Never forward the API Authorization header to the signed blob URL.
        with self.opener.open(urllib.request.Request(location),
                              timeout=60) as response:
            data = response.read(LIMIT + 1)
        require(len(data) <= LIMIT, "Artifact exceeds compressed size limit")
        return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true",
                        help="Authenticate and render only; HTTP writes disabled")
    parser.add_argument("--run-id", type=int,
                        help="Read-only local preview of an opted-in source run")
    args = parser.parse_args()
    try:
        event = None
        if args.run_id is not None:
            require(args.dry_run, "--run-id requires --dry-run")
            run_id = args.run_id
        else:
            require(os.environ.get("GITHUB_EVENT_NAME") == "workflow_run"
                    and os.environ.get("GITHUB_REPOSITORY") == REPOSITORY
                    and os.environ.get("GITHUB_SERVER_URL") == "https://github.com",
                    "Publishing requires the trusted workflow_run context")
            event = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_bytes())
            run_id = event["workflow_run"]["id"]
        trusted = Path(__file__).resolve().parents[2] / WORKFLOW
        body = publish(GitHub(writable=not args.dry_run), run_id,
                       trusted.read_bytes(), event=event)
        print(body if body and args.dry_run else
              "Comparison comment processed." if body else
              "No eligible comparison publication.")
        return 0
    except urllib.error.URLError:
        print("GitHub API request failed; no successful publication confirmed.",
              file=sys.stderr)
    except subprocess.CalledProcessError:
        print("GitHub authentication failed.", file=sys.stderr)
    except (ValueError, KeyError, TypeError, OSError, RecursionError):
        print("Benchmark publication rejected; check source, current revisions "
              "and artifact contract.", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())

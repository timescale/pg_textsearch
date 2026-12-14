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
import zipfile

from compare_cranfield import compare, comparison_matrix, comparison_target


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


def require(condition):
    if not condition:
        raise ValueError("Invalid benchmark publication data")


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
        re.escape(PREFIX) + r"(all|cranfield|msmarco|wikipedia) "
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
                return strict_json(archive.read(name))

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
        for arm, sha in ((base, request.base), (head, request.head)):
            require(arm["sha"] == sha)
            identity = arm["compatibility"]
            require(identity["protocol"] == 2)
            for key in ("dataset", "documents"):
                require(identity[key] == corpus[key])
            if dataset != "cranfield":
                for key in ("requested_size", "corpus_bytes", "corpus_sha256"):
                    require(identity[key] == corpus[key])
            require(identity["settings"]["pg_textsearch.compress_segments"]
                    == "on")
            for key in ("compare_cranfield.py", "compare_cranfield.sql"):
                require(HASH.fullmatch(identity["hashes"][key]) is not None)
            require(sum(r["full_oracle"] is True
                        for r in arm["rankings"].values()) ==
                    (225 if dataset == "cranfield" else 8))
            for ranking in arm["rankings"].values():
                require(len(ranking["actual"]) <= 10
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
    except (ValueError, KeyError, TypeError, UnicodeError, RecursionError,
            OverflowError, zipfile.BadZipFile):
        # Do not echo attacker-controlled query IDs or JSON into workflow logs.
        raise ValueError("Invalid comparison artifact") from None

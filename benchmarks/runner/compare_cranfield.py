#!/usr/bin/env python3
"""Manual, same-host corpus comparison of two reviewed upstream SHAs."""

import argparse
from contextlib import contextmanager
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

import compare_multi_field as mf


HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
CRANFIELD = HERE.parent / "sql" / "cranfield"


def comparison_matrix(dataset="all", size="100K"):
    if dataset == "all":
        return {"include": [{"dataset": "msmarco", "size": "1M"},
                            {"dataset": "wikipedia", "size": "100K"}]}
    comparison_target(dataset, size)
    return {"include": [{"dataset": dataset, "size": size}]}


def comparison_target(dataset, size):
    if dataset == "multi-field":
        if size not in mf.CORPORA:
            raise ValueError("multi-field requires wikipedia_size=10K or 100K")
        return dataset, mf.CORPORA[size]["documents"]
    if dataset == "cranfield":
        return "cranfield", 1400
    sizes = {"10K": 10000, "100K": 100000}
    if dataset == "msmarco":
        sizes.update({"1M": 1000000, "full": 8841823})
    elif dataset == "wikipedia":
        # Existing subset downloader uses Simple Wikipedia, not English 1M.
        sizes["full"] = None
    if dataset not in ("msmarco", "wikipedia") or size not in sizes:
        raise ValueError(f"Unsupported comparison dataset/size: {dataset}/{size}"
                         "; Wikipedia 1M is not a Simple Wikipedia corpus")
    return dataset, sizes[size]


def require_disk(path, needed):
    free = shutil.disk_usage(path).free
    if free < needed:
        raise ValueError(f"Insufficient disk: {free} bytes free, {needed} "
                         "required by conservative admission budget; "
                         "no smaller corpus will be substituted")
    return free


def prepare_data(dataset, size, documents, output):
    if dataset == "multi-field":
        require_disk(mf.SOURCE, 12 * 1024**3)
        return mf.prepare(output, command, size)
    if dataset == "cranfield":
        return {"dataset": dataset, "documents": documents}, []
    directory = HERE.parent / "datasets" / dataset
    # Full English Wikipedia needs the XML, extraction and database together.
    # Budgets are admission guards, not promises about arbitrary revisions.
    gib = 1024**3
    budget = (160 if dataset == "wikipedia" and size == "full" else
              28 if dataset == "msmarco" and size == "full" else
              12 if dataset == "msmarco" else 8) * gib
    free = require_disk(directory, budget)
    if (directory / "data").exists():
        raise ValueError("Comparison requires a fresh, uncached dataset directory")
    download_size = "100K" if dataset == "msmarco" and size == "10K" else size
    started = time.monotonic()
    command(["bash", str(directory / "download.sh"), download_size],
            output / "download.log")
    data = directory / "data"
    corpus = data / ("collection.tsv" if dataset == "msmarco"
                     else "wikipedia.tsv")
    if dataset == "msmarco" and size == "10K":
        prefix = data / "comparison-prefix.tsv"
        with corpus.open("rb") as src, prefix.open("wb") as dest:
            for _ in range(documents):
                line = src.readline()
                if not line:
                    raise ValueError("Downloaded corpus shorter than requested")
                dest.write(line)
        prefix.replace(corpus)
    count = 0
    digest = hashlib.sha256()
    with corpus.open("rb") as src:
        for line in src:
            count += 1
            digest.update(line)
    if not count or (documents is not None and count != documents):
        raise ValueError(f"Requested {documents} documents, prepared {count}")
    files = [directory / "load.sql", directory / "queries.sql",
             directory / "download.sh"]
    if dataset == "msmarco":
        files.append(directory / "benchmark_queries.tsv")
    return {
        "dataset": dataset, "requested_size": size, "documents": count,
        "corpus_bytes": corpus.stat().st_size,
        "corpus_sha256": digest.hexdigest(),
        "free_disk_before_download": free, "admission_budget_bytes": budget,
        "download_prepare_seconds": time.monotonic() - started,
        "source": ("MS MARCO passage collection, explicit prefix unless full"
                   if dataset == "msmarco" else
                   "English Wikipedia latest dump" if size == "full" else
                   "Simple Wikipedia 20260501, wikiextractor 3.0.6 prefix"),
    }, files


def number(value):
    return (type(value) in (int, float) and math.isfinite(value)
            and value > 0)


def split_settings(settings):
    observed = {k: v for k, v in settings.items()
                if k.startswith("pg_textsearch.")}
    pinned = {k: v for k, v in settings.items()
              if k not in observed or k == "pg_textsearch.compress_segments"}
    return pinned, observed


def validate_rankings(rankings, allow_empty=False):
    if not rankings:
        raise ValueError("Missing correctness results")
    for query, ranking in rankings.items():
        expected, actual = ranking["expected"], ranking["actual"]
        if (expected is None or actual is None
                or (not allow_empty and (not expected or not actual))
                or len(expected) != len(actual)
                or ranking["documents_match"] is not True):
            raise ValueError(f"Incomplete/incorrect results for query {query}")
        if any(not number(-s) for s in expected + actual):
            raise ValueError(f"Nonfinite/nonmatching score for query {query}")
        if any(abs(a - b) > 0.001
               for a, b in zip(sorted(expected), sorted(actual))):
            raise ValueError(f"Ranking mismatch for query {query}")


def compare(base, head):
    if base["compatibility"].get("dataset") == "multi-field":
        return summarize(base, head, mf.validate(base, head))
    for arm in (base, head):
        large = arm["compatibility"].get("dataset", "cranfield") != "cranfield"
        queries = 800 if large else 225
        validate_rankings(arm["rankings"], allow_empty=large)
        if len(arm["rankings"]) != queries or len(arm["samples"]) != 3:
            raise ValueError("Expected complete query manifest and three trials")
        if large and sum(r.get("full_oracle") is True
                         for r in arm["rankings"].values()) != 8:
            raise ValueError("Expected one full-corpus oracle query per bucket")
        expected_results = sum(
            len(r["expected"]) for r in arm["rankings"].values()
        )
        for sample in arm["samples"]:
            if (not expected_results or not number(sample["total_ms"])
                    or sample["queries"] != queries
                    or sample["results"] != expected_results):
                raise ValueError("Invalid/incomplete timing trial")
    if base["compatibility"] != head["compatibility"]:
        raise ValueError("Incompatible corpus, harness, PG or settings")
    if base["rankings"].keys() != head["rankings"].keys():
        raise ValueError("Query identity mismatch")
    for query, reference in base["rankings"].items():
        validate_rankings({query: {
            "expected": reference["expected"],
            "actual": head["rankings"][query]["expected"],
            "documents_match": True,
        }}, allow_empty=large)
    values = [
        [s["total_ms"] / s["queries"] for s in arm["samples"]]
        for arm in (base, head)
    ]
    return summarize(base, head, values)


def summarize(base, head, values):
    medians = [statistics.median(v) for v in values]
    return {
        "status": "complete",
        "unit": "ms/query",
        "direction": "smaller_is_better",
        "base_sha": base["sha"], "head_sha": head["sha"],
        "base_samples": values[0], "head_samples": values[1],
        "base_median": medians[0], "head_median": medians[1],
        "delta_pct": 100 * (medians[1] - medians[0]) / medians[0],
        "policy": "report-only; one build per arm, base then head",
    }


def command(args, log, *, cwd=REPO, env=None, capture=False, sql=None):
    with log.open("a") as output:
        output.write(f"\n$ {args!r}\n")
        started = time.monotonic()
        output.write(json.dumps({"event": "command_start",
                                "at": datetime.now(timezone.utc).isoformat()})
                     + "\n")
        output.flush()
        try:
            result = subprocess.run(
                args, cwd=cwd, env=env, input=sql, text=True,
                stdout=subprocess.PIPE if capture else output, stderr=output,
                check=True, timeout=75 * 60,
            )
        finally:
            output.write(json.dumps({
                "event": "command_end",
                "at": datetime.now(timezone.utc).isoformat(),
                "elapsed_seconds": time.monotonic() - started,
            }) + "\n")
        if capture:
            output.write(result.stdout)
            return result.stdout.strip()
    return None


@contextmanager
def monitor_resources(log):
    # Native procps sampler: host-wide CPU, memory, swap and block I/O.
    # -y excludes the misleading first row averaged since boot.
    with log.open("w") as output:
        process = subprocess.Popen(
            ["vmstat", "-w", "-t", "-y", "5"], stdout=output,
            stderr=subprocess.STDOUT, env=dict(os.environ, TZ="UTC"),
        )
        try:
            yield process
        finally:
            status = process.poll()
            if status is not None:
                print(f"warning: vmstat exited with status {status}",
                      file=output)
            else:
                process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
                    print("warning: vmstat did not stop in time", file=output)


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2, allow_nan=False) + "\n")


def upstream_sha(sha, log):
    if not re.fullmatch(r"[0-9a-f]{40}", sha):
        raise ValueError("Use full lowercase 40-character commit SHAs")
    refs = command(
        ["git", "for-each-ref", "--format=%(refname)",
         f"--contains={sha}", "refs/remotes/origin/"],
        log, capture=True,
    )
    if not refs:
        raise ValueError(f"SHA is not on a fetched upstream branch: {sha}")


def run_arm(name, sha, work, results, corpus, workload_files):
    output = results / name
    output.mkdir()
    source = work / name
    command(["git", "worktree", "add", "--detach", str(source), sha],
            output / "build.log")
    command(["make", "clean"], output / "build.log", cwd=source)
    command(["make", "-j2", "PG_CFLAGS=-O2 -DNDEBUG"],
            output / "build.log", cwd=source)
    command(["sudo", "--preserve-env=PATH", "make", "install"],
            output / "build.log", cwd=source)
    library = Path(command(["pg_config", "--pkglibdir"],
                           output / "build.log", capture=True))
    binary_hash = hashlib.sha256(
        (library / "pg_textsearch.so").read_bytes()
    ).hexdigest()
    if hashlib.sha256((source / "pg_textsearch.so").read_bytes()
                      ).hexdigest() != binary_hash:
        raise ValueError(f"{name}: installed binary differs from built binary")
    data = work / f"{name}-data"
    sock = work / f"{name}-socket"
    sock.mkdir()
    env = dict(os.environ, PGHOST=str(sock), PGPORT="55439",
               PGDATABASE="bench_test", PGUSER=os.environ["USER"],
               DATA_DIR=str(HERE.parent / "datasets" / corpus["dataset"] / "data"))
    command(["initdb", "-D", str(data), "--encoding=UTF8", "--locale=C.UTF-8",
             "--auth-local=trust", "--auth-host=reject"],
            output / "server-setup.log")
    with (data / "postgresql.conf").open("a") as config:
        config.write(
            f"\nunix_socket_directories = '{sock}'\n"
            "port = 55439\nlisten_addresses = ''\n"
            "shared_preload_libraries = 'pg_textsearch'\n"
            "shared_buffers = '128MB'\nmaintenance_work_mem = '64MB'\n"
            "jit = off\n"
            "max_parallel_maintenance_workers = 0\n"
            "pg_textsearch.compress_segments = on\n"
        )
    try:
        command(["pg_ctl", "-D", str(data), "-l",
                 str(output / "postgres.log"), "-w", "start"],
                output / "server-setup.log", env=env)
        psql = ["psql", "-XAtq", "-v", "ON_ERROR_STOP=1"]
        command(["createdb", "bench_test"], output / "load.log", env=env)
        command(psql + ["-c", "CREATE EXTENSION pg_textsearch"],
                output / "load.log", env=env)
        started = time.monotonic()
        dataset = corpus["dataset"]
        if dataset == "multi-field":
            raw = mf.run(psql, env, output, sha, command, corpus)
            raw.update(sha=sha, binary_sha256=binary_hash,
                       elapsed_seconds=time.monotonic() - started)
            raw["compatibility"].update(
                **corpus, hashes={
                    f.name: hashlib.sha256(f.read_bytes()).hexdigest()
                    for f in [Path(__file__), *workload_files]})
            write_json(output / "result.json", raw)
            return raw
        large = dataset != "cranfield"
        directory = HERE.parent / "datasets" / dataset if large else CRANFIELD
        command(psql + ["-f", str(directory / ("load.sql" if large
                                               else "01-load.sql"))],
                output / "load.log", cwd=REPO if large else CRANFIELD, env=env)
        load_seconds = time.monotonic() - started
        if large:
            query_sql = (directory / "queries.sql").read_text()
            marker = "-- Warm up:"
            if query_sql.count(marker) != 1:
                raise ValueError("Query setup boundary changed; review harness")
            command(psql, output / "query-setup.log", env=env,
                    sql=query_sql.split(marker)[0])
            command(psql, output / "query-setup.log", env=env, sql="""
                DO $$ BEGIN
                    IF (SELECT count(*) FROM (
                        SELECT token_bucket FROM benchmark_queries
                        GROUP BY token_bucket HAVING count(*) = 100
                    ) b) <> 8 OR EXISTS (
                        SELECT FROM benchmark_queries
                        WHERE token_bucket NOT BETWEEN 1 AND 8
                            OR query_id IS NULL OR query_text IS NULL
                    ) THEN
                        RAISE EXCEPTION 'Expected 100 queries in each bucket';
                    END IF;
                END $$;
            """)
            table, doc_id, text, index = (
                ("msmarco_passages", "passage_id", "passage_text",
                 "msmarco_bm25_idx") if dataset == "msmarco" else
                ("wikipedia_articles", "article_id", "content",
                 "wikipedia_bm25_idx"))
            queries = """SELECT query_id, query_text,
                row_number() OVER (PARTITION BY token_bucket ORDER BY query_id)
                    = 1 AS full_oracle
                FROM benchmark_queries"""
        else:
            table, doc_id, text, index = (
                "cranfield_full_documents", "doc_id", "full_text",
                "cranfield_full_tapir_idx")
            queries = """SELECT query_id, query_text, true AS full_oracle
                FROM cranfield_full_queries"""
        # Identifiers come only from the fixed dataset branches above.
        command(psql, output / "query-setup.log", env=env, sql=f"""
            CREATE VIEW comparison_documents AS
                SELECT {doc_id} AS doc_id, {text} AS full_text FROM {table};
            CREATE VIEW comparison_queries AS SELECT *,
                '{index}'::text AS index_name FROM ({queries}) q;
        """)
        query_count = 800 if large else 225
        metadata = json.loads(command(psql, output / "metadata.log", env=env,
            capture=True, sql="""
                SELECT json_build_object(
                    'pg_version', version(),
                    'extension_version', (SELECT extversion FROM pg_extension
                        WHERE extname = 'pg_textsearch'),
                    'settings', (SELECT json_object_agg(name, setting)
                        FROM pg_settings WHERE name IN (
                            'shared_buffers', 'work_mem',
                            'maintenance_work_mem', 'server_encoding',
                            'lc_collate', 'lc_ctype', 'jit',
                            'max_parallel_maintenance_workers',
                            'default_text_search_config')
                            OR (name LIKE 'pg_textsearch.%'
                                AND name <> 'pg_textsearch.library_version')));
            """))
        raw = json.loads(command(
            psql + ["-v", f"documents={corpus['documents']}",
                    "-v", f"queries={query_count}",
                    "-v", f"query_timeout={'60min' if large else '10min'}",
                    "-f", str(HERE / "compare_cranfield.sql")],
            output / "queries.log", env=env, capture=True,
        ))
        validate_rankings(raw["rankings"], allow_empty=large)
        files = [CRANFIELD / "dataset.sql", CRANFIELD / "01-load.sql",
                 HERE / "compare_cranfield.sql", Path(__file__),
                 *workload_files]
        # Preparation duration/free-space observations belong to provenance,
        # not compatibility: the immutable corpus identity must match.
        identity = {k: v for k, v in corpus.items()
                    if k not in ("free_disk_before_download",
                                 "download_prepare_seconds")}
        metadata["settings"], extension_settings = split_settings(
            metadata["settings"])
        raw.update(
            sha=sha, extension_version=metadata.pop("extension_version"),
            extension_settings=extension_settings,
            binary_sha256=binary_hash,
            compatibility={
                "protocol": 2, **identity, **metadata,
                "hashes": {f.name: hashlib.sha256(f.read_bytes()).hexdigest()
                           for f in files},
            },
            load_and_index_seconds=load_seconds,
            database_bytes=int(command(
                psql + ["-c", "SELECT pg_database_size(current_database())"],
                output / "metadata.log", env=env, capture=True)),
            free_disk_after_load=shutil.disk_usage(work).free,
        )
        write_json(output / "result.json", raw)
        return raw
    finally:
        # Stop even after startup/SQL failure, before installing the other arm.
        if (data / "postmaster.pid").exists():
            command(["pg_ctl", "-D", str(data), "-m", "immediate",
                     "-w", "stop"], output / "server-setup.log", env=env)
        # Clusters are private generated children of this run's temp directory.
        # Remove the stopped base before loading head to avoid two large DBs.
        shutil.rmtree(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base_sha")
    parser.add_argument("head_sha")
    parser.add_argument("--dataset", choices=("cranfield", "msmarco",
                                             "wikipedia", "multi-field"),
                        required=True)
    parser.add_argument("--size", choices=("10K", "100K", "1M", "full"),
                        default="100K")
    parser.add_argument("--output", type=Path, default=REPO / "comparison-results")
    args = parser.parse_args()
    if (os.environ.get("GITHUB_ACTIONS") != "true"
            or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted"):
        parser.error("Build/install requires a disposable GitHub-hosted runner")
    output = args.output.resolve()
    output.mkdir(exist_ok=False)
    report = {"status": "incomplete", "base_sha": args.base_sha,
              "head_sha": args.head_sha}
    write_json(output / "comparison.json", report)
    try:
        dataset, documents = comparison_target(args.dataset, args.size)
        for sha in (args.base_sha, args.head_sha):
            upstream_sha(sha, output / "resolve.log")
        provenance = {
            "harness_sha": command(["git", "rev-parse", "HEAD"],
                                   output / "resolve.log", capture=True),
            "run_url": (f"{os.environ['GITHUB_SERVER_URL']}/"
                        f"{os.environ['GITHUB_REPOSITORY']}/actions/runs/"
                        f"{os.environ['GITHUB_RUN_ID']}"),
            "run_attempt": os.environ["GITHUB_RUN_ATTEMPT"],
            "image": os.environ.get("ImageVersion", "unknown"),
            "measured_at": datetime.now(timezone.utc).isoformat(),
            "machine": command(["uname", "-a"], output / "resolve.log",
                               capture=True),
            "cpu": command(["lscpu"], output / "resolve.log", capture=True),
            "memory": Path("/proc/meminfo").read_text(),
            "free_disk_bytes": shutil.disk_usage(REPO).free,
        }
        write_json(output / "provenance.json", provenance)
        with (
            monitor_resources(output / "resources.log"),
            tempfile.TemporaryDirectory(prefix="pgts-compare-") as directory,
        ):
            corpus, workload_files = prepare_data(
                dataset, args.size, documents, output)
            write_json(output / "dataset.json", corpus)
            work = Path(directory)
            try:
                base = run_arm("base", args.base_sha, work, output, corpus,
                               workload_files)
                head = run_arm("head", args.head_sha, work, output, corpus,
                               workload_files)
                report = compare(base, head)
            finally:
                for name in ("base", "head"):
                    if (work / name).exists():
                        command(["git", "worktree", "remove", "--force",
                                 str(work / name)], output / "cleanup.log")
    except (ValueError, KeyError, TypeError, OSError,
            subprocess.SubprocessError) as error:
        report.update(status="invalid", error=str(error))
        print(f"Comparison failed: {error}", file=sys.stderr)
    write_json(output / "comparison.json", report)
    summary = (
        f"## {args.dataset} comparison: {report['status']}\n\n"
        f"Base: `{args.base_sha}`; head: `{args.head_sha}`.\n\n"
        "Report-only: warm, sequential queries; three trials, not independent "
        "builds. Base runs first; host/cache/order noise is not calibrated.\n\n"
    )
    if report["status"] == "complete":
        if dataset == "multi-field":
            summary += (f"Corpus: **{corpus['documents']:,} documents**; "
                        f"**{corpus['queries']} queries**.\n\n"
                        + mf.DESCRIPTION + "\n\n")
        else:
            summary += (
                f"Corpus: **{dataset}**, **{corpus['documents']:,} documents**; "
                f"**{800 if dataset != 'cranfield' else 225} queries/pass**.\n\n"
                "Larger corpora: full standalone oracle for one fixed query per "
                "bucket (8 total); all returned document scores and all "
                "base/head ranked scores checked. Cranfield: full oracle for "
                "all 225 queries. Empty results are checked, not dropped.\n\n"
            )
        summary += (
            "| Metric | Base | Head | Change |\n|---|---:|---:|---:|\n"
            f"| Median ms/query | {report['base_median']:.4f} | "
            f"{report['head_median']:.4f} | {report['delta_pct']:+.2f}% |\n\n"
            "Smaller is better. Raw samples, ranking checks and provenance "
            "are in the comparison artifact.\n"
        )
    else:
        summary += "No valid performance comparison. Inspect retained logs.\n"
    (output / "summary.md").write_text(summary)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as dest:
            dest.write(summary)
    return 0 if report["status"] == "complete" else 1


if __name__ == "__main__":
    sys.exit(main())

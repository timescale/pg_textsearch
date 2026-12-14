#!/usr/bin/env python3
"""Manual, same-host Cranfield comparison of two reviewed upstream SHAs."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile
import time


HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
CRANFIELD = HERE.parent / "sql" / "cranfield"


def number(value):
    return (type(value) in (int, float) and math.isfinite(value)
            and value > 0)


def validate_rankings(rankings):
    if not rankings:
        raise ValueError("Missing correctness results")
    for query, ranking in rankings.items():
        expected, actual = ranking["expected"], ranking["actual"]
        if (not expected or not actual or len(expected) != len(actual)
                or ranking["documents_match"] is not True):
            raise ValueError(f"Incomplete/incorrect results for query {query}")
        if any(not number(-s) for s in expected + actual):
            raise ValueError(f"Nonfinite/nonmatching score for query {query}")
        if any(abs(a - b) > 0.001
               for a, b in zip(sorted(expected), sorted(actual))):
            raise ValueError(f"Ranking mismatch for query {query}")


def compare(base, head):
    for arm in (base, head):
        validate_rankings(arm["rankings"])
        if len(arm["rankings"]) != 225 or len(arm["samples"]) != 3:
            raise ValueError("Expected 225 queries and three complete trials")
        expected_results = sum(
            len(r["expected"]) for r in arm["rankings"].values()
        )
        for sample in arm["samples"]:
            if (not number(sample["total_ms"]) or sample["queries"] != 225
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
        }})
    values = [
        [s["total_ms"] / s["queries"] for s in arm["samples"]]
        for arm in (base, head)
    ]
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
        output.flush()
        result = subprocess.run(
            args, cwd=cwd, env=env, input=sql, text=True,
            stdout=subprocess.PIPE if capture else output, stderr=output,
            check=True,
        )
        if capture:
            output.write(result.stdout)
            return result.stdout.strip()
    return None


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


def run_arm(name, sha, work, results):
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
               PGDATABASE="bench_test", PGUSER=os.environ["USER"])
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
        command(psql + ["-f", "01-load.sql"], output / "load.log",
                cwd=CRANFIELD, env=env)
        load_seconds = time.monotonic() - started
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
            psql + ["-f", str(HERE / "compare_cranfield.sql")],
            output / "queries.log", env=env, capture=True,
        ))
        validate_rankings(raw["rankings"])
        files = [CRANFIELD / "dataset.sql", CRANFIELD / "01-load.sql",
                 HERE / "compare_cranfield.sql", Path(__file__)]
        raw.update(
            sha=sha, extension_version=metadata.pop("extension_version"),
            binary_sha256=binary_hash,
            compatibility={
                "protocol": 1, **metadata,
                "hashes": {f.name: hashlib.sha256(f.read_bytes()).hexdigest()
                           for f in files},
            },
            load_and_index_seconds=load_seconds,
        )
        write_json(output / "result.json", raw)
        return raw
    finally:
        # Stop even after startup/SQL failure, before installing the other arm.
        if (data / "postmaster.pid").exists():
            command(["pg_ctl", "-D", str(data), "-m", "immediate",
                     "-w", "stop"], output / "server-setup.log", env=env)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base_sha")
    parser.add_argument("head_sha")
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
        }
        write_json(output / "provenance.json", provenance)
        with tempfile.TemporaryDirectory(prefix="pgts-compare-") as directory:
            work = Path(directory)
            try:
                base = run_arm("base", args.base_sha, work, output)
                head = run_arm("head", args.head_sha, work, output)
                report = compare(base, head)
            finally:
                for name in ("base", "head"):
                    if (work / name).exists():
                        command(["git", "worktree", "remove", "--force",
                                 str(work / name)], output / "cleanup.log")
    except (ValueError, KeyError, TypeError, OSError,
            subprocess.CalledProcessError) as error:
        report.update(status="invalid", error=str(error))
        print(f"Comparison failed: {error}", file=sys.stderr)
    write_json(output / "comparison.json", report)
    summary = (
        f"## Cranfield comparison: {report['status']}\n\n"
        f"Base: `{args.base_sha}`; head: `{args.head_sha}`.\n\n"
        "Report-only: warm, sequential queries; three passes, not independent "
        "builds. Base runs first; host/cache/order noise is not calibrated.\n\n"
    )
    if report["status"] == "complete":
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

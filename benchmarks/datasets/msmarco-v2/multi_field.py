#!/usr/bin/env python3
"""Opt-in MS MARCO v2 document title/body benchmark; stdlib + psql only."""

import argparse
import csv
import gzip
import hashlib
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import sys
import tarfile
from datetime import datetime, timezone


SOURCE = "https://microsoft.github.io/msmarco/TREC-Deep-Learning.html"


def digest(path):
    sha256 = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            sha256.update(chunk)
    return sha256.hexdigest()


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def prepare(args, *, exclude_nul_ordinals=()):
    args.output.mkdir(parents=True, exist_ok=False)
    count = 0
    excluded = []
    members = []
    with (args.output / "documents.csv").open(
        "w", newline="", encoding="utf-8"
    ) as output, tarfile.open(args.corpus, "r|") as archive:
        writer = csv.writer(output, lineterminator="\n", quoting=csv.QUOTE_ALL)
        for member in archive:
            if not member.isfile() or not member.name.endswith(".gz"):
                continue
            members.append(member.name)
            with archive.extractfile(member) as compressed, gzip.open(
                compressed, "rt", encoding="utf-8"
            ) as documents:
                for line in documents:
                    doc = json.loads(line)
                    fields = ("docid", "title", "body")
                    if not isinstance(doc, dict) or any(
                        not isinstance(doc.get(key), str) for key in fields
                    ):
                        raise ValueError(
                            "expected document docid/title/body strings"
                        )
                    nul = any("\0" in doc[k] for k in fields)
                    ordinal = count + len(excluded) + 1
                    if nul and ordinal in exclude_nul_ordinals:
                        excluded.append(ordinal)
                        continue
                    if not doc["docid"] or nul:
                        raise ValueError("empty docid or NUL in document")
                    writer.writerow([doc[key] for key in fields])
                    count += 1
                    if args.limit and count == args.limit:
                        break
            if args.limit and count == args.limit:
                break
    query_count = 0
    with args.queries.open(encoding="utf-8", newline="") as source, (
        args.output / "queries.csv"
    ).open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        for row in csv.reader(source, delimiter="\t", quoting=csv.QUOTE_NONE):
            if len(row) != 2 or not all(row) or any("\0" in v for v in row):
                raise ValueError("expected nonempty query_id<TAB>query_text")
            writer.writerow(row)
            query_count += 1
            if query_count == args.query_limit:
                break
    if not count or not query_count:
        raise ValueError("corpus and query set must both be nonempty")
    write_json(args.output / "manifest.json", {
        "label": args.label, "format": "MS MARCO v2 document JSONL",
        "source": SOURCE, "corpus_file": args.corpus.name,
        "corpus_sha256": digest(args.corpus),
        "queries_file": args.queries.name,
        "queries_sha256": digest(args.queries),
        "selection": "archive-order prefix" if args.limit else "all documents",
        "excluded_nul_ordinals": excluded,
        "document_limit": args.limit, "documents": count,
        "members": members, "queries": query_count,
        "query_selection": "input-order prefix",
        "query_limit": args.query_limit,
        "sha256": {name: digest(args.output / name)
                   for name in ("documents.csv", "queries.csv")},
        "command": sys.argv,
    })


def sql_literal(value):
    return "'" + str(value).replace("'", "''") + "'"


def workload(args):
    def path(directory, name):
        return sql_literal((directory / name).resolve().as_posix())

    documents = path(args.data, "documents.csv")
    queries = path(args.data, "queries.csv")
    exports = "\n".join(
        f"\\copy {table} TO {path(args.output, name)} "
        "WITH (FORMAT csv, HEADER)"
        for table, name in (
            ("build_result", "build.csv"), ("samples", "samples.csv"),
            ("results", "results.csv"), ("versions", "versions.csv"),
            ("settings", "settings.csv"),
        )
    )
    return f"""\\set ON_ERROR_STOP on
SET standard_conforming_strings = on;
CREATE EXTENSION IF NOT EXISTS pg_textsearch;
CREATE SCHEMA pgts_mf_bench;
SET search_path = pgts_mf_bench, public;
CREATE TABLE documents (docid text PRIMARY KEY, title text, body text);
CREATE TABLE queries (ordinal bigint GENERATED ALWAYS AS IDENTITY,
                      query_id text PRIMARY KEY, query_text text NOT NULL);
\\copy documents FROM {documents} WITH (FORMAT csv)
\\copy queries(query_id, query_text) FROM {queries} WITH (FORMAT csv)
CREATE TEMP TABLE build_clock AS SELECT clock_timestamp() AS started;
CREATE INDEX documents_bm25 ON documents USING bm25 (title, body)
    WITH (text_config = 'english', k1 = 1.2, b = 0.75);
CREATE TEMP TABLE build_result AS
SELECT extract(epoch FROM clock_timestamp() - started) AS build_seconds,
       pg_relation_size('documents_bm25') AS index_bytes,
       pg_table_size('documents') AS heap_bytes FROM build_clock;
ANALYZE documents;
SET enable_seqscan = off;
CREATE TABLE samples (
    query_id text, repetition integer, execution_ms float8, plan json
);
CREATE TABLE results (query_id text, hits jsonb);
DO $benchmark$
DECLARE
    q record;
    expression text;
    statement text;
    plan json;
    hits jsonb;
    i integer;
BEGIN
    FOR q IN SELECT * FROM queries ORDER BY ordinal LOOP
        expression := format(
            'documents <@> bm25_query(''pgts_mf_bench.documents_bm25'', '
            'bm25_field(''title'', %L, 2.0), bm25_field(''body'', %L, 1.0))',
            q.query_text, q.query_text);
        statement := format(
            'SELECT docid, %s AS score FROM documents '
            'ORDER BY %s LIMIT {args.top_k}',
            expression, expression);
        -- One unmeasured execution captures hits and warms this query.
        EXECUTE 'SELECT coalesce(jsonb_agg(r), ''[]''::jsonb) FROM (' ||
                statement || ') r' INTO hits;
        INSERT INTO results VALUES (q.query_id, hits);
        FOR i IN 1..{args.repetitions} LOOP
            EXECUTE 'EXPLAIN (ANALYZE, BUFFERS, FORMAT JSON) ' ||
                    statement INTO plan;
            IF plan::text NOT LIKE '%"Index Name": "documents_bm25"%' THEN
                RAISE EXCEPTION 'query % did not use BM25: %',
                                q.query_id, plan;
            END IF;
            INSERT INTO samples VALUES (
                q.query_id, i, (plan->0->>'Execution Time')::float8, plan);
        END LOOP;
    END LOOP;
END
$benchmark$;
CREATE TEMP TABLE versions AS
SELECT version() AS server,
       current_setting('pg_textsearch.library_version') AS library, extversion,
       current_database() AS database, current_user AS role,
       inet_server_addr() AS server_addr, inet_server_port() AS server_port,
       pg_postmaster_start_time() AS postmaster_start
FROM pg_extension WHERE extname = 'pg_textsearch';
CREATE TEMP TABLE settings AS
SELECT name, setting, unit FROM pg_settings
WHERE name LIKE 'pg_textsearch.%' OR name IN (
    'shared_buffers', 'work_mem', 'maintenance_work_mem',
    'max_parallel_maintenance_workers', 'max_parallel_workers',
    'max_worker_processes', 'effective_cache_size', 'jit', 'enable_seqscan',
    'server_encoding', 'lc_collate', 'lc_ctype', 'default_text_search_config',
    'block_size')
ORDER BY name;
{exports}
"""


def run(args):
    args.output.mkdir(parents=True, exist_ok=False)
    report = {
        "status": "running",
        "started_utc": datetime.now(timezone.utc).isoformat(),
        "hardware": args.hardware, "client_platform": platform.platform(),
        "python": platform.python_version(),
        "extension_build_revision": args.extension_revision,
        "top_k": args.top_k, "repetitions": args.repetitions,
        "title_weight": 2.0, "body_weight": 1.0,
        "warmup": "one result-capturing execution per query",
        "metric": "server EXPLAIN ANALYZE Execution Time (ms)",
    }
    try:
        manifest = json.loads((args.data / "manifest.json").read_text())
        for name in ("documents.csv", "queries.csv"):
            if digest(args.data / name) != manifest["sha256"][name]:
                raise ValueError(f"{name} differs from preparation manifest")
        report["dataset"] = manifest
        repo = Path(__file__).resolve().parents[3]
        report["git_commit"] = subprocess.check_output(
            ["git", "-C", str(repo), "rev-parse", "HEAD"], text=True
        ).strip()
        report["git_dirty"] = bool(subprocess.check_output(
            ["git", "-C", str(repo), "status", "--porcelain",
             "--untracked-files=no"], text=True
        ).strip())
        script = workload(args)
        (args.output / "run.sql").write_text(script, encoding="utf-8")
        with (args.output / "psql.log").open("w", encoding="utf-8") as log:
            result = subprocess.run(
                [args.psql, "-X", "-w", "-v", "ON_ERROR_STOP=1"] +
                (["-d", args.dbname] if args.dbname else []) +
                ["-f", str(args.output / "run.sql")],
                stdout=log, stderr=subprocess.STDOUT,
                env={**os.environ, "PGCLIENTENCODING": "UTF8"},
            )
            # CalledProcessError would include the full libpq conninfo.
            if result.returncode:
                raise RuntimeError(f"psql exited {result.returncode}; "
                                   "see psql.log")
        with (args.output / "versions.csv").open(
            encoding="utf-8", newline=""
        ) as versions:
            report["server_identity"] = next(csv.DictReader(versions), None)
            if not report["server_identity"]:
                raise ValueError("missing server identity")
        timings = {}
        with (args.output / "samples.csv").open(
            encoding="utf-8", newline=""
        ) as samples:
            for row in csv.DictReader(samples):
                timings.setdefault(row["query_id"], []).append(
                    float(row["execution_ms"])
                )
        if len(timings) != manifest["queries"] or any(
            len(values) != args.repetitions for values in timings.values()
        ):
            raise ValueError("incomplete timing samples")
        report["queries"] = {
            q: {"median_ms": statistics.median(v), "min_ms": min(v),
                "max_ms": max(v)} for q, v in timings.items()
        }
        report["status"] = "ok"
    except (
        OSError, ValueError, KeyError, TypeError, RuntimeError, csv.Error,
        subprocess.CalledProcessError,
    ) as error:
        report.update(status="error", error=str(error))
        raise
    finally:
        write_json(args.output / "summary.json", report)


def main():
    # A query, or the plan that repeats it, may exceed CSV's 128 KiB limit.
    csv.field_size_limit(1 << 30)  # PostgreSQL's field size limit
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    prep = commands.add_parser("prepare", help="convert a local document tar")
    prep.add_argument("--corpus", type=Path, required=True)
    prep.add_argument("--queries", type=Path, required=True)
    prep.add_argument("--output", type=Path, required=True)
    prep.add_argument("--limit", type=int, default=100000,
                      help="0 = all documents")
    prep.add_argument("--query-limit", type=int, default=100)
    prep.add_argument("--label", default="MS MARCO v2 document / dev1")
    bench = commands.add_parser("run", help="load/index/query a fresh schema")
    bench.add_argument("--data", type=Path, required=True)
    bench.add_argument("--output", type=Path, required=True)
    bench.add_argument("--hardware", required=True,
                       help="server CPU, RAM, storage, OS/container limits")
    bench.add_argument("--extension-revision", required=True,
                       help="commit used to build the installed binary")
    bench.add_argument("--psql", default="psql")
    bench.add_argument("--dbname",
                       help="disposable target database or libpq conninfo; "
                       "otherwise PGDATABASE or PGSERVICE must name it")
    bench.add_argument("--top-k", type=int, default=10)
    bench.add_argument("--repetitions", type=int, default=5)
    args = parser.parse_args()
    if args.command == "prepare":
        if args.limit < 0 or args.query_limit < 1:
            parser.error("limit must be >= 0 and query-limit >= 1")
        prepare(args)
    else:
        if args.top_k < 1 or args.repetitions < 1:
            parser.error("top-k and repetitions must be >= 1")
        if not (args.dbname or os.environ.get("PGDATABASE")
                or os.environ.get("PGSERVICE")):
            parser.error("refusing to connect without an explicit target: "
                         "pass --dbname or set PGDATABASE or PGSERVICE")
        run(args)


if __name__ == "__main__":
    main()

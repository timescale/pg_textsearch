"""Fixed MS MARCO v2 title/body protocol for the revision comparison."""

import csv
import hashlib
import json
from pathlib import Path
import sys
from types import SimpleNamespace


BENCH = Path(__file__).resolve().parents[1]
SOURCE = BENCH / "datasets" / "msmarco-v2"
DATA = SOURCE / "data"
GOLD = BENCH / "sql" / "multi_field_gold.sql"
FILES = [Path(__file__), SOURCE / "multi_field.py", GOLD,
         BENCH / "expected" / "multi_field_gold.csv",
         BENCH.parent / "test" / "sql" / "validation.sql"]
URL = "https://msmarco-gkbqakfehxgtezgg.b01.azurefd.net/msmarcoranking"
PREFIX_SHA = "52577957d79b8981fb1a20de6c7f0a8ce495d91a8bf9f3e618d8a733a0928bde"
PREFIXES = {
    "10K": (40 * 1024**2, PREFIX_SHA),
    "100K": (400 * 1024**2,
             "7f253ea448e60e3bc06fdbe550ccb272090614afd4276235490c6aa7c25f3cce"),
}
# Sorted (dev1 ID, PG17 Index Scan Order By) pairs bind the measured
# expressions to both field names, query strings and weights.
ORDERS_SHA = "e5f574f1e82ceac0bd20fe25c2e40d8fd9883f847cafab3014d29827ad5e2634"
CORPUS = {
    "dataset": "multi-field", "requested_size": "10K", "documents": 10000,
    "queries": 100, "excluded_nul_ordinals": [3543], "corpus_bytes": 70797784,
    "corpus_sha256":
        "fa3c1e671a3440ffa38ed81529c91e23beb2fcb65bbac94467a6d925c4c76d8d",
    "queries_sha256":
        "79c81f246925772829cd5a791f2f5cf31df0f140fe7a2de7e404e3170de8046e",
}
CORPORA = {
    "10K": CORPUS,
    "100K": {
        **CORPUS, "requested_size": "100K", "documents": 100000,
        "excluded_nul_ordinals": [3543, 22181], "corpus_bytes": 772696455,
        "corpus_sha256":
            "fb3b9067c33c6bf6fb8086f0b2a2261ed0d3051c146a059a389f3c725dde1c32",
    },
}
PROTOCOL = {"protocol": 3, "top_k": 10, "title_weight": 2, "body_weight": 1,
            "warmups": 1, "repetitions": 3, "text_config": "english",
            "k1": 1.2, "b": 0.75}
# PG17 settings.csv pairs: setting and unit (empty for unitless values).
FIXED_SETTINGS = {
    "block_size": ["8192", ""],
    "default_text_search_config": ["pg_catalog.english", ""],
    "effective_cache_size": ["524288", "8kB"],
    "enable_seqscan": ["off", ""],
    "jit": ["off", ""],
    "maintenance_work_mem": ["65536", "kB"],
    "max_parallel_maintenance_workers": ["0", ""],
    "max_parallel_workers": ["8", ""],
    "max_worker_processes": ["8", ""],
    "pg_textsearch.compress_segments": ["on", ""],
    "server_encoding": ["UTF8", ""],
    "shared_buffers": ["16384", "8kB"],
    "work_mem": ["4096", "kB"],
}
DESCRIPTION = (
    "MS MARCO v2 documents, title 2 / body 1 (not passages). This is a "
    "biased archive-order sample, not full-corpus performance evidence. "
    "Pinned NUL-containing records are excluded; first 100 dev1 "
    "queries. One warmup per query, then three EXPLAIN ANALYZE index scans. "
    "Median of the three repetition means, excluding planning. Both arms passed "
    "the fixed SQL gold set and matched ordered top-10 IDs and scores on "
    "warmup; no independent oracle or relevance judgments for dev1."
)


def runner():
    # The trusted publisher only needs the data validator, not the workload.
    sys.path.insert(0, str(SOURCE))
    try:
        import multi_field
        return multi_field
    finally:
        sys.path.pop(0)


def prepare(output, command, size):
    corpus = CORPORA[size]
    DATA.mkdir()
    prefix = DATA / "prefix.tar"
    queries = DATA / "docv2_dev_queries.tsv"
    curl = ["curl", "-fsSL", "--retry", "3"]
    limit, expected_hash = PREFIXES[size]
    command(curl + ["--range", f"0-{limit - 1}", "--max-filesize", str(limit),
                    "-o", str(prefix), f"{URL}/msmarco_v2_doc.tar"],
            output / "download.log")
    command(curl + ["--max-filesize", "1000000", "-o", str(queries),
                    f"{URL}/{queries.name}"], output / "download.log")
    mf = runner()
    if mf.digest(prefix) != expected_hash:
        raise ValueError("Unexpected MS MARCO v2 archive prefix")
    mf.prepare(SimpleNamespace(
        corpus=prefix, queries=queries, output=DATA / "csv", label=URL,
        limit=corpus["documents"], query_limit=corpus["queries"]),
        exclude_nul_ordinals=corpus["excluded_nul_ordinals"])
    manifest = DATA / "csv" / "manifest.json"
    (output / "manifest.json").write_bytes(manifest.read_bytes())
    m = json.loads(manifest.read_bytes())
    if (any(m[k] != corpus[k] for k in
            ("documents", "queries", "excluded_nul_ordinals"))
            or m["sha256"]["documents.csv"] != corpus["corpus_sha256"]
            or m["sha256"]["queries.csv"] != corpus["queries_sha256"]):
        raise ValueError("Expected pinned documents and 100 dev1 queries")
    return corpus, FILES


def execution_ms(plan, rows):
    if not isinstance(plan, list) or len(plan) != 1:
        raise ValueError("Expected one timed multi-field plan")
    root = plan[0]["Plan"]
    scans = root.get("Plans", [])
    if (root["Node Type"] != "Limit" or len(scans) != 1
            or scans[0].get("Node Type") != "Index Scan"
            or scans[0].get("Relation Name") != "documents"
            or scans[0].get("Index Name") != "documents_bm25"
            or any(type(node.get("Actual Loops")) is not int
                   or node["Actual Loops"] != 1
                   or type(node.get("Actual Rows")) is not int
                   or node["Actual Rows"] != rows for node in (root, scans[0]))
            or "bm25_query(" not in scans[0].get("Order By", "")):
        raise ValueError("Expected an executed ordered documents_bm25 scan")
    ms = plan[0]["Execution Time"]
    if (type(ms) not in (int, float) or not 0.001 <= ms <= 4_500_000
            or round(ms, 3) != ms):
        raise ValueError("Invalid execution time")
    return ms


def run(psql, env, output, sha, command, corpus):
    log = output / "queries.log"
    supported = command(psql, log, env=env, capture=True, sql="""
        SELECT CASE WHEN to_regtype('bm25field') IS NOT NULL THEN
            to_regprocedure('bm25_field(text,text,anycompatible)') IS NOT NULL
            AND to_regprocedure('bm25_query(text,bm25field[])') IS NOT NULL
            AND to_regtype('bm25rowquery') IS NOT NULL END;
    """)
    if supported != "t":
        raise ValueError(f"{sha} lacks the multi-field API "
                         "(bm25_query and bm25_field required)")
    gold = command(psql + ["-f", str(GOLD)], log, env=env, capture=True)
    data = DATA / "csv"
    mf = runner()
    if (mf.digest(data / "documents.csv") != corpus["corpus_sha256"]
            or mf.digest(data / "queries.csv") != corpus["queries_sha256"]):
        raise ValueError("Unexpected MS MARCO v2 document or query hash")
    script = output / "run.sql"
    script.write_text(mf.workload(SimpleNamespace(
        data=data, output=output, **PROTOCOL)))
    command(psql + ["-f", str(script)], log, env=env)

    def rows(name):
        with (output / name).open(encoding="utf-8", newline="") as f:
            yield from csv.DictReader(f)

    settings = {r["name"]: [r["setting"], r["unit"]]
                for r in rows("settings.csv")
                if r["name"] != "pg_textsearch.library_version"}
    version = next(rows("versions.csv"))
    hits = {r["query_id"]: json.loads(r["hits"]) for r in rows("results.csv")}
    samples = {q: [None] * PROTOCOL["repetitions"] for q in hits}
    for row in rows("samples.csv"):
        trials = samples[row["query_id"]]
        i = int(row["repetition"]) - 1
        if not 0 <= i < len(trials) or trials[i] is not None:
            raise ValueError("Invalid or duplicate multi-field repetition")
        trials[i] = json.loads(row["plan"])
    return {"compatibility": {**PROTOCOL, "pg_version": version["server"],
                              "settings": settings},
            "extension_version": version["extversion"], "gold": gold,
            "rankings": hits, "samples": samples}


def validate(base, head):
    if base["compatibility"] != head["compatibility"]:
        raise ValueError("Incompatible multi-field inputs or settings")
    corpus = CORPORA[base["compatibility"]["requested_size"]]
    settings = base["compatibility"].get("settings")
    if (not isinstance(settings, dict)
            or any(settings.get(k) != v for k, v in FIXED_SETTINGS.items())
            or any(not isinstance(pair, list) or len(pair) != 2
                   or not all(isinstance(v, str) for v in pair)
                   for pair in settings.values())):
        raise ValueError("Missing or invalid multi-field settings or units")
    hits = base["rankings"]
    if (len(hits) != corpus["queries"] or not any(hits.values())
            or hits != head["rankings"]):
        raise ValueError("Incomplete or different multi-field top-10 results")
    for ranking in hits.values():
        if (not isinstance(ranking, list) or len(ranking) > PROTOCOL["top_k"]
                or len({r["docid"] for r in ranking}) != len(ranking)
                or ranking != sorted(ranking, key=lambda r: r["score"])
                or any(not isinstance(r["docid"], str) or not r["docid"]
                       or type(r["score"]) not in (float, int)
                       or not -1e100 < r["score"] < 0 for r in ranking)):
            raise ValueError("Invalid multi-field hits")
    values = []
    for arm in (base, head):
        identity = arm["compatibility"]
        for k, v in {**corpus, **PROTOCOL}.items():
            if identity[k] != v or type(identity[k]) is not type(v):
                raise ValueError(f"Unexpected multi-field {k}")
        samples = arm["samples"]
        if (arm["gold"] != "SQL gold and public multi-field ranking agree"
                or samples.keys() != hits.keys()
                or any(len(v) != PROTOCOL["repetitions"]
                       for v in samples.values())):
            raise ValueError("Missing SQL gold check or timed plans")
        means = []
        for i in range(PROTOCOL["repetitions"]):
            orders = []
            total = 0
            for q, plans in samples.items():
                plan = plans[i]
                total += execution_ms(plan, len(hits[q]))
                orders.append((q, plan[0]["Plan"]["Plans"][0]["Order By"]))
            payload = json.dumps(sorted(orders)).encode()
            if hashlib.sha256(payload).hexdigest() != ORDERS_SHA:
                raise ValueError("Unexpected dev1 IDs or weighted expressions")
            means.append(total / len(hits))
        values.append(means)
    return values

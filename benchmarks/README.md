# pg_textsearch Benchmarks

Performance benchmarks for the pg_textsearch BM25 full-text search extension.

## Quick Start

```bash
# Run Cranfield benchmark (quick validation, ~1400 docs)
./runner/run_benchmark.sh cranfield

# Run MS MARCO benchmark (8.8M passages) - requires download
./runner/run_benchmark.sh msmarco --download --load --query

# Run Wikipedia benchmark
./runner/run_benchmark.sh wikipedia --download --load --query

# Run all benchmarks
./runner/run_benchmark.sh all

# Measure the filtered-seed top-K optimization (synthetic, no download)
./run_filtered_seed.sh

# Measure index-build memory (synthetic, Linux, no download)
python3 run_build_memory.py
```

## Datasets

### Multi-Field SQL Gold Set (No Download)

From the repository root, on PostgreSQL 17 or newer:

```bash
# Generate without installing pg_textsearch in this database.
psql -Xq -v ON_ERROR_STOP=1 -v emit=1 \
    -f benchmarks/sql/multi_field_gold.sql > /tmp/multi_field_gold.csv
diff --strip-trailing-cr -u benchmarks/expected/multi_field_gold.csv \
    /tmp/multi_field_gold.csv

# Also check the public typed index scan (extension installed/preloaded).
psql -Xq -v ON_ERROR_STOP=1 -f benchmarks/sql/multi_field_gold.sql
```

The eight original synthetic documents reuse the small corpus in
`test/sql/multi_field_ranking.sql`; no external dataset is redistributed.
The checked-in CSV was generated on PostgreSQL 17.11 by the existing
`multi_field_bm25_reference()` in `test/sql/validation.sql`, **not** by the
extension's exhaustive scorer. Generation runs before any BM25 index is
created and also works in a database with only `plpgsql` installed.
Everything runs in a rolled-back transaction.

The five queries cover independent field statistics, English vs. simple
analysis, NULL/empty/stopword-only fields, repeated query terms, missing
terms, weighted sums and zero-weight candidates. The reference uses
index-wide document count for IDF, per-field populated-document averages,
and quantized field lengths. CSV scores are **positive** BM25 rounded to
four decimals; `<@>` returns their negatives. Ties use insertion-order CTIDs,
reported as stable document IDs. These are mathematical ranking fixtures,
not human relevance judgments or a performance result. The ordinary
`multi_field_gold` regression verifies both CSV/reference equality and
the public typed index scan; broader lifecycle coverage remains in
`multi_field_ranking`.

### Cranfield Collection (Quick Validation)
- **Size:** 1,400 aerodynamics abstracts, 225 queries
- **Purpose:** Quick validation of BM25 correctness and basic performance
- **Time:** ~1-2 minutes total

### MS MARCO Passage Ranking (Full Scale)
- **Size:** 8.8 million passages, 6,980 dev queries with relevance judgments
- **Purpose:** Large-scale performance benchmarking, search quality evaluation
- **Source:** [Microsoft MS MARCO](https://microsoft.github.io/msmarco/)
- **Download:** ~2GB compressed
- **Time:** Index build may take 30+ minutes depending on hardware

### MS MARCO v2 Title/Body (Optional Multi-Field)

Use the **document** corpus, not the 138M-passage collection used by the
existing v2 runner. The [official dataset description][msmarco-v2] specifies
11,959,635 documents in a tar of 60 gzipped JSONL files (about 32.3 GiB).
`docid`, `title` and `body` are retained; URL/headings are not indexed.
The query source is the document-ranking **dev1** set,
`docv2_dev_queries.tsv` (4,552 queries), not passage queries.

The script requires Python 3.10+ and `psql`; no Python packages. Downloads
are deliberately separate. **Nothing in ordinary tests downloads data.**
Allow space for the archive, converted CSV, heap, index and WAL; the
100K-document prefix below is a smoke/scale sample, not the full collection
or a statistically representative sample. `--limit 0` selects all documents.
The whole archive is hashed even when only a prefix is converted.

Run these commands from the repository root on the database server, using
a disposable database and the extension built from this checkout:

```bash
# Build/install, configure shared_preload_libraries and restart as usual.
revision=$(git rev-parse HEAD)
mkdir -p benchmarks/datasets/msmarco-v2/data
data="$PWD/benchmarks/datasets/msmarco-v2/data"
base=https://msmarco-gkbqakfehxgtezgg.b01.azurefd.net/msmarcoranking
curl -fL --retry 3 "$base/msmarco_v2_doc.tar" \
    -o "$data/msmarco_v2_doc.tar"
curl -fL --retry 3 "$base/docv2_dev_queries.tsv" \
    -o "$data/docv2_dev_queries.tsv"

runner=benchmarks/datasets/msmarco-v2/multi_field.py
python3 "$runner" prepare \
    --corpus "$data/msmarco_v2_doc.tar" \
    --queries "$data/docv2_dev_queries.tsv" \
    --output "$data/title-body-100k" --limit 100000 --query-limit 100

export PGHOST=127.0.0.1 PGPORT=5432 PGDATABASE=msmarco_multifield
createdb "$PGDATABASE"
hardware="$(uname -a; lscpu; free -h; lsblk -d -o NAME,MODEL,SIZE,ROTA)"
python3 "$runner" run --data "$data/title-body-100k" \
    --output benchmarks/results/title-body-100k \
    --extension-revision "$revision" --hardware "$hardware" \
    --top-k 10 --repetitions 5
```

Set `PGUSER`/`.pgpass` as needed, never put passwords in arguments. The
runner refuses to connect unless `--dbname` (a database name or libpq
conninfo), `PGDATABASE` or `PGSERVICE` names the target explicitly; it
then records the resolved database, role, server address/port and
postmaster start time in `versions.csv` and `summary.json`, not raw
connection arguments or environment variables. For a
remote server, `--hardware` must describe the **server**, not the client.
Include VM/container CPU and memory limits and disk type. Both output
directories must be new. The runner creates `pgts_mf_bench` and refuses to
overwrite an existing schema; it never drops data. Retain the schema for
inspection or delete only your disposable database when finished.

Preparation records input filenames, SHA-256 hashes, shard order, row
counts, prefix limits and exact arguments in `manifest.json`; CSV hashes
are checked again before loading. Empty strings remain empty strings.
Use `--label` to identify a different corpus or synthetic smoke data
honestly. Source URLs above were reachable on 2026-12-09; the document
archive reported 34,648,862,720 bytes. Corpus contents are not checked in.

The workload is deliberately fixed: English analysis on both fields,
`k1=1.2`, `b=0.75`, title weight 2, body weight 1, same text in both
clauses, no Boolean filter, one client and an explicit typed top-k query.
This is a weighted sum of field BM25 scores, **not BM25F**. It records
index-build seconds, heap/index bytes, PostgreSQL/extension versions,
relevant settings, the supplied binary-build revision, runner revision,
dirty-tree state, hardware description and exact executable SQL.
`results.csv` preserves document IDs/negative scores; `samples.csv`
preserves every analyzed plan and server execution time. Each query first
runs once unmeasured, then five times by default. `enable_seqscan=off`
requests the BM25 path; a run fails unless each measured plan uses it.

`summary.json` reports per-query median/min/max **server execution**
milliseconds, including EXPLAIN instrumentation overhead but excluding
client/network and planning time. These are warm-query, sequential timings,
not cold-cache latency, concurrent throughput, or relevance metrics.
No qrels are used; a prefix corpus cannot support full-corpus recall claims.
After creating its output directory, a failed run returns nonzero and
leaves `status: error` plus any SQL logs, never a success-shaped partial
measurement. The schema may be partially populated.

#### Validation and comparison status

Besides synthetic checks, a bounded run on 2026-12-09 used the first 1,000
documents from `msmarco_v2_doc/msmarco_doc_00.gz` and the first 100 official
dev1 queries. An HTTP 206 response supplied the first 16 MiB of the tar;
the complete query file added 191,992 bytes. The document prefix was
repacked as a valid, explicitly derived sample tar, not passed off as the
full archive. The source gzip trailer/CRC was unavailable from that range.
On PostgreSQL 17.11, all 500 measured plans used `documents_bm25`;
10 queries returned no hits. This is a small, biased warm-query smoke run,
not full-corpus performance or relevance evidence. Runner and extension
source revision: `6427368570a819f4b3198eb3492ed89e9ad8d31c`, whose C sources
are those of `dc2159fad47006b8f6c3611ed70d3fd3d3e8ed6f`; later extension
changes were not re-measured.

No title/body comparative numbers are claimed. The validation host had no
`pg_search` installation and no running Docker engine. The existing
ParadeDB passage scripts are **not** an apples-to-apples title/body baseline,
and current [ParadeDB field/tokenizer syntax][paradedb-text] also differs
from those scripts.

For a publishable comparison, pin a ParadeDB release on a separate server
or database (the extensions' access methods can conflict), import these
exact CSVs, and keep hardware, PostgreSQL version/settings, build workers,
field weights, query set/order, top-k, warmups and cache state identical.
Verify both plans use their native indexes. Check analyzed tokens,
stopwords, repeated query terms, sparse-field average lengths and IDF
denominators before calling scores/rankings equivalent: "English" and
matching `k1`/`b` alone do not prove equivalence. Record result overlap and
explain ranking differences rather than treating raw scores as a speed
comparison. Until those checks can be run, this is a reproducible
pg_textsearch workload, not evidence that either engine is faster.

[msmarco-v2]: https://microsoft.github.io/msmarco/TREC-Deep-Learning.html
[paradedb-text]: https://www.paradedb.com/docs/reference/indexing/field-types/text

The small converter/failure checks run with
`make test-multi-field-benchmark`. To include the SQL runner end to end,
point `PGHOST`, `PGPORT`, `PGUSER` and `PGDATABASE` (or `PGSERVICE`) at a
fresh disposable database with the extension preloaded, then run:

```bash
MULTI_FIELD_BENCHMARK_TEST=1 \
MULTI_FIELD_EXTENSION_REVISION="$(git rev-parse HEAD)" \
python3 test/scripts/multi_field_benchmark_test.py
```

### Wikipedia (Real-World Content)
- **Size:** Configurable (10K, 100K, 1M, or full ~6M articles)
- **Purpose:** Real-world document lengths and vocabulary
- **Source:** [Wikimedia Dumps](https://dumps.wikimedia.org/)
- **Time:** Varies significantly by size

### Filtered-Seed Top-K (Synthetic, Self-Contained)
- **Size:** Configurable, default 200K synthetic documents
- **Purpose:** Measure `pg_textsearch.filtered_seed` on filtered top-k
  queries (`WHERE <filter> ORDER BY <score> LIMIT k`), where an
  unseeded scan pays executor backoff re-drives
- **Script:** `./run_filtered_seed.sh [ndocs]`
- **Time:** ~10 seconds at the default size; no download needed
- **Method:** Toggles the GUC over identical data and queries. Reports
  median latency and, where `bm25_debug_scoring_passes` exists, scoring
  passes. Drops cells unless every arm uses the BM25 index; result
  parity is covered separately by the `filtered_seed` regression
- **Note:** Compare only the *seed on* columns across versions. The
  *seed off* baseline is not stable across the #435 change, because the
  `LIMIT` binding became per-scan even with seeding disabled

## Benchmark Runner

The main runner script is `runner/run_benchmark.sh`:

```bash
./runner/run_benchmark.sh [dataset] [options]

# Datasets:
#   msmarco     - MS MARCO Passage Ranking (8.8M passages)
#   wikipedia   - Wikipedia articles
#   cranfield   - Cranfield collection (1,400 docs)
#   all         - Run all benchmarks

# Options:
#   --download  - Download dataset if not present
#   --load      - Load data and create index (drops existing)
#   --query     - Run query benchmarks only
#   --report    - Generate markdown report
#   --port PORT - Postgres port (default: 5433 for release build)
```

## Build Memory

`run_build_memory.py` reproduces vocabulary-driven build-memory growth
with 100,000 synthetic documents. It starts a disposable local cluster
using `PG_CONFIG` (default: `pg_config`), with the **installed** extension.
It never installs binaries or connects to an existing server.
Requires Linux, Python 3, and PostgreSQL server tools; run as a non-root user.

```bash
PG_CONFIG=/path/to/pg_config python3 run_build_memory.py

# Run only the one-million-term case, or change the corpus/workers
python3 run_build_memory.py --case unique
python3 run_build_memory.py --case unique --rows 200000 --workers 4
```

The default matrix compares 1,000 repeated terms, 500K/1M/2M unique terms,
and the 1M case with a lower memory budget and with parallelism disabled.
Every document also contains one shared term for a result-count check.
Defaults are two workers and `maintenance_work_mem=64MB`; the low-budget
and serial controls use 16MB. Tables explicitly request the chosen worker
count; builds verify the actual count and query results rather than silently
comparing different degrees of parallelism. Allow about a minute and 1.5 GiB
of available memory for the unfixed implementation. Parallel cases require
at least 100K rows.
The serial-only case accepts smaller corpora.

Results go into a new `results/build_memory_<timestamp>/` directory:
`summary.json` records versions, settings, timings, index sizes, sampled
memory peaks by phase, and failures; per-case CSV files contain leader
RSS/private memory, worker private memory, aggregate build PSS, and
temporary-file sizes. Logs are retained; the cluster data is removed.
PSS avoids counting shared pages multiple times. Sampling can miss brief
peaks; `--interval` controls the delay between samples (default 0.1s).

For an **intentional OOM experiment**, use a private cgroup v2 scope:

```bash
systemd-run --user --scope -p MemoryMax=384M -p MemorySwapMax=0 \
  -p OOMPolicy=continue \
  python3 run_build_memory.py --case unique --cgroup
```

This requires a systemd user manager with memory-controller delegation.
Use 512M for a higher-limit comparison. `--cgroup` records the current
scope's memory and OOM counters; these include the runner and client
processes, not just PostgreSQL. An OOM/failure returns nonzero and records
the error rather than publishing a successful result. Keep results/data
on a **disk-backed filesystem**, not tmpfs: `--output /disk/new-directory`
selects another location. Tmpfs data would itself consume the memory cap.
Benchmark failures are expected on unfixed builds under tight limits.

## Running Benchmarks

### Prerequisites

1. PostgreSQL with pg_textsearch installed
2. For Wikipedia: `pip install 'wikiextractor==3.0.6'`
3. For best results, use a release build of Postgres (port 5433)

### Download Data

```bash
# MS MARCO
cd datasets/msmarco && ./download.sh

# Wikipedia (full)
cd datasets/wikipedia && ./download.sh full

# Wikipedia (subset for testing)
cd datasets/wikipedia && ./download.sh 100K
```

### Load and Index

```bash
# Using psql directly
psql -p 5433 -v data_dir="'$PWD/datasets/msmarco/data'" \
    -f datasets/msmarco/load.sql

# Or use the runner
./runner/run_benchmark.sh msmarco --load --port 5433
```

### Run Query Benchmarks

```bash
psql -p 5433 -f datasets/msmarco/queries.sql
```

### Run Concurrent Queries and Updates

The mixed update/query benchmark reproduces a workload with continuous
top-10 disjunction queries and one client targeting 1,000 indexed updates per
second. It runs a read-only phase followed by an identical query phase with
updates, records reader and writer throughput, and samples PostgreSQL wait
events once per second.

The defaults target the MS MARCO v2 schema and run each measured phase for ten
minutes with 32 query clients:

```bash
PGPORT=5433 \
./datasets/msmarco/mixed-update-query/run.sh
```

To run against the original 8.8 million-passage MS MARCO schema:

```bash
PGPORT=5433 \
TABLE=msmarco_passages \
INDEX=msmarco_bm25_idx \
QUERY_TABLE=msmarco_queries \
./datasets/msmarco/mixed-update-query/run.sh
```

Relation settings can be schema-qualified, for example
`TABLE=benchmarks.msmarco_passages` and
`INDEX=benchmarks.msmarco_bm25_idx`.

Use shorter phases for a smoke run:

```bash
PGPORT=5433 DURATION=30 WARMUP=10 READ_CLIENTS=4 \
UPDATE_TARGETS=1000 \
./datasets/msmarco/mixed-update-query/run.sh
```

The writer toggles a trailing `pgtsupdate` token in the selected source rows,
so run against a disposable database or restore the corpus after benchmarking.

Results are written below
`benchmarks/results/mixed-update-query/<timestamp>/`. `metadata.env` records
the resolved non-secret connection and workload settings. `summary.tsv`
contains read-only and mixed query QPS, average and p99 latency, completed
updates, update TPS, and update latency. `waits.tsv` contains sampled reader
and writer wait events, and `wait_summary.tsv` aggregates them. `warmup.log`,
`read_only.out`, `mixed_reader.out`, and `mixed_writer.out` preserve pgbench
output. The `read_only_pgbench.*`, `mixed_reader_pgbench.*`, and
`mixed_writer_pgbench.*` files are per-transaction pgbench logs.

## Metrics Collected

### Index Build
- Total time to build BM25 index
- Memory usage during index build

### Query Performance
- Single query latency (p50, p95, p99)
- Batch query throughput (QPS)
- Query latency by query type:
  - Single-word queries
  - Multi-word queries
  - Question-style queries
  - Rare term queries

### Search Quality (MS MARCO)
- MRR@10 (Mean Reciprocal Rank)
- Comparison with known relevance judgments

## CI Integration

Benchmarks run automatically:
- **On PR:** Cranfield only (quick validation)
- **Nightly:** MS MARCO subset
- **Weekly:** Full benchmark suite

See `.github/workflows/benchmark.yml` for configuration.

## Results

Historical results are stored in `results/` (gitignored).

Each run produces:
- `benchmark_[dataset]_[timestamp].md` - Markdown report
- `[dataset]_load_[timestamp].log` - Load phase logs
- `[dataset]_queries_[timestamp].log` - Query benchmark logs
- `metrics_[timestamp].env` - Machine-readable metrics

## Interpreting Results

### Index Build Time

| Dataset | Expected Time (Release Build) |
|---------|------------------------------|
| Cranfield | < 5 seconds |
| MS MARCO | 15-60 minutes |
| Wikipedia (100K) | 2-10 minutes |
| Wikipedia (full) | 1-4 hours |

### Query Latency

For a well-tuned system with sufficient memory:
- Top-10 queries: < 100ms
- Batch throughput: 10-100 QPS (depending on query complexity)

### Memory Requirements

- Cranfield: < 64MB
- MS MARCO: 1-4GB (depending on index memory limit)
- Wikipedia: 512MB-8GB (depending on size)

## Adding New Benchmarks

To add a new dataset:

1. Create directory: `datasets/[name]/`
2. Add scripts:
   - `download.sh` - Download and prepare data
   - `load.sql` - Load data and create index
   - `queries.sql` - Query benchmarks
3. Update this README

## Comparison with Other Systems

For competitive benchmarks, you can run the same queries against:
- Native Postgres `ts_rank` (built-in full-text search)
- Other PostgreSQL full-text search extensions
- External systems (Elasticsearch, Meilisearch)

See `datasets/[name]/queries_native.sql` for native Postgres equivalents.

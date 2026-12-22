# pg_textsearch Benchmarks

Performance benchmarks for the pg_textsearch BM25 full-text search extension.

## Quick Start

```bash
# From benchmarks/, against an existing disposable database with the
# installed extension preloaded. WARNING: drops Cranfield benchmark tables.
PGHOST=localhost PGPORT=5433 PGDATABASE=pgts_bench bash run_cranfield.sh

# Run MS MARCO benchmark (8.8M passages) - requires download
./runner/run_benchmark.sh msmarco --download --load --query

# Run Wikipedia benchmark
./runner/run_benchmark.sh wikipedia --download --load --query

# Run download-backed suites (run Cranfield separately as above)
./runner/run_benchmark.sh all

# Measure the filtered-seed top-K optimization (synthetic, no download)
./run_filtered_seed.sh

# Measure index-build memory (synthetic, Linux, no download)
python3 run_build_memory.py
```

## Comparing a PR against its base

The **Benchmarks** GitHub Actions workflow has a manual `compare` suite.
By default it runs **MS MARCO (1,000,000 passages) and Simple Wikipedia
(100,000 articles)**. Full MS MARCO remains an explicit longer comparison;
the existing nightly corpora and schedule are unchanged.
The [multi-field sample](#ms-marco-v2-titlebody-optional-multi-field) is
opt-in and separate from the scalar passage benchmark.
Each dataset builds two reviewed, full upstream commit SHAs on its own
disposable Ubuntu runner using PostgreSQL 17. It does not publish to Pages;
PR comments require explicit opt-in and an activated trusted reporter.
The existing `baseline` suite is PostgreSQL GIN, not an
earlier pg_textsearch revision.

Review both exact commits before dispatching: the runner builds their code
and executes their installation scripts. Only commits reachable from fetched
upstream branches are accepted; fork-only PR heads are not supported. The
comparison job has read-only repository permissions and no persisted checkout
credentials. Never add write tokens or secrets to it.

```bash
# Get exact upstream PR revisions, then review them.
gh pr view <PR-number> --repo timescale/pg_textsearch \
  --json baseRefOid,headRefOid

# Substitute the reviewed full 40-character SHAs. --ref selects the harness.
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare \
  -f compare_base=<base-SHA> -f compare_head=<head-SHA>

# Optional individual runs; explicitly select dataset and size.
# The existing wikipedia_size input selects individual comparison sizes.
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f dataset=msmarco -f wikipedia_size=100K \
  -f compare_base=<base-SHA> -f compare_head=<head-SHA>
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f dataset=wikipedia -f wikipedia_size=100K \
  -f compare_base=<base-SHA> -f compare_head=<head-SHA>

# Optional longer full-MS-MARCO comparison
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f dataset=msmarco -f wikipedia_size=full \
  -f compare_base=<base-SHA> -f compare_head=<head-SHA>

# Deprecated correctness/debug smoke only, not a performance benchmark
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f dataset=cranfield \
  -f compare_base=<base-SHA> -f compare_head=<head-SHA>
```

Open the run's **Summary** for the median milliseconds/query and percentage
change (positive means slower). Download each dataset's
`revision-comparison-<dataset>-*` artifact for all three samples per arm,
query correctness results, corpus
and harness checksums, effective settings, binary identities and build/server
logs. Invalid or interrupted runs do not produce a successful comparison;
available diagnostics are uploaded even on failure. No comparison results
are written to the historical dashboard.

`resources.log` samples host-wide CPU (including I/O wait and steal),
memory, swap-in/out and block-I/O throughput every five seconds with native
`vmstat`. Timestamps are UTC; the since-boot average is omitted. Command
logs record UTC start/end events and elapsed seconds even on failure.
Each scalar arm's `queries.log` marks correctness, warmup and each timing pass,
so resource samples can be correlated with the actual expensive phase.
Sampling runs through preparation and both arms, then stops on success or
failure. Early sampler exits log a warning, not a benchmark failure.
These are host observations, not per-process attribution or proof
that a busy/noisy host caused a particular query latency. Five-second samples
can miss short timing passes; this is phase/resource diagnosis, not a profiler.

Scalar compatibility fixes the common PostgreSQL settings and
`pg_textsearch.compress_segments=on`. Other extension GUCs are recorded
separately as `extension_settings` provenance, not required to match:
adding/removing a GUC or retuning a default is part of the revision being
measured. Ranking validation must still pass.

Legacy manual full/insert runs default to compression on, matching nightly.
Explicit compression-off runs retain summaries/artifacts but do not publish
to the compressed historical dashboard series. Publication readiness is
captured after successful production/extraction/formatting, before uploads
and summaries; a failed publisher does not suppress later valid series.

### Posting comparison results to a PR

Comparisons remain **artifacts-only by default**. After the reporter is on
the default branch, request a PR comment explicitly:

```bash
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f publish_comparison=true \
  -f compare_base=<current-base-SHA> -f compare_head=<current-PR-head-SHA>
```

`dry_run=true` overrides that opt-in. Scheduled/other suites never request
comparison comments. Builds still have only `contents: read`, no secrets
and no persisted checkout credentials. Never give candidate-code jobs a
PR write token or use `pull_request_target` to execute candidate code.

`.github/workflows/benchmark-report.yml` is a separate
[`workflow_run` reporter](https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows#workflow_run).
**Activation requires it and its Python helpers on the default branch.**
Adding it only to an unmerged PR cannot trigger it as trusted code. Before
that deployment, local read-only verification and simulated API tests do
not prove live bot posting. Repository policy must also permit the requested
PR-comment permission; no policy bypass or alternate write credential is
provided.

The reporter checks out only the trusted default branch `main`, never the
candidate or artifact scripts. Only this job receives `actions: read`,
`contents: read` and `pull-requests: write`. It authenticates repository,
workflow identity/path, successful dispatch/run/attempt, successful complete
dataset jobs, one open upstream PR, exact current head and default-branch
base through GitHub APIs. Forks, stale revisions and partial reruns fail
closed. Older retained attempt artifacts are ignored, never substituted.

Publish intent, workload selection and both SHAs are encoded in GitHub's
run name, not trusted from a result manifest. The source run's immutable
workflow bytes must equal the trusted reporter checkout's workflow bytes.
This authenticates the opt-in/dry-run expression; a candidate-modified
workflow cannot forge authorization in an artifact. If a PR changes that
workflow, dispatch from `main` with the PR SHA as `compare_head` instead.
Benchmark evidence is still self-reported: artifact checks do not prove
that candidate code honestly measured performance or correctness.

Artifact names/provenance and GitHub's SHA-256 archive digest are checked.
ZIPs are read in memory, never extracted: at most 8 MiB compressed, 64
members and 64 MiB total declared uncompressed, with at most 8 MiB per JSON.
Traversal/duplicate paths, symlinks, encryption, duplicate JSON keys,
excessive nesting/collections, nonfinite numbers and incomplete or
incompatible reports are rejected. The trusted helper recomputes all shown
medians/deltas. Only fixed labels/prose, validated counts/numbers and exact
SHAs enter comments; artifact Markdown, query text and URLs are not copied.
Oversized diagnostics can prevent a comment without discarding the source
run's retained artifacts.

The reporter serializes its writes and upserts one versioned-marker comment
owned by `github-actions[bot]`. It never edits human/manual comments or
another bot's comments; duplicate/malformed bot markers fail closed. Newer
run numbers/attempts cannot be overwritten by older runs. PR/run state and
comment ownership/content are rechecked before editing; a revision change
detected immediately after writing withdraws the measurements. GitHub has
no atomic PR-head-plus-comment transaction, and subsequent commits do not
automatically remove historical comments; every comment names its exact
covered revisions.

Maintainers can inspect an opted-in run without permitting HTTP writes:

```bash
python3 benchmarks/runner/report_comparison.py --dry-run --run-id <run-id>
```

Use the reviewed checkout matching the trusted workflow. Authentication
uses `GH_TOKEN`/`GITHUB_TOKEN` or the local `gh auth token`; tokens are never
sent to signed artifact-download hosts. `--run-id` without `--dry-run` is
rejected. Normal publishing requires the trusted `workflow_run` context.
Until activated and verified, any maintainer-posted measurements must be
explicitly labeled manual. A benchmark-pipeline change is not a product
optimization; small movements do not establish a speedup or regression.

### Scalar workload sizes, validation and resource limits

`dataset=all` selects 1M MS MARCO and 100K Simple Wikipedia,
independently of `wikipedia_size`. This is a measured routine size, not
the largest size that merely fits the timeout. Select MS MARCO individually
with `wikipedia_size=full` for all 8,841,823 passages (28 GiB admission
budget). Full English Wikipedia needs 160 GiB and is normally infeasible.
Simple Wikipedia does not provide a million eligible articles.

**Cranfield and 10K subsets are deprecated as performance benchmarks.**
They remain explicitly selectable only for correctness/debug smoke tests,
not informative speedup/regression evidence, and are absent from comparison
defaults. Historical nightly series and legacy scheduled workloads are
preserved, not deleted or silently rewritten.

The two matrix jobs may run in parallel, but each has a different hosted
VM, checkout, installed extension and private cluster/socket directories.
Within each job base and head run sequentially on that same VM, with
isolated arm state. There is no cross-dataset shared installation or data
cache. `fail-fast: false` lets the other datasets finish if one fails; each
has its own summary, report and always-upload diagnostics. No combined
latency average or cross-dataset performance verdict is produced.

For Cranfield, comparison uses the checked-in 1,400-document corpus and all
225 actual query IDs. Each query must use the BM25 index and match a full-corpus
standalone oracle before timing: top-10 scores, cardinality and returned
document/score association. Ties may return different document IDs.

MS MARCO and Wikipedia use their existing loaders and all 800 existing
bucketed queries, not Cranfield or a replacement synthetic workload. Query
setup is reused without the legacy random warmup/timing loops. Every query
must use the index; every returned document's score is checked against
standalone scoring. Additionally, the first query ID in each of the eight
buckets is checked against a full-corpus standalone top-10 oracle. This is
**sampled exhaustive correctness coverage**, not an exhaustive 800-query
oracle. All 800 queries' ranked scores/cardinalities must also match between
base and head. Empty results remain in the manifest and are compared.
Intentional ranking changes invalidate the performance-only comparison.

| Comparison | Explicit sizes | Corpus |
|---|---|---|
| Cranfield (deprecated smoke only) | 1,400 | Checked-in collection |
| MS MARCO | `10K`, `100K`, `1M`, `full` | Ordered passage prefix, or all 8,841,823 passages |
| Wikipedia | `10K`, `100K`, `full` | Pinned Simple Wikipedia prefix, or full English Wikipedia |

Wikipedia `1M` is rejected: the existing subset downloader uses Simple
Wikipedia, which does not contain one million eligible articles. Full
English Wikipedia is a **different workload**, not an enlarged Simple
Wikipedia prefix. Never compare metrics across different datasets/sizes.
The prepared TSV checksum, exact row/byte count, requested size, preparation
time and source identity are retained in `dataset.json`. A short download
fails instead of being silently treated as the requested size.

Larger runs are optional and can be costly. MS MARCO downloads the full
1,035,009,698-byte archive even for a prefix. The pinned Simple Wikipedia
archive is 348,092,888 bytes (source HEAD observations, December 2026).
Prior full MS MARCO artifacts observed a 6.15 GB table plus 2.55 GB BM25
index; arbitrary candidate revisions can use more. Admission guards require
12 GiB free for MS MARCO prefixes, 28 GiB for full MS MARCO, 8 GiB for
Simple Wikipedia, and 160 GiB for full English Wikipedia (XML, extraction,
TSV, database/WAL). These are conservative guards, **not measured upper
bounds or completion guarantees**. Full English is normally infeasible on
standard hosted runners and fails with free/required bytes before downloading;
it never falls back to Simple Wikipedia. There is no larger-runner routing.
Each stopped arm's private cluster is deleted before loading the next arm.
Both arms consume the exact same once-prepared corpus and query harness.

Cranfield retains a 25-minute comparison-step limit and 30-minute job limit.
MS MARCO/Wikipedia, including both default jobs, have a 300-minute
comparison-step limit and 330-minute job limit;
individual commands are
capped at 75 minutes and the combined SQL preflight/warmup/timing statement
at 60 minutes. Timeouts fail, never report partial samples as success.
Logs/initial incomplete JSON survive step cancellation when artifact upload
can run; forced job cancellation or runner disk exhaustion can prevent
uploads. Per-arm database bytes, load/index duration and remaining disk are
retained for successful arms. Full-size runtime has not been calibrated.

Scale selection evidence: the successful
[2026-12-16 nightly](https://github.com/timescale/pg_textsearch/actions/runs/49731373556)
used full MS MARCO and 100K Wikipedia. Its full benchmark job took
15m27s: MS MARCO benchmark 5m14s, download 19s; Wikipedia preparation
4m05s. These are **not paired-comparison runtime estimates**: the comparison
builds/loads twice and runs standalone oracles absent from nightly timing.
The longer limits accommodate those checks. Larger corpora alone do not
eliminate noise.

The [original full-scale validation](https://github.com/timescale/pg_textsearch/actions/runs/49771625695)
passed on PostgreSQL 17.12: full MS MARCO **2h10m34s**, 100K Wikipedia
**13m20s**, **2h10m49s** overall. This is a deliberate manual, longer-running
comparison, not an automatic per-PR benchmark. Base was
`c636671d8be0805065c95f7cfb67df0d334b0c88`; candidate/harness was
`064414a0c0fb1b7d5c9d1956ffd1c597726be4f3`.
Both reports were digest-checked and independently recomputed from their
arm results with the trusted validator. All 800 queries, eight full-corpus
oracles and three timing passes completed in both arms of each workload.

MS MARCO's prepared TSV was 3,061,567,852 bytes; each private arm database
was 12,673,373,875 bytes, with over 73.2 GB disk free after loading. Serial
load/index time was 15m42s / 16m12s; correctness checks and the second arm
explain why the complete comparison takes much longer than nightly timing.
Wikipedia's 100K TSV was 110,670,990 bytes; databases were about 149.7 MB,
with over 88.5 GB free after loading. These observations establish feasibility
on those runners, not arbitrary-candidate resource guarantees or calibrated
performance-regression thresholds.

Historical scalar resource measurements (2026-12-21), on PostgreSQL 17:

| Workload | Documents | Comparison job | Correctness per arm |
|---|---:|---:|---:|
| [MS MARCO 1M](https://github.com/timescale/pg_textsearch/actions/runs/50725153587) | 1,000,000 | 15m30s | 303.3s / 303.9s |
| [Simple Wikipedia 100K, attempt 1](https://github.com/timescale/pg_textsearch/actions/runs/50725157503/attempts/1) | 100,000 | 10m21s | 92.1s / 91.8s |

Both used base `868746173a59775c3d09607b9289a91efcbe6801` and
candidate/harness `dcd7c2aac5a5fa2fd002d49ea3fe3d4ddd66a948`.
Each VM exposed four logical Intel Xeon 6975P-C CPUs and about 15.3 GiB
RAM. During correctness, host CPU user time averaged about 25% (consistent
with one busy CPU in this serial protocol), I/O wait was below 0.2%, and
steal time was zero in the sampled intervals. Neither run swapped.
MS MARCO's minimum sampled free memory was 8,645,692 KiB; its database was
896,218,803 bytes per arm and serial load/index took about 53s / 52s.
Wikipedia retained at least 11,227,248 KiB free.

The measured time is dominated by deliberate correctness work, not the
three short timed query loops. These runs do not justify buying more CPU
cores or RAM as a fix, nor exclude unsampled host interference. Keep the
eight full-corpus oracles, all-query parity and three timing passes intact;
reduce routine MS MARCO to 1M instead. The older 2h10 full-corpus run used
different revisions and an AMD runner, so this is a workload-cost choice,
not a same-workload speedup claim or calibrated noise threshold.

Historical deprecated smoke checks on PostgreSQL 17.12 (December 2026):

| Dataset | Rows / prepared TSV bytes | Queries / returned rows per pass | Comparison job |
|---|---|---|---|
| [MS MARCO `10K`](https://github.com/timescale/pg_textsearch/actions/runs/49308022274) | 10,000 / 3,224,289 | 800 / 7,339 | 3m40s |
| [Simple Wikipedia `10K`](https://github.com/timescale/pg_textsearch/actions/runs/49308032444) | 10,000 / 22,664,422 | 800 / 8,000 | 7m40s |

Both arms completed all three passes and eight full-corpus oracle checks.
MS MARCO's 52 empty-query results were retained. Preparation took 28.29s
and 212.74s respectively; private database sizes were 16,586,419 and
34,330,291 bytes per arm. The runners initially had about 90.1 and 93.2 GB
free, far below the full-English admission budget. These checks verify the
pipeline, not a speedup or a full-size capacity/runtime claim. The larger
default validation above supersedes them for scale selection.

This is **report-only**, not a merge gate or a full-scale performance claim.
JIT is disabled in this fixed protocol. Each arm has one serial index build,
one full-query warmup after correctness checks, and three warm sequential
query passes. Base always runs first.
The metric includes server-side query-loop overhead, not client/network
latency. Runner/cache/order noise is not calibrated; repeated passes are
not independent builds. There is no invented regression threshold.
The manual compression/profile/scaling switches do not alter this fixed
protocol. This common comparison timing loop is not identical to the legacy
nightly percentile/weighted reports. Full nightly suites remain separate.

Run the lightweight parser/comparison checks locally (Bash, Python 3 and
`bc` required; the live sampler test needs procps `vmstat` with `-w -t -y`
and skips otherwise), from the repository root:

```bash
python3 -m unittest discover -s benchmarks/runner -v
```

## Datasets

### Multi-Field SQL Gold Set (No Download)

Five queries over eight documents check field weights, stemming, empty
fields and ties. From the repository root, compare the SQL reference with
the checked-in CSV, then check the BM25 index scan:

```bash
psql -Xq -v ON_ERROR_STOP=1 -v emit=1 \
    -f benchmarks/sql/multi_field_gold.sql |
    diff --strip-trailing-cr -u benchmarks/expected/multi_field_gold.csv -

# Requires pg_textsearch installed and preloaded
psql -Xq -v ON_ERROR_STOP=1 -f benchmarks/sql/multi_field_gold.sql
```

`multi_field_bm25_reference()` in `test/sql/validation.sql` generates the
scores without using the extension. The CSV records positive BM25 scores
rounded to four decimals. `<@>` returns their negatives. Both commands
roll back their changes.

### Cranfield Collection (Deprecated Performance Benchmark)
- **Status:** Correctness/debug smoke only; not a performance default.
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

For a **separate** revision comparison, use the `compare` suite above.
Both upstream revisions must support `bm25_query` and `bm25_field`.
`all` never includes this workload. Use `100K` for the larger comparison;
`10K` remains an explicit pipeline smoke check:

```bash
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f dataset=multi-field -f wikipedia_size=100K \
  -f compare_base=<base-SHA> -f compare_head=<head-SHA>
```

The common harness pins the downloaded archive prefix and prepared CSVs:

| Size | Archive prefix | Source records | Excluded NUL ordinals | Prepared document CSV |
|---|---:|---:|---|---:|
| `10K` | 40 MiB | 10,001 | 3,543 | 70,797,784 bytes |
| `100K` | 400 MiB | 100,002 | 3,543 and 22,181 | 772,696,455 bytes |

Both use the first 100 dev1 queries, unchanged across sizes, and check both
CSV hashes before each arm. No other invalid records are skipped. The
100K corpus has ten times the documents and about eleven times the text
of the smoke set, but remains a **biased first-shard sample**, not full-corpus
or relevance evidence. Do not compare it to passage timings.
The runner requires 12 GiB free before downloading; it fails rather than
substituting a smaller corpus. This admission budget is not a resource
guarantee for arbitrary candidate revisions.

The [100K paired run](https://github.com/timescale/pg_textsearch/actions/runs/51024572356)
passed on PostgreSQL 17.12: base
`1ff4a442ad4a0a797fd1045d04abe837b43e0334` versus candidate/harness
`394c0dc8a386819d5db1e7a880cfe437799d5ffe`.
The job took **8m14s**, including a **5m39s comparison step**.
Median execution was **1.12772 / 1.13078 ms/query** (+0.27%, no performance
verdict). Both arms passed SQL gold, matched all 100 ordered warmups
(942 hits, four empty queries) and executed all 600 timed index scans.
Each index was 623,771,648 bytes; index build took 94.11s / 93.68s.
The four-vCPU Intel Xeon 6975P-C runner exposed 16,078,384 KiB RAM;
67 samples retained at least 9,234,100 KiB free, with no swapping.
Both archive digest and metrics were independently verified. This is
artifacts-only evidence for that exact revision, not live automatic posting
or an exhaustive independent top-10 oracle on the 100 dev1 queries.

The `revision-comparison-multi-field-*` artifact records both builds,
settings, plans and hits. The same runner starts a fresh cluster per arm,
base first. Each query warms once, then runs three times (not the five
in the local example below). Report the median of the three mean server
execution times across queries, including EXPLAIN ANALYZE overhead.
Every timed plan must execute one `Limit` over the ordered title/body
index scan on `documents`, return the warmup row count and report positive
execution time in 0.001 ms increments. A digest of the dev1 IDs and
PostgreSQL 17 `Order By` expressions checks both clauses, weights and text. A
change to EXPLAIN formatting requires reviewing that digest. Unlike the
scalar comparisons, both arms must include the fixed PostgreSQL 17 settings,
and all captured settings and units except the library version must match.
Both arms check the fixed SQL gold set and
must agree exactly on ordered warmup top-10 IDs and scores, including
empty results. This can reject reordered ties and cannot detect errors
shared by both revisions. There is no independent dev1 relevance or
top-10 oracle. Automatic comments require the updated workflow and
reporter on `main`; use `dry_run=true` for a branch trial.

#### Post-merge automatic publication check

This cannot run against an unmerged reporter safely. After the updated
workflow and reporter reach `main`, choose an **open upstream PR** whose
exact head and current main base both support the multi-field API:

```bash
gh workflow run benchmark.yml --repo timescale/pg_textsearch --ref main \
  -f benchmark_suite=compare -f dataset=multi-field -f wikipedia_size=100K \
  -f compare_base=<current-main-SHA> -f compare_head=<open-PR-head-SHA> \
  -f publish_comparison=true
```

Verify that the source comparison and trusted `workflow_run` reporter
succeed, and that the uniquely marked `github-actions[bot]` comment names
those exact SHAs, 100,000 documents and 100 queries. Rerun the same source
run without advancing the PR or base, then verify the same comment ID is
updated to the new attempt, with no duplicate. A merged/closed PR, stale
head/base, or source workflow differing from trusted main must not publish.
Keep this live check **pending until observed**; local reporter tests and
branch artifacts do not establish automatic publication of the new scale.
No token or permission change is needed in candidate jobs.

#### Standalone run

Use the [MS MARCO v2 document corpus][msmarco-v2] (32.3 GiB) and its
dev1 queries. This example takes the first 1,000 documents and 100 queries.
Run it from the repository root on the database server with Python 3.10+,
`psql` and pg_textsearch built from this checkout and preloaded. Use a
disposable database and new output directories.

```bash
data=benchmarks/datasets/msmarco-v2/data
mkdir -p "$data"
base=https://msmarco-gkbqakfehxgtezgg.b01.azurefd.net/msmarcoranking
curl -fL --retry 3 "$base/msmarco_v2_doc.tar" \
    -o "$data/msmarco_v2_doc.tar"
curl -fL --retry 3 "$base/docv2_dev_queries.tsv" \
    -o "$data/docv2_dev_queries.tsv"

runner=benchmarks/datasets/msmarco-v2/multi_field.py
python3 "$runner" prepare \
    --corpus "$data/msmarco_v2_doc.tar" \
    --queries "$data/docv2_dev_queries.tsv" \
    --output "$data/title-body-1k" --limit 1000 --query-limit 100

export PGHOST=127.0.0.1 PGPORT=5432 PGDATABASE=msmarco_multifield
createdb "$PGDATABASE"
hardware="$(uname -a; lscpu; free -h; lsblk -d -o NAME,MODEL,SIZE,ROTA)"
python3 "$runner" run --data "$data/title-body-1k" \
    --output benchmarks/results/title-body-1k \
    --extension-revision "$(git rev-parse HEAD)" --hardware "$hardware" \
    --top-k 10 --repetitions 5
```

Set `PGUSER` and use `.pgpass` if needed. Specify the database with
`PGDATABASE`, `PGSERVICE` or `--dbname`. The runner leaves the
`pgts_mf_bench` schema in place even on a partial load. Include any VM or
container limits in `--hardware`.

`prepare` hashes the entire archive and records the selection and CSV
checksums in `manifest.json`. It rejects NUL characters, including one
in document 3,543 of the raw corpus. If you filter the input for a larger
run, record the filter and use `--label` to identify the sample.

One client searches both fields with `english`, `k1=1.2` and `b=0.75`.
Title matches get twice the weight of body matches. Each query runs once
to warm the cache, then five times with `EXPLAIN ANALYZE`. Every measured
plan must use the BM25 index. `summary.json` reports server execution time
including instrumentation, excluding planning and network time. This
sample has no relevance judgments.

Keep `run.sql`, `build.csv` (time and sizes), `results.csv` (hits and
scores) and `samples.csv` (plans and timings) with the manifest and
summary. Compare runs on the same input, hardware and server settings.

[msmarco-v2]: https://microsoft.github.io/msmarco/TREC-Deep-Learning.html

`make test-multi-field-benchmark` checks the converter without a download.
To test the SQL runner too, point `PGDATABASE` at a fresh disposable
database with pg_textsearch preloaded and run:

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
# For Cranfield use bash run_cranfield.sh, not this unified runner.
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

The existing workflow provides:
- **On relevant PR changes:** lightweight benchmark-helper tests, not timings.
- **Nightly:** existing full MS MARCO / 100K Wikipedia suites and retained
  legacy Cranfield series.
- **Manual `compare`:** paired full MS MARCO / 100K Wikipedia by default;
  deprecated tiny workloads are explicit correctness/debug smoke only.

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
| Cranfield (deprecated performance workload) | < 5 seconds |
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

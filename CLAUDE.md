# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with
code in this repository.

## Project Overview

pg_textsearch is a Postgres extension providing full-text search with BM25
ranking. (Internal name: Tapir) It implements a memtable-based architecture
similar to LSM trees, with in-memory structures that spill to disk segments
for scalability.

**Current Version**: 1.7.0-dev

**Postgres Version Support**: 17, 18, and 19 (required CI checks).

**Schema Organization**: Currently uses public schema. Future versions may
consider a dedicated `pg_textsearch` schema for cleaner namespace management.

## Important Notes for Development

- **pg_textsearch requires shared_preload_libraries** - Add `pg_textsearch`
  to `shared_preload_libraries` in postgresql.conf and restart the server
  before CREATE EXTENSION. A server restart is also required after updating
  the binary (e.g., after `make install` during development).

- **Every test failure matters.** We keep CI green on main. Do not
  dismiss failures as "pre-existing" — they almost never are. If a
  test fails, investigate and fix the root cause. If you believe a
  failure is unrelated to your changes, verify by checking out main
  and running the same test. Even if it does reproduce on main, it
  still needs to be investigated and fixed, not ignored.

- **Physical replication**: every page mutation is WAL-logged with stock
  records (`GenericXLog`, `log_newpage_buffer()`, and the btree page-reuse
  conflict record). pg_textsearch registers no custom rmgr, so stock replay
  reconstructs every page without loading `pg_textsearch.so`.
  **Read [ARCHITECTURE.md](ARCHITECTURE.md#storage-and-wal) before changing
  the write/read/spill flow.**

- **Standby-safe segment reclaim**: displaced segment pages are parked in a
  WAL-logged tombstone chain off the metapage and returned to the FSM only
  once a later VACUUM or merge observes that the reclaim horizon has passed
  their stamp. **`hot_standby_feedback = on` is required** on hot standbys
  serving queries. Observe the parked count with
  `bm25_pending_free_pages(index_name)`.
  See [ARCHITECTURE.md](ARCHITECTURE.md#deferred-reclaim).

## Core Architecture

### Storage Architecture

The index uses an LSM-like layered storage approach:
- **Memtable (L0)**: An on-disk paged structure stored in the index
  relation itself. Writes append doc records (ctid + length +
  packed bm25vector bytes) to a tail page chained off the
  metapage. Mutations are WAL-logged via `GenericXLog`.
  See [ARCHITECTURE.md](ARCHITECTURE.md#storage-and-wal).
- **Segments**: Immutable disk-based structures using V2 block storage format
  with skip lists for efficient top-k queries

### Query Optimization

- **Block-Max WAND (BMW)**: Top-k query optimization that uses block-level
  upper bounds to skip non-contributing blocks
- **Skip Lists**: Segment format includes skip entries for fast block seeking

### Source Code Structure

The `src/` directory is organized in layers (see CONTRIBUTING.md for
details):

- **Layer 1 (Postgres interface):** `access/` (AM handler, build,
  scan, vacuum), `types/` (bm25query, bm25vector), `planner/`
  (optimizer hooks, cost estimation)
- **Layer 2 (Index coordination):** `scoring/` (BM25, Block-Max
  WAND), `index/` (state lifecycle, registry, metapage, posting
  source abstraction)
- **Layer 3 (Storage):** `memtable/` (on-disk paged L0 — chain of
  doc-record pages mutated under buffer locks, WAL-logged via
  `GenericXLog`; see
  [ARCHITECTURE.md](ARCHITECTURE.md#storage-and-wal)), `segment/`
  (on-disk segments, merge, compression)
- **Cross-cutting:** `debug/` (dump utilities), `mod.c` (init)

### Data Types

- `bm25vector` - Stores term frequencies with index context for BM25 scoring
  - Format: `"index_name:{lexeme1:freq1,lexeme2:freq2,...}"`
- `bm25query` - Represents queries for BM25 scoring with optional index context
  - Format: `"query terms"` or `"index_name:{query terms}"` (via to_bm25query)

## Development Commands

### Building and Testing
```bash
make                   # build extension
make install           # install to Postgres
make test              # run SQL regression tests only
make installcheck      # run SQL regression tests
make test-all          # run SQL, default shell, and replication tests

# Run a single test
$(pg_config --pgxs | xargs dirname)/../../src/test/regress/pg_regress \
  --inputdir=test --outputdir=test basic  # runs basic.sql only

# Individual test types
make test-concurrency  # multi-session concurrency tests
make test-recovery     # crash recovery tests
make test-segment      # multi-backend segment tests
make test-stress       # long-running stress tests
make test-shell        # run default shell tests (excludes replication)
make test-local        # run tests with dedicated Postgres instance
make expected          # generate expected output from test results
```

### Debug Builds
```bash
# Enable debug index dumps (add to Makefile or command line)
make PG_CPPFLAGS="-I$(pwd)/src -g -O2 -DDEBUG_DUMP_INDEX"
```

### Code Quality
```bash
make format            # auto-format C code with clang-format
make format-check      # check C code formatting (alias: lint-format)
make format-diff       # show formatting differences
make format-single FILE=path/to/file.c  # format specific file
```

## Configuration

### GUC Parameters

| Parameter | Description | Default |
|-----------|-------------|---------|
| `pg_textsearch.default_limit` | Default limit for queries without LIMIT | 1000 |
| `pg_textsearch.log_scores` | Log BM25 scores during scans | false |
| `pg_textsearch.log_bmw_stats` | Log BMW blocks scanned/skipped | false |
| `pg_textsearch.bulk_load_threshold` | Terms/xact to trigger spill (0 = disable) | 100000 |
| `pg_textsearch.memtable_pages_threshold` | Chain pages before auto-spill (0 = disable) | 64 |
| `pg_textsearch.allow_rls` | Allow BM25 indexes on RLS-protected tables (superuser-only) | on |
| `pg_textsearch.segments_per_level` | Segments before compaction | 8 |
| `pg_textsearch.max_segment_size` | Conservative size budget for newly merged multi-source segments (1-4095MB) | 4095MB |
| `pg_textsearch.background_compaction_schedule` | Default cron schedule captured by indexes entering managed background mode | `*/5 * * * *` |
| `pg_textsearch.compress_segments` | Enable compression for new segment blocks | true |
| `pg_textsearch.filtered_seed` | Seed the BM25 internal top-K from estimated filter selectivity. The existing planner hook attaches private query-value hints to direct `Limit -> IndexScan` pairs with constant query and LIMIT/OFFSET values. Each scan reads its own hint and applies the current GUCs; missing hints use the default and backoff. | true |
| `pg_textsearch.filtered_seed_margin` | Seed = `ceil(margin * LIMIT / selectivity)`. Higher captures the true top-k in one scoring pass more often, at the cost of scoring deeper. Range [1, 1000] | 3.0 |
| `pg_textsearch.memtable_cache_enabled` | Serve query reads from the in-memory memtable cache instead of the on-disk chain (chain remains source of truth; standbys always use the chain) | true |
| `pg_textsearch.log_cache_state` | Log in-memory cache apply outcomes (OK / BUDGET_EXCEEDED / cold_build / RETRY / ABORT / fall back to chain) | false |
| `pg_textsearch.memory_limit` | Approximate shared-memory budget (KB, `PGC_SIGHUP`) for the in-memory memtable cache. Three tiers: per-index per-record growth guard (`limit/8`) → BUDGET_EXCEEDED + chain fallback before a record crosses it; global soft cap (`limit/2`) → best-effort eviction of the largest non-caller cache; the global `limit` is an approximate admission threshold → catch-up or cold-build fallback when the entry-time estimate is already at the limit. Admitted or concurrent work may increase estimated usage past the limit. `0` = unlimited. | 2 GB |


### Index Options

| Option | Description | Default |
|--------|-------------|---------|
| `text_config` | Postgres text search configuration | (required) |
| `k1` | BM25 term frequency saturation | 1.2 |
| `b` | BM25 length normalization | 0.75 |
| `compaction` | Spill-time compaction: `inline`, managed pg_durable `background`, or `manual`. Alterable with `ALTER INDEX ... SET` | inline |
| `compaction_schedule` | Optional per-index cron schedule for background mode | global GUC |

## Test Structure

- **SQL tests** (`test/sql/`): Core functionality, BM25 scoring (scoring1-6),
  storage/segments, query optimization (bmw, wand), table features
  (partitioned, inheritance), and edge cases
- **Shell tests** (`test/scripts/`): concurrency.sh, recovery.sh, segment.sh,
  stress.sh for multi-session, crash recovery, and load testing
- **Expected output** (`test/expected/`): Reference outputs for regression tests

## BM25 Implementation

### Query Processing

- `text <@> bm25query` - primary operator, works in index scans and standalone
- `text <@> text` - implicit form, planner rewrites to `text <@> bm25query`
- `bm25_query(index, bm25_field(pos, text [, weight]), ...)` - weighted
  multi-field ranked query; see [Multi-Field Indexes](#multi-field-indexes)
- Returns negative BM25 scores for Postgres ASC ordering
- bm25query with index name required for WHERE clause queries

### Query Style Guidelines

**Do not use WHERE clauses that compare against BM25 scores** as a
generic way to filter for matching documents. Numeric score
comparisons like `WHERE content <@> query < 0` are an anti-pattern
when used as a convenience filter in tests and examples:

- BM25 scores are for ranking, not filtering; their numeric values are
  opaque and not meaningful to compare against thresholds
- A WHERE clause with `<@>` triggers standalone scoring (sequential
  scan), not an index scan; index scans require ORDER BY
- The correct pattern is `ORDER BY content <@> query LIMIT n`

For counting matching documents, use a subquery with ORDER BY:
```sql
-- WRONG: standalone scoring as a convenience filter
SELECT count(*) FROM docs
WHERE content <@> to_bm25query('term', 'idx') < 0;

-- RIGHT: index scan via ORDER BY
SELECT count(*) FROM (
    SELECT 1 FROM docs
    ORDER BY content <@> to_bm25query('term', 'idx')
) sub;
```

**Exception: standalone scoring as an explicit test target.** Tests
that deliberately exercise the standalone scoring code path (e.g.,
comparing index scan results against standalone results) should use
WHERE with `<@>` and document the intent. See `validation.sql`
(`validate_index_vs_standalone`), `queries.sql`, and `vector.sql`
for examples of this pattern.

### Block-Max WAND Optimization

Top-k queries use Block-Max WAND optimization:
- Block-level upper bounds computed during index build
- Early termination when blocks cannot contribute to results
- Skip lists for fast block seeking in segments

### VACUUM and Alive Bitset

VACUUM uses per-segment alive bitsets (1 bit per doc) to mark dead
documents instead of rebuilding segments. This is O(dead_docs) instead
of O(all_docs). Dead docs are filtered during BMW scoring and
physically removed during segment merge.

The serial cleanup pass holds the maintenance object lock, but not the
per-index LWLock, while scanning the full index fork for reclaimable DEAD
memtable pages. This serializes force-merge truncation without blocking
spills or later readers behind an O(index-pages) shared lock.

**Stale statistics after VACUUM**: After VACUUM marks docs dead, the
segment's `total_docs`, `total_tokens`, and per-term `doc_freq` are
not updated. This means BM25 IDF calculations use slightly stale
corpus statistics until the next segment merge/compaction, which
corrects them. For small numbers of deletes this is negligible; mass
deletion can affect ranking quality until the next merge. Per-field
statistics on a multi-field index are stale in exactly the same way.

Lazy VACUUM also assigns no transaction ID, so PostgreSQL commits it
asynchronously and does not flush the WAL its index cleanup wrote. A
crash immediately afterwards can rewind the index to its pre-VACUUM
shape. That is safe — dead entries are filtered at the heap and a
later VACUUM repeats the work — but a test must not assume VACUUM's
index maintenance is durable without a following synchronous commit.

## Multi-Field Indexes

A bm25 index can cover several keys, each with its own analyzer via the
operator-class option `text_config`; the index-level `text_config`
is the default for keys that do not override it. Durable field
identity is the zero-based key ordinal.

Storage is complete: v10 metapage field descriptors and per-field
statistics, field-qualified dictionaries and postings, and field-major
fieldnorms all survive DML, spill, merge, compaction, VACUUM, crash
recovery, and physical replication.

Ranked multi-field queries are public. `bm25_query(index_name,
bm25_field(position, query_text [, weight]), ...)` takes a mandatory
index name, which must be a BM25 index on the anchored column, and one
or more clauses with **one-based** key positions from 1 to the index's
key count (the durable format is zero-based; the constructor
translates). Each clause is analyzed with its own key's `text_config`.
Weights default to `1.0`, must be finite and nonnegative, and the
weighted per-clause scores sum into one `float8` score per document.
`bm25_field()` is `IMMUTABLE PARALLEL SAFE`, so the cast it applies to a
non-`float8` weight must be too; any other cast is an error that asks
for an explicit `weight::double precision`.

The `ORDER BY` left operand must be the index's **first** key;
anchoring on a later indexed column is an error, not a silent empty
result. Ranked scans emit `(score DESC, CTID ASC)`. Standalone
(non-index-scan) evaluation supports a single clause, scored with that
clause's analyzer, statistics, postings and normalization and then
multiplied by its weight; a multi-clause value evaluated standalone
raises `FEATURE_NOT_SUPPORTED`. To project a ranked multi-clause score,
repeat the identical `<@> bm25_query(...)` ranking expression in `SELECT`
and `ORDER BY`; the planner binds it to the ordered scan's score.
`bm25_get_current_score()` is planner-only, not a callable SQL API. The
earlier
limitation that ranked `<@>` only resolved key ordinal zero is gone;
legacy `to_bm25query(text, index_name)` still resolves ordinal zero, so
an untyped query anchored on a later key is an error. Ranking does not
depend on the plan or the query value's source: constant, prepared,
generic-plan, `LATERAL` and column values under index scans, heap
sorts, projections, `WHERE`, `GROUP BY`/`DISTINCT`, `FOR UPDATE` and
DML subqueries all return the index scan's scores, in its order apart
from ties, for its candidates, or one consistent error. Candidates are
the ranked-posting hits (zero-weight hits included, at score 0); a
Boolean filter inside the scan adds every filter-accepted row at score
0. A heap plan also returns non-candidates at score 0, and its order
among equal scores, zero-score ties included, is unspecified. A typed
ranking scores a NULL first key 0, as the index's empty field; legacy
untyped rankings and non-ranking scores keep NULL for a NULL operand.
The planner checks constants; run-time values carry an anchor
descriptor that the scorer checks like the ordered index scan, even for
a NULL operand of a ranking; an empty table is never checked. A
non-first field cannot be ranked through an expression anchor or a
view/subquery that hides the indexed row (`cannot bind` error), and a
multi-clause `ORDER BY` fails under row locks and DML. Scoring needs
`SELECT` only on the requested fields' columns (zero-weight fields
included); unrequested keys are neither authorized nor evaluated. See
`test/sql/multi_field_ranking.sql`'s ranking contract matrix.

Boolean `key @@ tsquery` index scans are field-scoped: each key is
answered from its own postings and its own analyzer. Cross-field
Boolean `AND` still has no public syntax. The exact field-aware
scorers are reachable only through internal `bm25_test_*` scaffolds,
which are revoked from `PUBLIC` and are not an API; use them only as a
correctness oracle in tests. See
[ARCHITECTURE.md](ARCHITECTURE.md#multi-field-indexes) for the full
contract.

## Benchmarking

The `benchmarks/` directory contains performance testing tools:

### Datasets
- `sql/cranfield/` - Classic IR benchmark (Cranfield collection)
- `datasets/msmarco/` - MS MARCO passage ranking (download required)
- `datasets/wikipedia/` - Wikipedia articles (download required)

### Scripts
- `run_cranfield.sh` - Classic IR benchmark using Cranfield collection
- `run_memory_stress.sh` - Memory usage and capacity testing
- `sql/memory_stress*.sql` - Memory stress test configurations
- `runner/run_benchmark.sh` - Full benchmark runner with metrics extraction

### Comparative Benchmarks
- `engines/tantivy/` - Tantivy comparison for validation

## Continuous Integration

GitHub Actions workflows:
- `ci.yml` - Main CI pipeline testing Postgres 17, 18, and 19
- `sanitizer-build-and-test.yml` - Address sanitizer builds
- `formatting.yml` - Code formatting validation
- `release.yml` - Automated release workflow
- `package-release.yml` - Release packaging
- `upgrade-tests.yml` - Version upgrade testing
- `benchmark.yml` - Performance benchmarks
- `nightly-stress.yml` - Nightly stress tests with memory leak detection
- `claude-code-review.yml` - AI code review integration
- `claude.yml` - Claude Code automation

See [RELEASING.md](RELEASING.md) for release instructions.

## Debug Functions

- `bm25_dump_index(index_name)` - Shows internal index structure with term
  dictionary, posting lists, and document entries
- `bm25_dump_index(index_name, filepath)` - Dumps full index to file
- `bm25_summarize_index(index_name)` - Shows high-level index statistics
- `bm25_spill_index(index_name)` - Forces memtable spill to disk segment,
  returns number of entries spilled
- `bm25_force_merge(index_name)` - Runs one bounded, copy-on-write
  compaction pass, combining the largest adjacent groups that fit
  `pg_textsearch.max_segment_size`. It does **not** guarantee a single
  segment: large indexes may intentionally retain several immutable
  segments, and an existing segment that already exceeds the budget
  remains an uncombinable singleton. Published sources stay immutable
  while replacements are built; displaced pages enter deferred reclaim
  (see #380) rather than becoming immediately reusable. Waits for index
  maintenance when another session holds it.
- `bm25_level_counts(idx regclass)` - Segments held at each of the eight
  LSM levels
- `bm25_needs_compaction(idx regclass)` - Whether `bm25_compact_step()`
  would run a pass. Runs the same selection without publishing, so a
  level that is full of over-budget segments reports false; safe as a
  loop condition. Never waits: reports true when another session holds
  index maintenance.
- `bm25_compact(idx regclass)` - Run compaction passes to completion,
  releasing same-index maintenance admission between passes so a long
  cascade does not starve a queued VACUUM. Requires index ownership. A
  published pass is a physical change and is **not** undone by ROLLBACK.
  Waits for index maintenance when another session holds it; the
  maintenance lock is private to this extension, so waiting cannot deadlock
  with a concurrent `REINDEX INDEX CONCURRENTLY`.
- `bm25_compact_step(idx regclass)` - Run at most one pass and report
  whether one ran, letting a caller spread a cascade over several
  transactions. Requires index ownership. Waits on the same terms as
  `bm25_compact()`, so a `false` return always means "no reducible debt",
  never "maintenance was busy".
- `bm25_pending_free_pages(index_name)` - Count displaced segment pages
  currently parked in the deferred-free tombstone chain (issue #380),
  awaiting standby-safe FSM reclaim
- `bm25_debug_pageviz(index_name, file_path)` - Generate page layout visualization
- `bm25_debug_scoring_passes([reset])` - Session-local count of BM25
  scoring passes. A scan seeded for its own filter costs exactly one
  pass; each executor backoff re-drive adds another. Scan depth is
  invisible in query results, so this is how the per-scan seeding of
  issue #435 is asserted. Pass `true` to return the count and reset it

## Parallel Index Build

Parallel index build uses multiple workers to speed up CREATE INDEX on large
tables.

### Requirements

- Table must have >= 100,000 estimated rows (configurable via
  `TP_MIN_PARALLEL_TUPLES`)
- `max_parallel_maintenance_workers` must be > 0
- Workers are automatically allocated based on table statistics

### How It Works

1. Leader launches parallel workers and assigns heap block ranges
2. Workers scan their assigned blocks, tokenize documents, and build
   local in-memory indexes
3. Workers write intermediate segment data to temporary BufFiles
4. Leader performs an N-way merge of all worker BufFiles, writing the
   final merged segment directly to index pages
5. Result is a single merged segment

### Configuration

| GUC | Description | Default |
|-----|-------------|---------|
| `max_parallel_maintenance_workers` | Max workers for parallel operations | 2 |

### Limitations

- Postgres may launch fewer workers than requested for smaller tables

## Important Notes

### Concurrency Safety

- All shared memory structures protected by appropriate locks
- String interning is thread-safe via hash table locks
- Transaction isolation maintained through proper cleanup

### Testing Requirements

- Always run `make installcheck` before committing changes
- Concurrency tests verify thread safety under load
- Shell tests verify crash recovery and multi-backend behavior

### Code Style

- Uses clang-format for consistent C formatting
- Postgres coding conventions followed
- Memory allocation patterns follow Postgres standards
- Wrap all lines at 79 characters
- The L0 memtable is an on-disk chain of pages in the index relation
  (one chain per index). Mutated under standard buffer locks and
  WAL-logged via `GenericXLog`. Read
  [ARCHITECTURE.md](ARCHITECTURE.md#storage-and-wal) before changing
  the write/read/spill flow.

### Pre-Commit Checklist

**ALWAYS complete these steps before committing changes:**
1. `make` - Compile the extension
2. `make installcheck` - Run SQL regression tests
3. **Check test/regression.diffs** - Examine diffs to ensure your changes
   didn't introduce failures
4. If you modified error messages, update corresponding test/expected/*.out
5. `make format-check` - Verify code formatting
6. Re-run `make installcheck` after fixing any SQL test expectation files

### Git Workflow

- **After PRs are merged**: Always check if main has been updated, even if you
  didn't do the merge yourself. Run `git fetch && git rebase origin/main` on
  active branches to avoid merge conflicts.
- **Before pushing**: Verify your branch is up-to-date with main to prevent
  conflicts from divergent histories.

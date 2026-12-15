# Upgrading pg_textsearch

An upgrade has two parts: restarting PostgreSQL with the new library, then
updating the extension in each database. Some upgrades also need an index
rebuild. The common procedure is below; the version notes record additional
requirements.

## Check your versions

```sql
SELECT
    current_setting('pg_textsearch.library_version', true) AS loaded_version,
    (SELECT extversion FROM pg_extension
     WHERE extname = 'pg_textsearch') AS installed_version;
```

`loaded_version` is the binary running in the server. `installed_version`
is the extension's SQL version in this database. They can differ. If the
loaded version is NULL, ask your database operator to check the installation
and preload configuration before proceeding.

## Check the requirements for your upgrade

Read the [version notes](#version-notes) for the changes you are crossing
**before replacing the old library**. For example, when upgrading from
v1.2.0 to v1.5.1, read all the notes from v1.3.0 through v1.5.1. You do not
need to install each intermediate binary.

Existing indexes created by older versions may or may not need to be
rebuilt after upgrading the extension. If an index was created under an
older version and has never been rebuilt, check the
[compatibility matrix](#compatibility-matrix) and all the
[intervening version notes](#version-notes) too. Upgrading the extension can
update the index’s header without rebuilding its contents.

## Upgrade

1. **Install the target release and restart PostgreSQL.** Install both the
   library and its SQL upgrade files. On a managed service, your provider
   handles this step. After restarting PostgreSQL, check that
   `loaded_version` matches your desired target version using the SQL above.

   With replicas, check the version notes before allowing the new server
   to write to or maintain indexes that older servers still use.

2. **Update each database where the extension is installed:**

   ```sql
   ALTER EXTENSION pg_textsearch UPDATE TO 'TARGET_VERSION';
   ```

   Replace `TARGET_VERSION` with the release you installed. PostgreSQL runs
   the available intermediate SQL upgrade scripts for you; you do not need
   to issue ALTER for each intervening release.

3. **Rebuild any indexes required by the version notes:**

   ```sql
   REINDEX INDEX public.docs_bm25;
   ```

   Substitute your index name. NOTE: standard `REINDEX` blocks writes to the
   table while it runs. `ALTER EXTENSION` alone does not rebuild indexes.

4. **Check the result.** Both versions should now match your target. Run
   familiar searches, confirm EXPLAIN uses the BM25 index, and check for
   missing expected documents or upgrade warnings.

## Compatibility matrix

"Metapage" means the index's header format. This table shows which header
versions each listed reader accepts. A Yes does not establish complete
query results; the version notes explain the rebuild cases.

| Metapage | Written at build by | v1.3.0 | v1.3.1 / v1.4.0 | v1.5.x / v1.6.x | v1.7.0-dev |
|----------|---------------------|--------|-----------------|-----------------|------------|
| <=5 | v0.5.0 or earlier | No | No | No | No |
| 6 | v0.5.1–v1.2.0 | Yes | Yes | Yes | Yes |
| 7 | v1.3.0 | Yes | Yes | Yes | Yes |
| 8 | v1.3.1–v1.4.0 | No | Yes | Yes | Yes |
| 9 | v1.5.0–v1.6.x | No | No | Yes | Yes |
| 10 | v1.7.0-dev | No | No | No | Yes |

The build column refers to the binary used for the last full build or
rebuild. The header may have advanced since then. Extend this table as
releases add formats or change reader support.

## Version notes

### Earlier releases

Indexes built with v0.5.0 or earlier use header versions that the readers
listed above cannot read. These indexes must be rebuilt. Once the target
extension version is installed and working, use `REINDEX`, or create
replacement indexes and drop the old ones.

### v1.3.0: unspilled documents from older indexes

Documents left in the pre-v1.3 memtable (not yet written into segments) can
be missing after changing binaries. If keeping these indexes, stop writes
and spill pending data with the old version before switching binaries.
Then check that expected documents are still found. If completeness is
uncertain, REINDEX rebuilds from the table.

The legacy docid pointer can also remain as stale bookkeeping after a
successful spill. Its presence, or a later release's migration warning,
is not proof that rows are missing.

### v1.3.1: header version 8

New indexes use header version 8. Existing version-6 and version-7 headers
upgrade when the new binary changes them. This format change alone does
not require REINDEX.

A v1.3.0 server cannot read version-8 headers. All servers that use an index
must be running a compatible binary before v1.3.1 changes its header. This
can happen before `ALTER EXTENSION`. Switching back to v1.3.0 does not undo
the format change.

### v1.5.0: Boolean completeness and a new header format

**Boolean queries:** indexes built before v1.5.0 omitted empty and
stopword-only documents. Rebuild if you need complete results for queries
such as `!missing` or `alpha | !missing`, which can match those documents.
Ordinary positive-term ranked searches do not need a rebuild for this
reason. Neither does a positively anchored query like `alpha & !missing`.
Include empty and stopword-only rows when checking negative Boolean queries.

An automatic upgrade to header version 9 does not backfill those documents.
Upgrading SQL or adding new rows does not backfill them either.

**Replicas and rollback:** v1.5.x and v1.6.x can change an older index to
header version 9 while writing to or maintaining it. Pre-v1.5 servers
cannot read that format. Upgrade all servers that use those indexes before
letting a new server change them. This can happen before `ALTER EXTENSION`;
delaying that command does not avoid the problem. Switching back to the old
binary does not undo the format change.

### v1.5.1

No additional index-format changes from v1.5.0.

In this release, there is no supported non-superuser SQL function to inspect
an index's header state. `bm25_dump_index()` shows the header version, but
requires superuser. If an index's history is unknown, rebuilding it removes
the uncertainty about omitted documents.

### v1.6.0

No additional index-format changes from v1.5.1.

**REINDEX affected indexes:** earlier parallel builds on tables with HOT
update chains could omit rows. A crash during VACUUM could also leave alive
bitmaps and live-document counts inconsistent, causing incorrect top-k
results. Rebuild indexes affected by either bug; installing the new binary
and updating the extension SQL does not repair their contents.

After restarting with the new library, run
`ALTER EXTENSION pg_textsearch UPDATE TO '1.6.0';` in each database to install
the partition-aware scoring functions for `text` and `text[]`.

### v1.6.1

No additional index-format changes from v1.6.0. Upgrading from v1.6.0 does
not require rebuilding indexes.

### v1.7.0 (in development)

After restarting with the new library, run `ALTER EXTENSION pg_textsearch
UPDATE;` in each database. It installs the `bm25field` type, `bm25_field()`,
`bm25_query()`, the per-key `text_config` operator-class option and the scoring
functions that ranked multi-field queries need; without it those queries are
unavailable.

**Storage formats:** new builds use metapage **v10** (per-field descriptors
and statistics) and segment **V6** (field-aware dictionaries, postings and
norms). The new reader accepts metapages v6-v9 and segments V3-V5 as legacy
one-field data. Read-time normalization does not rewrite those pages;
subsequent metapage mutations can upgrade the header to v10, and new
segments written by builds, spills or merges use V6.

No blanket index rebuild is required solely for these format additions.
A one-key index retains its earlier scoring convention, including after
`REINDEX`; only indexes with several keys use per-field length statistics.
Earlier completeness/corruption rebuild requirements above still apply:
neither header promotion nor `ALTER EXTENSION` repairs missing rows.
To turn a one-key index into a title/body index, **create a new multi-key
index**; `REINDEX` rebuilds the existing definition, it does not add keys.
After migrating queries, drop the superseded one-key index if applications
pass a prepared `$1::bm25query`: a generic plan cannot see that value's index
name and may choose the old sibling. A sibling or inheritance-child index
(including a TimescaleDB chunk index) serves a query that names another
index only when it is scored with the same analyzers and BM25 parameters:
identical keys, expressions, predicate, per-key `text_config`, `k1` and `b`
as persisted at build time; otherwise the scan fails closed with
`tpquery index mismatch`. Alternatively, use `plan_cache_mode =
force_custom_plan` or pass the index name literally to `bm25_query()` or
`to_bm25query()`.

A generic (`$1`) plan that scans a same-key sibling differing only in `k1`,
`b` or the partial-index predicate (`WHERE`) now fails with
`tpquery index mismatch`; before 1.7.0 it returned the named index's scores.
Name the scanned index, use a custom plan, or drop the sibling.

After `ALTER INDEX ... SET (text_config | k1 | b)` on an inheritance parent
or hypertable index, REINDEX the parent **and every child or chunk index**.
A child index created after the ALTER, or a parent reindexed without its
children, no longer stands in for the parent and fails closed.

**Replicas and rollback:** older binaries cannot read the new v10/V6
formats. Upgrade every server that reads these indexes before allowing
the new binary to write or maintain them, not merely before
`ALTER EXTENSION`. Switching back to an old binary does not reverse page
format changes. Plan rollback with a compatible backup or an index
recreation strategy under the old version.

**Behavior change for ordered BM25 scores on uncovered columns:** an
untyped query such as `to_bm25query('needle', 'docs_idx')` that orders
results, directly in `ORDER BY` or through `GROUP BY` or `DISTINCT`, must now
be anchored on the index's first key column. Ordering by a score on a column
the index does not cover now raises `index "..." is not on column "..."` for
every source of the query value and every plan. This includes a column of
another table and a `varchar` column coerced to `text`. A run-time query value
is checked when the first row is scored, so a query that reaches no row
returns nothing instead of raising the error. Earlier releases
already raised this error for a constant query on a plain `text` column.
They instead scored a coerced column, a prepared-statement parameter
(including generic plans), a `LATERAL` value, or a query stored in a table
column against the named index's statistics. To keep a ranking, order by the
indexed column or name an index on the column being ordered.

Untyped scores that are not used for ordering, such as projections, `WHERE`
thresholds and aggregates, are computed as before.

**Behavior change for `bm25query` text output:** every `bm25query` value,
legacy values included, now prints as a versioned envelope that
schema-qualifies its index. `to_bm25query('hello world', 'docs_idx')`, which
earlier releases printed as `docs_idx:hello world`, now prints as
`pg_textsearch.query.v2:public.docs_idx:hello world`; an indexless value
prints `pg_textsearch.query.v2::hello world` instead of the bare text; a
typed `bm25_query()` value prints as `pg_textsearch.query.v3:...`; and a
value whose index has been dropped names it as `[oid=N]`. The new form
appears in `::text` casts, client results, `EXPLAIN`, text-format `COPY TO`
and `pg_dump` output of stored values and literal `bm25query` constants.
Input stays compatible: the earlier `index_name:query` and bare-text forms
are still accepted, with the first colon separating the index name.

**Restoring stored index-bound queries on the same version:** input resolves
the index name immediately. A default `pg_dump` restore into an empty
database loads table data before indexes, so `COPY` of a stored query can
fail with `index ... does not exist`. For example, if `public.saved` holds
queries naming `public.docs_bm`, use a custom-format dump:

```sh
pg_dump -Fc -f backup.dump source_db
pg_restore -l backup.dump > restore.list
# Move the TABLE DATA line for public.saved immediately after the INDEX
# line for public.docs_bm. Leave the other entries in dependency order.
createdb -T template0 target_db
pg_restore --exit-on-error -L restore.list -d target_db backup.dump
```

For several referenced indexes, load the saved queries after all those
indexes exist. Unbound query values do not need this ordering.

The new text cannot be read by earlier releases, which treat
`pg_textsearch.query.v2` as an index name and fail with
`index "pg_textsearch.query.v2" does not exist`. A dump or text-format
`COPY` taken from this release therefore does not load into an earlier one,
and text-format logical replication of a `bm25query` column to an older
subscriber fails. Binary output of untyped values keeps the v1/v2 layouts
earlier releases receive, while typed values use a v3 layout they reject.
A binary value names its index by OID, which is meaningful only in the
database that produced it, so binary transfer is not a general downgrade
path either.

### v1.7.0: text search configuration OIDs after `pg_upgrade`

Indexes built with v1.7.0 or later retain the schema-qualified name of each
key's text search configuration. After `pg_upgrade`, they resolve that name
instead of trusting a built-in OID that PostgreSQL may have reassigned.
These indexes do not need REINDEX solely because PostgreSQL was upgraded.

Indexes built before v1.7.0 must be REINDEXed after `pg_upgrade` and before
allowing writes, except indexes using the built-in `simple` configuration.
Until rebuilt, queries and inserts fail with a REINDEX hint rather than
silently using a different configuration. VACUUM also fails if it needs to
rebuild a pre-V5 segment in an affected index.

Find older indexes with:

```sql
SELECT bm25_summarize_index('public.docs_bm25');
```

The output includes `text_config: legacy (oid N)` for an index built before
v1.7.0. Rebuilding every BM25 index that existed before the extension upgrade
is also safe.

For custom configurations, use a schema-qualified `text_config`. During
`pg_upgrade`, PostgreSQL restores `CREATE INDEX` with an empty `search_path`,
so an unqualified custom configuration name cannot be resolved. If a custom
configuration or its schema was renamed, update the reloption and REINDEX
before `pg_upgrade`. After the database upgrade, indexes with a saved
configuration name resolve by that name until they are next rebuilt.

Renaming a built-in configuration can make an index fail even on the same
cluster: built-in configurations are resolved by their saved name, not their
OID. Update the index's `text_config` reloption to the new qualified name and
REINDEX it after the rename.

The reader also preserves the saved identity on single-key v9 pages
written by development builds. Promoting an unnamed page to v10 does not
recover its original name. Recreate an index to change an opclass-level
configuration name; changing the index-level default cannot override it.
The v10/V6 replica and rollback restrictions above still apply.

REINDEX to avoid the remaining identity edge cases: recreating a configuration
under the same name rebinds a named index; changing or resetting
`text_config` does not update an existing index; an older index whose
reloption was changed without REINDEX may still match the remapped OID;
PostgreSQL major versions may change stemming behavior; and OID wraparound
could make a stale custom OID appear valid again. A legacy built-in index
whose `text_config` was changed or reset now fails until it is rebuilt.

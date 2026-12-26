window.BENCHMARK_DATA = {
  "lastUpdate": 1798269590831,
  "repoUrl": "https://github.com/timescale/pg_textsearch",
  "entries": {
    "Concurrent INSERT (pg_textsearch)": [
      {
        "commit": {
          "author": {
            "email": "tj@timescale.com",
            "name": "Todd J. Green",
            "username": "tjgreen42"
          },
          "committer": {
            "email": "tj@timescale.com",
            "name": "Todd J. Green",
            "username": "tjgreen42"
          },
          "distinct": true,
          "id": "c3caec35d362856bc5a5494bc3fd523020880916",
          "message": "bench: try ubuntu-latest-8-cores-TJ again",
          "timestamp": "2026-04-09T15:06:48-07:00",
          "tree_id": "62c899d63d61478e397f05e0e373affdaa54fc33",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3caec35d362856bc5a5494bc3fd523020880916"
        },
        "date": 1775773019940,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2546.416843,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.393,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4314.029852,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4196.182927,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.953,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4253.848806,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.881,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "tj@timescale.com",
            "name": "Todd J. Green",
            "username": "tjgreen42"
          },
          "committer": {
            "email": "tj@timescale.com",
            "name": "Todd J. Green",
            "username": "tjgreen42"
          },
          "distinct": true,
          "id": "9ccf215ce11017abcf7934dc2d4fa18b06c4b582",
          "message": "bench: fix remaining-rows guard and spurious failure warning\n\n- Use `(SELECT last_value FROM insert_seq)` instead of `currval()`\n  which fails in a fresh psql session that never called nextval()\n- Hard-code staging table names per engine instead of deriving via\n  string substitution (ParadeDB name was wrong: msmarco_staging_paradedb\n  vs actual msmarco_paradedb_staging)\n- Use ${failed:-0} to avoid spurious warnings when pgbench omits\n  the failed transactions line on success",
          "timestamp": "2026-04-09T17:05:45-07:00",
          "tree_id": "222d2f801152ca258542b2e78b57f650a10cd6dc",
          "url": "https://github.com/timescale/pg_textsearch/commit/9ccf215ce11017abcf7934dc2d4fa18b06c4b582"
        },
        "date": 1775779953142,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2536.604189,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.394,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4181.756825,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.478,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4062.786288,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.985,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4218.044165,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.897,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "tj@timescale.com",
            "name": "Todd J. Green",
            "username": "tjgreen42"
          },
          "committer": {
            "email": "tj@timescale.com",
            "name": "Todd J. Green",
            "username": "tjgreen42"
          },
          "distinct": true,
          "id": "05414a352926fbce22a75420712ea861ba70cc9c",
          "message": "bench: add concurrent INSERT links to benchmarks index page",
          "timestamp": "2026-04-09T18:35:50-07:00",
          "tree_id": "18d06406f983fd8fa21b02b42754207d66109091",
          "url": "https://github.com/timescale/pg_textsearch/commit/05414a352926fbce22a75420712ea861ba70cc9c"
        },
        "date": 1775785586033,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2442.674639,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4050.264832,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.494,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4104.38632,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.975,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4114.942463,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.944,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "b622d909d9a12186814b72baa49037048a9ef6ac",
          "message": "docs: improve README WHERE clause examples (#306)\n\n## Summary\n- Replace score-threshold-only examples with more intuitive patterns\n- Explicit index specification now uses ORDER BY + LIMIT instead of a\nscore comparison\n- Post-filtering section leads with a price filter (common case), then\nshows score thresholds as a secondary option with caveats about\ncorpus-dependent interpretation\n- Faceted search uses a top-k subquery instead of a score cutoff\n\n## Testing\nDocs-only change, no code affected.",
          "timestamp": "2026-04-10T03:24:20Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/b622d909d9a12186814b72baa49037048a9ef6ac"
        },
        "date": 1775807507081,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2467.245467,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.405,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4053.820488,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.493,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 3934.22093,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 1.017,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 3873.993689,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 2.065,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "id": "d94be32c3c919ab7c946df0942385d7999240c72",
          "message": "refactor: add debug warning for stale locks at xact end\n\nWith per-operation locking, locks should be released by each\noperation. The xact callback is now a safety net — log when it\nfires to flag bugs in lock release paths.",
          "timestamp": "2026-04-10T19:57:51Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d94be32c3c919ab7c946df0942385d7999240c72"
        },
        "date": 1775859639458,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2508.930358,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4573.060642,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.437,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7525.07532,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.532,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 36407.355794,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.22,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "b622d909d9a12186814b72baa49037048a9ef6ac",
          "message": "docs: improve README WHERE clause examples (#306)\n\n## Summary\n- Replace score-threshold-only examples with more intuitive patterns\n- Explicit index specification now uses ORDER BY + LIMIT instead of a\nscore comparison\n- Post-filtering section leads with a price filter (common case), then\nshows score thresholds as a secondary option with caveats about\ncorpus-dependent interpretation\n- Faceted search uses a top-k subquery instead of a score cutoff\n\n## Testing\nDocs-only change, no code affected.",
          "timestamp": "2026-04-10T03:24:20Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/b622d909d9a12186814b72baa49037048a9ef6ac"
        },
        "date": 1775893053364,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2596.827043,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.385,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4343.946116,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.46,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4298.491544,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.931,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4225.361596,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.893,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "b622d909d9a12186814b72baa49037048a9ef6ac",
          "message": "docs: improve README WHERE clause examples (#306)\n\n## Summary\n- Replace score-threshold-only examples with more intuitive patterns\n- Explicit index specification now uses ORDER BY + LIMIT instead of a\nscore comparison\n- Post-filtering section leads with a price filter (common case), then\nshows score thresholds as a secondary option with caveats about\ncorpus-dependent interpretation\n- Faceted search uses a top-k subquery instead of a score cutoff\n\n## Testing\nDocs-only change, no code affected.",
          "timestamp": "2026-04-10T03:24:20Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/b622d909d9a12186814b72baa49037048a9ef6ac"
        },
        "date": 1775979938460,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2521.055856,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.397,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4390.697527,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.456,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4227.237509,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.946,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4182.402426,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.913,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "id": "fb627c342c4019f1970b2660bc505892356fed6a",
          "message": "test: update expected outputs for bm25_spill_index block numbers\n\nAdding tp_clear_docid_pages to tp_spill_memtable shifts segment\nroot block numbers by 1 because the docid page is now properly\nfreed before the next segment allocation.",
          "timestamp": "2026-04-11T22:31:54Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/fb627c342c4019f1970b2660bc505892356fed6a"
        },
        "date": 1776045002155,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2608.048448,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.383,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4863.467921,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.411,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7951.52942,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.503,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12332.063385,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.649,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "b622d909d9a12186814b72baa49037048a9ef6ac",
          "message": "docs: improve README WHERE clause examples (#306)\n\n## Summary\n- Replace score-threshold-only examples with more intuitive patterns\n- Explicit index specification now uses ORDER BY + LIMIT instead of a\nscore comparison\n- Post-filtering section leads with a price filter (common case), then\nshows score thresholds as a secondary option with caveats about\ncorpus-dependent interpretation\n- Faceted search uses a top-k subquery instead of a score cutoff\n\n## Testing\nDocs-only change, no code affected.",
          "timestamp": "2026-04-10T03:24:20Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/b622d909d9a12186814b72baa49037048a9ef6ac"
        },
        "date": 1776066533328,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2642.62639,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.378,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4456.46425,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.449,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4521.862528,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.885,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4391.218749,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.822,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "b622d909d9a12186814b72baa49037048a9ef6ac",
          "message": "docs: improve README WHERE clause examples (#306)\n\n## Summary\n- Replace score-threshold-only examples with more intuitive patterns\n- Explicit index specification now uses ORDER BY + LIMIT instead of a\nscore comparison\n- Post-filtering section leads with a price filter (common case), then\nshows score thresholds as a secondary option with caveats about\ncorpus-dependent interpretation\n- Faceted search uses a top-k subquery instead of a score cutoff\n\n## Testing\nDocs-only change, no code affected.",
          "timestamp": "2026-04-10T03:24:20Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/b622d909d9a12186814b72baa49037048a9ef6ac"
        },
        "date": 1776153095424,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2698.399732,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.371,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4421.823671,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.452,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4592.621903,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.871,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4210.942287,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.9,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "id": "dd08790abc9c1cd93e7b943ed2ef9f9e6aeaed7f",
          "message": "fix: address code review feedback\n\n- Expand comment on lockless threshold checks explaining why\n  approximate reads are safe (false positive → unnecessary lock,\n  false negative → deferred to next insert)\n- Document how the global soft limit warning state is reached\n  (all eviction candidates locked or empty)\n- Document spill lock duration and deadlock safety\n- Clarify tp_check_hard_limit is a read-only check, no lock held\n- Document vacuum spill preconditions (AccessExclusiveLock held,\n  DSA pinned, pre-lock read is fast bailout)\n- Fix user-facing messages: \"tapir index\" → \"pg_textsearch index\",\n  \"Tapir shared DSA\" → \"pg_textsearch shared DSA\"\n- Remove all DEBUG traces from state.c (stale-lock safety net,\n  bulk-load spill, build-mode lifecycle)",
          "timestamp": "2026-04-14T00:52:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/dd08790abc9c1cd93e7b943ed2ef9f9e6aeaed7f"
        },
        "date": 1776194201366,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2819.578995,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.355,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5305.738223,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.377,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8652.328391,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.462,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 13058.300603,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.613,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e8f54c3b2c776b8f09ab29d5b5a093873cbfafd8",
          "message": "fix: create shared index state after parallel build (#312)\n\n## Summary\n\n- After a parallel index build, `tp_build()` returned without creating\nshared index state in the registry, forcing subsequent accesses through\nthe crash-recovery path (`tp_rebuild_index_from_disk`)\n- This created a race window where concurrent backends could recreate\nthe shared state independently, leaving the inserting backend's memtable\ninvisible to scans — `tp_memtable_source_create()` would see\n`total_postings == 0` and skip the memtable\n- Fix calls `tp_create_shared_index_state()` after `tp_build_parallel()`\nreturns and populates `total_docs`/`total_len` from the metapage,\nmatching the serial build path's behavior\n\nCloses #310\n\n## Test plan\n\n- [ ] `parallel_build` regression test passes consistently (was flaky\nbefore)\n- [ ] Full regression suite (53 tests) passes\n- [ ] `make format-check` passes",
          "timestamp": "2026-04-15T02:36:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e8f54c3b2c776b8f09ab29d5b5a093873cbfafd8"
        },
        "date": 1776239299563,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2336.047185,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.428,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4437.329617,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.451,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7233.610174,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.553,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11317.853968,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.707,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "8b8d5bdaf4b658b2a10d330659083f9d41940740",
          "message": "feat: VACUUM performance benchmark (partial vs full) (#319)\n\n## Summary\n\n- Add a VACUUM benchmark that measures partial vs full VACUUM\nperformance against a multi-segment BM25 index\n- The standard load produces a single merged segment, so the benchmark\nfirst inserts 4 batches of ~100K rows with controlled memtable spills\n(`bm25_spill_index`) to create distinct segments (1 large original + 4\nsmall L0)\n- Three scenarios, each affecting ~100K rows:\n- **Partial VACUUM**: delete from one batch — only its segment is\naffected, VACUUM skips the rest\n- **Full VACUUM (delete)**: delete uniformly via `hashint4()` — dead\ntuples in all segments\n- **Full VACUUM (update)**: update uniformly — old tuple versions create\ndead entries across all segments\n- Tracks per-scenario: VACUUM wall-clock time, post-vacuum index size,\nquery latency\n- Integrated into CI with metrics extraction, GitHub Actions historical\ntracking, and job summary tables\n- Runs as part of the nightly benchmark schedule\n- Available locally via `./benchmarks/runner/run_benchmark.sh msmarco\n--vacuum`\n\nMotivation: establish a baseline before the partial vacuum optimization\nPR lands.\n\n## Local results (pg18-release, 8.8M MS MARCO passages)\n\n| Scenario | VACUUM Time | Query Latency |\n|----------|------------|---------------|\n| Partial (concentrated delete, 1 segment) | 3.7s | 11.1 ms/query |\n| Full (uniform delete, all segments) | 234s | 10.0 ms/query |\n| Full (uniform update, all segments) | 230s | 7.6 ms/query |\n\nPartial-to-full ratio is ~62x. The full VACUUM is dominated by\nrebuilding the large 8.7M-doc segment even though only ~1% of its docs\nare dead.\n\n## Testing\n\n- Ran full benchmark locally against pg18-release with 8.8M MS MARCO\npassages\n- Validated metric extraction and GitHub Actions formatting pipelines\nend-to-end",
          "timestamp": "2026-04-16T01:21:07Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/8b8d5bdaf4b658b2a10d330659083f9d41940740"
        },
        "date": 1776325970928,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2539.191954,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.394,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4706.201461,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.425,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7664.495623,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.522,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11865.625852,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.674,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "199bfcb9dae8b46417f6551fd683edd6f5a8c4c0",
          "message": "Remove WHERE clauses comparing against BM25 scores in tests (#322)\n\n## Summary\n\n- Remove `WHERE content <@> query < 0` and similar score-comparison\n  WHERE clauses from 22 SQL test files\n- Replace with idiomatic `ORDER BY ... LIMIT` patterns that use the\n  BM25 index scan instead of standalone scoring\n- For COUNT queries, wrap in `ORDER BY` subqueries\n- Add `SET enable_seqscan = off` where needed for small-table tests\n- Add query style guidelines to CLAUDE.md\n\nBM25 scores are for ranking, not filtering. The numeric thresholds\n(`< 0`, `< -0.001`, `> -5`) were opaque, and the WHERE clause\ntriggered standalone scoring (seq scan) instead of the index scan\nthat ORDER BY provides.\n\nTwo intentional exceptions left in place:\n- `validation.sql`: deliberately uses standalone scoring as a\n  reference to validate index scan correctness\n- `aerodocs.sql`: CROSS JOIN evaluating all doc-query pairs where\n  an index scan isn't applicable\n\n## Testing\n\nAll 57 SQL regression tests pass + shell tests pass on PG17.",
          "timestamp": "2026-04-16T16:57:30Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/199bfcb9dae8b46417f6551fd683edd6f5a8c4c0"
        },
        "date": 1776412217842,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2614.754585,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.382,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4955.728288,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.404,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7939.154897,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.504,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12371.644989,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.647,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "54ab691bfad94b016bdeb5dbd22ed7680e12e393",
          "message": "refactor: deduplicate read_term_at_index into dictionary.c (#324)\n\n## Summary\n\n- Extract shared term-reading logic from `segment.c` and `merge.c`\n  into `dictionary.c` as `tp_segment_read_term_at_index()`\n- Both files had nearly identical static functions for reading a term\n  string from the segment string pool\n\n## Testing\n\n- Compiles cleanly on PG17 and PG18\n- All regression tests pass (no behavioral change)",
          "timestamp": "2026-04-17T20:33:31Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/54ab691bfad94b016bdeb5dbd22ed7680e12e393"
        },
        "date": 1776498226919,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2089.327105,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.479,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3786.665425,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.528,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6899.744865,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.58,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11095.497615,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.721,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "54ab691bfad94b016bdeb5dbd22ed7680e12e393",
          "message": "refactor: deduplicate read_term_at_index into dictionary.c (#324)\n\n## Summary\n\n- Extract shared term-reading logic from `segment.c` and `merge.c`\n  into `dictionary.c` as `tp_segment_read_term_at_index()`\n- Both files had nearly identical static functions for reading a term\n  string from the segment string pool\n\n## Testing\n\n- Compiles cleanly on PG17 and PG18\n- All regression tests pass (no behavioral change)",
          "timestamp": "2026-04-17T20:33:31Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/54ab691bfad94b016bdeb5dbd22ed7680e12e393"
        },
        "date": 1776584711493,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2473.614355,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.404,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4650.515171,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.43,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7460.523519,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.536,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11807.892937,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.678,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "54ab691bfad94b016bdeb5dbd22ed7680e12e393",
          "message": "refactor: deduplicate read_term_at_index into dictionary.c (#324)\n\n## Summary\n\n- Extract shared term-reading logic from `segment.c` and `merge.c`\n  into `dictionary.c` as `tp_segment_read_term_at_index()`\n- Both files had nearly identical static functions for reading a term\n  string from the segment string pool\n\n## Testing\n\n- Compiles cleanly on PG17 and PG18\n- All regression tests pass (no behavioral change)",
          "timestamp": "2026-04-17T20:33:31Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/54ab691bfad94b016bdeb5dbd22ed7680e12e393"
        },
        "date": 1776671532340,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2462.905209,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.406,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4605.586546,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.434,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7462.09997,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.536,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11598.933909,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.69,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "da18d486a5c5a09f75d4c441821d2488e7a7d4b2",
          "message": "chore: bump version to 1.1.0-dev (#332)\n\n## Summary\nPost-1.0.0 release bump — we forgot to do this after the 1.0.0 release.\n\n- Rename `pg_textsearch--1.0.0-dev.sql` → `pg_textsearch--1.1.0-dev.sql`\n- Rename upgrade script `pg_textsearch--1.0.0--1.0.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0-dev.sql`\n- Update version strings in `pg_textsearch.control`, `src/mod.c`,\n`CLAUDE.md`, `Makefile`, test scripts, and expected outputs\n- Drop the `timescaledb-docker-ha` step from `RELEASING.md`; that part\nof the release procedure now lives in internal docs\n\n## Testing\n- `make test` passes\n- `make format-check` clean",
          "timestamp": "2026-04-21T02:51:41Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/da18d486a5c5a09f75d4c441821d2488e7a7d4b2"
        },
        "date": 1776757856813,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2639.339292,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.379,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4979.531753,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.402,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8192.918241,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.488,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12676.968005,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.631,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "da18d486a5c5a09f75d4c441821d2488e7a7d4b2",
          "message": "chore: bump version to 1.1.0-dev (#332)\n\n## Summary\nPost-1.0.0 release bump — we forgot to do this after the 1.0.0 release.\n\n- Rename `pg_textsearch--1.0.0-dev.sql` → `pg_textsearch--1.1.0-dev.sql`\n- Rename upgrade script `pg_textsearch--1.0.0--1.0.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0-dev.sql`\n- Update version strings in `pg_textsearch.control`, `src/mod.c`,\n`CLAUDE.md`, `Makefile`, test scripts, and expected outputs\n- Drop the `timescaledb-docker-ha` step from `RELEASING.md`; that part\nof the release procedure now lives in internal docs\n\n## Testing\n- `make test` passes\n- `make format-check` clean",
          "timestamp": "2026-04-21T02:51:41Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/da18d486a5c5a09f75d4c441821d2488e7a7d4b2"
        },
        "date": 1776844175776,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2449.932202,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.408,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4604.615229,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.434,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7426.832482,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.539,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11593.488008,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.69,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1776930835118,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2532.337994,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4762.928841,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7766.272004,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.515,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11929.354363,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.671,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1777017196667,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2582.063045,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.387,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4858.373835,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.412,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7689.199973,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.52,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9453.787711,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.846,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1777103069108,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2561.691169,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.39,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4821.698316,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7718.420798,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.518,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12181.242422,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.657,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1777189579362,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2463.220201,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.406,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4591.46742,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.436,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7346.700819,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.544,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11214.429088,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.713,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1777276979625,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2452.751683,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.408,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4616.825916,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.433,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7600.403346,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.526,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11642.483274,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.687,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1777363376460,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2347.410759,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.426,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4425.603418,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.452,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7230.644468,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.553,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11158.013907,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.717,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "email": "tj@timescale.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "35a2dc6345805037e8d48071adb7d746a2e193da",
          "message": "Release v1.1.0 (#334)\n\n## Summary\n- Bump version from `1.1.0-dev` to `1.1.0` across control, `mod.c`,\n`Makefile`,\n`README.md`, `CLAUDE.md`, `RELEASING.md`, and hardcoded version strings\nin\n  `test/scripts/*.sh`\n- Rename SQL files (`pg_textsearch--1.1.0-dev.sql` →\n`pg_textsearch--1.1.0.sql`\nand `pg_textsearch--1.0.0--1.1.0-dev.sql` →\n`pg_textsearch--1.0.0--1.1.0.sql`)\n  and update internal version strings / `RAISE INFO` messages\n- Swap in new v1.1.0 banner image; drop the v1.0.0 banner\n- Update README status line to \"v1.1.0 - Production ready\"\n- Regenerate expected test output for the new version string (including\n  alternative `*_1.out` files)\n\n## Notes\n- Segment format was bumped v4 → v5 during the dev cycle (alive bitset,\n#317). Read paths remain backward-compatible with v3/v4 segments;\nupgrade\ntests (#327) cover this. No additional version constants bumped for the\n  release itself.\n\n## Testing\n- `make test` — 58/58 passed against pg17\n- `make format-check` — passed",
          "timestamp": "2026-04-22T22:58:52Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/35a2dc6345805037e8d48071adb7d746a2e193da"
        },
        "date": 1777449542471,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2409.689319,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4701.790843,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.425,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7487.721559,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.534,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11776.469355,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.679,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "142b32d81dedac7fbb17af0506c66707219066c2",
          "message": "chore: bump version to 1.2.0-dev (+ automate version bumps) (#341)\n\n## Summary\n\nPost-1.1.0 dev bump, plus tooling so future bumps are mechanical.\n\nThree commits:\n\n1. **Drop CREATE EXTENSION load banner; add bump-version.sh** — Remove\n   the `RAISE INFO 'pg_textsearch vX.Y.Z'` block that fired on every\n   \\`CREATE EXTENSION\\`. It produced one INFO line that 62 expected\n   outputs had to absorb, so every release regenerated 62 files for\n   the same one-line diff. Survey of nearby extensions (pgvector,\n   pgvectorscale, pg_search, timescaledb) and standard contribs\n   (pg_stat_statements, hstore, pg_trgm, pgcrypto, postgis) confirms\n   none emit a load banner; pg_textsearch was the outlier. The\n   library-version mismatch \\`RAISE EXCEPTION\\` (the actual\n   correctness check) stays. Version remains discoverable via\n   \\`SHOW pg_textsearch.library_version\\`, \\`\\\\dx\\`, and\n   \\`pg_extension.extversion\\`.\n\n   Also adds \\`scripts/bump-version.sh\\`, which automates the text\n   substitutions across SQL files, Makefile DATA, control file,\n   mod.c, README, CLAUDE.md, test scripts, and the msmarco benchmark\n   version check. Auto-detects dev-bump vs release mode from the\n   version pattern; refuses to run on a dirty tree; reports\n   stragglers after substituting; prints next-steps for the human.\n\n2. **docs: simplify RELEASING.md around bump-version.sh** — Collapse\n   the per-file substitution checklist (the script does it now) and\n   replace with a step-driven sequence. Add a section on auditing\n   the upgrade SQL script — the one piece the script can't automate\n   and the most likely place to ship a regression.\n\n3. **chore: bump version to 1.2.0-dev** — Generated by running\n   \\`scripts/bump-version.sh 1.1.0 1.2.0-dev\\` (the dogfood proves\n   the script works). Renames the base SQL file, creates the\n   upgrade-script stub, updates default_version /\n   PG_MODULE_MAGIC_EXT / Makefile / README / CLAUDE.md / test\n   scripts / msmarco benchmark.\n\n## Testing\n\n- \\`make test\\` — 58/58 pass on pg18-release after the bump\n- \\`make format-check\\` — clean\n- The script itself is the integration test (commit 3 is its output)\n\n## Follow-up for the next release\n\nReplace the banner image and add 1.1.0 to the upgrade-tests matrix\nwhen cutting v1.2.0; \\`scripts/bump-version.sh\\` reminds you of both\nin its next-steps output.",
          "timestamp": "2026-04-29T16:57:37Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/142b32d81dedac7fbb17af0506c66707219066c2"
        },
        "date": 1777536129737,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2422.249219,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.413,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4666.777904,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.429,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7352.03635,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.544,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11770.649736,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.68,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "142b32d81dedac7fbb17af0506c66707219066c2",
          "message": "chore: bump version to 1.2.0-dev (+ automate version bumps) (#341)\n\n## Summary\n\nPost-1.1.0 dev bump, plus tooling so future bumps are mechanical.\n\nThree commits:\n\n1. **Drop CREATE EXTENSION load banner; add bump-version.sh** — Remove\n   the `RAISE INFO 'pg_textsearch vX.Y.Z'` block that fired on every\n   \\`CREATE EXTENSION\\`. It produced one INFO line that 62 expected\n   outputs had to absorb, so every release regenerated 62 files for\n   the same one-line diff. Survey of nearby extensions (pgvector,\n   pgvectorscale, pg_search, timescaledb) and standard contribs\n   (pg_stat_statements, hstore, pg_trgm, pgcrypto, postgis) confirms\n   none emit a load banner; pg_textsearch was the outlier. The\n   library-version mismatch \\`RAISE EXCEPTION\\` (the actual\n   correctness check) stays. Version remains discoverable via\n   \\`SHOW pg_textsearch.library_version\\`, \\`\\\\dx\\`, and\n   \\`pg_extension.extversion\\`.\n\n   Also adds \\`scripts/bump-version.sh\\`, which automates the text\n   substitutions across SQL files, Makefile DATA, control file,\n   mod.c, README, CLAUDE.md, test scripts, and the msmarco benchmark\n   version check. Auto-detects dev-bump vs release mode from the\n   version pattern; refuses to run on a dirty tree; reports\n   stragglers after substituting; prints next-steps for the human.\n\n2. **docs: simplify RELEASING.md around bump-version.sh** — Collapse\n   the per-file substitution checklist (the script does it now) and\n   replace with a step-driven sequence. Add a section on auditing\n   the upgrade SQL script — the one piece the script can't automate\n   and the most likely place to ship a regression.\n\n3. **chore: bump version to 1.2.0-dev** — Generated by running\n   \\`scripts/bump-version.sh 1.1.0 1.2.0-dev\\` (the dogfood proves\n   the script works). Renames the base SQL file, creates the\n   upgrade-script stub, updates default_version /\n   PG_MODULE_MAGIC_EXT / Makefile / README / CLAUDE.md / test\n   scripts / msmarco benchmark.\n\n## Testing\n\n- \\`make test\\` — 58/58 pass on pg18-release after the bump\n- \\`make format-check\\` — clean\n- The script itself is the integration test (commit 3 is its output)\n\n## Follow-up for the next release\n\nReplace the banner image and add 1.1.0 to the upgrade-tests matrix\nwhen cutting v1.2.0; \\`scripts/bump-version.sh\\` reminds you of both\nin its next-steps output.",
          "timestamp": "2026-04-29T16:57:37Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/142b32d81dedac7fbb17af0506c66707219066c2"
        },
        "date": 1777622406529,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2924.023345,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.342,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5609.360258,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.357,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8960.882963,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.446,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10354.281873,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.773,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "7f7bd41a8914b480dc30c0e275e6a1ab04facc33",
          "message": "fix(replication): WAL-log segment writes (#342) + 24-test physical replication suite (#343)\n\n## Summary\n\nFixes #342 — pg_textsearch's segment writes weren't reaching streaming\nstandbys, so replica queries errored with `invalid page index at block\nN`. Three code paths needed to emit WAL; this PR adds it. Bundled with a\nphysical-replication test suite that pinned down the bug, surfaced two\nof the three affected paths, and verifies the fix end-to-end.\n\n## The fix\n\nThree previously WAL-silent paths now emit WAL:\n\n| File / function | WAL added |\n|---|---|\n| `src/segment/segment.c` `write_page_index_internal` (covers serial\nCREATE INDEX, parallel-build leader, memtable spill, level merge — all\nflow through `write_page_index`) | `log_newpage_buffer(buf, false)`\ninside `START_CRIT_SECTION()`. `page_std=false` because page-index\nentries live in the pd_lower/pd_upper \"hole\" — `REGBUF_STANDARD` would\nzero them on replay. |\n| `src/access/build_context.c` `tp_write_segment_from_build_ctx` (serial\nCREATE INDEX data pages) | Post-hoc `GenericXLog FULL_IMAGE` pass over\n`writer.pages`, mirroring the existing pass in `tp_write_segment`. |\n| `src/access/build_parallel.c` `tp_build_parallel` (parallel CREATE\nINDEX merged data pages — caught by @upirr's review) | Same `GenericXLog\nFULL_IMAGE` pass over `sink.writer.pages`. |\n\n## Verification\n\n| Script | Path exercised | Before fix → After fix |\n|---|---|---|\n| `test/scripts/replication_issue_342.sh` | 3000-doc memtable spill →\n`write_page_index_internal` | standby `could not read blocks` →\n3000/3000 |\n| `test/scripts/replication_parallel_build.sh` | 150K rows + 4 parallel\nworkers → `tp_build_parallel` | standby `invalid segment header at block\n1` → 150000/150000 |\n\nBoth verified locally by reverting the corresponding fix and re-running.\n\n## Suite\n\n30 tests across 9 scripts (`make test-replication-extended`). After this\nPR: **18 pass, 11 fail, 1 skip**. All 11 failures map to a separate bug\n— long-lived standby backend staleness — tracked in **#345**; the PITR\ntest fails on a third issue (corpus stats not WAL-replayed). Out of\nscope here.",
          "timestamp": "2026-05-02T03:02:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/7f7bd41a8914b480dc30c0e275e6a1ab04facc33"
        },
        "date": 1777708123976,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2768.231201,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.361,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5347.278423,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.374,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8888.732424,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.45,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 13454.276825,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.595,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "7f7bd41a8914b480dc30c0e275e6a1ab04facc33",
          "message": "fix(replication): WAL-log segment writes (#342) + 24-test physical replication suite (#343)\n\n## Summary\n\nFixes #342 — pg_textsearch's segment writes weren't reaching streaming\nstandbys, so replica queries errored with `invalid page index at block\nN`. Three code paths needed to emit WAL; this PR adds it. Bundled with a\nphysical-replication test suite that pinned down the bug, surfaced two\nof the three affected paths, and verifies the fix end-to-end.\n\n## The fix\n\nThree previously WAL-silent paths now emit WAL:\n\n| File / function | WAL added |\n|---|---|\n| `src/segment/segment.c` `write_page_index_internal` (covers serial\nCREATE INDEX, parallel-build leader, memtable spill, level merge — all\nflow through `write_page_index`) | `log_newpage_buffer(buf, false)`\ninside `START_CRIT_SECTION()`. `page_std=false` because page-index\nentries live in the pd_lower/pd_upper \"hole\" — `REGBUF_STANDARD` would\nzero them on replay. |\n| `src/access/build_context.c` `tp_write_segment_from_build_ctx` (serial\nCREATE INDEX data pages) | Post-hoc `GenericXLog FULL_IMAGE` pass over\n`writer.pages`, mirroring the existing pass in `tp_write_segment`. |\n| `src/access/build_parallel.c` `tp_build_parallel` (parallel CREATE\nINDEX merged data pages — caught by @upirr's review) | Same `GenericXLog\nFULL_IMAGE` pass over `sink.writer.pages`. |\n\n## Verification\n\n| Script | Path exercised | Before fix → After fix |\n|---|---|---|\n| `test/scripts/replication_issue_342.sh` | 3000-doc memtable spill →\n`write_page_index_internal` | standby `could not read blocks` →\n3000/3000 |\n| `test/scripts/replication_parallel_build.sh` | 150K rows + 4 parallel\nworkers → `tp_build_parallel` | standby `invalid segment header at block\n1` → 150000/150000 |\n\nBoth verified locally by reverting the corresponding fix and re-running.\n\n## Suite\n\n30 tests across 9 scripts (`make test-replication-extended`). After this\nPR: **18 pass, 11 fail, 1 skip**. All 11 failures map to a separate bug\n— long-lived standby backend staleness — tracked in **#345**; the PITR\ntest fails on a third issue (corpus stats not WAL-replayed). Out of\nscope here.",
          "timestamp": "2026-05-02T03:02:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/7f7bd41a8914b480dc30c0e275e6a1ab04facc33"
        },
        "date": 1777794666534,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2518.499654,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.397,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4686.99311,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.427,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7602.085817,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.526,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11578.529113,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.691,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "5886b94f61767c0c06b31ec9d5de9b4b4d1094b8",
          "message": "feat: compact bm25vector v2 wire format (#346)\n\nFirst PR of a three-PR series fixing #345 (long-lived standby backend\nstaleness). Design doc lands here as\n`docs/plans/2026-05-01-physical-replication.md`; PR 3 deletes it.\n\n## Summary\n\nTighten the `bm25vector` per-entry encoding before the WAL work for #345\nlands. v1 used `int32 frequency + int32 lexeme_len + MAXALIGN padding`\nper entry — ~16 bytes for a 6-char lexeme. v2 packs entries as varint\n(LEB128) frequency + varint lexeme_len + lexeme bytes — ~8 bytes for the\nsame entry, with no padding waste.\n\nPer-entry size, English-stem typical case (lexeme ≈ 6 chars, freq = 1):\n\n| | Bytes |\n|---|---|\n| v1 | ~16 |\n| v2 (this PR) | **~8** |\n\nFor a 100-token doc with 70 unique stems, ~570 bytes of vector payload\nafter this PR (vs ~1150 in v1). The compaction applies everywhere\n`bm25vector` is materialized — not just in the upcoming #345 WAL\nrecords.\n\n## Format detection\n\nEach v2 value carries a 4-byte ASCII `\"BM25\"` magic immediately after\nthe varlena header, plus a 1-byte version field and 3 reserved bytes.\nThe magic is unambiguously not a valid v1 `index_name_len` value, so\nreaders sniff the first 4 bytes after `vl_len_` and dispatch to v1 or v2\nparsers.\n\n## Backward compatibility\n\n- `tpvector_recv` accepts both v1 and v2 binary input; v1 is converted\nto v2 in palloc'd memory before returning.\n- `tpvector_canonicalize()` runs at every operator boundary\n(`tpvector_eq`, `tpvector_send`, `tpvector_out`) on `PG_DETOAST_DATUM`\noutput, so any persisted v1 value is upgraded on first read.\n- Writers always emit v2; `tpvector_send` always emits v2 wire bytes.\n- Internal walkers and storage paths only ever see v2.\n\n`bm25vector` columns persisted in user tables (uncommon — the type is\nnormally transient) continue to work; the value is upgraded on first\nread.\n\n## API change\n\n`TpVectorEntry` is now opaque (variable-length byte stream). Internal\ncallers (`tp_insert` in `build.c`, the memtable scan path in\n`memtable/scan.c`) decode entries via `tpvector_entry_decode()` into a\n`TpVectorEntryView` struct.\n\n## Files\n\n- `src/types/vector.{c,h}` — v2 layout, varint helpers, v1→v2 converter,\ncanonicalize wrapper.\n- `src/access/build.c`, `src/memtable/scan.c` — internal callers updated\nto use the decoded view.\n- `docs/plans/2026-05-01-physical-replication.md` — three-PR design doc\nanchoring this work; deleted in PR 3.\n\n## Testing\n\n- All 58 SQL regression tests pass on PG17 (debug build).\n- All shell tests pass.\n- Format check passes.\n\n## Lifecycle\n\nThis PR is purely preparatory. PR 2 will use the v2 layout to carry\n`INSERT_TERMS` WAL record payloads. PR 3 removes the now-redundant\ndocid-page machinery.",
          "timestamp": "2026-05-03T16:08:56Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/5886b94f61767c0c06b31ec9d5de9b4b4d1094b8"
        },
        "date": 1777882320513,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2859.546067,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.35,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5511.280453,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.363,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8947.928267,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.447,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9992.151818,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.801,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "5886b94f61767c0c06b31ec9d5de9b4b4d1094b8",
          "message": "feat: compact bm25vector v2 wire format (#346)\n\nFirst PR of a three-PR series fixing #345 (long-lived standby backend\nstaleness). Design doc lands here as\n`docs/plans/2026-05-01-physical-replication.md`; PR 3 deletes it.\n\n## Summary\n\nTighten the `bm25vector` per-entry encoding before the WAL work for #345\nlands. v1 used `int32 frequency + int32 lexeme_len + MAXALIGN padding`\nper entry — ~16 bytes for a 6-char lexeme. v2 packs entries as varint\n(LEB128) frequency + varint lexeme_len + lexeme bytes — ~8 bytes for the\nsame entry, with no padding waste.\n\nPer-entry size, English-stem typical case (lexeme ≈ 6 chars, freq = 1):\n\n| | Bytes |\n|---|---|\n| v1 | ~16 |\n| v2 (this PR) | **~8** |\n\nFor a 100-token doc with 70 unique stems, ~570 bytes of vector payload\nafter this PR (vs ~1150 in v1). The compaction applies everywhere\n`bm25vector` is materialized — not just in the upcoming #345 WAL\nrecords.\n\n## Format detection\n\nEach v2 value carries a 4-byte ASCII `\"BM25\"` magic immediately after\nthe varlena header, plus a 1-byte version field and 3 reserved bytes.\nThe magic is unambiguously not a valid v1 `index_name_len` value, so\nreaders sniff the first 4 bytes after `vl_len_` and dispatch to v1 or v2\nparsers.\n\n## Backward compatibility\n\n- `tpvector_recv` accepts both v1 and v2 binary input; v1 is converted\nto v2 in palloc'd memory before returning.\n- `tpvector_canonicalize()` runs at every operator boundary\n(`tpvector_eq`, `tpvector_send`, `tpvector_out`) on `PG_DETOAST_DATUM`\noutput, so any persisted v1 value is upgraded on first read.\n- Writers always emit v2; `tpvector_send` always emits v2 wire bytes.\n- Internal walkers and storage paths only ever see v2.\n\n`bm25vector` columns persisted in user tables (uncommon — the type is\nnormally transient) continue to work; the value is upgraded on first\nread.\n\n## API change\n\n`TpVectorEntry` is now opaque (variable-length byte stream). Internal\ncallers (`tp_insert` in `build.c`, the memtable scan path in\n`memtable/scan.c`) decode entries via `tpvector_entry_decode()` into a\n`TpVectorEntryView` struct.\n\n## Files\n\n- `src/types/vector.{c,h}` — v2 layout, varint helpers, v1→v2 converter,\ncanonicalize wrapper.\n- `src/access/build.c`, `src/memtable/scan.c` — internal callers updated\nto use the decoded view.\n- `docs/plans/2026-05-01-physical-replication.md` — three-PR design doc\nanchoring this work; deleted in PR 3.\n\n## Testing\n\n- All 58 SQL regression tests pass on PG17 (debug build).\n- All shell tests pass.\n- Format check passes.\n\n## Lifecycle\n\nThis PR is purely preparatory. PR 2 will use the v2 layout to carry\n`INSERT_TERMS` WAL record payloads. PR 3 removes the now-redundant\ndocid-page machinery.",
          "timestamp": "2026-05-03T16:08:56Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/5886b94f61767c0c06b31ec9d5de9b4b4d1094b8"
        },
        "date": 1777967604537,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2377.637742,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.421,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4469.980672,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.447,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7670.153802,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.522,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9279.050613,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.862,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "bdd3b317af4007bfca6d1b43ff8446fb55d0e2ae",
          "message": "fix: replicate memtable mutations via custom rmgr (#347)\n\nCloses #345, #349, #350.\n\n## What was broken\n\n`pg_textsearch` keeps the working set of recent docs in a DSA\nshared-memory memtable (one per index, shared across backends). Pre-PR,\nthe memtable on a streaming standby was populated only by the standby's\nown first-access rebuild. After that, primary writes did not propagate:\nthey updated docid pages on disk via GenericXLog but never touched the\nstandby's in-memory memtable. Three bugs followed.\n\n- **#345**: a long-lived standby backend's BM25 query results were\nfrozen at the time of its first index access. Subsequent primary inserts\nwere invisible until the backend reconnected.\n- **#349**: when the primary compacted L0 segments into L1, the standby\nreceived the metapage unlink/link via GenericXLog (buffer locks only),\nbut a backend mid-walk on the L0 chain followed `next_segment` pointers\ninto pages that the FSM had since recycled. Symptoms ranged from wrong\ncounts to `ERROR: invalid page index at block N / magic=0x00000000`.\n- **#350**: `total_docs` and `total_len` (the BM25 corpus stats that\ndrive IDF and BMW) were never WAL-logged. After PITR to a between-spills\nLSN, the recovered cluster's metapage held the last spill's snapshot,\nthe in-memory atomics started at zero, and the standard query path\nreturned zero results until a `REINDEX`.\n\n## Summary\n\nA custom WAL resource manager (rmgr ID 149,\n[registered](https://wiki.postgresql.org/wiki/CustomWALResourceManagers))\nemits three record types so streaming-replication standbys and primary\ncrash recovery keep their in-shared-memory memtable in sync with the\nsegment chain on disk.\n\n| Record | Standby redo |\n|---|---|\n| `INSERT_TERMS` | Apply the v2 bm25vector to the memtable (idempotent\nby CTID). |\n| `SPILL` | Apply the L0 chain-link, optional new-segment splice, and\nmemtable clear, atomically under per-index `LW_EXCLUSIVE`. |\n| `MERGE_LINKAGE` | Apply the metap unlink/link, optional new-segment\nsplice, and corpus-stat shrinkage, atomically under `LW_EXCLUSIVE`. |\n\n`SPILL` is emitted from all five spill recipes (auto-spill,\n`bm25_spill_index`, VACUUM bulkdelete, PRE_COMMIT bulk-load,\nglobal-memory eviction). Each spill entry point also has a\n`RecoveryInProgress()` guard so a standby never autonomously spills.\nEmission is gated on `RelationNeedsWAL(rel)` so UNLOGGED and TEMP\nindexes do not ship records that cannot apply on a standby.\n\nThe full invariants and scenario-by-scenario verification of the\ncold-start bootstrap path are spec'd at\n[`docs/replication/CORRECTNESS.md`](docs/replication/CORRECTNESS.md).\nRead that before changing `tp_rebuild_index_from_disk`.\n\n## Notes on the tricky parts\n\n- **Corpus stats.** The bootstrap writes `total_docs = metap.total +\nmemtable_count` via `pg_atomic_write` under the per-index exclusive\nlock, not `fetch_add`. The two halves are disjoint by construction\n(segments versus the memtable), so the write is unambiguous; `fetch_add`\nwould double-count any cohort that redo applied during the WAL-replay\ndrain and that a subsequent SPILL also folded into `metap.total_docs`.\nThe PITR \"BM25 returns zero\" symptom in #350 was the pre-fix\nunconditional-overwrite case.\n\n- **Concurrent bootstrap.** Two backends arriving at the same empty\nregistry slot resolve to the same shared state via\n`tp_registry_register_if_absent` (atomic register-or-attach), not to a\nunregister/re-register race.\n\n- **Defensive WAL decoding.** Header-length checks before any field\nderef; bounds check on `MERGE_LINKAGE.level` before mutating\n`metap.level_heads/level_counts`; designated initializers on all\nemission headers so compiler padding is zeroed.\n\n- **`bm25_force_merge` locking.** `tp_xlog_merge_linkage` requires the\ncaller to hold the per-index `LW_EXCLUSIVE`; this serializes the\nstandby's redo against in-flight scans (#349). All other call paths take\nthat lock first, but `bm25_force_merge` was a pre-existing exception: it\nheld only `RowExclusiveLock` on the relation and called the merge helper\ndirectly. The SQL function now wraps the force-merge body in\n`tp_acquire_index_lock(LW_EXCLUSIVE)` / `tp_release_index_lock`.\n\n## Testing\n\n| Suite | New coverage |\n|---|---|\n| `replication_spill_paths.sh` | 4 tests: `tp_xlog_spill` from each\nspill recipe, cold-start corpus stats (#350), `MERGE_LINKAGE` round-trip\n(#349) |\n| `wal_audit.sh` | 3 tests: `RelationNeedsWAL` guard, `tp_rmgr_identify`\nnames, `INSERT_TERMS` records present in WAL window |\n| `recovery.sh` | `test_empty_index_rebuild`: empty index + restart\nfires the bootstrap empty-index branch |\n| `unlogged_index.sql` | UNLOGGED merge through `merge.c` GenericXLog\nfallback; delete + VACUUM + force-merge to drive shrinkage on that path\n|\n\nExisting replication suite (`replication.sh`,\n`replication_correctness.sh`, `replication_concurrency.sh`,\n`replication_failover.sh`, `replication_cascading.sh`,\n`replication_compat.sh`, `replication_parallel_build.sh`,\n`replication_issue_342.sh`) all pass.",
          "timestamp": "2026-05-06T02:20:08Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/bdd3b317af4007bfca6d1b43ff8446fb55d0e2ae"
        },
        "date": 1778054658898,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2882.673316,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.347,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5419.257696,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.369,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8923.426252,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.448,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9723.652014,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.823,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "bdd3b317af4007bfca6d1b43ff8446fb55d0e2ae",
          "message": "fix: replicate memtable mutations via custom rmgr (#347)\n\nCloses #345, #349, #350.\n\n## What was broken\n\n`pg_textsearch` keeps the working set of recent docs in a DSA\nshared-memory memtable (one per index, shared across backends). Pre-PR,\nthe memtable on a streaming standby was populated only by the standby's\nown first-access rebuild. After that, primary writes did not propagate:\nthey updated docid pages on disk via GenericXLog but never touched the\nstandby's in-memory memtable. Three bugs followed.\n\n- **#345**: a long-lived standby backend's BM25 query results were\nfrozen at the time of its first index access. Subsequent primary inserts\nwere invisible until the backend reconnected.\n- **#349**: when the primary compacted L0 segments into L1, the standby\nreceived the metapage unlink/link via GenericXLog (buffer locks only),\nbut a backend mid-walk on the L0 chain followed `next_segment` pointers\ninto pages that the FSM had since recycled. Symptoms ranged from wrong\ncounts to `ERROR: invalid page index at block N / magic=0x00000000`.\n- **#350**: `total_docs` and `total_len` (the BM25 corpus stats that\ndrive IDF and BMW) were never WAL-logged. After PITR to a between-spills\nLSN, the recovered cluster's metapage held the last spill's snapshot,\nthe in-memory atomics started at zero, and the standard query path\nreturned zero results until a `REINDEX`.\n\n## Summary\n\nA custom WAL resource manager (rmgr ID 149,\n[registered](https://wiki.postgresql.org/wiki/CustomWALResourceManagers))\nemits three record types so streaming-replication standbys and primary\ncrash recovery keep their in-shared-memory memtable in sync with the\nsegment chain on disk.\n\n| Record | Standby redo |\n|---|---|\n| `INSERT_TERMS` | Apply the v2 bm25vector to the memtable (idempotent\nby CTID). |\n| `SPILL` | Apply the L0 chain-link, optional new-segment splice, and\nmemtable clear, atomically under per-index `LW_EXCLUSIVE`. |\n| `MERGE_LINKAGE` | Apply the metap unlink/link, optional new-segment\nsplice, and corpus-stat shrinkage, atomically under `LW_EXCLUSIVE`. |\n\n`SPILL` is emitted from all five spill recipes (auto-spill,\n`bm25_spill_index`, VACUUM bulkdelete, PRE_COMMIT bulk-load,\nglobal-memory eviction). Each spill entry point also has a\n`RecoveryInProgress()` guard so a standby never autonomously spills.\nEmission is gated on `RelationNeedsWAL(rel)` so UNLOGGED and TEMP\nindexes do not ship records that cannot apply on a standby.\n\nThe full invariants and scenario-by-scenario verification of the\ncold-start bootstrap path are spec'd at\n[`docs/replication/CORRECTNESS.md`](docs/replication/CORRECTNESS.md).\nRead that before changing `tp_rebuild_index_from_disk`.\n\n## Notes on the tricky parts\n\n- **Corpus stats.** The bootstrap writes `total_docs = metap.total +\nmemtable_count` via `pg_atomic_write` under the per-index exclusive\nlock, not `fetch_add`. The two halves are disjoint by construction\n(segments versus the memtable), so the write is unambiguous; `fetch_add`\nwould double-count any cohort that redo applied during the WAL-replay\ndrain and that a subsequent SPILL also folded into `metap.total_docs`.\nThe PITR \"BM25 returns zero\" symptom in #350 was the pre-fix\nunconditional-overwrite case.\n\n- **Concurrent bootstrap.** Two backends arriving at the same empty\nregistry slot resolve to the same shared state via\n`tp_registry_register_if_absent` (atomic register-or-attach), not to a\nunregister/re-register race.\n\n- **Defensive WAL decoding.** Header-length checks before any field\nderef; bounds check on `MERGE_LINKAGE.level` before mutating\n`metap.level_heads/level_counts`; designated initializers on all\nemission headers so compiler padding is zeroed.\n\n- **`bm25_force_merge` locking.** `tp_xlog_merge_linkage` requires the\ncaller to hold the per-index `LW_EXCLUSIVE`; this serializes the\nstandby's redo against in-flight scans (#349). All other call paths take\nthat lock first, but `bm25_force_merge` was a pre-existing exception: it\nheld only `RowExclusiveLock` on the relation and called the merge helper\ndirectly. The SQL function now wraps the force-merge body in\n`tp_acquire_index_lock(LW_EXCLUSIVE)` / `tp_release_index_lock`.\n\n## Testing\n\n| Suite | New coverage |\n|---|---|\n| `replication_spill_paths.sh` | 4 tests: `tp_xlog_spill` from each\nspill recipe, cold-start corpus stats (#350), `MERGE_LINKAGE` round-trip\n(#349) |\n| `wal_audit.sh` | 3 tests: `RelationNeedsWAL` guard, `tp_rmgr_identify`\nnames, `INSERT_TERMS` records present in WAL window |\n| `recovery.sh` | `test_empty_index_rebuild`: empty index + restart\nfires the bootstrap empty-index branch |\n| `unlogged_index.sql` | UNLOGGED merge through `merge.c` GenericXLog\nfallback; delete + VACUUM + force-merge to drive shrinkage on that path\n|\n\nExisting replication suite (`replication.sh`,\n`replication_correctness.sh`, `replication_concurrency.sh`,\n`replication_failover.sh`, `replication_cascading.sh`,\n`replication_compat.sh`, `replication_parallel_build.sh`,\n`replication_issue_342.sh`) all pass.",
          "timestamp": "2026-05-06T02:20:08Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/bdd3b317af4007bfca6d1b43ff8446fb55d0e2ae"
        },
        "date": 1778141387687,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2536.711853,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.394,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4639.402868,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.431,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7711.24332,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.519,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11644.521144,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.687,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "bdd3b317af4007bfca6d1b43ff8446fb55d0e2ae",
          "message": "fix: replicate memtable mutations via custom rmgr (#347)\n\nCloses #345, #349, #350.\n\n## What was broken\n\n`pg_textsearch` keeps the working set of recent docs in a DSA\nshared-memory memtable (one per index, shared across backends). Pre-PR,\nthe memtable on a streaming standby was populated only by the standby's\nown first-access rebuild. After that, primary writes did not propagate:\nthey updated docid pages on disk via GenericXLog but never touched the\nstandby's in-memory memtable. Three bugs followed.\n\n- **#345**: a long-lived standby backend's BM25 query results were\nfrozen at the time of its first index access. Subsequent primary inserts\nwere invisible until the backend reconnected.\n- **#349**: when the primary compacted L0 segments into L1, the standby\nreceived the metapage unlink/link via GenericXLog (buffer locks only),\nbut a backend mid-walk on the L0 chain followed `next_segment` pointers\ninto pages that the FSM had since recycled. Symptoms ranged from wrong\ncounts to `ERROR: invalid page index at block N / magic=0x00000000`.\n- **#350**: `total_docs` and `total_len` (the BM25 corpus stats that\ndrive IDF and BMW) were never WAL-logged. After PITR to a between-spills\nLSN, the recovered cluster's metapage held the last spill's snapshot,\nthe in-memory atomics started at zero, and the standard query path\nreturned zero results until a `REINDEX`.\n\n## Summary\n\nA custom WAL resource manager (rmgr ID 149,\n[registered](https://wiki.postgresql.org/wiki/CustomWALResourceManagers))\nemits three record types so streaming-replication standbys and primary\ncrash recovery keep their in-shared-memory memtable in sync with the\nsegment chain on disk.\n\n| Record | Standby redo |\n|---|---|\n| `INSERT_TERMS` | Apply the v2 bm25vector to the memtable (idempotent\nby CTID). |\n| `SPILL` | Apply the L0 chain-link, optional new-segment splice, and\nmemtable clear, atomically under per-index `LW_EXCLUSIVE`. |\n| `MERGE_LINKAGE` | Apply the metap unlink/link, optional new-segment\nsplice, and corpus-stat shrinkage, atomically under `LW_EXCLUSIVE`. |\n\n`SPILL` is emitted from all five spill recipes (auto-spill,\n`bm25_spill_index`, VACUUM bulkdelete, PRE_COMMIT bulk-load,\nglobal-memory eviction). Each spill entry point also has a\n`RecoveryInProgress()` guard so a standby never autonomously spills.\nEmission is gated on `RelationNeedsWAL(rel)` so UNLOGGED and TEMP\nindexes do not ship records that cannot apply on a standby.\n\nThe full invariants and scenario-by-scenario verification of the\ncold-start bootstrap path are spec'd at\n[`docs/replication/CORRECTNESS.md`](docs/replication/CORRECTNESS.md).\nRead that before changing `tp_rebuild_index_from_disk`.\n\n## Notes on the tricky parts\n\n- **Corpus stats.** The bootstrap writes `total_docs = metap.total +\nmemtable_count` via `pg_atomic_write` under the per-index exclusive\nlock, not `fetch_add`. The two halves are disjoint by construction\n(segments versus the memtable), so the write is unambiguous; `fetch_add`\nwould double-count any cohort that redo applied during the WAL-replay\ndrain and that a subsequent SPILL also folded into `metap.total_docs`.\nThe PITR \"BM25 returns zero\" symptom in #350 was the pre-fix\nunconditional-overwrite case.\n\n- **Concurrent bootstrap.** Two backends arriving at the same empty\nregistry slot resolve to the same shared state via\n`tp_registry_register_if_absent` (atomic register-or-attach), not to a\nunregister/re-register race.\n\n- **Defensive WAL decoding.** Header-length checks before any field\nderef; bounds check on `MERGE_LINKAGE.level` before mutating\n`metap.level_heads/level_counts`; designated initializers on all\nemission headers so compiler padding is zeroed.\n\n- **`bm25_force_merge` locking.** `tp_xlog_merge_linkage` requires the\ncaller to hold the per-index `LW_EXCLUSIVE`; this serializes the\nstandby's redo against in-flight scans (#349). All other call paths take\nthat lock first, but `bm25_force_merge` was a pre-existing exception: it\nheld only `RowExclusiveLock` on the relation and called the merge helper\ndirectly. The SQL function now wraps the force-merge body in\n`tp_acquire_index_lock(LW_EXCLUSIVE)` / `tp_release_index_lock`.\n\n## Testing\n\n| Suite | New coverage |\n|---|---|\n| `replication_spill_paths.sh` | 4 tests: `tp_xlog_spill` from each\nspill recipe, cold-start corpus stats (#350), `MERGE_LINKAGE` round-trip\n(#349) |\n| `wal_audit.sh` | 3 tests: `RelationNeedsWAL` guard, `tp_rmgr_identify`\nnames, `INSERT_TERMS` records present in WAL window |\n| `recovery.sh` | `test_empty_index_rebuild`: empty index + restart\nfires the bootstrap empty-index branch |\n| `unlogged_index.sql` | UNLOGGED merge through `merge.c` GenericXLog\nfallback; delete + VACUUM + force-merge to drive shrinkage on that path\n|\n\nExisting replication suite (`replication.sh`,\n`replication_correctness.sh`, `replication_concurrency.sh`,\n`replication_failover.sh`, `replication_cascading.sh`,\n`replication_compat.sh`, `replication_parallel_build.sh`,\n`replication_issue_342.sh`) all pass.",
          "timestamp": "2026-05-06T02:20:08Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/bdd3b317af4007bfca6d1b43ff8446fb55d0e2ae"
        },
        "date": 1778226448718,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2848.569455,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.351,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5497.31337,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.364,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9156.745806,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.437,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9674.597808,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.827,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "67af30f909398eb5ce88981b8faa92c59eefbc47",
          "message": "Restore standard installcheck behavior (#353)\n\n## Summary\n- remove the custom `installcheck` override so PGXS owns the target\nagain\n- keep SQL regression coverage available through `make installcheck` /\n`make test`\n- keep shell-script coverage available through `make test-shell` and\n`make test-all`\n- update Makefile help, CLAUDE.md, and test README to describe the\ntarget split\n\n## Motivation\nDownstream consumers expect PGXS `installcheck` to run SQL regression\ntests without triggering extension-specific shell scripts. The previous\noverride made `installcheck` run both SQL regression and shell tests,\nwhich forced downstream harnesses to avoid the standard target.\n\nUpstream shell-script coverage remains explicit through local targets\nand existing GitHub Actions steps.\n\n## Validation\n- `git diff --check`\n- `make -n installcheck` shows PGXS pg_regress only\n- `make -n test-all` shows SQL regression plus shell-script targets\n- searched for stale docs claiming `installcheck` runs all tests\n- code review + re-review",
          "timestamp": "2026-05-09T01:17:00Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/67af30f909398eb5ce88981b8faa92c59eefbc47"
        },
        "date": 1778312966497,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2505.576963,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4717.839179,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.424,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7586.840596,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.527,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11991.887467,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.667,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "29d7438717689bbb7796d27e09c1b03e77cfb88a",
          "message": "ci(benchmark): add step timeouts + diagnostic capture so hangs are debuggable (#354)\n\n## Problem\n\nThe nightly **Benchmarks** workflow has been failing intermittently for\nweeks, all hanging on the same step (`Run MS MARCO concurrent insert\nqueries`) on **bucket-7 (7-token) MS MARCO queries**:\n\n| Date | SHA | Result |\n|---|---|---|\n| 2026-04-27 | `35a2dc63` | ❌ cancelled (pre-rmgr) |\n| 2026-05-01 | `142b32d8` | ❌ cancelled (pre-rmgr) |\n| 2026-05-02–03 | `7f7bd41a` | ❌ × 2 |\n| 2026-05-06 | `bdd3b317` | ✅ |\n| 2026-05-07–08 | `bdd3b317` | ❌ × 2 |\n| 2026-05-09 | `67af30f9` | ❌ |\n\nEach run waited the full **6-hour job-level timeout**, was then\ncancelled by GitHub Actions, and because cancellation skips `if:\nalways()` cleanup/upload steps, **no `postgres.log`, `pg_stat_activity`,\nor `pg_locks` was ever uploaded**. We have zero diagnostic data to\nroot-cause the underlying hang.\n\n## What this PR changes\n\nThis PR makes the workflow fail fast on hangs and preserve evidence so\nthe next failure tells us exactly what is stuck.\n\n### 1. Step-level `timeout-minutes` on all long-running insert-benchmark\nsteps\n\nSized at **~2–3× observed durations** from the last successful run (May\n6):\n\n| Step | Observed | Timeout | Headroom |\n|---|---|---|---|\n| Run MS MARCO insert benchmark | 13 min | 45 min | 3.4× |\n| Run MS MARCO concurrent insert | 26 min | 60 min | 2.3× |\n| **Run MS MARCO concurrent insert queries** (the hang-prone step) | 37\ns | 30 min | huge |\n| Run Wikipedia insert / concurrent | <1 min ea. | 30 min | huge |\n| Validate / Cranfield steps | <1 min ea. | 10–15 min | huge |\n\nWhen a step hits its timeout it **FAILS** (rather than the whole job\nbeing cancelled), which lets subsequent `if: always()` steps run.\n\n### 2. New `Capture diagnostics on failure` step (`if: failure()`)\n\nDumps `pg_stat_activity`, `pg_locks`, `tail -n 500\ntmp_bench/postgres.log`, and **gdb stack traces of any still-running\nbackends** to `diagnostics.log`. The gdb stacks are especially important\nhere because pg_textsearch's BMW scan loop currently has no\n`CHECK_FOR_INTERRUPTS`, so `statement_timeout` / `pg_cancel_backend()`\ncannot interrupt a hung scan — gdb is the only way to see where it's\nstuck.\n\n### 3. Reorder `Format insert metrics` before `Upload insert benchmark\nresults`\n\nThe generated `*_action.json` files were previously listed in the upload\n`path:` but produced *after* the upload step ran, so they were never\nactually archived. Pure bug.\n\n### 4. Add `if: always()` to the upload step\n\n**The single most important change for next-time debuggability.**\nWithout it, GitHub Actions skips this step on cancellation/failure and\nwe lose `postgres.log` + `diagnostics.log`.\n\n### 5. Add `SET statement_timeout = 5min` to query SQL files\n\nDefense in depth in\n`benchmarks/datasets/{msmarco,wikipedia}/queries.sql` and\n`benchmarks/sql/cranfield/02-queries.sql`. Note: this **cannot**\ninterrupt a C-loop hang in BMW (no `CHECK_FOR_INTERRUPTS` there) but\ndoes catch plpgsql / planner-side runaways.\n\n## What this PR explicitly does **not** fix\n\nThe underlying bucket-7 BMW hang itself. That bug:\n- **Pre-dates** the rmgr/replication work (pre-rmgr commits `35a2dc63`,\n`7f7bd41a` cancelled in the same step before any WAL/replication PR\nlanded).\n- Is intermittent / data-dependent (same SHA `bdd3b317` succeeded once\nand hung twice on subsequent runs).\n- Cannot be debugged from current run logs because we have no artifact.\n\nI will file a tracking issue documenting the symptom and the missing\n`CHECK_FOR_INTERRUPTS` in `src/access/scan.c` / `src/scoring/bmw.c`\n(which is the reason hangs are uninterruptible — likely worth a separate\nsmall PR independently of root-causing the bucket-7 case).\n\n## Verification\n\n- [x] `actionlint .github/workflows/benchmark.yml` — clean.\n- [x] `python3 -c \"import yaml; yaml.safe_load(...)\"` — parses.\n- [x] All `timeout-minutes` values comfortably fit within the 6h job\ntimeout (sum ≈ 5h 25min worst case).\n- [x] Step ordering verified: extract → format → upload → publish.\n\nCo-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>\n\n---------\n\nCo-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>",
          "timestamp": "2026-05-10T04:43:51Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/29d7438717689bbb7796d27e09c1b03e77cfb88a"
        },
        "date": 1778399765343,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2615.908454,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.382,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4889.912304,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7794.429926,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.513,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8869.816133,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.902,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "be2f453d1c62bfb3a0c87f8886b5a002758ba9dc",
          "message": "fix: chunked tokenization for oversized documents (#348)\n\n## Summary\n- Documents whose unique-token volume exceeds Postgres's `tsvector` 1 MB\nlexeme-dictionary cap (`MAXSTRPOS`) previously failed `CREATE INDEX`,\n`INSERT` (aminsert), `VACUUM` rebuild, `to_tpvector`, and standalone\n`<@>` scoring with `ERROR: string is too long for tsvector (N bytes, max\n1048575 bytes)`.\n- New `tp_tokenize_text` helper splits inputs >256 KB on ASCII\nwhitespace (UTF-8-safe byte fallback when no whitespace is present),\ntokenizes each chunk via `to_tsvector_byid`, and merges per-chunk\n`(term, freq)` arrays via sort + collapse. Single-chunk fast path is\nunchanged.\n- All five tokenization sites (`build.c` ×2, `build_parallel.c`,\n`vacuum.c`, `types/vector.c::to_tpvector`) route through the helper. The\nstandalone scoring path in `bm25_text_bm25query_score` was also\nrefactored to use the helper plus a sorted-array term lookup, since\n`find_term_frequency` previously walked the tsvector directly and would\nhave re-hit the same 1 MB cap on seq-scan rows.\n- Whitespace splitting is correct for whitespace-delimited scripts\n(Latin, Cyrillic, Greek, Arabic). Non-whitespace-delimited scripts (CJK,\nThai) get byte/codepoint splits — acceptable because Postgres's default\ntext-search parser doesn't emit per-word tokens for those scripts.\nDocumented in README.\n\n## Trigger\nThe bug requires *unique-token volume*, not raw byte size:\n`repeat('hello world ', 100000)` is 1.2 MB but only 2 lexemes and\nindexes fine. The repro and tests use ~250 K distinct tokens (~1.9 MB\nraw text).\n\n## Testing\n- New \\`test/sql/large_documents.sql\\` covers \\`CREATE INDEX\\`,\n\\`INSERT\\`, index-scan query, seq-scan / standalone-scoring query, and\n\\`VACUUM\\` on a 2 MB+ many-unique-token document.\n- Full \\`make installcheck\\` (60 tests) passes locally on PG 17.",
          "timestamp": "2026-05-11T02:44:56Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/be2f453d1c62bfb3a0c87f8886b5a002758ba9dc"
        },
        "date": 1778487974386,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2375.221218,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.421,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4581.750969,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.437,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7744.386187,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.517,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11947.611912,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.67,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e50c7997d3a6e9403d535c023740b6c8821949e6",
          "message": "fix: sort posting list when spilling memtable (root-cause MS MARCO bucket-8 hang) (#360)\n\n## Summary\n\nRoot-cause and fix the MS MARCO bucket-8 hang in production benchmarks\n([nightly run\n25648758099](https://github.com/timescale/pg_textsearch/actions/runs/25648758099)),\nplus close the watchdog gap that allowed the underlying corruption to\npersist undetected.\n\n## Root cause: unsorted block_postings in spilled segments\n\n`tp_write_segment` (memtable → segment spill path) iterates a term's\nposting-list entries in array order and writes them as\n`block_postings[]` *without sorting*. This is fine under single-writer\nCOPY/CREATE INDEX, because entries are appended in CTID order, which\nmatches `doc_id` order after `tp_docmap_finalize`. Under **concurrent\ninserts**, multiple backends interleave appends to the same posting list\nin arbitrary thread-scheduling order:\n\n```c\n// src/memtable/posting.c:191\nposting_list->is_sorted = false;  /* New entry may break sort order */\n```\n\nThat `is_sorted` flag is set on every insert but **never set back to\n`true`** anywhere — there's no sort step on the read side. The spilled\nsegment's `block_postings` then violate the sorted-block invariant the\nentire BMW machinery relies on (binary search on `block_last_doc_ids`,\n`seek_term_to_doc` finding \"first doc ≥ target\", `find_wand_pivot`'s\nsmallest-first walk), and merges *propagate* the corruption to higher\nlevels.\n\n### Diagnostic evidence\n\nA temporary debug function (`bm25_check_segment_consistency`, removed in\nthe final commit once root cause was fixed) walked every segment / term\n/ block and compared cached skip-data against actual on-disk\n`block_postings`. Run against the failing benchmark's MS MARCO corpus\nbefore the fix:\n\n```\nChecked 2 segments, 4,080,947 terms, 5,776,365 blocks.\nTotal inconsistencies: 904,174\n```\n\nAll examples were \"not strictly ascending within block\", with delta\nmagnitudes up to ~200,000 doc_ids — genuine out-of-order data, not a\none-byte glitch. (Check #1 — `skip.last_doc_id ≠\npostings[doc_count-1].doc_id` — fired zero times, so the skip *metadata*\nwas always consistent with what got written; what got written was the\nbug.)\n\n## Fix\n\n### 1. Sort posting list by doc_id when spilling memtable to segment\n\n`src/segment/segment.c` — `qsort(block_postings, doc_count, ...,\ncmp_by_doc_id)` after building it in `tp_write_segment`, before\nsplitting into `TP_BLOCK_SIZE` blocks. `doc_id` is monotonic with CTID\nafter `tp_docmap_finalize`, so this is equivalent to sorting by CTID —\nthe invariant the segment format documents and the merge / scoring code\nassumes. `build_context.c` is unaffected (EXPULL streams already-sorted\nentries).\n\n### 2. Harden `seek_term_to_doc` to actually scan multiple blocks\n(defense-in-depth)\n\n`src/scoring/bmw.c` — The old code had two unverified fall-through paths\nthat loaded *one* \"next\" block and returned `true` based purely on\n`!iter.finished`, without verifying that the newly loaded block's first\ndoc actually reached `target_doc_id`. Under correct invariants those\nfall-throughs are unreachable, but with the segment-sort bug they fired\nand `seek_to_pivot`'s `i--; continue;` re-entry spun forever (the\ngdb-observed bucket-8 hang at `bmw.c:1329`).\n\nRestructured so the fast path and binary-search path both just\n*position* the iterator at a candidate starting block, then a single\nblock-advancing scan loop keeps advancing until it finds a posting `>=\ntarget` (returns `true`) or exhausts the iterator. The post-condition\n`cur_doc_id >= target_doc_id` is now guaranteed by control flow.\n\nEven with the segment-sort root cause fixed, this is a worthwhile\ncorrectness improvement — the original `seek_term_to_doc` was latently\nincorrect for *any* skip-data inconsistency.\n\n### 3. `CHECK_FOR_INTERRUPTS` in BMW hot loops\n\n`src/scoring/bmw.c` — Added in two places:\n- Inside the new `for(;;)` block-advancing loop in `seek_term_to_doc`\n(per-iter disk I/O + decompression should be cancelable).\n- Inside `seek_to_pivot`'s `for` loop (the prior PR #355 added CFI only\nto the outer WAND main loop; if `seek_to_pivot` itself spins, we never\nreturn there).\n\n### 4. Validation watchdog actually validates\n\nThe corruption above existed for as long as concurrent inserts have, and\nwe had a validation step (`validate_queries.sql` against\n`ground_truth.tsv`) explicitly designed to catch this class of\ncorrectness regression. **It never fired.** Two latent bugs:\n\n- `validate_queries.sql` had an ambiguous-column reference (`WHERE\nquery_id = p_query_id` where `query_id` shadows a plpgsql variable).\npsql errored out partway through with `ON_ERROR_STOP`.\n- Every `Validate ...` workflow step pipes `psql` through `tee` (no `set\n-o pipefail`), then `grep -q \"VALIDATION FAILED\"` to decide pass/fail.\nWhen the SQL errors before reaching the FAILED marker, psql's non-zero\nexit is swallowed by `tee`, the grep finds nothing, and the step claims\nsuccess.\n\nFixed in `benchmarks/datasets/msmarco/validate_queries.sql` (qualify as\n`ground_truth.query_id`) and in `.github/workflows/benchmark.yml` (6\naffected `Validate ...` steps): each now sets `set -o pipefail` and\nrequires an explicit `VALIDATION PASSED` marker — absence of which fails\nthe step. Future SQL-level errors in validation will fail the run loudly\ninstead of silently passing. (Cranfield has no validation step in the\nworkflow at all; out of scope.)\n\n## Verification\n\n- ✅ Built clean on PG 17 / PG 18 (`-O2 -g`, no new warnings)\n- ✅ All **61** regression tests pass via `pg_regress`\n- ✅ `make format-check` clean\n- ✅ Local stress repro: 8-thread pgbench concurrent inserts of 4000 docs\nover 8 terms → spill → consistency check (during development). Before\nthis fix: thousands of inconsistencies. After: 0.\n- ✅ **First successful end-to-end benchmark run**\n[25689967666](https://github.com/timescale/pg_textsearch/actions/runs/25689967666):\n- `Run MS MARCO insert benchmark` completed in seconds (was 32m+ hang) —\nbucket-8 p99=59ms, n=100, results=1000\n- `Run MS MARCO concurrent insert` (8-thread pgbench, 8.8M passages) ran\nthe full query suite + validation — first time these steps have ever\nreached completion",
          "timestamp": "2026-05-12T00:19:38Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e50c7997d3a6e9403d535c023740b6c8821949e6"
        },
        "date": 1778574799427,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2997.290668,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.334,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5464.987821,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.366,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9119.800359,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.439,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9546.339613,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.838,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "62308b82a5e514320d0802beab2ebe4ea33d751b",
          "message": "ci(benchmark): wikipedia validate by per-rank score, not per-doc set (#372)\n\nPort the per-rank score validation approach from msmarco (#366) to the\nWikipedia validator.\n\n## Motivation\n\nBenchmark run\n[25745376667](https://github.com/timescale/pg_textsearch/actions/runs/25745376667)\non `release-1.2.0` failed Wikipedia validation. Of 80 queries:\n- **19** had `docs_match=f, scores_match=t, max_abs_diff=0.000000` —\npure tie-cluster doc-set differences (BMW vs ground-truth tie-break\nordering). All matched on scores.\n- **1** had a real per-rank score divergence beyond 4 decimal places.\n\nThe old script used doc-set comparison plus 4-decimal rounding and\ntreated *any* divergence as fatal. This produces the same tie-cluster\nfalse-positive class that #366 fixed for MS MARCO.\n\n## Change\n\nWikipedia validator now mirrors `msmarco/validate_queries.sql`\nstructurally:\n- Per-rank score comparison (rank 1..10) within **0.001** absolute\ntolerance — same threshold and shape as msmarco.\n- `LIMIT 10` is held inside the inner subquery so it propagates to the\nBM25 index scan (BMW K=10). See #365 for the trap of letting the planner\npark the LIMIT above a WindowAgg.\n- Doc-set match is still reported as supplementary diagnostic info, but\nno longer part of the pass/fail decision.\n- Allowlist mechanism with tracking-issue references, starting empty for\nWikipedia.\n\n## Behavior\n\nRe-running run 25745376667 with this change would have:\n- ✅ Eliminated all 19 tie-cluster false positives.\n- ✅ Still flagged the 1 real divergence (or passed it if its abs diff is\n≤ 0.001 — the same tolerance applied to msmarco, which is the\nestablished standard).\n\n## Notes\n\n`benchmarks/datasets/msmarco-v2/validate_queries.sql` still uses the\nlegacy doc-set logic and should likely receive the same treatment. Out\nof scope for this PR to keep the diff focused on what failed on run\n25745376667.\n\nFollow-up to #366.",
          "timestamp": "2026-05-13T00:37:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/62308b82a5e514320d0802beab2ebe4ea33d751b"
        },
        "date": 1778661173625,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2551.105954,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.392,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4679.875105,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.427,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7732.182658,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.517,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11535.459956,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.694,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "62308b82a5e514320d0802beab2ebe4ea33d751b",
          "message": "ci(benchmark): wikipedia validate by per-rank score, not per-doc set (#372)\n\nPort the per-rank score validation approach from msmarco (#366) to the\nWikipedia validator.\n\n## Motivation\n\nBenchmark run\n[25745376667](https://github.com/timescale/pg_textsearch/actions/runs/25745376667)\non `release-1.2.0` failed Wikipedia validation. Of 80 queries:\n- **19** had `docs_match=f, scores_match=t, max_abs_diff=0.000000` —\npure tie-cluster doc-set differences (BMW vs ground-truth tie-break\nordering). All matched on scores.\n- **1** had a real per-rank score divergence beyond 4 decimal places.\n\nThe old script used doc-set comparison plus 4-decimal rounding and\ntreated *any* divergence as fatal. This produces the same tie-cluster\nfalse-positive class that #366 fixed for MS MARCO.\n\n## Change\n\nWikipedia validator now mirrors `msmarco/validate_queries.sql`\nstructurally:\n- Per-rank score comparison (rank 1..10) within **0.001** absolute\ntolerance — same threshold and shape as msmarco.\n- `LIMIT 10` is held inside the inner subquery so it propagates to the\nBM25 index scan (BMW K=10). See #365 for the trap of letting the planner\npark the LIMIT above a WindowAgg.\n- Doc-set match is still reported as supplementary diagnostic info, but\nno longer part of the pass/fail decision.\n- Allowlist mechanism with tracking-issue references, starting empty for\nWikipedia.\n\n## Behavior\n\nRe-running run 25745376667 with this change would have:\n- ✅ Eliminated all 19 tie-cluster false positives.\n- ✅ Still flagged the 1 real divergence (or passed it if its abs diff is\n≤ 0.001 — the same tolerance applied to msmarco, which is the\nestablished standard).\n\n## Notes\n\n`benchmarks/datasets/msmarco-v2/validate_queries.sql` still uses the\nlegacy doc-set logic and should likely receive the same treatment. Out\nof scope for this PR to keep the diff focused on what failed on run\n25745376667.\n\nFollow-up to #366.",
          "timestamp": "2026-05-13T00:37:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/62308b82a5e514320d0802beab2ebe4ea33d751b"
        },
        "date": 1778746315106,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2783.92098,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.359,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5392.609233,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.371,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9132.808239,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.438,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9364.448672,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.854,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1778832879347,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2460.758156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.406,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4309.733745,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6670.179977,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.6,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8199.778177,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.976,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1778917938008,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2708.812566,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.369,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4941.450211,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.405,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7354.85458,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.544,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7927.453378,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.009,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779004865815,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2347.72094,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.426,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4284.75368,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.467,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6607.097138,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.605,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7937.580656,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.008,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779093528824,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2362.641809,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4284.750724,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.467,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6506.21797,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.615,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7788.031896,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.027,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779179158549,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2407.685767,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4418.8444,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.453,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6649.173926,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.602,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8269.941905,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.967,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779265506245,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2470.951614,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.405,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4418.028882,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.453,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6790.70886,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.589,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8504.462729,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.941,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779352127654,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2395.048558,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.418,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4485.734049,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.446,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6714.379437,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.596,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8137.489264,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.983,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779438171793,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2712.238148,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.369,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5013.763578,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7576.611282,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.528,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9281.150242,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.862,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779523276722,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2391.596272,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.418,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4292.455241,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.466,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6485.73495,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.617,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8030.785427,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.996,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779610217351,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2443.672618,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4466.012488,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.448,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6778.943751,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.59,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8444.087891,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.947,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779698776378,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2361.797511,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4265.318188,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.469,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6501.265676,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.615,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8190.380155,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.977,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779784010663,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2287.809636,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.437,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4146.120902,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.482,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6464.719936,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.619,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7788.858092,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.027,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b",
          "message": "Replace shared-memory memtable with on-disk paged structure (#374) (#375)\n\nReplaces the shared-memory memtable with an on-disk paged structure,\nremoving the custom WAL resource manager and the docid recovery pages it\nrequired.\n\nCloses #374. (Supersedes the design proposed there, which kept an\nin-memory memtable behind custom-but-page-less WAL records.)\n\n## Motivation\n\nThe original L0 layer was a shared-memory inverted index (DSA-backed\ndshash tables) replayed on standbys via a custom rmgr (ID 149). This\nworked on a regular streaming standby — extension loaded, rmgr\nregistered, redo applies to the in-shmem memtable — but it broke\nPostgreSQL's stateless WAL-redo helper used for single-page\nreconstruction: that environment has no shared memory and cannot load\n`pg_textsearch.so`, so `INSERT_TERMS` redo is undefined and\n`SPILL`/`MERGE_LINKAGE` are brittle.\n\nRather than re-engineer custom WAL records to be page-only, this PR\nremoves the in-memory memtable entirely. The memtable becomes a chain of\npages in the index relation itself, mutated under buffer locks,\nWAL-logged via `GenericXLog`. Walredo and any other stateless replay\nenvironment reconstructs every page without loading the extension.\n\n## What changes\n\n- **Memtable storage.** A chain of pages rooted at the metapage's new\n`(memtable_head_blkno, memtable_tail_blkno)` fields. Each page has a\nmagic header (`TP_MEMTABLE_PAGE_MAGIC`) and a sequence of\nvariable-length doc records (`ctid, doc_length, vector_len,\nvector_bytes`). Oversized `TpVector` payloads are stored as a FRAGMENT\nhead + N CONTINUATION pages, reassembled by the reader.\n- **Write path.** `tp_add_document_terms` builds a `TpVector` and calls\n`tp_memtable_append`, which extends or appends to the tail page under a\nsingle `GenericXLog` record. Per-index `LW_SHARED` is held for the txn;\nthe tail buffer is taken `EXCLUSIVE` only while the record is being\nwritten.\n- **Read path.** `chain_source` walks the chain under the per-index\n`LW_SHARED`. Scoring and query-time `doc_freq` paths take a\n`TpDataSource *` so they consult the chain instead of dshash.\n- **Spill.** `tp_do_spill` extracts the chain via `chain_source`, builds\nan L0 segment via `tp_write_segment`, then one `GenericXLog` over\n`{metapage, new segment header}` publishes the result. Held under\n`LW_EXCLUSIVE`.\n- **Custom rmgr deleted.** `src/replication/rmgr.c` is gone, the call to\n`tp_register_rmgr()` in `_PG_init` is removed, and the `INSERT_TERMS` /\n`SPILL` / `MERGE_LINKAGE` record types no longer exist. Slot 149 is\nintentionally retired.\n- **`pg_textsearch.memory_limit` and `bm25_memory_usage()` removed.**\nThe soft-limit byte-accounting was DSA-specific and not meaningful for\nthe page-backed layer. Replaced by a chain-page-count trigger\n`pg_textsearch.memtable_pages_threshold` (default 64). Postgres'\nshared-buffer pressure is the real cap on memtable size now; an\noversized chain just gets paged out by the buffer manager like any other\nrelation.\n- **`MarkGUCPrefixReserved(\"pg_textsearch\")`** added to `_PG_init` so\nstale `postgresql.conf` entries for the removed GUCs are flagged at\nserver start instead of being silently ignored.\n- **PARALLEL UNSAFE** marker added to `bm25_text_bm25query_score` and\n`bm25_textarray_bm25query_score`: the chain source needs a stable\nper-index lock for the lifetime of the query.\n\n## Spec\n\nSee [`docs/memtable_v2.md`](docs/memtable_v2.md) for the on-disk page\nformat, write/read/spill flow, concurrency contract, and WAL replay\nstory. Replaces the obsolete `docs/replication/CORRECTNESS.md`.\n\n## Performance (this PR vs. main 1.2.x, default GUCs)\n\n### Bulk path\n\n| Path                        | main 1.2.x | this PR  | delta    |\n|-----------------------------|------------|----------|----------|\n| 50k bulk INSERT             | 2.48s      | 2.20s    | **-11%** |\n| 10k INSERT (post-spill)     | 232ms      | 204ms    | **-12%** |\n\n### Read latency vs. memtable chain size\n\nBy design, read latency scales with the size of the in-flight memtable\nchain (see [`docs/memtable_v2.md`](docs/memtable_v2.md)). How full the\nchain is allowed to get is a per-deployment tradeoff governed by\n`pg_textsearch.memtable_pages_threshold` (default 64).\n\n| Memtable size                 | Chain pages | this PR  |\n|-------------------------------|-------------|----------|\n| 0 docs (segments-only)        | 0           | 2–5 ms   |\n| 2k docs (default threshold)   | 64          | 3.2 ms   |\n| 10k docs                      | 255         | 14 ms    |\n| 30k docs                      | 960         | 59 ms    |\n\nGH `Benchmarks` workflow run for full numbers vs. the most recent\nsuccessful `main` scheduled run is in the comments below.\n\n## Upgrade\n\n`TP_METAPAGE_VERSION` is bumped 6 → 7. **v6 metapages fail at open with\na clear `REINDEX INDEX` error**; there is no dual-format support. The\n`pg_textsearch--1.2.0--1.3.0-dev.sql` upgrade script handles the\nSQL-level side (drops the removed `bm25_memory_usage` function, marks\nscoring functions PARALLEL UNSAFE), but operators must `REINDEX` each\n`bm25` index to migrate v6 metapages to v7. The upgrade-tests CI matrix\nexercises this path for v1.2.0 (added in Batch 4 of post-review fixes).\n\n## Out of scope / follow-ups\n\n- #377 — Drop `shared_preload_libraries` requirement (subsumes registry\nteardown / `TpMemtable` deletion)\n- #378 — Release rmgr ID 149 from the PostgreSQL wiki\n- #379 — Reclaim orphaned chain pages after spill\n- #380 — Standby-safe horizon for displaced segment pages during merge\n(predates this PR)\n- #381 — Reduce WAL amplification for FRAGMENT chain-page writes\n- #382 — Tail-page contention on high-concurrency single-term inserts\n- #383 — Re-establish read compatibility for v6 metapages (avoid forced\nREINDEX on upgrade)\n\n\n## Testing\n\n- `make installcheck`: **64/64 green**.\n- `make format-check`: clean (clang-format 21.1.8).\n- `bash test/scripts/wal_audit.sh`: all 3 tests pass — verifies zero\ncustom rmgr records in any LSN window, including across a SIGKILL +\nrestart crash window.\n- `bash test/scripts/shutdown_spill.sh`: pass.\n- `bash test/scripts/docid_chain_recovery.sh`: pass (test now exercises\nthe new memtable chain; file rename deferred to a follow-up).\n- `pg_waldump` on the regression's traffic: zero rmgr ID 149 records.",
          "timestamp": "2026-05-15T01:11:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/023c3841b7d41fd3dbdbaa6f48ef3da46c9a362b"
        },
        "date": 1779870846076,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2694.030462,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.371,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4978.689937,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.402,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7594.815226,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.527,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9164.894231,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.873,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "dfc15f0dcf577b420c098057e92de9e7e2b0c63f",
          "message": "fix(memtable): validate reassembled fragment payloads in release builds (#385)\n\n## What\n\nMake `tpvector_validate_v2_buffer()` unconditional on the\nfragment-reassembly\npath in `src/memtable/chain_source.c`. Inline-record validation stays\ngated by\n`#ifdef USE_ASSERT_CHECKING` (no perf change for the common case).\n\n## Why\n\nAfter `reassemble_fragment()` stitches a multi-page payload together,\n`ingest_terms()` decodes it via `tpvector_entry_decode_advance`, which\nassumes a well-formed v2 buffer. The structural validation was\n`#ifdef USE_ASSERT_CHECKING`-gated — so release builds had no defense\nagainst a malformed reassembled buffer.\n\nA structurally-malformed payload here would:\n1. OOB-read in the varint decoder\n2. Silently poison the per-term accumulators\n3. Get serialised into the next L0 segment at spill, surviving restarts\n\nThe author's perf rationale (page CRC + same-backend write) is sound for\n**inline** records but doesn't transfer to **fragments**:\n- the bytes are reassembled across multiple buffer-locked page reads,\n- a fragment is by definition larger than a single page, so per-record\n  validation cost is amortised over a much larger payload,\n- on a standby, the bytes come from WAL replay rather than our local\n  write.\n\n## How\n\nOne call site change in `chain_source.c` — call\n`tpvector_validate_v2_buffer(full, rec->vector_len)` right after\n`reassemble_fragment()` and before `ingest_terms()`. The validation\nfunction already `ereport`s `ERRCODE_DATA_CORRUPTED` on bad input, so\nthe index becomes detection-first rather than silent-corruption-first.\n\n## Testing\n\n- `make installcheck` — 64/64 pass\n- `make format-check` (clang-format 21.1.8) — clean\n\nA targeted regression test that injects a malformed fragment payload\nand asserts the read path errors out (suggested in the review as\nTEST-5b) is a follow-up; this PR is the minimal correctness fix.\n\n## Context\n\nIdentified by the v2 memtable hardening review of PR #374 (FRAG-1,\nMedium severity).\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>\nCo-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>",
          "timestamp": "2026-05-27T22:38:37Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/dfc15f0dcf577b420c098057e92de9e7e2b0c63f"
        },
        "date": 1779957309413,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2401.653662,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.416,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4388.377345,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.456,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6549.159708,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.611,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8175.022811,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.979,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c9ee76e0fa7de6d4d987fd478011c33664a5fe55",
          "message": "test: add multi-backend reindex regression for issue #390 (#396)\n\nAdds `test/scripts/multi_backend_reindex.sh`, a multi-backend regression\ntest for [#390](https://github.com/timescale/pg_textsearch/issues/390)\n(\"BM25 index returns stale heap TIDs after heap rewrite\").\n\n## Why\n\nThe bug surfaced in v1.2.0 when one backend had already touched the BM25\nindex (priming its private `TpLocalIndexState` cache in\n`src/index/state.c`) and a second backend ran a statement that rewrites\nthe heap and reindexes BM25 — most commonly `ALTER TABLE ... ADD COLUMN\n... GENERATED ALWAYS AS (...) STORED`. v1.2.0 registered no\n`CacheRegisterRelcacheCallback`, so the orphaned in-memory memtable\nstayed alive in DSA, and a later spill from the primed backend wrote a\nsegment of pre-rewrite CTIDs into the new index file. Queries against\nthose stale CTIDs then failed with:\n\n```\nERROR: could not read blocks N..N in file \"base/<db>/<heap_fno>\": read only 0 of 8192 bytes\n```\n\n`main` (1.3.0-dev) is unaffected because the on-disk memtable design\nfrom #374/#375/#392 makes the bug unreachable: the heap rewrite swaps\nthe index relfilenode, the on-disk memtable chain is empty in the new\nfile, and any stale local-state pointer is harmless. This PR pins that\nbehaviour so the bug class cannot be reintroduced (e.g. by any future\nchange that revives shared-memory memtable state without proper\ninvalidation).\n\n## What it asserts\n\n1. Backend A's session reaches every phase marker and produces no `could\nnot read blocks` / `invalid (page|segment)` / `XX001` errors during the\nlate INSERT + forced spill.\n2. `bm25_summarize_index` `docs_persisted` equals the live heap row\ncount (catches a stale segment being added to the metapage).\n3. Top-100 BM25 scan for `'lorem'` (in every pre-ALTER row) completes\nwithout error and returns 100 rows.\n4. BM25 scan for `'moonlight'` (a token unique to post-ALTER late\ninserts, joined against the live heap on id) returns exactly 50 rows —\nproves the late-insert path correctly populated the new index file.\n5. The heap was actually compacted by ALTER (sanity check on the test\nsetup itself).\n\n## Setup notes\n\n- `fillfactor=10` + INSERT 30k + DELETE all but 1000 rows so the old\nheap spans ~4286 pages. Any stale CTID retained by the primed backend\npoints well beyond the new heap's EOF, turning a silent-wrong-data bug\ninto a deterministic read error.\n- Pinned `pg_textsearch.bulk_load_threshold = 0` and\n`pg_textsearch.memtable_pages_threshold = 0` so no implicit spill fires\nbefore the explicit `bm25_spill_index()` call.\n- Drives both backends from a single persistent `psql` session that\nspawns Backend B via `\\!`. This keeps Backend A's connection (and its\nprimed local-state cache) alive across the heap rewrite, exactly\nmatching the in-production race.\n- Unique per-PID data dir (`tmp_reindex_test_<port>_<pid>`) and a port\n(`55458`) not used by any other script; `TEST_PORT` is overridable via\nenv.\n\n## Local verification\n\n| Branch | Result |\n|---|---|\n| `regression-test-issue-390` (this PR, on `main`) | ✅ Pass |\n| `v1.2.0` | ❌ Fail with `ERROR: could not read blocks 638..638 in file\n\"base/16384/16447\": read only 0 of 8192 bytes` — exact issue #390\nsymptom |\n\n`make installcheck` is also clean on this branch (68/68).\n\n## Wiring\n\n- **Makefile:** new `test-reindex` target, added to `test-shell`\naggregate and `.PHONY`, plus a help-text line.\n- **.github/workflows/ci.yml:** appended to the shell-tests block next\nto `multi_index.sh` (one entry per supported PG version in the matrix).\n- **.github/workflows/sanitizer-build-and-test.yml:** appended to the\nsanitizer shell-tests block. Sanitizers are particularly valuable here\nbecause the v1.2.0 bug class was stale-pointer / use-after-realloc.\n\nRefs #390",
          "timestamp": "2026-05-29T02:03:55Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c9ee76e0fa7de6d4d987fd478011c33664a5fe55"
        },
        "date": 1780043673999,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2689.795298,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.372,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4935.058191,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.405,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7451.286448,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.537,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8445.014849,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.947,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f50e9831edffd97f4f1977448fe708c4575f7ebb",
          "message": "Release v1.3.0 (#399)\n\nRelease v1.3.0.\n\n## Headlines\n\n- **On-disk memtable** (#374, #375, #385, #389): the L0 memtable now\n  lives in the index relation itself as a chain of WAL-logged pages\n  via `GenericXLog`, replacing the shared-memory structure. Removes\n  the old soft-limit machinery and a long tail of physical-replication\n  edge cases. New metapage version (v7), read-compatible with v6 via\n  lazy upgrade. See [`docs/memtable_v2.md`](docs/memtable_v2.md).\n- **In-memory memtable cache** (#391, #392, #395): query reads can be\n  served from a per-backend cache built over the on-disk chain, with\n  a 3-tier memory cap (per-index / global soft / global hard).\n  Controlled by `pg_textsearch.memtable_cache_enabled` and\n  `pg_textsearch.memory_limit`. See\n  [`docs/memtable_cache.md`](docs/memtable_cache.md).\n- **Multi-backend reindex regression coverage** (#386, #390, #396):\n  fixes a stale-CTIDs class of bug that surfaced under ALTER TABLE\n  heap rewrites concurrent with memtable activity.\n- **CI hardening** (#372, #394).\n\n## Release checklist (from RELEASING.md)\n\n- [x] Audit `sql/pg_textsearch--1.2.0--1.3.0.sql` against the main\n  SQL diff. Covers 11 new CREATE FUNCTIONs (memtable + cache test\n  scaffolds), DROP of `bm25_memory_usage()`, and the two ALTER\n  FUNCTION ... PARALLEL UNSAFE changes (`bm25_text_bm25query_score`,\n  `bm25_textarray_bm25query_score`).\n- [x] Ran `./scripts/bump-version.sh 1.3.0-dev 1.3.0`.\n- [x] Replaced banner image (`images/tapir_and_friends_v1.3.0.png`).\n- [x] `1.2.0` is already present in the upgrade-tests matrix (added\n  during the dev-bump in #373).",
          "timestamp": "2026-05-29T20:35:07Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f50e9831edffd97f4f1977448fe708c4575f7ebb"
        },
        "date": 1780128302667,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2311.871629,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.433,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4180.039544,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.478,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6343.981724,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.631,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7774.494201,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.029,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f50e9831edffd97f4f1977448fe708c4575f7ebb",
          "message": "Release v1.3.0 (#399)\n\nRelease v1.3.0.\n\n## Headlines\n\n- **On-disk memtable** (#374, #375, #385, #389): the L0 memtable now\n  lives in the index relation itself as a chain of WAL-logged pages\n  via `GenericXLog`, replacing the shared-memory structure. Removes\n  the old soft-limit machinery and a long tail of physical-replication\n  edge cases. New metapage version (v7), read-compatible with v6 via\n  lazy upgrade. See [`docs/memtable_v2.md`](docs/memtable_v2.md).\n- **In-memory memtable cache** (#391, #392, #395): query reads can be\n  served from a per-backend cache built over the on-disk chain, with\n  a 3-tier memory cap (per-index / global soft / global hard).\n  Controlled by `pg_textsearch.memtable_cache_enabled` and\n  `pg_textsearch.memory_limit`. See\n  [`docs/memtable_cache.md`](docs/memtable_cache.md).\n- **Multi-backend reindex regression coverage** (#386, #390, #396):\n  fixes a stale-CTIDs class of bug that surfaced under ALTER TABLE\n  heap rewrites concurrent with memtable activity.\n- **CI hardening** (#372, #394).\n\n## Release checklist (from RELEASING.md)\n\n- [x] Audit `sql/pg_textsearch--1.2.0--1.3.0.sql` against the main\n  SQL diff. Covers 11 new CREATE FUNCTIONs (memtable + cache test\n  scaffolds), DROP of `bm25_memory_usage()`, and the two ALTER\n  FUNCTION ... PARALLEL UNSAFE changes (`bm25_text_bm25query_score`,\n  `bm25_textarray_bm25query_score`).\n- [x] Ran `./scripts/bump-version.sh 1.3.0-dev 1.3.0`.\n- [x] Replaced banner image (`images/tapir_and_friends_v1.3.0.png`).\n- [x] `1.2.0` is already present in the upgrade-tests matrix (added\n  during the dev-bump in #373).",
          "timestamp": "2026-05-29T20:35:07Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f50e9831edffd97f4f1977448fe708c4575f7ebb"
        },
        "date": 1780215299120,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2382.63865,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4274.201022,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.468,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6468.523965,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.618,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7857.938886,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.018,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f50e9831edffd97f4f1977448fe708c4575f7ebb",
          "message": "Release v1.3.0 (#399)\n\nRelease v1.3.0.\n\n## Headlines\n\n- **On-disk memtable** (#374, #375, #385, #389): the L0 memtable now\n  lives in the index relation itself as a chain of WAL-logged pages\n  via `GenericXLog`, replacing the shared-memory structure. Removes\n  the old soft-limit machinery and a long tail of physical-replication\n  edge cases. New metapage version (v7), read-compatible with v6 via\n  lazy upgrade. See [`docs/memtable_v2.md`](docs/memtable_v2.md).\n- **In-memory memtable cache** (#391, #392, #395): query reads can be\n  served from a per-backend cache built over the on-disk chain, with\n  a 3-tier memory cap (per-index / global soft / global hard).\n  Controlled by `pg_textsearch.memtable_cache_enabled` and\n  `pg_textsearch.memory_limit`. See\n  [`docs/memtable_cache.md`](docs/memtable_cache.md).\n- **Multi-backend reindex regression coverage** (#386, #390, #396):\n  fixes a stale-CTIDs class of bug that surfaced under ALTER TABLE\n  heap rewrites concurrent with memtable activity.\n- **CI hardening** (#372, #394).\n\n## Release checklist (from RELEASING.md)\n\n- [x] Audit `sql/pg_textsearch--1.2.0--1.3.0.sql` against the main\n  SQL diff. Covers 11 new CREATE FUNCTIONs (memtable + cache test\n  scaffolds), DROP of `bm25_memory_usage()`, and the two ALTER\n  FUNCTION ... PARALLEL UNSAFE changes (`bm25_text_bm25query_score`,\n  `bm25_textarray_bm25query_score`).\n- [x] Ran `./scripts/bump-version.sh 1.3.0-dev 1.3.0`.\n- [x] Replaced banner image (`images/tapir_and_friends_v1.3.0.png`).\n- [x] `1.2.0` is already present in the upgrade-tests matrix (added\n  during the dev-bump in #373).",
          "timestamp": "2026-05-29T20:35:07Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f50e9831edffd97f4f1977448fe708c4575f7ebb"
        },
        "date": 1780304808394,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2365.09116,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4343.923338,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.46,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6513.629538,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.614,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8092.664232,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.989,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "2f882353d7e85e1fdce905514342c2aea00a9de3",
          "message": "Make PG_CONFIG overridable via the environment (#402)\n\n## Summary\n\nChange `PG_CONFIG = pg_config` to `PG_CONFIG ?= pg_config` in the\nMakefile so the target `pg_config` can be selected via an **environment\nvariable**, in addition to the existing command-line override (`make\nPG_CONFIG=...`) and PATH-based selection.\n\n## Motivation\n\nWith a plain `=` assignment, make precedence means an environment\n`PG_CONFIG` is **ignored** (only a command-line override or PATH\nselection takes effect). Using `?=` (conditional assignment) lets the\nenvironment variable work too, which is convenient when building against\na specific PostgreSQL major version without prepending its bin directory\nto PATH:\n\n```sh\nPG_CONFIG=/usr/lib/postgresql/18/bin/pg_config make\n```\n\n## Behavior\n\n- Default unchanged: when `PG_CONFIG` is set neither in the environment\nnor on the command line, it still resolves to `pg_config`.\n- Command-line override (`make PG_CONFIG=...`) continues to win, as\nbefore.\n- Environment variable is now also honored.\n\nVerified all three selection paths resolve as expected and a clean build\nsucceeds.",
          "timestamp": "2026-06-02T01:22:38Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/2f882353d7e85e1fdce905514342c2aea00a9de3"
        },
        "date": 1780390109269,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2384.305395,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.419,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4317.846706,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.463,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6520.125137,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.613,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7946.634537,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.007,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "2f882353d7e85e1fdce905514342c2aea00a9de3",
          "message": "Make PG_CONFIG overridable via the environment (#402)\n\n## Summary\n\nChange `PG_CONFIG = pg_config` to `PG_CONFIG ?= pg_config` in the\nMakefile so the target `pg_config` can be selected via an **environment\nvariable**, in addition to the existing command-line override (`make\nPG_CONFIG=...`) and PATH-based selection.\n\n## Motivation\n\nWith a plain `=` assignment, make precedence means an environment\n`PG_CONFIG` is **ignored** (only a command-line override or PATH\nselection takes effect). Using `?=` (conditional assignment) lets the\nenvironment variable work too, which is convenient when building against\na specific PostgreSQL major version without prepending its bin directory\nto PATH:\n\n```sh\nPG_CONFIG=/usr/lib/postgresql/18/bin/pg_config make\n```\n\n## Behavior\n\n- Default unchanged: when `PG_CONFIG` is set neither in the environment\nnor on the command line, it still resolves to `pg_config`.\n- Command-line override (`make PG_CONFIG=...`) continues to win, as\nbefore.\n- Environment variable is now also honored.\n\nVerified all three selection paths resolve as expected and a clean build\nsucceeds.",
          "timestamp": "2026-06-02T01:22:38Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/2f882353d7e85e1fdce905514342c2aea00a9de3"
        },
        "date": 1780476780661,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2362.600245,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4256.729699,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.47,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6474.196145,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.618,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8026.899597,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.997,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "dcbb8063564374c9fdfec73445086694cb2b2703",
          "message": "Fix invalid segment header in standalone scoring during concurrent spill/merge (#404) (#405)\n\nFixes #404. The standalone `<@>` scoring path (used on a seqscan) opened\nsegment pages without the per-index lock, so a concurrent spill/merge\ncould free and recycle those blocks under the reader — surfacing as\n`invalid segment header ... magic=0x5450544D, expected 0x54505347`. It\nnow takes the lock `LW_SHARED` and re-reads the `level_heads` snapshot\nunder it before the segment reads (the unlocked snapshot can already\nname a recycled block), lazily on IDF cache-miss so cache-hit rows stay\nlock-free. The acquire is ownership-aware to coexist with the memtable\nchain source. The same unlocked segment walk in\n`bm25_summarize_index`/`bm25_dump_index` is fixed too.\n\nAdds `test/scripts/partial_concurrent_read.sh` (run by\n`test-concurrency`), which forces the standalone path under concurrent\nspill/merge; it fails before the fix and passes after.",
          "timestamp": "2026-06-04T04:24:43Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/dcbb8063564374c9fdfec73445086694cb2b2703"
        },
        "date": 1780562460365,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2442.790128,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4468.528472,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.448,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6768.654748,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.591,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8221.880832,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.973,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "dcbb8063564374c9fdfec73445086694cb2b2703",
          "message": "Fix invalid segment header in standalone scoring during concurrent spill/merge (#404) (#405)\n\nFixes #404. The standalone `<@>` scoring path (used on a seqscan) opened\nsegment pages without the per-index lock, so a concurrent spill/merge\ncould free and recycle those blocks under the reader — surfacing as\n`invalid segment header ... magic=0x5450544D, expected 0x54505347`. It\nnow takes the lock `LW_SHARED` and re-reads the `level_heads` snapshot\nunder it before the segment reads (the unlocked snapshot can already\nname a recycled block), lazily on IDF cache-miss so cache-hit rows stay\nlock-free. The acquire is ownership-aware to coexist with the memtable\nchain source. The same unlocked segment walk in\n`bm25_summarize_index`/`bm25_dump_index` is fixed too.\n\nAdds `test/scripts/partial_concurrent_read.sh` (run by\n`test-concurrency`), which forces the standalone path under concurrent\nspill/merge; it fails before the fix and passes after.",
          "timestamp": "2026-06-04T04:24:43Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/dcbb8063564374c9fdfec73445086694cb2b2703"
        },
        "date": 1780648692347,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2426.488779,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.412,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4334.205145,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.461,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6633.194152,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.603,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8290.597309,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.965,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1780733259989,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2390.331126,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.418,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4311.65119,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6437.571951,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.621,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7729.794581,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.035,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1780820636255,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2425.192629,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.412,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4457.462054,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.449,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6612.461362,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.605,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8100.160972,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.988,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1780908476115,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2363.660037,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4231.791081,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.473,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6423.999965,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.623,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7926.743342,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.009,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1780993563746,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2314.491697,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.432,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4217.2789,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.474,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6449.706029,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.62,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7843.738703,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.02,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1781080759075,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2449.20534,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.408,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4470.174069,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.447,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6710.042768,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.596,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8294.45616,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.964,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1781167629972,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2403.04373,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.416,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4348.231521,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.46,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6591.922235,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.607,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8187.494468,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.977,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1781253851194,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2387.598117,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.419,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4273.38931,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.468,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6674.642723,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.599,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8249.782997,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.97,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1781338989535,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2379.285122,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4312.254515,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6622.468099,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.604,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8096.279654,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.988,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1781426286102,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2371.253709,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.422,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4422.826552,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.452,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6586.239703,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.607,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8213.240583,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.974,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "876497f424c4472cbe440212e64ecb982cb22feb",
          "message": "Restrict debug_panic_after_spill_finalize to superusers (#407)\n\n`pg_textsearch.debug_panic_after_spill_finalize` was `PGC_USERSET` but\nforces an `elog(PANIC)` in the spill path, which crashes the whole\ncluster into recovery. Any role able to trigger a spill (e.g. a bulk\nINSERT past the threshold) could use it as a repeatable full-cluster\nDoS, so this makes it `PGC_SUSET` like the other debug GUCs. The\ncrash-safety shell test connects as the bootstrap superuser, so it's\nunaffected; verified manually that a non-superuser `SET` now gets\npermission denied.",
          "timestamp": "2026-06-05T18:15:59Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/876497f424c4472cbe440212e64ecb982cb22feb"
        },
        "date": 1781515844546,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2663.491882,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.375,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4906.328427,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.408,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7311.746187,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.547,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8896.57088,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.899,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "07e2bfd7aae8474c89d4c218afaea3f748dd5544",
          "message": "Fix VACUUM-vs-merge race: read segment metapage under the per-index lock (#411) (#412)\n\n## Summary\n\nFixes #411 — a TOCTOU race between `VACUUM`/autovacuum and concurrent\nsegment spill/merge that produced `invalid segment header` errors and,\nin the worst case, an out-of-bounds write in the alive bitset (`TRAP:\nfailed Assert(\"doc_id < bitset->num_docs\")` under cassert, or a SIGSEGV\nin release builds).\n\nThe race affects **both** VACUUM paths in `src/access/vacuum.c`. Both\nread the metapage `level_heads` snapshot and then open segments **by\nblock number**, while a concurrent spill/merge/compaction (`tp_do_spill`\n→ `tp_maybe_compact_level`, or `bm25_force_merge`, all under\n`LW_EXCLUSIVE`) frees and recycles those blocks via the FSM:\n\n- **`tp_bulkdelete`** (`ambulkdelete`, `CONTEXT: while vacuuming index`)\nheld **no** per-index lock across Phase 2\n(`tp_vacuum_identify_affected`) → Phase 3 (`tp_vacuum_mark_dead`). A\nsegment shrunk by a merge between the phases makes a\npreviously-collected `doc_id` exceed the reloaded bitset's `num_docs`,\ndriving the out-of-bounds write in `tp_alive_bitset_mark_dead`.\n- **`tp_vacuumcleanup`** (`amvacuumcleanup`, `CONTEXT: while cleaning up\nindex`) *did* take the per-index lock `LW_SHARED`, but **acquired it\nafter reading the metapage**, so the snapshot walked by\n`tp_count_live_docs` was already stale. Under autovacuum this is the\ndominant manifestation of `invalid segment header`.\n\n## Changes\n\n- **`tp_bulkdelete`**: acquire the per-index lock `LW_SHARED` after\nPhase 1's spill (which itself takes `LW_EXCLUSIVE`, so this avoids a\nshared→exclusive upgrade) and hold it across identify + mark/replace;\nrelease on every exit path.\n- **`tp_vacuumcleanup`**: acquire `LW_SHARED` **before** reading the\nmetapage so the `level_heads` snapshot is taken under the lock.\n- **`tp_alive_bitset_mark_dead`**: skip `doc_id >= num_docs` instead of\nwriting out of bounds — defense in depth for non-assert builds (the\nassert is preserved as a canary).\n\nInserts and scans already hold this lock `LW_SHARED`, so they are\nunaffected; only the exclusive segment-recyclers wait. This matches the\nexisting convention already used by `tp_vacuumcleanup`'s reclaim walk\nand the #404 read-path fix.\n\n## Test\n\nAdds `test/scripts/vacuum_concurrent_merge.sh` (wired into `make\ntest-concurrency`): concurrent writers (spilling many small segments) +\n`bm25_force_merge` loop + monotonic deleter + `VACUUM` loop on one\nshared `bm25` index, with aggressive autovacuum. It checks the server\nand client logs for `invalid segment header` and crash signatures. A\nserial `installcheck` cannot catch this concurrency bug, so a dedicated\nstress script is needed.\n\n## Verification (stock PostgreSQL 17.9, `--enable-cassert`)\n\nA/B with a concurrent harness (6 writers + force-merge loop + monotonic\ndeleter + 2 readers, aggressive autovacuum):\n\n| build | duration | `invalid segment header` (VACUUM ctx) | crash |\n|---|---|---|---|\n| unmodified `main` | 4 min | **18** | — |\n| `tp_bulkdelete` fix only | 10 min | 24 (all cleanup ctx) | — |\n| **both paths fixed (this PR)** | 10 min | **0** | none |\n\n- `vacuum_concurrent_merge.sh`: **fails within ~30 s on `main`**,\n**passes** with this change.\n- `make installcheck`: all 70 tests pass.\n- `make format-check`: clean on the changed files.",
          "timestamp": "2026-06-16T01:51:32Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/07e2bfd7aae8474c89d4c218afaea3f748dd5544"
        },
        "date": 1781601009033,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2370.216994,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.422,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4315.13154,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.463,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6474.899956,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.618,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7995.180909,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.001,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f69d22d7aebd026c416e09338c26d2018f78095b",
          "message": "Standby-safe deferred reclaim of displaced segment pages (#380) (#406)\n\nCloses #380.\n\n## The problem\n\nA segment merge used to free the displaced source pages straight to the\nFSM, which is fine on the primary but can let a hot standby's in-flight\nquery read a page that's already been reused — we have no custom rmgr to\nresolve recovery conflicts, so there's nothing to stop it.\n\n## The fix\n\nA merge now parks the displaced pages in a WAL-logged tombstone chain\noff the metapage (new v8 metapage field `pending_free_head`, each batch\nstamped with the merge's `FullTransactionId`). Parked pages only go back\nto the FSM once a later VACUUM or merge sees the stamp precede\n`GetOldestNonRemovableTransactionId`. This leans on\n`hot_standby_feedback=on` to hold the primary's horizon back while a\nstandby is still reading.\n\nTwo things worth a reviewer's attention:\n\n- The displaced pages flip from the level chain to the tombstone chain\nin the *same* `GenericXLog` record as the level swap, so a crash can\nnever leave them owned by neither list (lost) or both (double-free).\n- The drain unlinks the tombstone in WAL *before* calling\n`RecordFreeIndexPage`, so a crash mid-drain only leaks, never\ndouble-frees.\n\nTruncation's high-water mark now also folds in the tombstone chain so\nforce-merge can't shrink a parked page away. Everything stays\n`GenericXLog`-only — `wal_audit` confirms no rmgr.\n\n## On-disk format & upgrade\n\nThe metapage bumps to **v8** (adds `pending_free_head`). Existing\nindexes are read-compatible and upgrade lazily, with no REINDEX: a v6\n(≤1.2.x) or v7 (1.3.x) page is normalized on read and rewritten to v8 in\nplace on the first write (atomically, with `pd_lower` bumped so\n`GenericXLog` replays the new field). v5 and earlier still require\nREINDEX as before.\n\n## Observability\n\nNew superuser-only function `bm25_pending_free_pages(index_name)`\nreturns the number of displaced blocks currently parked (REVOKE'd from\nPUBLIC, `STABLE`, walks the tombstone chain under the per-index\n`LW_SHARED` lock).\n\n## Testing & CI\n\n- **`segment_reclaim`** SQL regression test (runs every PR):\npark-after-merge, drain-after-VACUUM, queries still correct.\n- **`standby_reclaim.sh`** crash-recovery test: parks pages, crashes\n(`-m immediate`), asserts stock recovery reconstructs the tombstone\nchain + `pending_free_head`, then VACUUM drains to zero.\n- **`replication_segment_reclaim.sh`** standby acceptance test: a live\nstandby snapshot with `hot_standby_feedback=on` holds the horizon so a\nmerge+VACUUM keeps pages parked; the standby reads cleanly across merge\nreplay; pages drain once the snapshot is released.\n- Both shell tests are wired into the gating CI jobs (`test:` on PG17/18\nand the PG17.2/PG18.1 `sanitizer:` jobs, where a use-after-recycle would\ntrip ASan) plus the non-gating coverage job. The `upgrade-tests` matrix\nnow includes 1.3.0 so the **v7→v8** lazy upgrade is exercised\nend-to-end.",
          "timestamp": "2026-06-17T00:52:21Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f69d22d7aebd026c416e09338c26d2018f78095b"
        },
        "date": 1781686675903,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2352.990776,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.425,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4339.176815,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.461,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6597.966702,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.606,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8097.075977,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.988,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f69d22d7aebd026c416e09338c26d2018f78095b",
          "message": "Standby-safe deferred reclaim of displaced segment pages (#380) (#406)\n\nCloses #380.\n\n## The problem\n\nA segment merge used to free the displaced source pages straight to the\nFSM, which is fine on the primary but can let a hot standby's in-flight\nquery read a page that's already been reused — we have no custom rmgr to\nresolve recovery conflicts, so there's nothing to stop it.\n\n## The fix\n\nA merge now parks the displaced pages in a WAL-logged tombstone chain\noff the metapage (new v8 metapage field `pending_free_head`, each batch\nstamped with the merge's `FullTransactionId`). Parked pages only go back\nto the FSM once a later VACUUM or merge sees the stamp precede\n`GetOldestNonRemovableTransactionId`. This leans on\n`hot_standby_feedback=on` to hold the primary's horizon back while a\nstandby is still reading.\n\nTwo things worth a reviewer's attention:\n\n- The displaced pages flip from the level chain to the tombstone chain\nin the *same* `GenericXLog` record as the level swap, so a crash can\nnever leave them owned by neither list (lost) or both (double-free).\n- The drain unlinks the tombstone in WAL *before* calling\n`RecordFreeIndexPage`, so a crash mid-drain only leaks, never\ndouble-frees.\n\nTruncation's high-water mark now also folds in the tombstone chain so\nforce-merge can't shrink a parked page away. Everything stays\n`GenericXLog`-only — `wal_audit` confirms no rmgr.\n\n## On-disk format & upgrade\n\nThe metapage bumps to **v8** (adds `pending_free_head`). Existing\nindexes are read-compatible and upgrade lazily, with no REINDEX: a v6\n(≤1.2.x) or v7 (1.3.x) page is normalized on read and rewritten to v8 in\nplace on the first write (atomically, with `pd_lower` bumped so\n`GenericXLog` replays the new field). v5 and earlier still require\nREINDEX as before.\n\n## Observability\n\nNew superuser-only function `bm25_pending_free_pages(index_name)`\nreturns the number of displaced blocks currently parked (REVOKE'd from\nPUBLIC, `STABLE`, walks the tombstone chain under the per-index\n`LW_SHARED` lock).\n\n## Testing & CI\n\n- **`segment_reclaim`** SQL regression test (runs every PR):\npark-after-merge, drain-after-VACUUM, queries still correct.\n- **`standby_reclaim.sh`** crash-recovery test: parks pages, crashes\n(`-m immediate`), asserts stock recovery reconstructs the tombstone\nchain + `pending_free_head`, then VACUUM drains to zero.\n- **`replication_segment_reclaim.sh`** standby acceptance test: a live\nstandby snapshot with `hot_standby_feedback=on` holds the horizon so a\nmerge+VACUUM keeps pages parked; the standby reads cleanly across merge\nreplay; pages drain once the snapshot is released.\n- Both shell tests are wired into the gating CI jobs (`test:` on PG17/18\nand the PG17.2/PG18.1 `sanitizer:` jobs, where a use-after-recycle would\ntrip ASan) plus the non-gating coverage job. The `upgrade-tests` matrix\nnow includes 1.3.0 so the **v7→v8** lazy upgrade is exercised\nend-to-end.",
          "timestamp": "2026-06-17T00:52:21Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f69d22d7aebd026c416e09338c26d2018f78095b"
        },
        "date": 1781772403304,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2806.91009,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.356,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5111.920174,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.391,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7673.081995,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.521,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9112.232343,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.878,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f69d22d7aebd026c416e09338c26d2018f78095b",
          "message": "Standby-safe deferred reclaim of displaced segment pages (#380) (#406)\n\nCloses #380.\n\n## The problem\n\nA segment merge used to free the displaced source pages straight to the\nFSM, which is fine on the primary but can let a hot standby's in-flight\nquery read a page that's already been reused — we have no custom rmgr to\nresolve recovery conflicts, so there's nothing to stop it.\n\n## The fix\n\nA merge now parks the displaced pages in a WAL-logged tombstone chain\noff the metapage (new v8 metapage field `pending_free_head`, each batch\nstamped with the merge's `FullTransactionId`). Parked pages only go back\nto the FSM once a later VACUUM or merge sees the stamp precede\n`GetOldestNonRemovableTransactionId`. This leans on\n`hot_standby_feedback=on` to hold the primary's horizon back while a\nstandby is still reading.\n\nTwo things worth a reviewer's attention:\n\n- The displaced pages flip from the level chain to the tombstone chain\nin the *same* `GenericXLog` record as the level swap, so a crash can\nnever leave them owned by neither list (lost) or both (double-free).\n- The drain unlinks the tombstone in WAL *before* calling\n`RecordFreeIndexPage`, so a crash mid-drain only leaks, never\ndouble-frees.\n\nTruncation's high-water mark now also folds in the tombstone chain so\nforce-merge can't shrink a parked page away. Everything stays\n`GenericXLog`-only — `wal_audit` confirms no rmgr.\n\n## On-disk format & upgrade\n\nThe metapage bumps to **v8** (adds `pending_free_head`). Existing\nindexes are read-compatible and upgrade lazily, with no REINDEX: a v6\n(≤1.2.x) or v7 (1.3.x) page is normalized on read and rewritten to v8 in\nplace on the first write (atomically, with `pd_lower` bumped so\n`GenericXLog` replays the new field). v5 and earlier still require\nREINDEX as before.\n\n## Observability\n\nNew superuser-only function `bm25_pending_free_pages(index_name)`\nreturns the number of displaced blocks currently parked (REVOKE'd from\nPUBLIC, `STABLE`, walks the tombstone chain under the per-index\n`LW_SHARED` lock).\n\n## Testing & CI\n\n- **`segment_reclaim`** SQL regression test (runs every PR):\npark-after-merge, drain-after-VACUUM, queries still correct.\n- **`standby_reclaim.sh`** crash-recovery test: parks pages, crashes\n(`-m immediate`), asserts stock recovery reconstructs the tombstone\nchain + `pending_free_head`, then VACUUM drains to zero.\n- **`replication_segment_reclaim.sh`** standby acceptance test: a live\nstandby snapshot with `hot_standby_feedback=on` holds the horizon so a\nmerge+VACUUM keeps pages parked; the standby reads cleanly across merge\nreplay; pages drain once the snapshot is released.\n- Both shell tests are wired into the gating CI jobs (`test:` on PG17/18\nand the PG17.2/PG18.1 `sanitizer:` jobs, where a use-after-recycle would\ntrip ASan) plus the non-gating coverage job. The `upgrade-tests` matrix\nnow includes 1.3.0 so the **v7→v8** lazy upgrade is exercised\nend-to-end.",
          "timestamp": "2026-06-17T00:52:21Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f69d22d7aebd026c416e09338c26d2018f78095b"
        },
        "date": 1781859677943,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2740.664594,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.365,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4975.940164,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.402,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7604.268488,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.526,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9096.330406,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.879,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f69d22d7aebd026c416e09338c26d2018f78095b",
          "message": "Standby-safe deferred reclaim of displaced segment pages (#380) (#406)\n\nCloses #380.\n\n## The problem\n\nA segment merge used to free the displaced source pages straight to the\nFSM, which is fine on the primary but can let a hot standby's in-flight\nquery read a page that's already been reused — we have no custom rmgr to\nresolve recovery conflicts, so there's nothing to stop it.\n\n## The fix\n\nA merge now parks the displaced pages in a WAL-logged tombstone chain\noff the metapage (new v8 metapage field `pending_free_head`, each batch\nstamped with the merge's `FullTransactionId`). Parked pages only go back\nto the FSM once a later VACUUM or merge sees the stamp precede\n`GetOldestNonRemovableTransactionId`. This leans on\n`hot_standby_feedback=on` to hold the primary's horizon back while a\nstandby is still reading.\n\nTwo things worth a reviewer's attention:\n\n- The displaced pages flip from the level chain to the tombstone chain\nin the *same* `GenericXLog` record as the level swap, so a crash can\nnever leave them owned by neither list (lost) or both (double-free).\n- The drain unlinks the tombstone in WAL *before* calling\n`RecordFreeIndexPage`, so a crash mid-drain only leaks, never\ndouble-frees.\n\nTruncation's high-water mark now also folds in the tombstone chain so\nforce-merge can't shrink a parked page away. Everything stays\n`GenericXLog`-only — `wal_audit` confirms no rmgr.\n\n## On-disk format & upgrade\n\nThe metapage bumps to **v8** (adds `pending_free_head`). Existing\nindexes are read-compatible and upgrade lazily, with no REINDEX: a v6\n(≤1.2.x) or v7 (1.3.x) page is normalized on read and rewritten to v8 in\nplace on the first write (atomically, with `pd_lower` bumped so\n`GenericXLog` replays the new field). v5 and earlier still require\nREINDEX as before.\n\n## Observability\n\nNew superuser-only function `bm25_pending_free_pages(index_name)`\nreturns the number of displaced blocks currently parked (REVOKE'd from\nPUBLIC, `STABLE`, walks the tombstone chain under the per-index\n`LW_SHARED` lock).\n\n## Testing & CI\n\n- **`segment_reclaim`** SQL regression test (runs every PR):\npark-after-merge, drain-after-VACUUM, queries still correct.\n- **`standby_reclaim.sh`** crash-recovery test: parks pages, crashes\n(`-m immediate`), asserts stock recovery reconstructs the tombstone\nchain + `pending_free_head`, then VACUUM drains to zero.\n- **`replication_segment_reclaim.sh`** standby acceptance test: a live\nstandby snapshot with `hot_standby_feedback=on` holds the horizon so a\nmerge+VACUUM keeps pages parked; the standby reads cleanly across merge\nreplay; pages drain once the snapshot is released.\n- Both shell tests are wired into the gating CI jobs (`test:` on PG17/18\nand the PG17.2/PG18.1 `sanitizer:` jobs, where a use-after-recycle would\ntrip ASan) plus the non-gating coverage job. The `upgrade-tests` matrix\nnow includes 1.3.0 so the **v7→v8** lazy upgrade is exercised\nend-to-end.",
          "timestamp": "2026-06-17T00:52:21Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f69d22d7aebd026c416e09338c26d2018f78095b"
        },
        "date": 1781943799621,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2353.135627,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.425,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4387.081905,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.456,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6321.498099,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.633,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7901.241597,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.012,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f69d22d7aebd026c416e09338c26d2018f78095b",
          "message": "Standby-safe deferred reclaim of displaced segment pages (#380) (#406)\n\nCloses #380.\n\n## The problem\n\nA segment merge used to free the displaced source pages straight to the\nFSM, which is fine on the primary but can let a hot standby's in-flight\nquery read a page that's already been reused — we have no custom rmgr to\nresolve recovery conflicts, so there's nothing to stop it.\n\n## The fix\n\nA merge now parks the displaced pages in a WAL-logged tombstone chain\noff the metapage (new v8 metapage field `pending_free_head`, each batch\nstamped with the merge's `FullTransactionId`). Parked pages only go back\nto the FSM once a later VACUUM or merge sees the stamp precede\n`GetOldestNonRemovableTransactionId`. This leans on\n`hot_standby_feedback=on` to hold the primary's horizon back while a\nstandby is still reading.\n\nTwo things worth a reviewer's attention:\n\n- The displaced pages flip from the level chain to the tombstone chain\nin the *same* `GenericXLog` record as the level swap, so a crash can\nnever leave them owned by neither list (lost) or both (double-free).\n- The drain unlinks the tombstone in WAL *before* calling\n`RecordFreeIndexPage`, so a crash mid-drain only leaks, never\ndouble-frees.\n\nTruncation's high-water mark now also folds in the tombstone chain so\nforce-merge can't shrink a parked page away. Everything stays\n`GenericXLog`-only — `wal_audit` confirms no rmgr.\n\n## On-disk format & upgrade\n\nThe metapage bumps to **v8** (adds `pending_free_head`). Existing\nindexes are read-compatible and upgrade lazily, with no REINDEX: a v6\n(≤1.2.x) or v7 (1.3.x) page is normalized on read and rewritten to v8 in\nplace on the first write (atomically, with `pd_lower` bumped so\n`GenericXLog` replays the new field). v5 and earlier still require\nREINDEX as before.\n\n## Observability\n\nNew superuser-only function `bm25_pending_free_pages(index_name)`\nreturns the number of displaced blocks currently parked (REVOKE'd from\nPUBLIC, `STABLE`, walks the tombstone chain under the per-index\n`LW_SHARED` lock).\n\n## Testing & CI\n\n- **`segment_reclaim`** SQL regression test (runs every PR):\npark-after-merge, drain-after-VACUUM, queries still correct.\n- **`standby_reclaim.sh`** crash-recovery test: parks pages, crashes\n(`-m immediate`), asserts stock recovery reconstructs the tombstone\nchain + `pending_free_head`, then VACUUM drains to zero.\n- **`replication_segment_reclaim.sh`** standby acceptance test: a live\nstandby snapshot with `hot_standby_feedback=on` holds the horizon so a\nmerge+VACUUM keeps pages parked; the standby reads cleanly across merge\nreplay; pages drain once the snapshot is released.\n- Both shell tests are wired into the gating CI jobs (`test:` on PG17/18\nand the PG17.2/PG18.1 `sanitizer:` jobs, where a use-after-recycle would\ntrip ASan) plus the non-gating coverage job. The `upgrade-tests` matrix\nnow includes 1.3.0 so the **v7→v8** lazy upgrade is exercised\nend-to-end.",
          "timestamp": "2026-06-17T00:52:21Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f69d22d7aebd026c416e09338c26d2018f78095b"
        },
        "date": 1782031451562,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2389.119922,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.419,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4266.321207,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.469,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6483.525797,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.617,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7746.008712,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.033,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f69d22d7aebd026c416e09338c26d2018f78095b",
          "message": "Standby-safe deferred reclaim of displaced segment pages (#380) (#406)\n\nCloses #380.\n\n## The problem\n\nA segment merge used to free the displaced source pages straight to the\nFSM, which is fine on the primary but can let a hot standby's in-flight\nquery read a page that's already been reused — we have no custom rmgr to\nresolve recovery conflicts, so there's nothing to stop it.\n\n## The fix\n\nA merge now parks the displaced pages in a WAL-logged tombstone chain\noff the metapage (new v8 metapage field `pending_free_head`, each batch\nstamped with the merge's `FullTransactionId`). Parked pages only go back\nto the FSM once a later VACUUM or merge sees the stamp precede\n`GetOldestNonRemovableTransactionId`. This leans on\n`hot_standby_feedback=on` to hold the primary's horizon back while a\nstandby is still reading.\n\nTwo things worth a reviewer's attention:\n\n- The displaced pages flip from the level chain to the tombstone chain\nin the *same* `GenericXLog` record as the level swap, so a crash can\nnever leave them owned by neither list (lost) or both (double-free).\n- The drain unlinks the tombstone in WAL *before* calling\n`RecordFreeIndexPage`, so a crash mid-drain only leaks, never\ndouble-frees.\n\nTruncation's high-water mark now also folds in the tombstone chain so\nforce-merge can't shrink a parked page away. Everything stays\n`GenericXLog`-only — `wal_audit` confirms no rmgr.\n\n## On-disk format & upgrade\n\nThe metapage bumps to **v8** (adds `pending_free_head`). Existing\nindexes are read-compatible and upgrade lazily, with no REINDEX: a v6\n(≤1.2.x) or v7 (1.3.x) page is normalized on read and rewritten to v8 in\nplace on the first write (atomically, with `pd_lower` bumped so\n`GenericXLog` replays the new field). v5 and earlier still require\nREINDEX as before.\n\n## Observability\n\nNew superuser-only function `bm25_pending_free_pages(index_name)`\nreturns the number of displaced blocks currently parked (REVOKE'd from\nPUBLIC, `STABLE`, walks the tombstone chain under the per-index\n`LW_SHARED` lock).\n\n## Testing & CI\n\n- **`segment_reclaim`** SQL regression test (runs every PR):\npark-after-merge, drain-after-VACUUM, queries still correct.\n- **`standby_reclaim.sh`** crash-recovery test: parks pages, crashes\n(`-m immediate`), asserts stock recovery reconstructs the tombstone\nchain + `pending_free_head`, then VACUUM drains to zero.\n- **`replication_segment_reclaim.sh`** standby acceptance test: a live\nstandby snapshot with `hot_standby_feedback=on` holds the horizon so a\nmerge+VACUUM keeps pages parked; the standby reads cleanly across merge\nreplay; pages drain once the snapshot is released.\n- Both shell tests are wired into the gating CI jobs (`test:` on PG17/18\nand the PG17.2/PG18.1 `sanitizer:` jobs, where a use-after-recycle would\ntrip ASan) plus the non-gating coverage job. The `upgrade-tests` matrix\nnow includes 1.3.0 so the **v7→v8** lazy upgrade is exercised\nend-to-end.",
          "timestamp": "2026-06-17T00:52:21Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f69d22d7aebd026c416e09338c26d2018f78095b"
        },
        "date": 1782119854529,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2318.538051,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.431,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4163.730162,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.48,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6347.619391,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.63,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7756.849938,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.031,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "578ff529894992fb9e67cae4c69424e65c84868e",
          "message": "Release v1.3.1 (#419)\n\n## Summary\n- prepare pg_textsearch v1.3.1 from current main\n- rename release SQL artifacts and set default/library version to 1.3.1\n- rename the release banner reference and image to v1.3.1\n\n## Release procedure\n- audited v1.3.0 -> current SQL delta; only new catalog object is\nbm25_pending_free_pages(text), covered by\nsql/pg_textsearch--1.3.0--1.3.1.sql\n- left upgrade-tests old_version matrix unchanged because it already\nincludes previous release 1.3.0\n\n## Validation\n- PG_CONFIG=/home/azureuser/pg17/bin/pg_config make\n- PG_CONFIG=/home/azureuser/pg17/bin/pg_config make format-check\n- PATH=/home/azureuser/pg17/bin:$PATH\nPG_CONFIG=/home/azureuser/pg17/bin/pg_config PGHOST=/tmp make test-local",
          "timestamp": "2026-06-23T01:39:54Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/578ff529894992fb9e67cae4c69424e65c84868e"
        },
        "date": 1782203211318,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2373.410206,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.421,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4405.933573,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.454,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6609.742229,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.605,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7854.503679,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.019,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "578ff529894992fb9e67cae4c69424e65c84868e",
          "message": "Release v1.3.1 (#419)\n\n## Summary\n- prepare pg_textsearch v1.3.1 from current main\n- rename release SQL artifacts and set default/library version to 1.3.1\n- rename the release banner reference and image to v1.3.1\n\n## Release procedure\n- audited v1.3.0 -> current SQL delta; only new catalog object is\nbm25_pending_free_pages(text), covered by\nsql/pg_textsearch--1.3.0--1.3.1.sql\n- left upgrade-tests old_version matrix unchanged because it already\nincludes previous release 1.3.0\n\n## Validation\n- PG_CONFIG=/home/azureuser/pg17/bin/pg_config make\n- PG_CONFIG=/home/azureuser/pg17/bin/pg_config make format-check\n- PATH=/home/azureuser/pg17/bin:$PATH\nPG_CONFIG=/home/azureuser/pg17/bin/pg_config PGHOST=/tmp make test-local",
          "timestamp": "2026-06-23T01:39:54Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/578ff529894992fb9e67cae4c69424e65c84868e"
        },
        "date": 1782289565105,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2359.317673,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.424,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4251.969963,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.47,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6494.829041,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.616,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7913.02346,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.011,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782375794728,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2345.376435,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.426,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4190.503207,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.477,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6574.034412,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.608,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8065.524518,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.992,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782462232775,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2363.934315,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4308.415171,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6671.691009,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.6,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8171.404182,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.979,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782547842059,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2431.00128,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.411,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4384.626491,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.456,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6727.353819,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.595,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8392.968403,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.953,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782634907312,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2344.845433,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.426,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4152.592019,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.482,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6568.594413,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.609,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8091.92717,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.989,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782723127555,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2383.396374,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4375.959542,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.457,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6691.639489,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.598,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8249.370656,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.97,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782807897438,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2364.367148,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4298.294018,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.465,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6457.5893,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.619,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7879.320629,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.015,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782895076715,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2469.523592,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.405,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4521.27883,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.442,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6751.630293,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.592,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8277.0377,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.967,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1782980218702,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1783.598444,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.561,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3227.108841,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.62,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5595.357282,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.715,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6992.759674,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.144,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783066450984,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2478.691417,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.403,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4521.099135,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.442,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6826.209171,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.586,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8426.77711,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.949,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783152523343,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2300.171871,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.435,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4228.220365,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.473,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6406.298299,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.624,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7816.585583,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.023,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783239209677,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1520.158315,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.658,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3223.63274,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.62,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4604.918156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.869,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4407.138153,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.815,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783327465112,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2365.242977,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4257.506614,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.47,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6477.18189,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.618,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7896.842325,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.013,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783412417526,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2397.395026,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.417,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4344.088041,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.46,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6615.718861,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.605,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8206.508796,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.975,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783497606698,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2407.604853,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4309.13818,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6490.7646,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.616,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8102.413412,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.987,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783585438470,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2361.964364,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4204.912443,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.476,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6529.278732,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.613,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8111.084344,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.986,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783671555769,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2394.234663,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.418,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4393.171892,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.455,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6806.375581,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.588,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8316.352639,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.962,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783755964757,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2436.09935,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.41,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 2709.033264,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.738,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5673.003042,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.705,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8040.297415,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.995,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783842908440,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2015.719314,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.496,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3276.282945,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.61,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4982.381577,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.803,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 5758.522276,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.389,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1783930528176,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2429.274969,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.412,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4423.980062,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.452,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6607.6381,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.605,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8124.291081,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.985,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784015384844,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1670.73606,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.599,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 2515.591709,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.795,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4489.542377,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.891,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7342.684626,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.09,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784101824099,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2820.458216,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.355,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5001.611899,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.4,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7742.979258,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.517,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9193.220024,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.87,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784188399428,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2661.672841,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.376,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4891.610293,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7480.522196,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.535,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8920.169445,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.897,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784274951286,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1289.329192,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.776,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 2456.993816,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.814,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4254.132091,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.94,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6470.293815,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.236,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784360756445,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2411.955853,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4310.770777,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6605.975743,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.606,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8104.853354,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.987,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784447679492,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2824.819255,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.354,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5123.901253,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.39,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7814.184979,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.512,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8976.972561,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.891,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d17ea9c2111ccb039caf68feaee6a73f78bf47c7",
          "message": "chore: bump version to 1.4.0-dev (#423)\n\n## Summary\n\nStarts the 1.4.0 development cycle and switches the README banner to a\nsingle, version-independent image.\n\n## Version bump (1.3.1 → 1.4.0-dev)\n\nRan `scripts/bump-version.sh 1.3.1 1.4.0-dev`, which:\n- Renamed `sql/pg_textsearch--1.3.1.sql` → `--1.4.0-dev.sql` and added\nthe `1.3.1--1.4.0-dev` upgrade stub.\n- Updated the Makefile `DATA` list, control file, `mod.c`, `CLAUDE.md`,\ntest scripts, and the msmarco benchmark version check.\n\n## Permanent banner\n\n- Added `images/banner.png` and removed the versioned\n`images/tapir_and_friends_v1.3.1.png`.\n- Pointed the README at `images/banner.png`.\n- Removed the banner-versioning logic from `scripts/bump-version.sh` and\nthe \"update the release banner image\" step from `RELEASING.md`, so the\nbanner stays fixed going forward.\n\n## Testing\n\n- `make` (PG17) — clean build.\n- `make test-local` — all 71 regression tests pass.\n- `make format-check` — passes (clang-format 21.1.8).",
          "timestamp": "2026-06-25T00:49:53Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d17ea9c2111ccb039caf68feaee6a73f78bf47c7"
        },
        "date": 1784535235269,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2676.622599,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.374,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4988.155096,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.401,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7456.229933,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.536,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8928.353498,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.896,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1784620908637,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2747.155171,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.364,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5010.501175,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7539.837957,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.531,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8666.738624,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.923,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1784707190865,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2770.630625,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.361,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5029.381561,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.398,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7613.003227,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.525,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9168.493207,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.873,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1784793635910,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2673.406983,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.374,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4956.997914,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.403,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7562.815256,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.529,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8699.783333,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.92,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1784880233591,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 827.733226,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 1.208,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 385.226154,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 5.192,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 1469.228692,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 2.723,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 1533.287527,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 5.218,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1784965921233,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2399.099588,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.417,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4403.497584,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.454,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6700.214212,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.597,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8284.434053,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.966,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785052825306,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2293.104996,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.436,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4106.505809,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.487,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6241.096693,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.641,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7788.827225,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.027,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785140569297,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2815.413901,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.355,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5114.614646,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.391,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7654.333737,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.523,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9151.974955,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.874,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785225915296,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2137.746781,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.468,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4043.390085,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.495,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6256.30597,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.639,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8200.596933,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.976,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785312391979,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2411.079877,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4326.965666,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.462,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6730.83183,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.594,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8036.37259,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.995,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785398360008,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2628.00567,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.381,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4955.051031,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.404,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7064.388463,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.566,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9506.857368,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.841,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785485464082,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2352.981805,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.425,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4202.029424,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.476,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6485.654602,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.617,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8064.613977,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.992,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785571027685,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2455.679041,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.407,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4468.642715,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.448,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6718.948788,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.595,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8361.39303,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.957,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785657441362,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1722.857786,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.58,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 1755.59588,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 1.139,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 3990.314919,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 1.002,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 5691.888207,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.406,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785745408616,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2410.258409,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.415,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4357.660397,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.459,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6817.090619,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.587,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8291.226653,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.965,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785830602130,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2315.399322,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.432,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4141.965639,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.483,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6437.465748,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.621,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8005.591604,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.999,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1785917069056,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2735.713,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.366,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4995.857939,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.4,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7621.122546,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.525,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8894.902773,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.899,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1786003460466,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2291.883373,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.436,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4122.68601,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.485,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6369.712858,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.628,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7889.743039,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.014,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1786088579440,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2613.506555,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.383,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4734.80858,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.422,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7391.818334,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.541,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9157.876555,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.874,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1786174347624,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2416.784014,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.414,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4471.126435,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.447,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6765.486233,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.591,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8024.446727,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.997,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1786260705885,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2569.582177,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.389,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4372.774606,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.457,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6172.285473,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.648,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7687.684623,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.041,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1786347784505,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2140.986751,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.467,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3916.686583,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.511,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6216.927793,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.643,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7702.202332,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.039,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3b2f2baabb22d4742e886331d6cb459d0c7d43c6",
          "message": "Add Chinese tokenization docs and end-to-end CI test (#428)\n\n## Summary\n\npg_textsearch tokenizes both documents and queries through the index's\n`text_config`, so Chinese support is a matter of choosing a\nChinese-aware\ntext search configuration — no extension changes required. This PR\ndocuments\nthat and adds an end-to-end test + CI job using zhparser.\n\n## Changes\n\n- **README**: new \"Chinese full-text search\" section covering the\n  `text_config` delegation model and a worked recipe with\n[zhparser](https://github.com/amutu/zhparser) (an SCWS dictionary-based\nChinese word segmenter) wired into a `bm25` index, plus caveats (no\nphrase\n  search, one config per index, managed-platform allow-listing).\n- **`test/sql/chinese.sql` + `test/expected/chinese.out`**: end-to-end\ntest\n  that indexes Chinese documents through zhparser and asserts dictionary\n  segmentation and ranked BM25 retrieval. Deterministic (zhparser v2.3\n  bundles `dict.utf8.xdb`, SCWS 1.2.3 pinned, `COLLATE \"C\"` ordering,\n  distinct-score rankings).\n- **`make test-chinese`**: runs only the `chinese` test. Intentionally\nkept\n**out of the default `REGRESS` schedule** so environments without\nzhparser\n  are unaffected.\n- **`.github/workflows/chinese-ci.yml`**: standalone workflow\n(PostgreSQL 17\n  & 18) that builds pinned SCWS 1.2.3 + zhparser v2.3 and runs\n  `make test-chinese`.\n\n## Testing\n\n- Built pg_textsearch, SCWS, and zhparser against PostgreSQL 17 and 18\nand\n  ran `make test-chinese` → passes, byte-identical output on both.\n- `chinese (17)` and `chinese (18)` CI jobs pass.\n- Verified `chinese` is excluded from the default `REGRESS` list, so\nexisting\n  pipelines are unaffected.",
          "timestamp": "2026-07-20T18:26:40Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3b2f2baabb22d4742e886331d6cb459d0c7d43c6"
        },
        "date": 1786434031695,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2838.13065,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.352,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5067.247314,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7780.292516,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.514,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9186.964232,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.871,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "68baccdf82bd3fb3dbee596bbe8ba0400d081d45",
          "message": "docs: lead the README with the banner image (#424)\n\nReplaces the top-level `# pg_textsearch` heading with the banner image\nso the README opens with the banner, and removes the now-duplicate\nbanner that previously sat below the status line.\n\nDocs-only change; no functional impact.",
          "timestamp": "2026-08-11T22:54:02Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/68baccdf82bd3fb3dbee596bbe8ba0400d081d45"
        },
        "date": 1786520610227,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2124.94767,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.471,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4025.648356,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.497,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6374.666009,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.627,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8107.272071,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.987,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d3e00e04c64d31ce79e1085d893d6da9ab817378",
          "message": "planner: drop non-deterministic implicit multi-index warning (#448)\n\n## Summary\n\nWhen two BM25 indexes exist on the same column (or two expression\nindexes match the same expression), the planner faces a genuine cost\ntie — `tp_costestimate` derives cost only from `total_docs`, which is\nidentical for indexes on the same column. Which tied index the planner\nscans then depends on relcache `indexlist` enumeration order, which is\nnot guaranteed stable across environments.\n\n`validate_indexscan_explicit_index()` emitted a per-scan\n`WARNING: planner chose index \"X\" instead of \"Y\"` in the *implicit*\nresolution case. Because X/Y depend on that enumeration order, the\nwarning text was non-deterministic across environments, making the\nmulti-index regression tests fragile. It was also non-actionable: the\ngeneric `multiple BM25 indexes ...` warning already advises naming an\nindex explicitly, and the returned rows are identical regardless of\nwhich tied index is scanned.\n\nThis PR removes the implicit-case WARNING/HINT. The explicit-case\n`ERROR` (raised when `to_bm25query()` names an index the planner did\nnot use) is a real tokenization-correctness guarantee and is kept\nunchanged, as are the generic multiple-index warnings.\n\n## Test changes\n\nThe multi-index test sections are updated to use portable index-scan\nqueries that don't print the tie-dependent chosen index, and their\ncomments are trimmed:\n\n- **unsupported**: the implicit query returns rows instead of\n  `EXPLAIN` (only doc 1 matches, so the result is stable); the\n  explicit `EXPLAIN` pins a deterministic index.\n- **explicit_index**: drops the implicit `EXPLAIN` whose plan line\n  named the tied index, keeping the existing deterministic-score\n  assertion that already covers the implicit path.\n- **expression_index**: no query change (the implicit query returns 0\n  rows); expected output regenerated without the removed warning.\n\n## Verification\n\nFull regression suite green on PostgreSQL 17 and 18 (72/72). Code\nformatting checked with `clang-format`.",
          "timestamp": "2026-08-13T04:33:42Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d3e00e04c64d31ce79e1085d893d6da9ab817378"
        },
        "date": 1786606925420,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2263.400104,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.442,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3932.186144,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.509,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5764.582588,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.694,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6746.518652,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.186,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e8ffde5f2f380301423fbcb0460286b53dd123a0",
          "message": "test: make memtable_reclaim horizon-safe (#449)\n\n## Summary\n- `memtable_reclaim` asserts dead memtable pages become reclaimable\nbefore its size checks. That assumption fails whenever another backend\nholds back `GetOldestNonRemovableTransactionId` (a long-lived reclaim\nhorizon), so the test fails on both reclaim bounds.\n- Sample whether a same-database client backend holds an xmin *across\nthe reclaim/VACUUM windows*. When unblocked, keep the strict bound\n(reuse must occur, no unexplained deferred pages). When a real external\nblocker exists, permit only growth explicitly accounted by post-rebuild\nDEAD pages. Cumulative multi-cycle coverage is retained.\n\n## Context\nReproducible on stock PostgreSQL by holding a `REPEATABLE READ`\nsnapshot. No product code change — deferred reclaim is correct behavior;\nthe test needed to account for it without masking a genuine reuse\nregression.\n\n## Verification\n- `memtable_reclaim` passes on PostgreSQL 17.9 and 18.4\n- Passes with a persistent same-DB held snapshot and with a transient\nholder that leaves after VACUUM\n- Unrelated-database / vacuum-worker backends do not relax the strict\ncheck\n- The strict no-blocker branch still fails when reuse is broken\n(verified via pinned-horizon mutation)\n\n\n\n---\n\nSupersedes #445 (that PR was auto-closed when its branch was renamed;\nidentical commit `dc7bed57`).",
          "timestamp": "2026-08-13T20:37:05Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e8ffde5f2f380301423fbcb0460286b53dd123a0"
        },
        "date": 1786694026779,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2751.399275,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.363,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4640.271459,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.431,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6918.613573,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.578,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8144.261295,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.982,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e8ffde5f2f380301423fbcb0460286b53dd123a0",
          "message": "test: make memtable_reclaim horizon-safe (#449)\n\n## Summary\n- `memtable_reclaim` asserts dead memtable pages become reclaimable\nbefore its size checks. That assumption fails whenever another backend\nholds back `GetOldestNonRemovableTransactionId` (a long-lived reclaim\nhorizon), so the test fails on both reclaim bounds.\n- Sample whether a same-database client backend holds an xmin *across\nthe reclaim/VACUUM windows*. When unblocked, keep the strict bound\n(reuse must occur, no unexplained deferred pages). When a real external\nblocker exists, permit only growth explicitly accounted by post-rebuild\nDEAD pages. Cumulative multi-cycle coverage is retained.\n\n## Context\nReproducible on stock PostgreSQL by holding a `REPEATABLE READ`\nsnapshot. No product code change — deferred reclaim is correct behavior;\nthe test needed to account for it without masking a genuine reuse\nregression.\n\n## Verification\n- `memtable_reclaim` passes on PostgreSQL 17.9 and 18.4\n- Passes with a persistent same-DB held snapshot and with a transient\nholder that leaves after VACUUM\n- Unrelated-database / vacuum-worker backends do not relax the strict\ncheck\n- The strict no-blocker branch still fails when reuse is broken\n(verified via pinned-horizon mutation)\n\n\n\n---\n\nSupersedes #445 (that PR was auto-closed when its branch was renamed;\nidentical commit `dc7bed57`).",
          "timestamp": "2026-08-13T20:37:05Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e8ffde5f2f380301423fbcb0460286b53dd123a0"
        },
        "date": 1786778544956,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2352.295007,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.425,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4081.782589,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.49,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6292.632102,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.636,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7897.091344,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.013,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e8ffde5f2f380301423fbcb0460286b53dd123a0",
          "message": "test: make memtable_reclaim horizon-safe (#449)\n\n## Summary\n- `memtable_reclaim` asserts dead memtable pages become reclaimable\nbefore its size checks. That assumption fails whenever another backend\nholds back `GetOldestNonRemovableTransactionId` (a long-lived reclaim\nhorizon), so the test fails on both reclaim bounds.\n- Sample whether a same-database client backend holds an xmin *across\nthe reclaim/VACUUM windows*. When unblocked, keep the strict bound\n(reuse must occur, no unexplained deferred pages). When a real external\nblocker exists, permit only growth explicitly accounted by post-rebuild\nDEAD pages. Cumulative multi-cycle coverage is retained.\n\n## Context\nReproducible on stock PostgreSQL by holding a `REPEATABLE READ`\nsnapshot. No product code change — deferred reclaim is correct behavior;\nthe test needed to account for it without masking a genuine reuse\nregression.\n\n## Verification\n- `memtable_reclaim` passes on PostgreSQL 17.9 and 18.4\n- Passes with a persistent same-DB held snapshot and with a transient\nholder that leaves after VACUUM\n- Unrelated-database / vacuum-worker backends do not relax the strict\ncheck\n- The strict no-blocker branch still fails when reuse is broken\n(verified via pinned-horizon mutation)\n\n\n\n---\n\nSupersedes #445 (that PR was auto-closed when its branch was renamed;\nidentical commit `dc7bed57`).",
          "timestamp": "2026-08-13T20:37:05Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e8ffde5f2f380301423fbcb0460286b53dd123a0"
        },
        "date": 1786865045965,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1085.942295,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.921,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3308.885136,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.604,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4811.640502,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.831,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7284.240505,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.098,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "5464d6617f9ec1f818da55e4e593fa394075fe91",
          "message": "Improved upgrade data-integrity test matrix (#450)\n\nAdds a stronger upgrade data-integrity test harness. The existing\n`upgrade-tests.yml` exercises only one on-disk shape and captures its\nbaseline from the already-upgraded binary, so it cannot detect\nsilently-dropped documents.\n\n**`test/scripts/upgrade_matrix.sh`** — for each old release, builds\nfour distinct on-disk states (single/two/multi segment, and an index\nwith unspilled L0 memtable data), upgrades to the current binary, and\nchecks recall against heap ground truth (a rare sentinel token vs. the\nheap) measured under the old binary, the new binary, and after\n`REINDEX`. Also covers the legacy metapage-v5 clean-`ERROR`-without-\n`REINDEX` path.\n\n**`upgrade-matrix` CI job** in `.github/workflows/upgrade-tests.yml`,\nrunning the harness on PG 17/18. Segment-backed shapes and the\n`REINDEX` safety net are hard assertions; upgrading a pre-1.3\n(metapage v6) index with unspilled L0 data drops those documents, so\nthat case is surfaced as a non-fatal `::warning::` (`REINDEX`\nrecovers). Set `STRICT_UNSPILLED=1` to make it a hard failure.\n\nThe workflow now also triggers on `v*` release tags and its `paths`\nfilter covers the harness and `src/index/**`, so the matrix runs on\nevery release; `RELEASING.md` documents this.\n\n## Reproduce\n```bash\nPG_CONFIG=/usr/lib/postgresql/17/bin/pg_config \\\n  test/scripts/upgrade_matrix.sh 0.5.0 0.5.1 1.0.0 1.2.0 1.3.0\n```",
          "timestamp": "2026-08-17T00:59:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/5464d6617f9ec1f818da55e4e593fa394075fe91"
        },
        "date": 1786952298478,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 389.844539,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 2.565,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 622.567598,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 3.213,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 2622.005482,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 1.526,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 4232.411574,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.89,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "5464d6617f9ec1f818da55e4e593fa394075fe91",
          "message": "Improved upgrade data-integrity test matrix (#450)\n\nAdds a stronger upgrade data-integrity test harness. The existing\n`upgrade-tests.yml` exercises only one on-disk shape and captures its\nbaseline from the already-upgraded binary, so it cannot detect\nsilently-dropped documents.\n\n**`test/scripts/upgrade_matrix.sh`** — for each old release, builds\nfour distinct on-disk states (single/two/multi segment, and an index\nwith unspilled L0 memtable data), upgrades to the current binary, and\nchecks recall against heap ground truth (a rare sentinel token vs. the\nheap) measured under the old binary, the new binary, and after\n`REINDEX`. Also covers the legacy metapage-v5 clean-`ERROR`-without-\n`REINDEX` path.\n\n**`upgrade-matrix` CI job** in `.github/workflows/upgrade-tests.yml`,\nrunning the harness on PG 17/18. Segment-backed shapes and the\n`REINDEX` safety net are hard assertions; upgrading a pre-1.3\n(metapage v6) index with unspilled L0 data drops those documents, so\nthat case is surfaced as a non-fatal `::warning::` (`REINDEX`\nrecovers). Set `STRICT_UNSPILLED=1` to make it a hard failure.\n\nThe workflow now also triggers on `v*` release tags and its `paths`\nfilter covers the harness and `src/index/**`, so the matrix runs on\nevery release; `RELEASING.md` documents this.\n\n## Reproduce\n```bash\nPG_CONFIG=/usr/lib/postgresql/17/bin/pg_config \\\n  test/scripts/upgrade_matrix.sh 0.5.0 0.5.1 1.0.0 1.2.0 1.3.0\n```",
          "timestamp": "2026-08-17T00:59:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/5464d6617f9ec1f818da55e4e593fa394075fe91"
        },
        "date": 1787038135626,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2663.050597,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.376,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4902.691529,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.408,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7289.291359,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.549,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8692.052794,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.92,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c3bb8e2c1bdc7611a583f90cae69aeeada34b249",
          "message": "Make the source tree compile with MSVC (#439)\n\n## Summary\n\nA first step toward Windows support (#82): make the source tree compile\nwith MSVC. There are no runtime, SQL, or on-disk-format changes on the\nsupported targets; the existing layouts are preserved and checked at\ncompile time. The only new files are a small portability header and a\ncompile-time assertion file that emits no code.\n\nThree kinds of changes:\n\n1. **Replace bare `__attribute__` with PostgreSQL's portability\n   macros.** The tree used `__attribute__((unused))`, `((aligned(N)))`\n   and `((packed))` directly, which MSVC does not parse.\n   `pg_attribute_unused()` and `pg_attribute_aligned(N)` from `c.h`\n   already handle MSVC. `c.h` has no MSVC-capable `packed` macro, so\n   the five packed layout-sensitive structs are wrapped in\n   `#pragma pack(push, 1)` / `#pragma pack(pop)` under\n   `#ifdef _MSC_VER`, and the attribute becomes a `TP_PACKED` macro in\n   a new `src/compat.h`: `pg_attribute_packed()` everywhere else,\n   empty under MSVC.\n\n2. **`PGDLLEXPORT` on V1 function prototypes in headers.**\n   `PG_FUNCTION_INFO_V1` declares the function `PGDLLEXPORT`, which\n   Windows needs for the loader to resolve it; MSVC then rejects any\n   second prototype without the marking (C2375), so the header\n   prototypes must carry it too. This is the same treatment PostgreSQL\n   applies to its own contrib headers.\n\n3. **Compile-time layout assertions (`src/layout_check.c`).** A new\n   translation unit of `StaticAssertDecl` assertions pins the existing\n   `sizeof` and `offsetof` values of the layout-sensitive structs\n   (alignment via a C99 `offsetof` probe, keeping PostgreSQL 17's C99\n   baseline). If the MSVC packing pragmas or alignment declarations\n   produced a different layout than the GCC attributes, the build\n   would fail, and the same assertions guard against future compiler\n   or platform drift.\n\n## Testing\n\n- Builds with MSVC 19.44 (Visual Studio 2022 Build Tools) against\n  PostgreSQL 17.10 and 18.4 (EDB distributions): no errors, and no\n  warnings attributable to these changes (the only warnings are\n  implicit narrowing/truncation C4244/C4267/C4305 sites already\n  present on main). The layout assertions hold on MSVC.\n- Runtime smoke test on Windows against both server versions:\n  `CREATE EXTENSION`, bm25 index build, ranking queries return\n  identical rows, order, and scores (to the four decimal places\n  printed) before and after `bm25_spill_index`, which forces reads\n  back through the packed on-disk structs; DELETE/VACUUM visibility\n  behaves as expected. `test/sql/basic.sql` run through psql produces\n  output identical to `test/expected/basic.out` on both versions\n  (modulo CRLF line endings and psql's `psql:file:line:` prefixes,\n  which pg_regress does not emit).\n- For GCC/Clang the modified lines compile to the same code as before:\n  the macros expand to exactly the previous attributes, and the\n  preprocessed struct definitions on a GNU target are identical\n  between `main` and this branch.\n- `make format-check` passes (clang-format 21.1.8, the version CI\n  pins).\n\n## Out of scope\n\nThis PR only makes the sources portable. It does not add a Windows\nbuild system (PGXS cannot drive MSVC), official binaries, or Windows\nCI. An unofficial out-of-tree build recipe (currently for the 1.3.1\nrelease) is at\n\n[nikitatsym/pg_textsearch-windows-msvc](https://github.com/nikitatsym/pg_textsearch-windows-msvc);\nI am happy to contribute a Windows CI job as a follow-up if there is\ninterest.\n\n## Breaking changes\n\nNone.",
          "timestamp": "2026-08-19T00:07:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3bb8e2c1bdc7611a583f90cae69aeeada34b249"
        },
        "date": 1787124626405,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2834.856673,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.353,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5163.68486,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.387,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7691.083385,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.52,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8641.671545,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.926,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c3bb8e2c1bdc7611a583f90cae69aeeada34b249",
          "message": "Make the source tree compile with MSVC (#439)\n\n## Summary\n\nA first step toward Windows support (#82): make the source tree compile\nwith MSVC. There are no runtime, SQL, or on-disk-format changes on the\nsupported targets; the existing layouts are preserved and checked at\ncompile time. The only new files are a small portability header and a\ncompile-time assertion file that emits no code.\n\nThree kinds of changes:\n\n1. **Replace bare `__attribute__` with PostgreSQL's portability\n   macros.** The tree used `__attribute__((unused))`, `((aligned(N)))`\n   and `((packed))` directly, which MSVC does not parse.\n   `pg_attribute_unused()` and `pg_attribute_aligned(N)` from `c.h`\n   already handle MSVC. `c.h` has no MSVC-capable `packed` macro, so\n   the five packed layout-sensitive structs are wrapped in\n   `#pragma pack(push, 1)` / `#pragma pack(pop)` under\n   `#ifdef _MSC_VER`, and the attribute becomes a `TP_PACKED` macro in\n   a new `src/compat.h`: `pg_attribute_packed()` everywhere else,\n   empty under MSVC.\n\n2. **`PGDLLEXPORT` on V1 function prototypes in headers.**\n   `PG_FUNCTION_INFO_V1` declares the function `PGDLLEXPORT`, which\n   Windows needs for the loader to resolve it; MSVC then rejects any\n   second prototype without the marking (C2375), so the header\n   prototypes must carry it too. This is the same treatment PostgreSQL\n   applies to its own contrib headers.\n\n3. **Compile-time layout assertions (`src/layout_check.c`).** A new\n   translation unit of `StaticAssertDecl` assertions pins the existing\n   `sizeof` and `offsetof` values of the layout-sensitive structs\n   (alignment via a C99 `offsetof` probe, keeping PostgreSQL 17's C99\n   baseline). If the MSVC packing pragmas or alignment declarations\n   produced a different layout than the GCC attributes, the build\n   would fail, and the same assertions guard against future compiler\n   or platform drift.\n\n## Testing\n\n- Builds with MSVC 19.44 (Visual Studio 2022 Build Tools) against\n  PostgreSQL 17.10 and 18.4 (EDB distributions): no errors, and no\n  warnings attributable to these changes (the only warnings are\n  implicit narrowing/truncation C4244/C4267/C4305 sites already\n  present on main). The layout assertions hold on MSVC.\n- Runtime smoke test on Windows against both server versions:\n  `CREATE EXTENSION`, bm25 index build, ranking queries return\n  identical rows, order, and scores (to the four decimal places\n  printed) before and after `bm25_spill_index`, which forces reads\n  back through the packed on-disk structs; DELETE/VACUUM visibility\n  behaves as expected. `test/sql/basic.sql` run through psql produces\n  output identical to `test/expected/basic.out` on both versions\n  (modulo CRLF line endings and psql's `psql:file:line:` prefixes,\n  which pg_regress does not emit).\n- For GCC/Clang the modified lines compile to the same code as before:\n  the macros expand to exactly the previous attributes, and the\n  preprocessed struct definitions on a GNU target are identical\n  between `main` and this branch.\n- `make format-check` passes (clang-format 21.1.8, the version CI\n  pins).\n\n## Out of scope\n\nThis PR only makes the sources portable. It does not add a Windows\nbuild system (PGXS cannot drive MSVC), official binaries, or Windows\nCI. An unofficial out-of-tree build recipe (currently for the 1.3.1\nrelease) is at\n\n[nikitatsym/pg_textsearch-windows-msvc](https://github.com/nikitatsym/pg_textsearch-windows-msvc);\nI am happy to contribute a Windows CI job as a follow-up if there is\ninterest.\n\n## Breaking changes\n\nNone.",
          "timestamp": "2026-08-19T00:07:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3bb8e2c1bdc7611a583f90cae69aeeada34b249"
        },
        "date": 1787210849513,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2749.32257,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.364,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4503.389155,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.444,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5657.645401,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.707,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7158.372176,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.118,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c3bb8e2c1bdc7611a583f90cae69aeeada34b249",
          "message": "Make the source tree compile with MSVC (#439)\n\n## Summary\n\nA first step toward Windows support (#82): make the source tree compile\nwith MSVC. There are no runtime, SQL, or on-disk-format changes on the\nsupported targets; the existing layouts are preserved and checked at\ncompile time. The only new files are a small portability header and a\ncompile-time assertion file that emits no code.\n\nThree kinds of changes:\n\n1. **Replace bare `__attribute__` with PostgreSQL's portability\n   macros.** The tree used `__attribute__((unused))`, `((aligned(N)))`\n   and `((packed))` directly, which MSVC does not parse.\n   `pg_attribute_unused()` and `pg_attribute_aligned(N)` from `c.h`\n   already handle MSVC. `c.h` has no MSVC-capable `packed` macro, so\n   the five packed layout-sensitive structs are wrapped in\n   `#pragma pack(push, 1)` / `#pragma pack(pop)` under\n   `#ifdef _MSC_VER`, and the attribute becomes a `TP_PACKED` macro in\n   a new `src/compat.h`: `pg_attribute_packed()` everywhere else,\n   empty under MSVC.\n\n2. **`PGDLLEXPORT` on V1 function prototypes in headers.**\n   `PG_FUNCTION_INFO_V1` declares the function `PGDLLEXPORT`, which\n   Windows needs for the loader to resolve it; MSVC then rejects any\n   second prototype without the marking (C2375), so the header\n   prototypes must carry it too. This is the same treatment PostgreSQL\n   applies to its own contrib headers.\n\n3. **Compile-time layout assertions (`src/layout_check.c`).** A new\n   translation unit of `StaticAssertDecl` assertions pins the existing\n   `sizeof` and `offsetof` values of the layout-sensitive structs\n   (alignment via a C99 `offsetof` probe, keeping PostgreSQL 17's C99\n   baseline). If the MSVC packing pragmas or alignment declarations\n   produced a different layout than the GCC attributes, the build\n   would fail, and the same assertions guard against future compiler\n   or platform drift.\n\n## Testing\n\n- Builds with MSVC 19.44 (Visual Studio 2022 Build Tools) against\n  PostgreSQL 17.10 and 18.4 (EDB distributions): no errors, and no\n  warnings attributable to these changes (the only warnings are\n  implicit narrowing/truncation C4244/C4267/C4305 sites already\n  present on main). The layout assertions hold on MSVC.\n- Runtime smoke test on Windows against both server versions:\n  `CREATE EXTENSION`, bm25 index build, ranking queries return\n  identical rows, order, and scores (to the four decimal places\n  printed) before and after `bm25_spill_index`, which forces reads\n  back through the packed on-disk structs; DELETE/VACUUM visibility\n  behaves as expected. `test/sql/basic.sql` run through psql produces\n  output identical to `test/expected/basic.out` on both versions\n  (modulo CRLF line endings and psql's `psql:file:line:` prefixes,\n  which pg_regress does not emit).\n- For GCC/Clang the modified lines compile to the same code as before:\n  the macros expand to exactly the previous attributes, and the\n  preprocessed struct definitions on a GNU target are identical\n  between `main` and this branch.\n- `make format-check` passes (clang-format 21.1.8, the version CI\n  pins).\n\n## Out of scope\n\nThis PR only makes the sources portable. It does not add a Windows\nbuild system (PGXS cannot drive MSVC), official binaries, or Windows\nCI. An unofficial out-of-tree build recipe (currently for the 1.3.1\nrelease) is at\n\n[nikitatsym/pg_textsearch-windows-msvc](https://github.com/nikitatsym/pg_textsearch-windows-msvc);\nI am happy to contribute a Windows CI job as a follow-up if there is\ninterest.\n\n## Breaking changes\n\nNone.",
          "timestamp": "2026-08-19T00:07:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3bb8e2c1bdc7611a583f90cae69aeeada34b249"
        },
        "date": 1787297402217,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2389.83159,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.418,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3991.488474,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.501,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6406.112843,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.624,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7972.319758,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.003,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c3bb8e2c1bdc7611a583f90cae69aeeada34b249",
          "message": "Make the source tree compile with MSVC (#439)\n\n## Summary\n\nA first step toward Windows support (#82): make the source tree compile\nwith MSVC. There are no runtime, SQL, or on-disk-format changes on the\nsupported targets; the existing layouts are preserved and checked at\ncompile time. The only new files are a small portability header and a\ncompile-time assertion file that emits no code.\n\nThree kinds of changes:\n\n1. **Replace bare `__attribute__` with PostgreSQL's portability\n   macros.** The tree used `__attribute__((unused))`, `((aligned(N)))`\n   and `((packed))` directly, which MSVC does not parse.\n   `pg_attribute_unused()` and `pg_attribute_aligned(N)` from `c.h`\n   already handle MSVC. `c.h` has no MSVC-capable `packed` macro, so\n   the five packed layout-sensitive structs are wrapped in\n   `#pragma pack(push, 1)` / `#pragma pack(pop)` under\n   `#ifdef _MSC_VER`, and the attribute becomes a `TP_PACKED` macro in\n   a new `src/compat.h`: `pg_attribute_packed()` everywhere else,\n   empty under MSVC.\n\n2. **`PGDLLEXPORT` on V1 function prototypes in headers.**\n   `PG_FUNCTION_INFO_V1` declares the function `PGDLLEXPORT`, which\n   Windows needs for the loader to resolve it; MSVC then rejects any\n   second prototype without the marking (C2375), so the header\n   prototypes must carry it too. This is the same treatment PostgreSQL\n   applies to its own contrib headers.\n\n3. **Compile-time layout assertions (`src/layout_check.c`).** A new\n   translation unit of `StaticAssertDecl` assertions pins the existing\n   `sizeof` and `offsetof` values of the layout-sensitive structs\n   (alignment via a C99 `offsetof` probe, keeping PostgreSQL 17's C99\n   baseline). If the MSVC packing pragmas or alignment declarations\n   produced a different layout than the GCC attributes, the build\n   would fail, and the same assertions guard against future compiler\n   or platform drift.\n\n## Testing\n\n- Builds with MSVC 19.44 (Visual Studio 2022 Build Tools) against\n  PostgreSQL 17.10 and 18.4 (EDB distributions): no errors, and no\n  warnings attributable to these changes (the only warnings are\n  implicit narrowing/truncation C4244/C4267/C4305 sites already\n  present on main). The layout assertions hold on MSVC.\n- Runtime smoke test on Windows against both server versions:\n  `CREATE EXTENSION`, bm25 index build, ranking queries return\n  identical rows, order, and scores (to the four decimal places\n  printed) before and after `bm25_spill_index`, which forces reads\n  back through the packed on-disk structs; DELETE/VACUUM visibility\n  behaves as expected. `test/sql/basic.sql` run through psql produces\n  output identical to `test/expected/basic.out` on both versions\n  (modulo CRLF line endings and psql's `psql:file:line:` prefixes,\n  which pg_regress does not emit).\n- For GCC/Clang the modified lines compile to the same code as before:\n  the macros expand to exactly the previous attributes, and the\n  preprocessed struct definitions on a GNU target are identical\n  between `main` and this branch.\n- `make format-check` passes (clang-format 21.1.8, the version CI\n  pins).\n\n## Out of scope\n\nThis PR only makes the sources portable. It does not add a Windows\nbuild system (PGXS cannot drive MSVC), official binaries, or Windows\nCI. An unofficial out-of-tree build recipe (currently for the 1.3.1\nrelease) is at\n\n[nikitatsym/pg_textsearch-windows-msvc](https://github.com/nikitatsym/pg_textsearch-windows-msvc);\nI am happy to contribute a Windows CI job as a follow-up if there is\ninterest.\n\n## Breaking changes\n\nNone.",
          "timestamp": "2026-08-19T00:07:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3bb8e2c1bdc7611a583f90cae69aeeada34b249"
        },
        "date": 1787383407349,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2548.437886,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.392,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4598.819152,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.435,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6795.827836,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.589,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9172.183844,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.872,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c3bb8e2c1bdc7611a583f90cae69aeeada34b249",
          "message": "Make the source tree compile with MSVC (#439)\n\n## Summary\n\nA first step toward Windows support (#82): make the source tree compile\nwith MSVC. There are no runtime, SQL, or on-disk-format changes on the\nsupported targets; the existing layouts are preserved and checked at\ncompile time. The only new files are a small portability header and a\ncompile-time assertion file that emits no code.\n\nThree kinds of changes:\n\n1. **Replace bare `__attribute__` with PostgreSQL's portability\n   macros.** The tree used `__attribute__((unused))`, `((aligned(N)))`\n   and `((packed))` directly, which MSVC does not parse.\n   `pg_attribute_unused()` and `pg_attribute_aligned(N)` from `c.h`\n   already handle MSVC. `c.h` has no MSVC-capable `packed` macro, so\n   the five packed layout-sensitive structs are wrapped in\n   `#pragma pack(push, 1)` / `#pragma pack(pop)` under\n   `#ifdef _MSC_VER`, and the attribute becomes a `TP_PACKED` macro in\n   a new `src/compat.h`: `pg_attribute_packed()` everywhere else,\n   empty under MSVC.\n\n2. **`PGDLLEXPORT` on V1 function prototypes in headers.**\n   `PG_FUNCTION_INFO_V1` declares the function `PGDLLEXPORT`, which\n   Windows needs for the loader to resolve it; MSVC then rejects any\n   second prototype without the marking (C2375), so the header\n   prototypes must carry it too. This is the same treatment PostgreSQL\n   applies to its own contrib headers.\n\n3. **Compile-time layout assertions (`src/layout_check.c`).** A new\n   translation unit of `StaticAssertDecl` assertions pins the existing\n   `sizeof` and `offsetof` values of the layout-sensitive structs\n   (alignment via a C99 `offsetof` probe, keeping PostgreSQL 17's C99\n   baseline). If the MSVC packing pragmas or alignment declarations\n   produced a different layout than the GCC attributes, the build\n   would fail, and the same assertions guard against future compiler\n   or platform drift.\n\n## Testing\n\n- Builds with MSVC 19.44 (Visual Studio 2022 Build Tools) against\n  PostgreSQL 17.10 and 18.4 (EDB distributions): no errors, and no\n  warnings attributable to these changes (the only warnings are\n  implicit narrowing/truncation C4244/C4267/C4305 sites already\n  present on main). The layout assertions hold on MSVC.\n- Runtime smoke test on Windows against both server versions:\n  `CREATE EXTENSION`, bm25 index build, ranking queries return\n  identical rows, order, and scores (to the four decimal places\n  printed) before and after `bm25_spill_index`, which forces reads\n  back through the packed on-disk structs; DELETE/VACUUM visibility\n  behaves as expected. `test/sql/basic.sql` run through psql produces\n  output identical to `test/expected/basic.out` on both versions\n  (modulo CRLF line endings and psql's `psql:file:line:` prefixes,\n  which pg_regress does not emit).\n- For GCC/Clang the modified lines compile to the same code as before:\n  the macros expand to exactly the previous attributes, and the\n  preprocessed struct definitions on a GNU target are identical\n  between `main` and this branch.\n- `make format-check` passes (clang-format 21.1.8, the version CI\n  pins).\n\n## Out of scope\n\nThis PR only makes the sources portable. It does not add a Windows\nbuild system (PGXS cannot drive MSVC), official binaries, or Windows\nCI. An unofficial out-of-tree build recipe (currently for the 1.3.1\nrelease) is at\n\n[nikitatsym/pg_textsearch-windows-msvc](https://github.com/nikitatsym/pg_textsearch-windows-msvc);\nI am happy to contribute a Windows CI job as a follow-up if there is\ninterest.\n\n## Breaking changes\n\nNone.",
          "timestamp": "2026-08-19T00:07:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3bb8e2c1bdc7611a583f90cae69aeeada34b249"
        },
        "date": 1787469907341,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1732.785638,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.577,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 2437.654691,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.82,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4076.457149,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.981,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6318.420793,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.266,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c3bb8e2c1bdc7611a583f90cae69aeeada34b249",
          "message": "Make the source tree compile with MSVC (#439)\n\n## Summary\n\nA first step toward Windows support (#82): make the source tree compile\nwith MSVC. There are no runtime, SQL, or on-disk-format changes on the\nsupported targets; the existing layouts are preserved and checked at\ncompile time. The only new files are a small portability header and a\ncompile-time assertion file that emits no code.\n\nThree kinds of changes:\n\n1. **Replace bare `__attribute__` with PostgreSQL's portability\n   macros.** The tree used `__attribute__((unused))`, `((aligned(N)))`\n   and `((packed))` directly, which MSVC does not parse.\n   `pg_attribute_unused()` and `pg_attribute_aligned(N)` from `c.h`\n   already handle MSVC. `c.h` has no MSVC-capable `packed` macro, so\n   the five packed layout-sensitive structs are wrapped in\n   `#pragma pack(push, 1)` / `#pragma pack(pop)` under\n   `#ifdef _MSC_VER`, and the attribute becomes a `TP_PACKED` macro in\n   a new `src/compat.h`: `pg_attribute_packed()` everywhere else,\n   empty under MSVC.\n\n2. **`PGDLLEXPORT` on V1 function prototypes in headers.**\n   `PG_FUNCTION_INFO_V1` declares the function `PGDLLEXPORT`, which\n   Windows needs for the loader to resolve it; MSVC then rejects any\n   second prototype without the marking (C2375), so the header\n   prototypes must carry it too. This is the same treatment PostgreSQL\n   applies to its own contrib headers.\n\n3. **Compile-time layout assertions (`src/layout_check.c`).** A new\n   translation unit of `StaticAssertDecl` assertions pins the existing\n   `sizeof` and `offsetof` values of the layout-sensitive structs\n   (alignment via a C99 `offsetof` probe, keeping PostgreSQL 17's C99\n   baseline). If the MSVC packing pragmas or alignment declarations\n   produced a different layout than the GCC attributes, the build\n   would fail, and the same assertions guard against future compiler\n   or platform drift.\n\n## Testing\n\n- Builds with MSVC 19.44 (Visual Studio 2022 Build Tools) against\n  PostgreSQL 17.10 and 18.4 (EDB distributions): no errors, and no\n  warnings attributable to these changes (the only warnings are\n  implicit narrowing/truncation C4244/C4267/C4305 sites already\n  present on main). The layout assertions hold on MSVC.\n- Runtime smoke test on Windows against both server versions:\n  `CREATE EXTENSION`, bm25 index build, ranking queries return\n  identical rows, order, and scores (to the four decimal places\n  printed) before and after `bm25_spill_index`, which forces reads\n  back through the packed on-disk structs; DELETE/VACUUM visibility\n  behaves as expected. `test/sql/basic.sql` run through psql produces\n  output identical to `test/expected/basic.out` on both versions\n  (modulo CRLF line endings and psql's `psql:file:line:` prefixes,\n  which pg_regress does not emit).\n- For GCC/Clang the modified lines compile to the same code as before:\n  the macros expand to exactly the previous attributes, and the\n  preprocessed struct definitions on a GNU target are identical\n  between `main` and this branch.\n- `make format-check` passes (clang-format 21.1.8, the version CI\n  pins).\n\n## Out of scope\n\nThis PR only makes the sources portable. It does not add a Windows\nbuild system (PGXS cannot drive MSVC), official binaries, or Windows\nCI. An unofficial out-of-tree build recipe (currently for the 1.3.1\nrelease) is at\n\n[nikitatsym/pg_textsearch-windows-msvc](https://github.com/nikitatsym/pg_textsearch-windows-msvc);\nI am happy to contribute a Windows CI job as a follow-up if there is\ninterest.\n\n## Breaking changes\n\nNone.",
          "timestamp": "2026-08-19T00:07:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c3bb8e2c1bdc7611a583f90cae69aeeada34b249"
        },
        "date": 1787556951911,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2647.768268,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.378,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4908.426807,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.407,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7380.303333,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.542,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8848.891445,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.904,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kunal Singh",
            "username": "the-osiris",
            "email": "91742676+the-osiris@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a514c8a36bbb53e399e00860c17b4b2b0df02978",
          "message": "perf: bound VACUUM CTID reads (#462)\n\n## Summary\n\n- open VACUUM segments without preloading their complete CTID mapping\n- read CTID block numbers and tuple offsets in bounded sequential\nbatches\n- reuse the same scratch buffers across batches and segment boundaries\n- add multi-page, multi-segment VACUUM regression coverage\n\nFixes #320.",
          "timestamp": "2026-08-24T17:18:37Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a514c8a36bbb53e399e00860c17b4b2b0df02978"
        },
        "date": 1787642987501,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2096.579633,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.477,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4268.267662,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.469,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6385.955481,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.626,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8376.556186,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.955,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1787729396112,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2491.334514,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.401,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4364.126477,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.458,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6741.884996,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.593,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8186.324286,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.977,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1787826738840,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2822.923808,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.354,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5017.280371,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7532.958914,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.531,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8985.19978,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.89,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1787914279545,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2472.127028,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.405,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4312.243893,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.464,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6650.391538,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.601,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7979.662199,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.003,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1787988311923,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2562.607488,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.39,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4445.128191,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.45,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6916.132707,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.578,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8408.499931,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.951,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1788074794990,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2361.879632,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3066.951209,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.652,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5798.012406,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.69,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7348.45693,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.089,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1788161646111,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2149.070967,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.465,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3612.546263,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.554,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5717.402446,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.7,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6961.969251,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.149,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "648b25c57f91635341fac01676c015405665d2bb",
          "message": "ci: harden package-release against transient arm64 QEMU failures (#467)\n\nCloses #466.\n\n## Why\n\n`v1.4.0` was published without any `.deb` packages. The\n[Package Release run for the\ntag](https://github.com/timescale/pg_textsearch/actions/runs/32163720583)\nfailed in `build-packages (18, arm64)` while installing build\ndependencies inside the QEMU-emulated arm64 container:\n\n```\nProcessing triggers for libc-bin (2.35-0ubuntu3.14) ...\nqemu: uncaught target signal 11 (Segmentation fault) - core dumped\ndpkg: error processing package libc-bin (--configure):\n installed libc-bin package post-installation script subprocess returned error exit status 139\nE: Sub-process /usr/bin/dpkg returned an error code (1)\n##[error]Process completed with exit code 100.\n```\n\nThat is a spurious QEMU user-mode emulation crash, not a build\nproblem — re-running the job succeeded on the first retry.\n\nThe `release` job declares `needs: [build-packages, build-source]`, so\nthat single failed matrix leg skipped the asset upload entirely. The\nrelease ended up with only the tarballs from `release.yml` and none of\nthe `pg-textsearch-v1.4.0-pg*-*.zip` bundles containing the `.deb`s.\nThe v1.4.0 assets have since been restored by re-running the job.\n\n## What changed\n\n- **Retry dependency installation.** `apt-get update`/`install` moved\n  into an `install_deps` retry loop inside `build.sh`, with\n  `-o Acquire::Retries=3` and a `dpkg --configure -a` recovery between\n  attempts, so an interrupted maintainer script does not wedge the\n  next try.\n- **Retry the container build.** The whole `docker run` is retried up\n  to three times. This is idempotent: `build.sh` starts with\n  `make clean` and `scripts/package-deb.sh` does\n  `rm -rf \"${BUILDDIR}\" \"${DEBDIR}\"` on entry. Root-owned leftovers\n  from a failed attempt are removed between tries.\n- **Fail loudly instead of silently shipping nothing.** The `release`\n  job now verifies all four `pgNN-ARCH` zips are present before\n  uploading anything, and a new `release-status` job writes an explicit\n  error to the run summary when a tag push does not produce release\n  assets.\n\n`needs` on the `release` job is deliberately left strict — publishing a\npartial set of platform packages would be worse than publishing none.\n\n## Testing\n\nWorkflow changes cannot be exercised until a tag is pushed, so the\nlogic was validated out of band:\n\n- YAML parses; every `run:` block passes `bash -n`, including the\n  heredoc'd `build.sh`.\n- The `docker run` retry loop was simulated with a stubbed `docker`:\n  succeeds on attempt 2 when the first attempt fails (`rc=0`), and\n  exits `1` after three failures.\n- The asset completeness check was run against a mock `artifacts/`\n  tree; it reports `MISSING: pg18-arm64` for exactly the v1.4.0\n  failure mode and passes once all four zips exist.",
          "timestamp": "2026-08-25T20:29:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/648b25c57f91635341fac01676c015405665d2bb"
        },
        "date": 1788247729372,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2566.402455,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.39,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4440.321739,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.45,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6816.765083,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.587,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7926.388245,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.009,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a8174dc86fa032e300332e655b42467785b9b993",
          "message": "Add per-index compaction controls (#475)\n\n## Summary\n\nExpose scheduler-independent SQL controls for inspecting and compacting\none\nBM25 index. This layer makes compaction usable by administrators and\nfuture\nscheduler adapters without introducing a dependency on pg_durable or any\nother job runner.\n\n## Why\n\nThe storage layer compacts automatically during a spill, but background\nworkers and operators need a stable way to inspect the segment layout\nand\nwork off outstanding compaction in bounded transactions. Those entry\npoints must preserve the same\ncapacity, locking, ownership, recovery, and relation-lifecycle\nguarantees as\ninline compaction.\n\n## APIs\n\n- `bm25_level_counts(regclass)` returns the persisted segment count for\neach\n  of the eight LSM levels.\n- `bm25_needs_compaction(regclass)` reports whether any level holds at\nleast\n  `segments_per_level` segments.\n- `bm25_compact(regclass)` runs compaction passes to completion under\none\n  per-index exclusive lock.\n- `bm25_compact_step(regclass)` runs at most one pass and reports\nwhether one\n  ran, allowing callers to split a cascade across transactions.\n\n## One pass, one publication\n\nBoth mutating functions drive the size-bounded engine from #474 through\na new\n`tp_compact_step`, so the stepped and full paths cannot diverge in\ncapacity\nchecking or level selection.\n\nA pass is the engine's unit of work and of publication. The planner\npicks the\nlowest triggered level, groups its segments into batches that fit\n`max_segment_size`, and recursively plans whatever additional compaction\nis\nneeded to make room at the destination levels. The whole plan is\nvalidated\nagainst the per-level segment capacity before any output is merged, and\nevery\noutput a pass produces becomes visible in one metapage update, so a pass\nthat\nfails leaves the segment layout it started from. That is what makes\nstopping\nbetween passes safe, and it is why `bm25_compact()` and repeated\n`bm25_compact_step()` calls converge on the same layout.\n\nThe guarantee covers the visible layout, not every physical page: a pass\ndrains the deferred-free tombstone chain before planning and merges its\noutputs before publishing, so a failed pass can leave pages reclaimed\nand\nunpublished output pages allocated but unreachable. `VACUUM` does not\nrecover\nthose — it reclaims dead memtable pages and past-horizon tombstones, not\npages\na failed pass never linked — so `REINDEX` is the remedy. A published\npass is a\nphysical change and is **not undone by `ROLLBACK`**.\n\nA pass is not a bounded amount of work, and neither function is\ncancellable\nwhile one runs: holding an `LWLock` also holds off interrupts.\n\n## Not rewriting what cannot be combined\n\nBatching is greedy over a head prefix of the level, and a batch that\nends up\nholding a single segment combines nothing: merging it rewrites the whole\nsegment to produce a segment of the same size. Spills prepend, so a\nlevel\nreads newest-first and its oldest, largest runs — the ones already past\n`max_segment_size` — sit at the tail. One pairable pair at the head of a\nlevel\ntherefore authorized rewriting every over-budget segment behind it.\n\nA pass now hands the trailing run of single-segment batches back to the\nlevel\nbefore planning further, and leaves those segments where they are, at\nthe\nlevel they were already on. That is cheap precisely because the\nselection is a\nhead prefix: the chain behind it is untouched, so returning segments is\njust\nmoving the level's head pointer back, and nothing on disk changes.\nCopy-on-write is preserved — no segment header is patched, which is what\nmakes\na failed pass leave the old layout intact, and those writes would not\nfit\nalongside the metapage update that publishes the pass in any case.\n\nTwo limits are deliberate. A single-segment batch in the *middle* of a\nprefix\nis still rewritten, because excising one would mean repointing its\npredecessor. And the trim applies only to the level a pass chose to\ncompact:\nin the capacity recourse a pass compacts a level to make room for its\nown\noutput, and there promoting a single-segment batch is what makes that\nroom, so\nhanding those back would leave the level exactly as full and turn a\nwasteful\npass into a failed one.\n\nOn a level holding a 2MB over-budget run behind two small segments, a\npass\npreviously copied the run to a fresh block and grew the index by 2.2MB;\nit now\nmerges only the pair and grows it by 32KB.\n\n## The top level is not a wall\n\nPreviously the engine treated L7 as terminal: it was never a compaction\ncandidate, so a pass that wanted to promote a run out of a full L6 into\na full\nL7 had no way to make room and planning failed with `bm25 segment count\nlimit\nreached at level 7`. Because nothing could ever reduce L7, that error\nwas a\none-way ratchet — an index that reached it could not compact again.\n\nThis PR makes the top level an ordinary level. A run that would promote\npast\nit stays there and the level compacts into itself under the same size\nbudget,\nso its count is always reducible and it needs no special ceiling. The\ncapacity\ncheck now applies one rule everywhere: a level is over capacity only\nwhen it\nalso holds too few segments to compact. `bm25_needs_compaction()` counts\nevery\nlevel to match.\n\nA level is a hybrid rank, not a pure size class: a pass places its\noutput at\nwhichever is higher, the output's size class or one level above its\nsources.\nThe forced promotion is what drains a level to zero instead of rewriting\nthe\nsame segments in place, so it stays.\n\nA level's ceiling is `8MB * segments_per_level^level`: `tp_size_class()`\nscales by the session's `pg_textsearch.segments_per_level`, which ranges\nfrom\n2 to 64, so the ladder's shape is not fixed. At the default\nfanout of 8 the L3 ceiling is 4096MB and `max_segment_size` caps a\ncombined\nsegment at 4095MB, so under default settings no merge emits a segment\nabove\nsize class 3 and L4 through L7 are reached only by promotion — but that\nis a\nproperty of the default, not of the design. At fanout 2 the L6 ceiling\nis\n512MB and a 4095MB output lands at L7 on size alone. `max_segment_size`\nalso\nbounds only segments a pass *combines*; a larger existing segment stays\na\nvalid uncombinable singleton, so a segment at any level may exceed it.\n\"Uncombinable\" is the property that it cannot be combined any further,\nnot\nthat it cannot be split.\n\n## Safety and behavior\n\n- Both mutating APIs require ownership of the physical BM25 index, and\nrecheck it after opening the relation because `ALTER OWNER` can complete\n  while a caller waits for the lock.\n- Partitioned parent indexes are rejected because they have no physical\nindex\n  storage; callers operate on each partition's index instead.\n- Permanent and unlogged indexes cannot be compacted in read-only\n  transactions, and no index can be compacted during recovery.\n- A backend may compact its own temporary index in a read-only\ntransaction.\n- `bm25_needs_compaction()` is derived from level counts alone and is\ntherefore advisory: it answers \"is any level at its segment threshold\",\nnot\n\"is there work to do\". A level whose every candidate group already\nexceeds\n`max_segment_size` is not carrying compaction debt — no pass would\nreduce\nit — but a count-only signal cannot tell the two apart, so it reports\ntrue\nwhile `bm25_compact_step()` returns false. It does **not** go false on\nsuch\nan index, so it must not be used on its own as a loop or retry\ncondition;\n  drive the loop from `bm25_compact_step()`'s return value instead.\n- `bm25_level_counts()` is `PARALLEL RESTRICTED` because it opens the\nindex\nrelation, which may be a local temporary index.\n`bm25_needs_compaction()`\n  is `VOLATILE` and `STRICT` because it reads live metapage state.\n- Fresh-install and upgrade SQL expose the same functions and\nprivileges.\n\n## Test coverage\n\nRegression coverage exercises threshold detection, full and stepped\ncascades and\ntheir convergence, ownership checks, partitioned and temporary\nrelations,\nread-only and recovery restrictions, and top-level behavior. New\ncoverage\npins the advisory pairing — full level reported, pass declined, full\ncompaction a terminating no-op — and that `ROLLBACK` does not undo a\npublished pass. Those\ntests record the contract; they do not prevent a caller from misusing\nit, so a\nscheduler that loops on `bm25_needs_compaction()` alone will still spin.\nA\nsource guard preserves the ownership check ordering around\n`relation_open`.\nBoth new shell tests run in the blocking CI shell-test step.\n\n`compaction_terminal` now asserts a deep cascade drains to a single\ntop-level\nsegment and settles, and that lower-level debt beside an occupied top\nlevel\nstill compacts with every document preserved. It was verified to fail\nwithout\nthe engine change.\n\n`force_merge.sql`'s `force_l7_multiple` fixture built two top-level\nsegments\nonly because the top level never compacted. It is renamed\n`force_l7_deep` and\nretargeted at the property that now holds: a deeper cascade still\nsettles at\none top-level segment. Multi-segment force merge stays covered by\n`force_l7_mixed`, whose post-merge assertion is tightened from \"the\nsegment\ncount did not increase\" — which a no-op would satisfy — to the exact\ncombined\nlayout.\n\n`compaction_uncombinable_tail` builds a level holding a 2MB over-budget\nrun\nbehind two small segments and asserts that compacting it merges only the\npair:\nthe run keeps its level rather than being promoted, and the index grows\nby far\nless than the run's size. It was verified to fail on both assertions\nwithout\nthe engine change.\n\n## Stack position\n\nThis is the second independently reviewable layer of GitHub stack #479.\nIt\nbuilds on the size-bounded engine in #474; later layers add transaction\ndispatch and optional scheduler integration.",
          "timestamp": "2026-09-01T23:23:31Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a8174dc86fa032e300332e655b42467785b9b993"
        },
        "date": 1788334181138,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2391.832283,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.418,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4298.975613,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.465,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6542.356651,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.611,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7537.50946,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.061,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a8174dc86fa032e300332e655b42467785b9b993",
          "message": "Add per-index compaction controls (#475)\n\n## Summary\n\nExpose scheduler-independent SQL controls for inspecting and compacting\none\nBM25 index. This layer makes compaction usable by administrators and\nfuture\nscheduler adapters without introducing a dependency on pg_durable or any\nother job runner.\n\n## Why\n\nThe storage layer compacts automatically during a spill, but background\nworkers and operators need a stable way to inspect the segment layout\nand\nwork off outstanding compaction in bounded transactions. Those entry\npoints must preserve the same\ncapacity, locking, ownership, recovery, and relation-lifecycle\nguarantees as\ninline compaction.\n\n## APIs\n\n- `bm25_level_counts(regclass)` returns the persisted segment count for\neach\n  of the eight LSM levels.\n- `bm25_needs_compaction(regclass)` reports whether any level holds at\nleast\n  `segments_per_level` segments.\n- `bm25_compact(regclass)` runs compaction passes to completion under\none\n  per-index exclusive lock.\n- `bm25_compact_step(regclass)` runs at most one pass and reports\nwhether one\n  ran, allowing callers to split a cascade across transactions.\n\n## One pass, one publication\n\nBoth mutating functions drive the size-bounded engine from #474 through\na new\n`tp_compact_step`, so the stepped and full paths cannot diverge in\ncapacity\nchecking or level selection.\n\nA pass is the engine's unit of work and of publication. The planner\npicks the\nlowest triggered level, groups its segments into batches that fit\n`max_segment_size`, and recursively plans whatever additional compaction\nis\nneeded to make room at the destination levels. The whole plan is\nvalidated\nagainst the per-level segment capacity before any output is merged, and\nevery\noutput a pass produces becomes visible in one metapage update, so a pass\nthat\nfails leaves the segment layout it started from. That is what makes\nstopping\nbetween passes safe, and it is why `bm25_compact()` and repeated\n`bm25_compact_step()` calls converge on the same layout.\n\nThe guarantee covers the visible layout, not every physical page: a pass\ndrains the deferred-free tombstone chain before planning and merges its\noutputs before publishing, so a failed pass can leave pages reclaimed\nand\nunpublished output pages allocated but unreachable. `VACUUM` does not\nrecover\nthose — it reclaims dead memtable pages and past-horizon tombstones, not\npages\na failed pass never linked — so `REINDEX` is the remedy. A published\npass is a\nphysical change and is **not undone by `ROLLBACK`**.\n\nA pass is not a bounded amount of work, and neither function is\ncancellable\nwhile one runs: holding an `LWLock` also holds off interrupts.\n\n## Not rewriting what cannot be combined\n\nBatching is greedy over a head prefix of the level, and a batch that\nends up\nholding a single segment combines nothing: merging it rewrites the whole\nsegment to produce a segment of the same size. Spills prepend, so a\nlevel\nreads newest-first and its oldest, largest runs — the ones already past\n`max_segment_size` — sit at the tail. One pairable pair at the head of a\nlevel\ntherefore authorized rewriting every over-budget segment behind it.\n\nA pass now hands the trailing run of single-segment batches back to the\nlevel\nbefore planning further, and leaves those segments where they are, at\nthe\nlevel they were already on. That is cheap precisely because the\nselection is a\nhead prefix: the chain behind it is untouched, so returning segments is\njust\nmoving the level's head pointer back, and nothing on disk changes.\nCopy-on-write is preserved — no segment header is patched, which is what\nmakes\na failed pass leave the old layout intact, and those writes would not\nfit\nalongside the metapage update that publishes the pass in any case.\n\nTwo limits are deliberate. A single-segment batch in the *middle* of a\nprefix\nis still rewritten, because excising one would mean repointing its\npredecessor. And the trim applies only to the level a pass chose to\ncompact:\nin the capacity recourse a pass compacts a level to make room for its\nown\noutput, and there promoting a single-segment batch is what makes that\nroom, so\nhanding those back would leave the level exactly as full and turn a\nwasteful\npass into a failed one.\n\nOn a level holding a 2MB over-budget run behind two small segments, a\npass\npreviously copied the run to a fresh block and grew the index by 2.2MB;\nit now\nmerges only the pair and grows it by 32KB.\n\n## The top level is not a wall\n\nPreviously the engine treated L7 as terminal: it was never a compaction\ncandidate, so a pass that wanted to promote a run out of a full L6 into\na full\nL7 had no way to make room and planning failed with `bm25 segment count\nlimit\nreached at level 7`. Because nothing could ever reduce L7, that error\nwas a\none-way ratchet — an index that reached it could not compact again.\n\nThis PR makes the top level an ordinary level. A run that would promote\npast\nit stays there and the level compacts into itself under the same size\nbudget,\nso its count is always reducible and it needs no special ceiling. The\ncapacity\ncheck now applies one rule everywhere: a level is over capacity only\nwhen it\nalso holds too few segments to compact. `bm25_needs_compaction()` counts\nevery\nlevel to match.\n\nA level is a hybrid rank, not a pure size class: a pass places its\noutput at\nwhichever is higher, the output's size class or one level above its\nsources.\nThe forced promotion is what drains a level to zero instead of rewriting\nthe\nsame segments in place, so it stays.\n\nA level's ceiling is `8MB * segments_per_level^level`: `tp_size_class()`\nscales by the session's `pg_textsearch.segments_per_level`, which ranges\nfrom\n2 to 64, so the ladder's shape is not fixed. At the default\nfanout of 8 the L3 ceiling is 4096MB and `max_segment_size` caps a\ncombined\nsegment at 4095MB, so under default settings no merge emits a segment\nabove\nsize class 3 and L4 through L7 are reached only by promotion — but that\nis a\nproperty of the default, not of the design. At fanout 2 the L6 ceiling\nis\n512MB and a 4095MB output lands at L7 on size alone. `max_segment_size`\nalso\nbounds only segments a pass *combines*; a larger existing segment stays\na\nvalid uncombinable singleton, so a segment at any level may exceed it.\n\"Uncombinable\" is the property that it cannot be combined any further,\nnot\nthat it cannot be split.\n\n## Safety and behavior\n\n- Both mutating APIs require ownership of the physical BM25 index, and\nrecheck it after opening the relation because `ALTER OWNER` can complete\n  while a caller waits for the lock.\n- Partitioned parent indexes are rejected because they have no physical\nindex\n  storage; callers operate on each partition's index instead.\n- Permanent and unlogged indexes cannot be compacted in read-only\n  transactions, and no index can be compacted during recovery.\n- A backend may compact its own temporary index in a read-only\ntransaction.\n- `bm25_needs_compaction()` is derived from level counts alone and is\ntherefore advisory: it answers \"is any level at its segment threshold\",\nnot\n\"is there work to do\". A level whose every candidate group already\nexceeds\n`max_segment_size` is not carrying compaction debt — no pass would\nreduce\nit — but a count-only signal cannot tell the two apart, so it reports\ntrue\nwhile `bm25_compact_step()` returns false. It does **not** go false on\nsuch\nan index, so it must not be used on its own as a loop or retry\ncondition;\n  drive the loop from `bm25_compact_step()`'s return value instead.\n- `bm25_level_counts()` is `PARALLEL RESTRICTED` because it opens the\nindex\nrelation, which may be a local temporary index.\n`bm25_needs_compaction()`\n  is `VOLATILE` and `STRICT` because it reads live metapage state.\n- Fresh-install and upgrade SQL expose the same functions and\nprivileges.\n\n## Test coverage\n\nRegression coverage exercises threshold detection, full and stepped\ncascades and\ntheir convergence, ownership checks, partitioned and temporary\nrelations,\nread-only and recovery restrictions, and top-level behavior. New\ncoverage\npins the advisory pairing — full level reported, pass declined, full\ncompaction a terminating no-op — and that `ROLLBACK` does not undo a\npublished pass. Those\ntests record the contract; they do not prevent a caller from misusing\nit, so a\nscheduler that loops on `bm25_needs_compaction()` alone will still spin.\nA\nsource guard preserves the ownership check ordering around\n`relation_open`.\nBoth new shell tests run in the blocking CI shell-test step.\n\n`compaction_terminal` now asserts a deep cascade drains to a single\ntop-level\nsegment and settles, and that lower-level debt beside an occupied top\nlevel\nstill compacts with every document preserved. It was verified to fail\nwithout\nthe engine change.\n\n`force_merge.sql`'s `force_l7_multiple` fixture built two top-level\nsegments\nonly because the top level never compacted. It is renamed\n`force_l7_deep` and\nretargeted at the property that now holds: a deeper cascade still\nsettles at\none top-level segment. Multi-segment force merge stays covered by\n`force_l7_mixed`, whose post-merge assertion is tightened from \"the\nsegment\ncount did not increase\" — which a no-op would satisfy — to the exact\ncombined\nlayout.\n\n`compaction_uncombinable_tail` builds a level holding a 2MB over-budget\nrun\nbehind two small segments and asserts that compacting it merges only the\npair:\nthe run keeps its level rather than being promoted, and the index grows\nby far\nless than the run's size. It was verified to fail on both assertions\nwithout\nthe engine change.\n\n## Stack position\n\nThis is the second independently reviewable layer of GitHub stack #479.\nIt\nbuilds on the size-bounded engine in #474; later layers add transaction\ndispatch and optional scheduler integration.",
          "timestamp": "2026-09-01T23:23:31Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a8174dc86fa032e300332e655b42467785b9b993"
        },
        "date": 1788420520107,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2422.927482,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.413,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4224.608423,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.473,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6509.031487,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.615,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7604.059961,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.052,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f940210f9a7761529fab1cf85fc10e5d70699f0b",
          "message": "Dispatch compaction requests at commit (#477)\n\n## Summary\n\nAdd scheduler-neutral transaction dispatch for background compaction. A\nspill\nthat leaves a level at the compaction threshold can record a request and\ninvoke a configured callback at the transaction boundary, instead of\nrunning\nthe cascade inline. pg_textsearch links against no scheduler to do it.\n\n## Why\n\nInline compaction charges its full cost to whichever transaction happens\nto\ncross a spill threshold, showing up as an unpredictable latency spike on\nan\nordinary `INSERT`. This adds a handoff point so a deployment can move\nthat\nwork to its own job runner. Inline stays the default.\n\n## Configuration\n\nThe policy is a per-index option.\n\n- `compaction`\n  - `inline` (default) — today's synchronous compaction, unchanged.\n  - `background` — record one request per affected index, dispatch at\n    pre-commit.\n  - `off` — leave the debt for an explicit caller.\n\n  Alterable with `ALTER INDEX ... SET (compaction = ...)` under\n  `ShareUpdateExclusiveLock`; the value is read after each spill.\n\n- `pg_textsearch.compaction_request_function` (`PGC_SUSET`) — a\n**schema-qualified** function name taking one `regclass`; its return\nvalue\nis ignored. Existence is checked at dispatch, not at `SET` time, so the\n  scheduler can be installed after the setting.\n\nQualification is required, not merely recommended: a one-part name\nresolves\nthrough the committing backend's `search_path`, and the callback then\nruns\n  as that backend's user with no privilege switch. The subtransaction\n  rollback does not undo that.\n\n## Behavior\n\nRequests are backend-local, deduplicated by index, and held in\n`TopTransactionContext`, so PostgreSQL frees them at commit, prepare,\nand\nabort alike rather than a transaction callback having to discard them at\neach\nof those points. That context outlives subtransactions, which is what\nmakes a\nrolled-back savepoint still dispatch — matching the spill it recorded,\nwhich\nalso survives. Pending OIDs are revalidated against the transaction's\nfinal\ncatalog state, so an index dropped later in the same transaction is\nskipped.\n\nTwo-phase transactions consequently dispatch nothing and keep their\ndebt,\nwithout any code to make that happen: `PREPARE TRANSACTION` frees the\npending\nlist along with the rest of the transaction's memory. `PRE_PREPARE` and\n`PREPARE` remain no-ops, unchanged from main.\n\n`background` compacts inline wherever the request could not be handed\noff,\nsince the alternative is to record one and discard it, stranding debt\nthe\nspill already committed:\n\n- **Temporary indexes**, which no other backend can open.\n- **Autovacuum**, which must not execute arbitrary user SQL.\n- **A spill caused by the callback itself**, whose request would land in\na\n  list the running dispatch has stopped reading.\n- **`CREATE INDEX`**, until the build commits.\n\n`off` is honored in all of these.\n\nLookup and callback failures raise a `WARNING` and leave the writer\nintact.\nCancellation and shutdown errors are rethrown, so a callback that\ncancels the\nbackend fails the commit it was invoked from.\n\n`tp_compaction_needed()` shares `tp_compaction_candidate()` with the\nplanner\nso it cannot drift from `bm25_needs_compaction()`, and carries the same\nadvisory caveat: a level whose segments all exceed `max_segment_size`\nreports\nas full even though no pass can reduce it. Such an index re-requests on\nevery\nspill and its scheduler finds nothing to do.\n\n### The callback's transactional effects are rolled back\n\nEach callback runs inside an internal subtransaction that is rolled back\nafter it returns, on success as well as on failure. **Only effects that\noutlive a subtransaction abort survive** — a sequence advance, or\nsubmission\nto a facility that does not keep its queue in transactional heap\nstorage. A\nscheduler that enqueues with a plain `INSERT` will see that row\ndisappear.\n\nThis is deliberate: the callback runs at pre-commit inside someone\nelse's\ntransaction and must not leave partial state behind when it errors. The\ntest\npins both halves — the callback demonstrably runs (its `nextval` is\nobserved)\nwhile its insert is discarded (`callback_local_rows = 0`).\n\n### `off` requires an external driver\n\nWith `compaction = 'off'` and no explicit caller, segments accumulate\nuntil a\nlevel reaches the per-level cap of 65535, after which spills fail with\n`bm25\nsegment count limit reached`. That cap is a backstop against silent\nunbounded\ngrowth, not a safe operating point: query performance degrades long\nbefore\nit. `off` is for deployments that drive `bm25_compact()` themselves.\n\n## Also in this PR\n\nTwo robustness fixes in the pre-commit path this change extends, in\ntheir own\ncommit:\n\n- `tp_get_local_index_state` and `tp_bulk_load_spill_check` caught a\nfailed\n`index_open` with `PG_CATCH` + `FlushErrorState` and continued.\nSwallowing\nan error without rolling back to a subtransaction leaves transaction\nstate\n  undefined; both now use `try_index_open`.\n- `tp_bulk_load_spill_check` took the per-index LWLock *before* opening\nthe\n  relation, putting catalog access and a potential heavyweight lock wait\n  inside the per-index lock ordering domain. It now opens first.\n\n## Documentation\n\nThe README documents `compaction` alongside the other index options, and\nits\nbackground-compaction section covers the inline fallbacks, how two-phase\ntransactions behave, the rollback constraint, and what `off` costs.\n`CLAUDE.md` and\n`docs/background_compaction.md` match.\n\n## Test coverage\n\n`test/sql/compaction_request.sql` covers the option and its `ALTER\nINDEX`\npath, callback-name validation, deduplication, abort and subtransaction\ncleanup, catalog revalidation, callback removal, callback failure,\ncancellation, temporary indexes, reentrancy, and both the final build\nbatch\nand `CREATE INDEX` under `off`.\n\nSeveral assertions are built to fail if the mechanism they describe were\nremoved:\n\n- A same-named function in an earlier schema on `search_path` is proven\n*not*\n  to be reached, so qualification is tested rather than asserted.\n- Replacement is tested by renaming the original away and creating a\ndifferent function under the same name, so a cached OID would still\nreach\n  the original. Replacing a body in place proves nothing, since\n  `CREATE OR REPLACE` preserves the OID.\n- Below-threshold spills are asserted to dispatch nothing, catching a\n  regression that dispatched on every spill rather than on real debt.\n- The abort case interposes a transaction before reading the counter, so\na\n  request that leaked past the abort is visible.\n\n`test/scripts/compaction_request_source.sh` guards the source-level\ninvariants the SQL suite cannot observe, including the memory context\nthe\npending list is allocated in — the property that makes the\ntransaction-end\nbehavior automatic. Both source guards now gate `installcheck` and\n`test-local`, not just `make test`.\n\n## Stack position\n\nThird layer of the background-compaction stack. It intentionally\ncontains no\npg_durable dependency; #476 supplies the optional adapter.",
          "timestamp": "2026-09-03T16:28:19Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f940210f9a7761529fab1cf85fc10e5d70699f0b"
        },
        "date": 1788506892111,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2368.685674,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.422,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4206.221315,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.475,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6469.513987,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.618,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7861.312084,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.018,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f940210f9a7761529fab1cf85fc10e5d70699f0b",
          "message": "Dispatch compaction requests at commit (#477)\n\n## Summary\n\nAdd scheduler-neutral transaction dispatch for background compaction. A\nspill\nthat leaves a level at the compaction threshold can record a request and\ninvoke a configured callback at the transaction boundary, instead of\nrunning\nthe cascade inline. pg_textsearch links against no scheduler to do it.\n\n## Why\n\nInline compaction charges its full cost to whichever transaction happens\nto\ncross a spill threshold, showing up as an unpredictable latency spike on\nan\nordinary `INSERT`. This adds a handoff point so a deployment can move\nthat\nwork to its own job runner. Inline stays the default.\n\n## Configuration\n\nThe policy is a per-index option.\n\n- `compaction`\n  - `inline` (default) — today's synchronous compaction, unchanged.\n  - `background` — record one request per affected index, dispatch at\n    pre-commit.\n  - `off` — leave the debt for an explicit caller.\n\n  Alterable with `ALTER INDEX ... SET (compaction = ...)` under\n  `ShareUpdateExclusiveLock`; the value is read after each spill.\n\n- `pg_textsearch.compaction_request_function` (`PGC_SUSET`) — a\n**schema-qualified** function name taking one `regclass`; its return\nvalue\nis ignored. Existence is checked at dispatch, not at `SET` time, so the\n  scheduler can be installed after the setting.\n\nQualification is required, not merely recommended: a one-part name\nresolves\nthrough the committing backend's `search_path`, and the callback then\nruns\n  as that backend's user with no privilege switch. The subtransaction\n  rollback does not undo that.\n\n## Behavior\n\nRequests are backend-local, deduplicated by index, and held in\n`TopTransactionContext`, so PostgreSQL frees them at commit, prepare,\nand\nabort alike rather than a transaction callback having to discard them at\neach\nof those points. That context outlives subtransactions, which is what\nmakes a\nrolled-back savepoint still dispatch — matching the spill it recorded,\nwhich\nalso survives. Pending OIDs are revalidated against the transaction's\nfinal\ncatalog state, so an index dropped later in the same transaction is\nskipped.\n\nTwo-phase transactions consequently dispatch nothing and keep their\ndebt,\nwithout any code to make that happen: `PREPARE TRANSACTION` frees the\npending\nlist along with the rest of the transaction's memory. `PRE_PREPARE` and\n`PREPARE` remain no-ops, unchanged from main.\n\n`background` compacts inline wherever the request could not be handed\noff,\nsince the alternative is to record one and discard it, stranding debt\nthe\nspill already committed:\n\n- **Temporary indexes**, which no other backend can open.\n- **Autovacuum**, which must not execute arbitrary user SQL.\n- **A spill caused by the callback itself**, whose request would land in\na\n  list the running dispatch has stopped reading.\n- **`CREATE INDEX`**, until the build commits.\n\n`off` is honored in all of these.\n\nLookup and callback failures raise a `WARNING` and leave the writer\nintact.\nCancellation and shutdown errors are rethrown, so a callback that\ncancels the\nbackend fails the commit it was invoked from.\n\n`tp_compaction_needed()` shares `tp_compaction_candidate()` with the\nplanner\nso it cannot drift from `bm25_needs_compaction()`, and carries the same\nadvisory caveat: a level whose segments all exceed `max_segment_size`\nreports\nas full even though no pass can reduce it. Such an index re-requests on\nevery\nspill and its scheduler finds nothing to do.\n\n### The callback's transactional effects are rolled back\n\nEach callback runs inside an internal subtransaction that is rolled back\nafter it returns, on success as well as on failure. **Only effects that\noutlive a subtransaction abort survive** — a sequence advance, or\nsubmission\nto a facility that does not keep its queue in transactional heap\nstorage. A\nscheduler that enqueues with a plain `INSERT` will see that row\ndisappear.\n\nThis is deliberate: the callback runs at pre-commit inside someone\nelse's\ntransaction and must not leave partial state behind when it errors. The\ntest\npins both halves — the callback demonstrably runs (its `nextval` is\nobserved)\nwhile its insert is discarded (`callback_local_rows = 0`).\n\n### `off` requires an external driver\n\nWith `compaction = 'off'` and no explicit caller, segments accumulate\nuntil a\nlevel reaches the per-level cap of 65535, after which spills fail with\n`bm25\nsegment count limit reached`. That cap is a backstop against silent\nunbounded\ngrowth, not a safe operating point: query performance degrades long\nbefore\nit. `off` is for deployments that drive `bm25_compact()` themselves.\n\n## Also in this PR\n\nTwo robustness fixes in the pre-commit path this change extends, in\ntheir own\ncommit:\n\n- `tp_get_local_index_state` and `tp_bulk_load_spill_check` caught a\nfailed\n`index_open` with `PG_CATCH` + `FlushErrorState` and continued.\nSwallowing\nan error without rolling back to a subtransaction leaves transaction\nstate\n  undefined; both now use `try_index_open`.\n- `tp_bulk_load_spill_check` took the per-index LWLock *before* opening\nthe\n  relation, putting catalog access and a potential heavyweight lock wait\n  inside the per-index lock ordering domain. It now opens first.\n\n## Documentation\n\nThe README documents `compaction` alongside the other index options, and\nits\nbackground-compaction section covers the inline fallbacks, how two-phase\ntransactions behave, the rollback constraint, and what `off` costs.\n`CLAUDE.md` and\n`docs/background_compaction.md` match.\n\n## Test coverage\n\n`test/sql/compaction_request.sql` covers the option and its `ALTER\nINDEX`\npath, callback-name validation, deduplication, abort and subtransaction\ncleanup, catalog revalidation, callback removal, callback failure,\ncancellation, temporary indexes, reentrancy, and both the final build\nbatch\nand `CREATE INDEX` under `off`.\n\nSeveral assertions are built to fail if the mechanism they describe were\nremoved:\n\n- A same-named function in an earlier schema on `search_path` is proven\n*not*\n  to be reached, so qualification is tested rather than asserted.\n- Replacement is tested by renaming the original away and creating a\ndifferent function under the same name, so a cached OID would still\nreach\n  the original. Replacing a body in place proves nothing, since\n  `CREATE OR REPLACE` preserves the OID.\n- Below-threshold spills are asserted to dispatch nothing, catching a\n  regression that dispatched on every spill rather than on real debt.\n- The abort case interposes a transaction before reading the counter, so\na\n  request that leaked past the abort is visible.\n\n`test/scripts/compaction_request_source.sh` guards the source-level\ninvariants the SQL suite cannot observe, including the memory context\nthe\npending list is allocated in — the property that makes the\ntransaction-end\nbehavior automatic. Both source guards now gate `installcheck` and\n`test-local`, not just `make test`.\n\n## Stack position\n\nThird layer of the background-compaction stack. It intentionally\ncontains no\npg_durable dependency; #476 supplies the optional adapter.",
          "timestamp": "2026-09-03T16:28:19Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f940210f9a7761529fab1cf85fc10e5d70699f0b"
        },
        "date": 1788593085684,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2482.154846,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.403,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4620.349579,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.433,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6803.514657,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.588,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8855.395484,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.903,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f940210f9a7761529fab1cf85fc10e5d70699f0b",
          "message": "Dispatch compaction requests at commit (#477)\n\n## Summary\n\nAdd scheduler-neutral transaction dispatch for background compaction. A\nspill\nthat leaves a level at the compaction threshold can record a request and\ninvoke a configured callback at the transaction boundary, instead of\nrunning\nthe cascade inline. pg_textsearch links against no scheduler to do it.\n\n## Why\n\nInline compaction charges its full cost to whichever transaction happens\nto\ncross a spill threshold, showing up as an unpredictable latency spike on\nan\nordinary `INSERT`. This adds a handoff point so a deployment can move\nthat\nwork to its own job runner. Inline stays the default.\n\n## Configuration\n\nThe policy is a per-index option.\n\n- `compaction`\n  - `inline` (default) — today's synchronous compaction, unchanged.\n  - `background` — record one request per affected index, dispatch at\n    pre-commit.\n  - `off` — leave the debt for an explicit caller.\n\n  Alterable with `ALTER INDEX ... SET (compaction = ...)` under\n  `ShareUpdateExclusiveLock`; the value is read after each spill.\n\n- `pg_textsearch.compaction_request_function` (`PGC_SUSET`) — a\n**schema-qualified** function name taking one `regclass`; its return\nvalue\nis ignored. Existence is checked at dispatch, not at `SET` time, so the\n  scheduler can be installed after the setting.\n\nQualification is required, not merely recommended: a one-part name\nresolves\nthrough the committing backend's `search_path`, and the callback then\nruns\n  as that backend's user with no privilege switch. The subtransaction\n  rollback does not undo that.\n\n## Behavior\n\nRequests are backend-local, deduplicated by index, and held in\n`TopTransactionContext`, so PostgreSQL frees them at commit, prepare,\nand\nabort alike rather than a transaction callback having to discard them at\neach\nof those points. That context outlives subtransactions, which is what\nmakes a\nrolled-back savepoint still dispatch — matching the spill it recorded,\nwhich\nalso survives. Pending OIDs are revalidated against the transaction's\nfinal\ncatalog state, so an index dropped later in the same transaction is\nskipped.\n\nTwo-phase transactions consequently dispatch nothing and keep their\ndebt,\nwithout any code to make that happen: `PREPARE TRANSACTION` frees the\npending\nlist along with the rest of the transaction's memory. `PRE_PREPARE` and\n`PREPARE` remain no-ops, unchanged from main.\n\n`background` compacts inline wherever the request could not be handed\noff,\nsince the alternative is to record one and discard it, stranding debt\nthe\nspill already committed:\n\n- **Temporary indexes**, which no other backend can open.\n- **Autovacuum**, which must not execute arbitrary user SQL.\n- **A spill caused by the callback itself**, whose request would land in\na\n  list the running dispatch has stopped reading.\n- **`CREATE INDEX`**, until the build commits.\n\n`off` is honored in all of these.\n\nLookup and callback failures raise a `WARNING` and leave the writer\nintact.\nCancellation and shutdown errors are rethrown, so a callback that\ncancels the\nbackend fails the commit it was invoked from.\n\n`tp_compaction_needed()` shares `tp_compaction_candidate()` with the\nplanner\nso it cannot drift from `bm25_needs_compaction()`, and carries the same\nadvisory caveat: a level whose segments all exceed `max_segment_size`\nreports\nas full even though no pass can reduce it. Such an index re-requests on\nevery\nspill and its scheduler finds nothing to do.\n\n### The callback's transactional effects are rolled back\n\nEach callback runs inside an internal subtransaction that is rolled back\nafter it returns, on success as well as on failure. **Only effects that\noutlive a subtransaction abort survive** — a sequence advance, or\nsubmission\nto a facility that does not keep its queue in transactional heap\nstorage. A\nscheduler that enqueues with a plain `INSERT` will see that row\ndisappear.\n\nThis is deliberate: the callback runs at pre-commit inside someone\nelse's\ntransaction and must not leave partial state behind when it errors. The\ntest\npins both halves — the callback demonstrably runs (its `nextval` is\nobserved)\nwhile its insert is discarded (`callback_local_rows = 0`).\n\n### `off` requires an external driver\n\nWith `compaction = 'off'` and no explicit caller, segments accumulate\nuntil a\nlevel reaches the per-level cap of 65535, after which spills fail with\n`bm25\nsegment count limit reached`. That cap is a backstop against silent\nunbounded\ngrowth, not a safe operating point: query performance degrades long\nbefore\nit. `off` is for deployments that drive `bm25_compact()` themselves.\n\n## Also in this PR\n\nTwo robustness fixes in the pre-commit path this change extends, in\ntheir own\ncommit:\n\n- `tp_get_local_index_state` and `tp_bulk_load_spill_check` caught a\nfailed\n`index_open` with `PG_CATCH` + `FlushErrorState` and continued.\nSwallowing\nan error without rolling back to a subtransaction leaves transaction\nstate\n  undefined; both now use `try_index_open`.\n- `tp_bulk_load_spill_check` took the per-index LWLock *before* opening\nthe\n  relation, putting catalog access and a potential heavyweight lock wait\n  inside the per-index lock ordering domain. It now opens first.\n\n## Documentation\n\nThe README documents `compaction` alongside the other index options, and\nits\nbackground-compaction section covers the inline fallbacks, how two-phase\ntransactions behave, the rollback constraint, and what `off` costs.\n`CLAUDE.md` and\n`docs/background_compaction.md` match.\n\n## Test coverage\n\n`test/sql/compaction_request.sql` covers the option and its `ALTER\nINDEX`\npath, callback-name validation, deduplication, abort and subtransaction\ncleanup, catalog revalidation, callback removal, callback failure,\ncancellation, temporary indexes, reentrancy, and both the final build\nbatch\nand `CREATE INDEX` under `off`.\n\nSeveral assertions are built to fail if the mechanism they describe were\nremoved:\n\n- A same-named function in an earlier schema on `search_path` is proven\n*not*\n  to be reached, so qualification is tested rather than asserted.\n- Replacement is tested by renaming the original away and creating a\ndifferent function under the same name, so a cached OID would still\nreach\n  the original. Replacing a body in place proves nothing, since\n  `CREATE OR REPLACE` preserves the OID.\n- Below-threshold spills are asserted to dispatch nothing, catching a\n  regression that dispatched on every spill rather than on real debt.\n- The abort case interposes a transaction before reading the counter, so\na\n  request that leaked past the abort is visible.\n\n`test/scripts/compaction_request_source.sh` guards the source-level\ninvariants the SQL suite cannot observe, including the memory context\nthe\npending list is allocated in — the property that makes the\ntransaction-end\nbehavior automatic. Both source guards now gate `installcheck` and\n`test-local`, not just `make test`.\n\n## Stack position\n\nThird layer of the background-compaction stack. It intentionally\ncontains no\npg_durable dependency; #476 supplies the optional adapter.",
          "timestamp": "2026-09-03T16:28:19Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f940210f9a7761529fab1cf85fc10e5d70699f0b"
        },
        "date": 1788679445519,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2709.436495,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.369,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4834.855749,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.414,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6962.612882,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.574,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9874.896841,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.81,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f940210f9a7761529fab1cf85fc10e5d70699f0b",
          "message": "Dispatch compaction requests at commit (#477)\n\n## Summary\n\nAdd scheduler-neutral transaction dispatch for background compaction. A\nspill\nthat leaves a level at the compaction threshold can record a request and\ninvoke a configured callback at the transaction boundary, instead of\nrunning\nthe cascade inline. pg_textsearch links against no scheduler to do it.\n\n## Why\n\nInline compaction charges its full cost to whichever transaction happens\nto\ncross a spill threshold, showing up as an unpredictable latency spike on\nan\nordinary `INSERT`. This adds a handoff point so a deployment can move\nthat\nwork to its own job runner. Inline stays the default.\n\n## Configuration\n\nThe policy is a per-index option.\n\n- `compaction`\n  - `inline` (default) — today's synchronous compaction, unchanged.\n  - `background` — record one request per affected index, dispatch at\n    pre-commit.\n  - `off` — leave the debt for an explicit caller.\n\n  Alterable with `ALTER INDEX ... SET (compaction = ...)` under\n  `ShareUpdateExclusiveLock`; the value is read after each spill.\n\n- `pg_textsearch.compaction_request_function` (`PGC_SUSET`) — a\n**schema-qualified** function name taking one `regclass`; its return\nvalue\nis ignored. Existence is checked at dispatch, not at `SET` time, so the\n  scheduler can be installed after the setting.\n\nQualification is required, not merely recommended: a one-part name\nresolves\nthrough the committing backend's `search_path`, and the callback then\nruns\n  as that backend's user with no privilege switch. The subtransaction\n  rollback does not undo that.\n\n## Behavior\n\nRequests are backend-local, deduplicated by index, and held in\n`TopTransactionContext`, so PostgreSQL frees them at commit, prepare,\nand\nabort alike rather than a transaction callback having to discard them at\neach\nof those points. That context outlives subtransactions, which is what\nmakes a\nrolled-back savepoint still dispatch — matching the spill it recorded,\nwhich\nalso survives. Pending OIDs are revalidated against the transaction's\nfinal\ncatalog state, so an index dropped later in the same transaction is\nskipped.\n\nTwo-phase transactions consequently dispatch nothing and keep their\ndebt,\nwithout any code to make that happen: `PREPARE TRANSACTION` frees the\npending\nlist along with the rest of the transaction's memory. `PRE_PREPARE` and\n`PREPARE` remain no-ops, unchanged from main.\n\n`background` compacts inline wherever the request could not be handed\noff,\nsince the alternative is to record one and discard it, stranding debt\nthe\nspill already committed:\n\n- **Temporary indexes**, which no other backend can open.\n- **Autovacuum**, which must not execute arbitrary user SQL.\n- **A spill caused by the callback itself**, whose request would land in\na\n  list the running dispatch has stopped reading.\n- **`CREATE INDEX`**, until the build commits.\n\n`off` is honored in all of these.\n\nLookup and callback failures raise a `WARNING` and leave the writer\nintact.\nCancellation and shutdown errors are rethrown, so a callback that\ncancels the\nbackend fails the commit it was invoked from.\n\n`tp_compaction_needed()` shares `tp_compaction_candidate()` with the\nplanner\nso it cannot drift from `bm25_needs_compaction()`, and carries the same\nadvisory caveat: a level whose segments all exceed `max_segment_size`\nreports\nas full even though no pass can reduce it. Such an index re-requests on\nevery\nspill and its scheduler finds nothing to do.\n\n### The callback's transactional effects are rolled back\n\nEach callback runs inside an internal subtransaction that is rolled back\nafter it returns, on success as well as on failure. **Only effects that\noutlive a subtransaction abort survive** — a sequence advance, or\nsubmission\nto a facility that does not keep its queue in transactional heap\nstorage. A\nscheduler that enqueues with a plain `INSERT` will see that row\ndisappear.\n\nThis is deliberate: the callback runs at pre-commit inside someone\nelse's\ntransaction and must not leave partial state behind when it errors. The\ntest\npins both halves — the callback demonstrably runs (its `nextval` is\nobserved)\nwhile its insert is discarded (`callback_local_rows = 0`).\n\n### `off` requires an external driver\n\nWith `compaction = 'off'` and no explicit caller, segments accumulate\nuntil a\nlevel reaches the per-level cap of 65535, after which spills fail with\n`bm25\nsegment count limit reached`. That cap is a backstop against silent\nunbounded\ngrowth, not a safe operating point: query performance degrades long\nbefore\nit. `off` is for deployments that drive `bm25_compact()` themselves.\n\n## Also in this PR\n\nTwo robustness fixes in the pre-commit path this change extends, in\ntheir own\ncommit:\n\n- `tp_get_local_index_state` and `tp_bulk_load_spill_check` caught a\nfailed\n`index_open` with `PG_CATCH` + `FlushErrorState` and continued.\nSwallowing\nan error without rolling back to a subtransaction leaves transaction\nstate\n  undefined; both now use `try_index_open`.\n- `tp_bulk_load_spill_check` took the per-index LWLock *before* opening\nthe\n  relation, putting catalog access and a potential heavyweight lock wait\n  inside the per-index lock ordering domain. It now opens first.\n\n## Documentation\n\nThe README documents `compaction` alongside the other index options, and\nits\nbackground-compaction section covers the inline fallbacks, how two-phase\ntransactions behave, the rollback constraint, and what `off` costs.\n`CLAUDE.md` and\n`docs/background_compaction.md` match.\n\n## Test coverage\n\n`test/sql/compaction_request.sql` covers the option and its `ALTER\nINDEX`\npath, callback-name validation, deduplication, abort and subtransaction\ncleanup, catalog revalidation, callback removal, callback failure,\ncancellation, temporary indexes, reentrancy, and both the final build\nbatch\nand `CREATE INDEX` under `off`.\n\nSeveral assertions are built to fail if the mechanism they describe were\nremoved:\n\n- A same-named function in an earlier schema on `search_path` is proven\n*not*\n  to be reached, so qualification is tested rather than asserted.\n- Replacement is tested by renaming the original away and creating a\ndifferent function under the same name, so a cached OID would still\nreach\n  the original. Replacing a body in place proves nothing, since\n  `CREATE OR REPLACE` preserves the OID.\n- Below-threshold spills are asserted to dispatch nothing, catching a\n  regression that dispatched on every spill rather than on real debt.\n- The abort case interposes a transaction before reading the counter, so\na\n  request that leaked past the abort is visible.\n\n`test/scripts/compaction_request_source.sh` guards the source-level\ninvariants the SQL suite cannot observe, including the memory context\nthe\npending list is allocated in — the property that makes the\ntransaction-end\nbehavior automatic. Both source guards now gate `installcheck` and\n`test-local`, not just `make test`.\n\n## Stack position\n\nThird layer of the background-compaction stack. It intentionally\ncontains no\npg_durable dependency; #476 supplies the optional adapter.",
          "timestamp": "2026-09-03T16:28:19Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f940210f9a7761529fab1cf85fc10e5d70699f0b"
        },
        "date": 1788766447322,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2505.893767,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4516.479322,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.443,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6807.035194,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.588,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8917.2362,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.897,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f940210f9a7761529fab1cf85fc10e5d70699f0b",
          "message": "Dispatch compaction requests at commit (#477)\n\n## Summary\n\nAdd scheduler-neutral transaction dispatch for background compaction. A\nspill\nthat leaves a level at the compaction threshold can record a request and\ninvoke a configured callback at the transaction boundary, instead of\nrunning\nthe cascade inline. pg_textsearch links against no scheduler to do it.\n\n## Why\n\nInline compaction charges its full cost to whichever transaction happens\nto\ncross a spill threshold, showing up as an unpredictable latency spike on\nan\nordinary `INSERT`. This adds a handoff point so a deployment can move\nthat\nwork to its own job runner. Inline stays the default.\n\n## Configuration\n\nThe policy is a per-index option.\n\n- `compaction`\n  - `inline` (default) — today's synchronous compaction, unchanged.\n  - `background` — record one request per affected index, dispatch at\n    pre-commit.\n  - `off` — leave the debt for an explicit caller.\n\n  Alterable with `ALTER INDEX ... SET (compaction = ...)` under\n  `ShareUpdateExclusiveLock`; the value is read after each spill.\n\n- `pg_textsearch.compaction_request_function` (`PGC_SUSET`) — a\n**schema-qualified** function name taking one `regclass`; its return\nvalue\nis ignored. Existence is checked at dispatch, not at `SET` time, so the\n  scheduler can be installed after the setting.\n\nQualification is required, not merely recommended: a one-part name\nresolves\nthrough the committing backend's `search_path`, and the callback then\nruns\n  as that backend's user with no privilege switch. The subtransaction\n  rollback does not undo that.\n\n## Behavior\n\nRequests are backend-local, deduplicated by index, and held in\n`TopTransactionContext`, so PostgreSQL frees them at commit, prepare,\nand\nabort alike rather than a transaction callback having to discard them at\neach\nof those points. That context outlives subtransactions, which is what\nmakes a\nrolled-back savepoint still dispatch — matching the spill it recorded,\nwhich\nalso survives. Pending OIDs are revalidated against the transaction's\nfinal\ncatalog state, so an index dropped later in the same transaction is\nskipped.\n\nTwo-phase transactions consequently dispatch nothing and keep their\ndebt,\nwithout any code to make that happen: `PREPARE TRANSACTION` frees the\npending\nlist along with the rest of the transaction's memory. `PRE_PREPARE` and\n`PREPARE` remain no-ops, unchanged from main.\n\n`background` compacts inline wherever the request could not be handed\noff,\nsince the alternative is to record one and discard it, stranding debt\nthe\nspill already committed:\n\n- **Temporary indexes**, which no other backend can open.\n- **Autovacuum**, which must not execute arbitrary user SQL.\n- **A spill caused by the callback itself**, whose request would land in\na\n  list the running dispatch has stopped reading.\n- **`CREATE INDEX`**, until the build commits.\n\n`off` is honored in all of these.\n\nLookup and callback failures raise a `WARNING` and leave the writer\nintact.\nCancellation and shutdown errors are rethrown, so a callback that\ncancels the\nbackend fails the commit it was invoked from.\n\n`tp_compaction_needed()` shares `tp_compaction_candidate()` with the\nplanner\nso it cannot drift from `bm25_needs_compaction()`, and carries the same\nadvisory caveat: a level whose segments all exceed `max_segment_size`\nreports\nas full even though no pass can reduce it. Such an index re-requests on\nevery\nspill and its scheduler finds nothing to do.\n\n### The callback's transactional effects are rolled back\n\nEach callback runs inside an internal subtransaction that is rolled back\nafter it returns, on success as well as on failure. **Only effects that\noutlive a subtransaction abort survive** — a sequence advance, or\nsubmission\nto a facility that does not keep its queue in transactional heap\nstorage. A\nscheduler that enqueues with a plain `INSERT` will see that row\ndisappear.\n\nThis is deliberate: the callback runs at pre-commit inside someone\nelse's\ntransaction and must not leave partial state behind when it errors. The\ntest\npins both halves — the callback demonstrably runs (its `nextval` is\nobserved)\nwhile its insert is discarded (`callback_local_rows = 0`).\n\n### `off` requires an external driver\n\nWith `compaction = 'off'` and no explicit caller, segments accumulate\nuntil a\nlevel reaches the per-level cap of 65535, after which spills fail with\n`bm25\nsegment count limit reached`. That cap is a backstop against silent\nunbounded\ngrowth, not a safe operating point: query performance degrades long\nbefore\nit. `off` is for deployments that drive `bm25_compact()` themselves.\n\n## Also in this PR\n\nTwo robustness fixes in the pre-commit path this change extends, in\ntheir own\ncommit:\n\n- `tp_get_local_index_state` and `tp_bulk_load_spill_check` caught a\nfailed\n`index_open` with `PG_CATCH` + `FlushErrorState` and continued.\nSwallowing\nan error without rolling back to a subtransaction leaves transaction\nstate\n  undefined; both now use `try_index_open`.\n- `tp_bulk_load_spill_check` took the per-index LWLock *before* opening\nthe\n  relation, putting catalog access and a potential heavyweight lock wait\n  inside the per-index lock ordering domain. It now opens first.\n\n## Documentation\n\nThe README documents `compaction` alongside the other index options, and\nits\nbackground-compaction section covers the inline fallbacks, how two-phase\ntransactions behave, the rollback constraint, and what `off` costs.\n`CLAUDE.md` and\n`docs/background_compaction.md` match.\n\n## Test coverage\n\n`test/sql/compaction_request.sql` covers the option and its `ALTER\nINDEX`\npath, callback-name validation, deduplication, abort and subtransaction\ncleanup, catalog revalidation, callback removal, callback failure,\ncancellation, temporary indexes, reentrancy, and both the final build\nbatch\nand `CREATE INDEX` under `off`.\n\nSeveral assertions are built to fail if the mechanism they describe were\nremoved:\n\n- A same-named function in an earlier schema on `search_path` is proven\n*not*\n  to be reached, so qualification is tested rather than asserted.\n- Replacement is tested by renaming the original away and creating a\ndifferent function under the same name, so a cached OID would still\nreach\n  the original. Replacing a body in place proves nothing, since\n  `CREATE OR REPLACE` preserves the OID.\n- Below-threshold spills are asserted to dispatch nothing, catching a\n  regression that dispatched on every spill rather than on real debt.\n- The abort case interposes a transaction before reading the counter, so\na\n  request that leaked past the abort is visible.\n\n`test/scripts/compaction_request_source.sh` guards the source-level\ninvariants the SQL suite cannot observe, including the memory context\nthe\npending list is allocated in — the property that makes the\ntransaction-end\nbehavior automatic. Both source guards now gate `installcheck` and\n`test-local`, not just `make test`.\n\n## Stack position\n\nThird layer of the background-compaction stack. It intentionally\ncontains no\npg_durable dependency; #476 supplies the optional adapter.",
          "timestamp": "2026-09-03T16:28:19Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f940210f9a7761529fab1cf85fc10e5d70699f0b"
        },
        "date": 1788852482934,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2726.507777,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.367,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4916.786397,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.407,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7421.161689,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.539,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8694.21227,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.92,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "nikitatsym",
            "username": "nikitatsym",
            "email": "131807271+nikitatsym@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "8dabad51ecdc6d0357b5aee1a3da95b7c2c38c95",
          "message": "Add a Windows MSVC build job to CI (#463)\n\nThis follows #439, where [tjgreen42 requested an MSVC CI\njob](https://github.com/timescale/pg_textsearch/pull/439#pullrequestreview-4963637797).\n\n- `scripts/msvc-build.ps1` is the Windows build recipe. PGXS cannot\ndrive MSVC and nmake cannot reuse the GNU Makefile, so instead of a\nsecond hand-maintained source list the script reads `OBJS` and `DATA`\nstraight out of the `Makefile`.\n- `ci.yml` adds a `build-msvc` matrix for PostgreSQL 17 and 18 on\n`windows-2022`, the same VS 2022 toolchain used to develop #439; EDB\nbinary zips are pinned by URL and SHA-256. Like\n`build-test-multiple-configs`, the job compiles and links only, with no\ntests and no artifacts.\n- A `scripts/README.md` entry documents the script and the pin-refresh\nprocedure.\n\nThe job adds two checks beyond compilation:\n\n- *Layout:* `src/layout_check.c`, introduced in #439 and already listed\nin `OBJS`, checks every packed or aligned on-disk struct against the\nreference GCC x86-64 layout, so MSVC layout drift fails at compile time.\n- *Exports:* every symbol bound through `MODULE_PATHNAME` in a `DATA`\nSQL file must appear in the DLL export table. On Windows, a missing\n`PGDLLEXPORT` would otherwise surface only when the relevant SQL runs\nduring extension creation or upgrade. Symbol names are compared\ncase-sensitively, and the scan fails closed on any `MODULE_PATHNAME`\noccurrence it cannot parse as an explicit symbol reference.\n\n`/W3 /WX` mirrors the Unix `-Werror`. The only suppressions are three\nconversion warnings (C4244, C4267, C4305) that `-Wextra` does not\nenable; any other warning fails the build.\n\nVerified locally on Windows against the PostgreSQL 17 and 18 EDB trees:\nboth build clean under `/WX` and pass the layout and export gates. [CI\nrun\n32907936088](https://github.com/nikitatsym/pg_textsearch/actions/runs/32907936088)\npassed all jobs, including both MSVC legs.\n\n`build-msvc` sits in `all-tests-passed.needs`, gating merges like the\nother build jobs.\n\nOut of scope: running the test suite on Windows (needs an installed tree\nand a running server) and official Windows binaries or packaging.",
          "timestamp": "2026-09-09T00:37:25Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/8dabad51ecdc6d0357b5aee1a3da95b7c2c38c95"
        },
        "date": 1788938954751,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2358.734205,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.424,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3603.000376,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.555,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6086.893027,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.657,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7943.657551,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.007,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3c77689e5186ada21d79312066b01661f5e7fa7f",
          "message": "docs: streamline user and developer documentation (#483)\n\nStreamline the README and developer guides, add a source-accurate\narchitecture guide and complete release history, and replace the stale\ntest guide.\n\nAlso remove superseded docs, correct examples and operational guidance,\ninclude the canonical guides in source packages, and stop version bumps\nfrom editing the README.",
          "timestamp": "2026-09-10T03:52:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3c77689e5186ada21d79312066b01661f5e7fa7f"
        },
        "date": 1789025365727,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1274.382985,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.785,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 1874.495053,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 1.067,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 3781.13436,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 1.058,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 5666.253305,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.412,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3c77689e5186ada21d79312066b01661f5e7fa7f",
          "message": "docs: streamline user and developer documentation (#483)\n\nStreamline the README and developer guides, add a source-accurate\narchitecture guide and complete release history, and replace the stale\ntest guide.\n\nAlso remove superseded docs, correct examples and operational guidance,\ninclude the canonical guides in source packages, and stop version bumps\nfrom editing the README.",
          "timestamp": "2026-09-10T03:52:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3c77689e5186ada21d79312066b01661f5e7fa7f"
        },
        "date": 1789111682698,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2360.8006,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.424,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4100.371079,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.488,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6236.938667,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.641,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7740.266861,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.034,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3c77689e5186ada21d79312066b01661f5e7fa7f",
          "message": "docs: streamline user and developer documentation (#483)\n\nStreamline the README and developer guides, add a source-accurate\narchitecture guide and complete release history, and replace the stale\ntest guide.\n\nAlso remove superseded docs, correct examples and operational guidance,\ninclude the canonical guides in source packages, and stop version bumps\nfrom editing the README.",
          "timestamp": "2026-09-10T03:52:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3c77689e5186ada21d79312066b01661f5e7fa7f"
        },
        "date": 1789197920163,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2819.790592,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.355,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5034.106704,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.397,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7612.929242,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.525,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8612.880138,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.929,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3c77689e5186ada21d79312066b01661f5e7fa7f",
          "message": "docs: streamline user and developer documentation (#483)\n\nStreamline the README and developer guides, add a source-accurate\narchitecture guide and complete release history, and replace the stale\ntest guide.\n\nAlso remove superseded docs, correct examples and operational guidance,\ninclude the canonical guides in source packages, and stop version bumps\nfrom editing the README.",
          "timestamp": "2026-09-10T03:52:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3c77689e5186ada21d79312066b01661f5e7fa7f"
        },
        "date": 1789284395638,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2376.827949,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.421,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4239.772115,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.472,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6526.063251,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.613,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7593.359629,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.054,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "8f480d6478edc7d36da06187ac3d9cbbf6c7373f",
          "message": "Add PostgreSQL 19 (beta) support (#460)\n\nAdd best-effort PostgreSQL 19 beta compatibility and experimental CI coverage while keeping PostgreSQL 17 and 18 required.",
          "timestamp": "2026-09-14T02:01:04Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/8f480d6478edc7d36da06187ac3d9cbbf6c7373f"
        },
        "date": 1789371325002,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2412.76615,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.414,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4275.504908,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.468,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6563.638465,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.609,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7855.106448,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.018,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f8616b8498a665570cfa22b9676eabb3b8f6e66b",
          "message": "Harden segment-build overflow guards against final-term wraparound (#458)\n\nFollow-up hardening to the uint32 limits from #432, fixing two overflow\ngaps in segment build.\n\n**`docs_capacity` doubling wraparound.** `build_context_grow_docs()`\ndoubled a `uint32` with no overflow check; at `2^31` the doubling\nwrapped to `0`, so `repalloc_huge` shrank the `fieldnorms`/`ctids`\narrays and the next write ran past their end. Now caps growth at\n`UINT32_MAX - 1` and sizes reallocations with `mul_size`.\n\n**String-pool offset guard.** The guard only checked the starting\noffset, so a final term crossing `PG_UINT32_MAX` was written past the\nformat limit. Now checks the entry size against the remaining range\nbefore assigning. Applied to all four copies: both paths in\n`build_context.c`, `tp_write_segment()`, and\n`write_merged_segment_to_sink()`.\n\nGuard-only changes; the trigger paths need a >4 GB string pool or >2^31\ndocuments.\n\n**Validation:** `make installcheck` (75/75), `make format-check` clean,\nPG 17.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>\nCo-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>",
          "timestamp": "2026-09-14T16:42:18Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f8616b8498a665570cfa22b9676eabb3b8f6e66b"
        },
        "date": 1789457306992,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2375.739757,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.421,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4181.975808,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.478,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6493.707477,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.616,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7880.473329,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.015,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "f8616b8498a665570cfa22b9676eabb3b8f6e66b",
          "message": "Harden segment-build overflow guards against final-term wraparound (#458)\n\nFollow-up hardening to the uint32 limits from #432, fixing two overflow\ngaps in segment build.\n\n**`docs_capacity` doubling wraparound.** `build_context_grow_docs()`\ndoubled a `uint32` with no overflow check; at `2^31` the doubling\nwrapped to `0`, so `repalloc_huge` shrank the `fieldnorms`/`ctids`\narrays and the next write ran past their end. Now caps growth at\n`UINT32_MAX - 1` and sizes reallocations with `mul_size`.\n\n**String-pool offset guard.** The guard only checked the starting\noffset, so a final term crossing `PG_UINT32_MAX` was written past the\nformat limit. Now checks the entry size against the remaining range\nbefore assigning. Applied to all four copies: both paths in\n`build_context.c`, `tp_write_segment()`, and\n`write_merged_segment_to_sink()`.\n\nGuard-only changes; the trigger paths need a >4 GB string pool or >2^31\ndocuments.\n\n**Validation:** `make installcheck` (75/75), `make format-check` clean,\nPG 17.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>\nCo-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>",
          "timestamp": "2026-09-14T16:42:18Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/f8616b8498a665570cfa22b9676eabb3b8f6e66b"
        },
        "date": 1789543701409,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2489.253696,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.402,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4416.083848,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.453,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6743.268586,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.593,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8175.943939,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.978,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3007056c4cb68c2f91a1830f3d3c14ac4a857591",
          "message": "Restrict BM25 indexes on RLS tables (#492)\n\n## Summary\n\nBM25 corpus statistics include all indexed rows. On tables using\nrow-level\nsecurity, a user who already knows a term may therefore infer frequency\ninformation influenced by inaccessible rows. The README now documents\nthis\nbehavior and links to Elastic's description of the analogous limitation.\n\nThis change also adds the default-on, superuser-controlled\n`pg_textsearch.allow_rls` setting. When disabled, it prevents:\n\n- creating or rebuilding BM25 indexes over RLS-protected tables\n- enabling RLS or changing table hierarchies in ways that would create a\n  prohibited RLS/BM25 combination\n\nExisting combinations remain usable. This preserves the current default\nbehavior while allowing providers and administrators to prohibit new\ncombinations as part of deployment policy.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-17T01:26:19Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3007056c4cb68c2f91a1830f3d3c14ac4a857591"
        },
        "date": 1789630225744,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2357.219106,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.424,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4270.638013,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.468,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6520.054608,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.613,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8461.697255,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.945,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a991f24d7254c7ee2da52353521b6a9283748f86",
          "message": "Add benchmark for mixed BM25 queries and updates (#494)\n\n## Summary\n\n- add a reusable pgbench workload with 32 continuous top-10 BM25 query\n  clients and one rate-limited indexed updater;\n- capture read-only and mixed throughput, latency, per-transaction logs,\nand\n  sampled PostgreSQL wait events;\n- make runs isolated, signal-safe, credential-safe, and covered by\nlifecycle\n  tests.\n\n## Results\n\nTested on PostgreSQL 18.6 with the locally available 8,841,823-row MS\nMARCO\npassage corpus. Absolute QPS is not comparable with PlanetScale's\n150M-document environment; the relevant result is writer progress under\ncontinuous ranked scans.\n\n| Version | Window | Read-only QPS | Mixed reader QPS | Completed\nupdates |\n|---|---:|---:|---:|---:|\n| 1.4.0 | 120 s | 2,285.70 | 2,268.98 | 1,875 |\n| 1.5.0-dev | 120 s | 2,316.42 | 2,291.53 | 1,884 |\n| 1.5.0 with #472 | 60 s | 2,292.90 | 2,137.53 | 13,211 |\n\nBoth 1.4.0 and current 1.5.0-dev fall to roughly 16 completed\nupdates/second\nbecause continuous readers can starve the exclusive spill/compaction\npath.\n#472 removes that starvation and completes about 220 updates/second in\nits\nshorter implementation run while maintaining reader throughput.\n\n## Running\n\n```bash\nPGPORT=5433 \\\nTABLE=msmarco_passages \\\nID_COLUMN=passage_id \\\nTEXT_COLUMN=passage_text \\\nINDEX=msmarco_bm25_idx \\\nQUERY_TABLE=msmarco_queries \\\nQUERY_COLUMN=query_text \\\n./benchmarks/datasets/msmarco/mixed-update-query/run.sh\n```\n\nThe writer changes indexed text by toggling a trailing token, so run the\nbenchmark against a disposable database clone.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-17T23:05:22Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a991f24d7254c7ee2da52353521b6a9283748f86"
        },
        "date": 1789716487629,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2236.545849,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.447,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 2665.036091,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.75,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5356.515038,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.747,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6818.477953,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.173,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a991f24d7254c7ee2da52353521b6a9283748f86",
          "message": "Add benchmark for mixed BM25 queries and updates (#494)\n\n## Summary\n\n- add a reusable pgbench workload with 32 continuous top-10 BM25 query\n  clients and one rate-limited indexed updater;\n- capture read-only and mixed throughput, latency, per-transaction logs,\nand\n  sampled PostgreSQL wait events;\n- make runs isolated, signal-safe, credential-safe, and covered by\nlifecycle\n  tests.\n\n## Results\n\nTested on PostgreSQL 18.6 with the locally available 8,841,823-row MS\nMARCO\npassage corpus. Absolute QPS is not comparable with PlanetScale's\n150M-document environment; the relevant result is writer progress under\ncontinuous ranked scans.\n\n| Version | Window | Read-only QPS | Mixed reader QPS | Completed\nupdates |\n|---|---:|---:|---:|---:|\n| 1.4.0 | 120 s | 2,285.70 | 2,268.98 | 1,875 |\n| 1.5.0-dev | 120 s | 2,316.42 | 2,291.53 | 1,884 |\n| 1.5.0 with #472 | 60 s | 2,292.90 | 2,137.53 | 13,211 |\n\nBoth 1.4.0 and current 1.5.0-dev fall to roughly 16 completed\nupdates/second\nbecause continuous readers can starve the exclusive spill/compaction\npath.\n#472 removes that starvation and completes about 220 updates/second in\nits\nshorter implementation run while maintaining reader throughput.\n\n## Running\n\n```bash\nPGPORT=5433 \\\nTABLE=msmarco_passages \\\nID_COLUMN=passage_id \\\nTEXT_COLUMN=passage_text \\\nINDEX=msmarco_bm25_idx \\\nQUERY_TABLE=msmarco_queries \\\nQUERY_COLUMN=query_text \\\n./benchmarks/datasets/msmarco/mixed-update-query/run.sh\n```\n\nThe writer changes indexed text by toggling a trailing token, so run the\nbenchmark against a disposable database clone.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-17T23:05:22Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a991f24d7254c7ee2da52353521b6a9283748f86"
        },
        "date": 1789802701205,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2419.981894,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.413,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4465.329863,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.448,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7905.476427,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.506,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11115.168868,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.72,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a991f24d7254c7ee2da52353521b6a9283748f86",
          "message": "Add benchmark for mixed BM25 queries and updates (#494)\n\n## Summary\n\n- add a reusable pgbench workload with 32 continuous top-10 BM25 query\n  clients and one rate-limited indexed updater;\n- capture read-only and mixed throughput, latency, per-transaction logs,\nand\n  sampled PostgreSQL wait events;\n- make runs isolated, signal-safe, credential-safe, and covered by\nlifecycle\n  tests.\n\n## Results\n\nTested on PostgreSQL 18.6 with the locally available 8,841,823-row MS\nMARCO\npassage corpus. Absolute QPS is not comparable with PlanetScale's\n150M-document environment; the relevant result is writer progress under\ncontinuous ranked scans.\n\n| Version | Window | Read-only QPS | Mixed reader QPS | Completed\nupdates |\n|---|---:|---:|---:|---:|\n| 1.4.0 | 120 s | 2,285.70 | 2,268.98 | 1,875 |\n| 1.5.0-dev | 120 s | 2,316.42 | 2,291.53 | 1,884 |\n| 1.5.0 with #472 | 60 s | 2,292.90 | 2,137.53 | 13,211 |\n\nBoth 1.4.0 and current 1.5.0-dev fall to roughly 16 completed\nupdates/second\nbecause continuous readers can starve the exclusive spill/compaction\npath.\n#472 removes that starvation and completes about 220 updates/second in\nits\nshorter implementation run while maintaining reader throughput.\n\n## Running\n\n```bash\nPGPORT=5433 \\\nTABLE=msmarco_passages \\\nID_COLUMN=passage_id \\\nTEXT_COLUMN=passage_text \\\nINDEX=msmarco_bm25_idx \\\nQUERY_TABLE=msmarco_queries \\\nQUERY_COLUMN=query_text \\\n./benchmarks/datasets/msmarco/mixed-update-query/run.sh\n```\n\nThe writer changes indexed text by toggling a trailing token, so run the\nbenchmark against a disposable database clone.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-17T23:05:22Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a991f24d7254c7ee2da52353521b6a9283748f86"
        },
        "date": 1789889155958,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2590.983339,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.386,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4732.50656,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9113.767987,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.439,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11639.460402,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.687,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a991f24d7254c7ee2da52353521b6a9283748f86",
          "message": "Add benchmark for mixed BM25 queries and updates (#494)\n\n## Summary\n\n- add a reusable pgbench workload with 32 continuous top-10 BM25 query\n  clients and one rate-limited indexed updater;\n- capture read-only and mixed throughput, latency, per-transaction logs,\nand\n  sampled PostgreSQL wait events;\n- make runs isolated, signal-safe, credential-safe, and covered by\nlifecycle\n  tests.\n\n## Results\n\nTested on PostgreSQL 18.6 with the locally available 8,841,823-row MS\nMARCO\npassage corpus. Absolute QPS is not comparable with PlanetScale's\n150M-document environment; the relevant result is writer progress under\ncontinuous ranked scans.\n\n| Version | Window | Read-only QPS | Mixed reader QPS | Completed\nupdates |\n|---|---:|---:|---:|---:|\n| 1.4.0 | 120 s | 2,285.70 | 2,268.98 | 1,875 |\n| 1.5.0-dev | 120 s | 2,316.42 | 2,291.53 | 1,884 |\n| 1.5.0 with #472 | 60 s | 2,292.90 | 2,137.53 | 13,211 |\n\nBoth 1.4.0 and current 1.5.0-dev fall to roughly 16 completed\nupdates/second\nbecause continuous readers can starve the exclusive spill/compaction\npath.\n#472 removes that starvation and completes about 220 updates/second in\nits\nshorter implementation run while maintaining reader throughput.\n\n## Running\n\n```bash\nPGPORT=5433 \\\nTABLE=msmarco_passages \\\nID_COLUMN=passage_id \\\nTEXT_COLUMN=passage_text \\\nINDEX=msmarco_bm25_idx \\\nQUERY_TABLE=msmarco_queries \\\nQUERY_COLUMN=query_text \\\n./benchmarks/datasets/msmarco/mixed-update-query/run.sh\n```\n\nThe writer changes indexed text by toggling a trailing token, so run the\nbenchmark against a disposable database clone.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-17T23:05:22Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a991f24d7254c7ee2da52353521b6a9283748f86"
        },
        "date": 1789976324945,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2340.227435,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.427,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3633.276149,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.55,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4826.405543,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.829,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6903.583601,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.159,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a991f24d7254c7ee2da52353521b6a9283748f86",
          "message": "Add benchmark for mixed BM25 queries and updates (#494)\n\n## Summary\n\n- add a reusable pgbench workload with 32 continuous top-10 BM25 query\n  clients and one rate-limited indexed updater;\n- capture read-only and mixed throughput, latency, per-transaction logs,\nand\n  sampled PostgreSQL wait events;\n- make runs isolated, signal-safe, credential-safe, and covered by\nlifecycle\n  tests.\n\n## Results\n\nTested on PostgreSQL 18.6 with the locally available 8,841,823-row MS\nMARCO\npassage corpus. Absolute QPS is not comparable with PlanetScale's\n150M-document environment; the relevant result is writer progress under\ncontinuous ranked scans.\n\n| Version | Window | Read-only QPS | Mixed reader QPS | Completed\nupdates |\n|---|---:|---:|---:|---:|\n| 1.4.0 | 120 s | 2,285.70 | 2,268.98 | 1,875 |\n| 1.5.0-dev | 120 s | 2,316.42 | 2,291.53 | 1,884 |\n| 1.5.0 with #472 | 60 s | 2,292.90 | 2,137.53 | 13,211 |\n\nBoth 1.4.0 and current 1.5.0-dev fall to roughly 16 completed\nupdates/second\nbecause continuous readers can starve the exclusive spill/compaction\npath.\n#472 removes that starvation and completes about 220 updates/second in\nits\nshorter implementation run while maintaining reader throughput.\n\n## Running\n\n```bash\nPGPORT=5433 \\\nTABLE=msmarco_passages \\\nID_COLUMN=passage_id \\\nTEXT_COLUMN=passage_text \\\nINDEX=msmarco_bm25_idx \\\nQUERY_TABLE=msmarco_queries \\\nQUERY_COLUMN=query_text \\\n./benchmarks/datasets/msmarco/mixed-update-query/run.sh\n```\n\nThe writer changes indexed text by toggling a trailing token, so run the\nbenchmark against a disposable database clone.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-17T23:05:22Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a991f24d7254c7ee2da52353521b6a9283748f86"
        },
        "date": 1790062210880,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2205.896128,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.453,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4108.472857,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.487,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6452.521006,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.62,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7845.791686,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.02,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "9e6cc25aadcad114a641ea4d74d4c8ee97a47ba3",
          "message": "Remove grep-based source guard scripts (#507)\n\n## Problem\n\n`test/scripts/*_source.sh` are five shell scripts wired into `make\ntest`, `make installcheck`, `make test-local`, and CI. None of them\nstart a server. They grep the C source for call spellings and compare\nline numbers to assert ordering — `compaction_request_source.sh` alone\nis 885 lines containing 148 `grep` assertions against source text.\n\nThis fails in both directions:\n\n- **False red.** A semantically neutral refactor breaks them, so they\nget rewritten to track the code rather than constrain it. A recent\nread-path change had to rewrite `boolean_lock_source.sh` purely because\nfunction names moved.\n- **False green.** A rename or an extracted helper slips past the\npattern while the guard still passes, so the invariant they claim to\nprotect isn't.\n\nThey also distort the code under test. `compaction_ownercheck_source.sh`\nidentifies the first unlock call by line position, which forces the\nspill path into a single-unlock shape chosen to satisfy the grep rather\nthan to express the locking intent.\n\n## Change\n\nRemoves all five scripts and their Makefile targets, dependency-list\nentries, `.PHONY` entries, help text, and CI steps.\n\nThe locking and ownership behavior they approximate is exercised by the\nconcurrency, recovery, and compaction shell suites, which run against a\nreal server and assert observable outcomes.\n\n`test-segment-io-limits` is kept — it compiles and runs an actual C test\nrather than grepping source.\n\n## Verification\n\n- PostgreSQL 18: 79/79 regression tests via `make test-local`\n- Build clean, 0 warnings\n- `ci.yml` validated as well-formed YAML; no remaining references to the\nremoved targets or scripts",
          "timestamp": "2026-09-23T02:01:02Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/9e6cc25aadcad114a641ea4d74d4c8ee97a47ba3"
        },
        "date": 1790148654924,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2012.360368,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.497,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3631.89778,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.551,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6027.362793,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.664,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8070.552972,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.991,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "810025f1f4b90e5630fa5169a4816ba395fff692",
          "message": "Use PostgreSQL injection points for fault tests (#511)\n\n## Summary\n\nReplaces the two test-only debug GUCs with PostgreSQL injection points,\nand\nmakes an injection-enabled PostgreSQL practical in CI by caching the\nbuilds.\n\n`pg_textsearch.debug_panic_after_spill_finalize` and\n`pg_textsearch.debug_segment_count_limit` are gone. The spill-PANIC and\nsegment-capacity faults are now injection points driven by a\n`pg_textsearch_test` helper extension, which attaches PID-scoped\ncallbacks the\nsame way `src/test/modules/injection_points` does upstream. Injection\npoints\ncompile to no-ops on a server built without `--enable-injection-points`,\nso\npackaged builds carry no fault-injection code.\n\nThe cases that need a fault live in `merge_injection`,\n`compaction_injection`,\nand `force_merge_injection`. Whether they run is a build-time question,\nso the\nMakefile answers it: `enable_injection_points` from `Makefile.global`\nadds them\nto `REGRESS` and installs the helper as part of `make install`. Coverage\nis\nunchanged; the tests moved rather than disappeared.\n\n## CI\n\nA new job builds and caches PostgreSQL 17.10 and 18.4 with injection\npoints\nenabled. The PG19 beta job now enables them too, so all three versions\nrun the\nfull suite including the injection tests. The sanitizer builds use the\nsame\nconfigure option.\n\nThe sanitizer cache key previously embedded the day of month and\n`hashFiles('.github/**')`, so it rebuilt PostgreSQL roughly daily and on\nany\nunrelated workflow edit. Keys are now derived from the build recipe,\nwhich is\nextracted into `.github/scripts/`, and the standard- and\nrandomized-memory\nvariants no longer share a key.\n\n## Testing\n\n- PG17, PG18, and PG19 injection SQL and shell suites\n- full regression suites with and without injection points\n- injection suite run twice in one database to confirm teardown\n- `make format-check`, actionlint\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-24T03:18:54Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/810025f1f4b90e5630fa5169a4816ba395fff692"
        },
        "date": 1790234949188,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2019.288325,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.495,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3663.851672,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.546,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5921.095846,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.676,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7163.938446,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.117,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "810025f1f4b90e5630fa5169a4816ba395fff692",
          "message": "Use PostgreSQL injection points for fault tests (#511)\n\n## Summary\n\nReplaces the two test-only debug GUCs with PostgreSQL injection points,\nand\nmakes an injection-enabled PostgreSQL practical in CI by caching the\nbuilds.\n\n`pg_textsearch.debug_panic_after_spill_finalize` and\n`pg_textsearch.debug_segment_count_limit` are gone. The spill-PANIC and\nsegment-capacity faults are now injection points driven by a\n`pg_textsearch_test` helper extension, which attaches PID-scoped\ncallbacks the\nsame way `src/test/modules/injection_points` does upstream. Injection\npoints\ncompile to no-ops on a server built without `--enable-injection-points`,\nso\npackaged builds carry no fault-injection code.\n\nThe cases that need a fault live in `merge_injection`,\n`compaction_injection`,\nand `force_merge_injection`. Whether they run is a build-time question,\nso the\nMakefile answers it: `enable_injection_points` from `Makefile.global`\nadds them\nto `REGRESS` and installs the helper as part of `make install`. Coverage\nis\nunchanged; the tests moved rather than disappeared.\n\n## CI\n\nA new job builds and caches PostgreSQL 17.10 and 18.4 with injection\npoints\nenabled. The PG19 beta job now enables them too, so all three versions\nrun the\nfull suite including the injection tests. The sanitizer builds use the\nsame\nconfigure option.\n\nThe sanitizer cache key previously embedded the day of month and\n`hashFiles('.github/**')`, so it rebuilt PostgreSQL roughly daily and on\nany\nunrelated workflow edit. Keys are now derived from the build recipe,\nwhich is\nextracted into `.github/scripts/`, and the standard- and\nrandomized-memory\nvariants no longer share a key.\n\n## Testing\n\n- PG17, PG18, and PG19 injection SQL and shell suites\n- full regression suites with and without injection points\n- injection suite run twice in one database to confirm teardown\n- `make format-check`, actionlint\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-24T03:18:54Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/810025f1f4b90e5630fa5169a4816ba395fff692"
        },
        "date": 1790321435527,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2215.196593,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.451,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3840.238044,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.521,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5672.125316,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.705,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 6913.163807,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.157,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "6f60ae24994892494b6040cae39c047adac27f13",
          "message": "Make segment compaction non-blocking (#472)\n\n## Summary\n\nSegment compaction previously held the per-index exclusive lock for the\nentire merge, so every writer on that index stalled for the full\nduration\nof the merge — seconds to minutes on a large index. This PR restructures\ncompaction so the expensive work happens without that lock, and only the\nfinal pointer swap is exclusive.\n\n## How it works\n\nCompaction is split into phases, and the exclusive lock is taken only\nfor\nthe last one:\n\n1. **Admission** — a private per-index *maintenance* lock serializes\n   compaction against other maintenance on the same index, without\n   blocking readers or writers. Different indexes compact concurrently.\n2. **Select / build** — sources are chosen and replacement segments are\n   built copy-on-write into freshly allocated pages. Published sources\n   stay immutable, so concurrent inserts, spills, and queries proceed\n   normally throughout.\n3. **Stamp reclaim** — displaced pages are parked in the deferred-free\n   tombstone chain stamped with the merge's `FullTransactionId` rather\n   than returned to the FSM immediately, keeping in-flight standby\n   queries safe.\n4. **Validate and publish** — the source identities captured in phase 1\nare re-validated; if a concurrent spill changed the graph, the work is\ndiscarded rather than published. Only the atomic pointer swap takes the\n   exclusive lock.\n\nCancellation or an error at any point before publication discards the\nnewly allocated pages and leaves the existing graph untouched, so an\ninterrupted compaction is never observable.\n\n## Scope\n\nCore compaction publication machinery only. VACUUM integration is\ndeliberately deferred to a follow-up so the two changes can be reviewed\nindependently.\n\n## Validation\n\n- PostgreSQL 18 clean build, 79/79 SQL regression tests, formatting\nclean\n- New `nonblocking_compaction.sh`: deterministic coverage of concurrent\n  insert/spill during an unlocked build, same-index maintenance\n  serialization, concurrent compaction of distinct indexes, the\n  publication barrier, and cancellation at each allocation point\n- New `parallel_vacuum.sh`, plus extended recovery, standby-reclaim,\n  segment, shutdown-spill, and concurrent-merge suites",
          "timestamp": "2026-09-26T03:26:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/6f60ae24994892494b6040cae39c047adac27f13"
        },
        "date": 1790407652471,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3641.930912,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.275,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7675.692585,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.261,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11420.795624,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.35,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 17860.908516,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.448,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "6f60ae24994892494b6040cae39c047adac27f13",
          "message": "Make segment compaction non-blocking (#472)\n\n## Summary\n\nSegment compaction previously held the per-index exclusive lock for the\nentire merge, so every writer on that index stalled for the full\nduration\nof the merge — seconds to minutes on a large index. This PR restructures\ncompaction so the expensive work happens without that lock, and only the\nfinal pointer swap is exclusive.\n\n## How it works\n\nCompaction is split into phases, and the exclusive lock is taken only\nfor\nthe last one:\n\n1. **Admission** — a private per-index *maintenance* lock serializes\n   compaction against other maintenance on the same index, without\n   blocking readers or writers. Different indexes compact concurrently.\n2. **Select / build** — sources are chosen and replacement segments are\n   built copy-on-write into freshly allocated pages. Published sources\n   stay immutable, so concurrent inserts, spills, and queries proceed\n   normally throughout.\n3. **Stamp reclaim** — displaced pages are parked in the deferred-free\n   tombstone chain stamped with the merge's `FullTransactionId` rather\n   than returned to the FSM immediately, keeping in-flight standby\n   queries safe.\n4. **Validate and publish** — the source identities captured in phase 1\nare re-validated; if a concurrent spill changed the graph, the work is\ndiscarded rather than published. Only the atomic pointer swap takes the\n   exclusive lock.\n\nCancellation or an error at any point before publication discards the\nnewly allocated pages and leaves the existing graph untouched, so an\ninterrupted compaction is never observable.\n\n## Scope\n\nCore compaction publication machinery only. VACUUM integration is\ndeliberately deferred to a follow-up so the two changes can be reviewed\nindependently.\n\n## Validation\n\n- PostgreSQL 18 clean build, 79/79 SQL regression tests, formatting\nclean\n- New `nonblocking_compaction.sh`: deterministic coverage of concurrent\n  insert/spill during an unlocked build, same-index maintenance\n  serialization, concurrent compaction of distinct indexes, the\n  publication barrier, and cancellation at each allocation point\n- New `parallel_vacuum.sh`, plus extended recovery, standby-reclaim,\n  segment, shutdown-spill, and concurrent-merge suites",
          "timestamp": "2026-09-26T03:26:44Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/6f60ae24994892494b6040cae39c047adac27f13"
        },
        "date": 1790494154037,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3010.540534,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.332,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5062.524492,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8290.489686,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.482,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12278.117801,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.652,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "710976a5250535d9c950395e54bf5cc85d89e240",
          "message": "Make VACUUM segment maintenance nonblocking (#503)\n\n## Summary\n\nVACUUM previously did its segment maintenance while holding the\nper-index\nexclusive lock, so dead-document identification, alive-bitmap mutation,\nand\ndead-page reclaim all blocked readers and writers for the duration. This\nmoves that work onto the copy-on-write publication path, leaving the\nexclusive lock held only for root snapshots and the brief validated\npublish.\n\n## How it works\n\n- **Bulk delete** snapshots the segment roots under a short lock,\nidentifies\n  dead documents and mutates alive bitmaps unlocked, then validates and\n  publishes. Readers, inserts, and spills continue throughout.\n- **Cleanup** unlinks emptied segments and scans the fork to reclaim\nDEAD\nmemtable pages. Reclaim first records the reachable chain and then\ninspects\n  pages under their buffer locks, so a racing spill can only make the\nreachable set conservative — a contended page is simply retained for a\nlater\n  VACUUM rather than freed unsafely.\n- **Ordering against compaction** is symmetric: whichever is admitted\nfirst\nruns, and the other either builds from the updated alive bits or\ndiscovers\nthe published output before applying deaths. This prevents both\nresurrection\n  of deleted documents and mutation through stale document IDs.\n- **Reclaim safety** keeps `dead_fxid` stamping, so a retired page\ncannot\nreach the FSM before old primary snapshots — or feedback-protected\nstandby\n  snapshots — are past it.\n- **Legacy statistics repair**: segments written before corpus\nstatistics were\ntracked are detected and corrected in place rather than being left to\nskew\n  BM25 scoring.\n\nParallel VACUUM can persist a zero-alive bitmap but cannot assign the\nreclaim\nXID needed to unlink it, so a later serial VACUUM or ordinary compaction\nnow\nprioritizes removing zero-alive segments even below the normal\ncompaction\nthreshold.\n\n## Validation\n\n- PostgreSQL 18 clean build, 79/79 SQL regression tests, formatting\nclean\n- New `vacuum_rebuild` regression test covering rebuild,\nlegacy-statistic\n  repair, and zero-alive segment removal\n- Extended `parallel_vacuum.sh`, `vacuum_concurrent_merge.sh`, and\n  `compaction_recovery.sh`\n- Deterministic nonblocking-compaction and inline-locking suites",
          "timestamp": "2026-09-28T00:17:56Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/710976a5250535d9c950395e54bf5cc85d89e240"
        },
        "date": 1790581618061,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2342.467775,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.427,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4304.546018,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.465,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7175.914621,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.557,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10478.027939,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.764,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "b628890d90a7aa571c01f54b6d21193d6e383e6a",
          "message": "Harden BM25 build progress tracking (#493)\n\n## Summary\n\n- start aggregate progress only after PostgreSQL creates an actual BM25\nindex object, avoiding false completion notices for `IF NOT EXISTS`\nno-ops\n- keep nested utility commands from replacing or contaminating an outer\npartitioned build's aggregate, including nested `CREATE INDEX` and\n`REINDEX`\n- discard active progress state when later utility processing fails,\nwhile retaining state across internal commits such as `CREATE INDEX\nCONCURRENTLY`\n- add focused regression coverage for actual-object activation, abort\ncleanup, nested DDL, and partition aggregation\n\nThis is the orthogonal build-progress tracking work extracted from #492.\n\n## Testing\n\n- PostgreSQL 17 full regression suite: 80/80 passed\n- formatting and regression-diff checks passed\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-09-29T05:21:48Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/b628890d90a7aa571c01f54b6d21193d6e383e6a"
        },
        "date": 1790667417483,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2493.237308,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.401,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4588.277643,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.436,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7285.968953,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.549,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10800.259217,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.741,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3296557626cf30eb95e26df9e98a2c59d624e52a",
          "message": "Validate tombstone chain links before reading pages (#525)\n\nReject invalid tombstone head and next-page pointers before reading\nbuffers. Drains now use the existing warning-and-recovery path,\npreserving valid prefixes; pending-page diagnostics raise corruption\nerrors without modifying the chain.\n\nAdd regression coverage for block zero, EOF, and past-EOF links in both\npositions.\n\nFixes #469.",
          "timestamp": "2026-09-30T03:30:03Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/3296557626cf30eb95e26df9e98a2c59d624e52a"
        },
        "date": 1790753862656,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2905.315127,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.344,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5121.988763,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.39,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7712.068797,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.519,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11811.661312,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.677,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4cdbfa14b83e15c8016c868f875a293ef1a1046a",
          "message": "Document Debian package publication process (#533)\n\nDocument PGDG apt onboarding and the recurring packaging/publication\nsteps. Keep apt availability non-blocking for 1.5.0 and CloudNativePG\nintegration a separate downstream follow-up.\n\nRefs #304.",
          "timestamp": "2026-10-01T03:12:49Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4cdbfa14b83e15c8016c868f875a293ef1a1046a"
        },
        "date": 1790840212402,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3142.560966,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.318,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6853.703109,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.292,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10943.645454,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.366,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15474.663642,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.517,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1790926446279,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2535.250663,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.394,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4248.721518,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.471,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7104.49884,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.563,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11189.230359,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.715,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791012768987,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3511.18689,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.285,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7068.859167,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.283,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11415.118717,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.35,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15870.056284,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.504,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791105499080,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2995.319142,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.334,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5389.96927,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.371,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9966.380826,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.401,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12579.822292,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.636,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791186778350,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3455.857943,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.289,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6777.21067,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.295,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10502.176237,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.381,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15905.701461,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.503,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791272046592,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2272.594845,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.44,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4131.122621,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.484,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6743.070262,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.593,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10059.090442,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.795,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791358578399,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3106.383868,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.322,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6768.309282,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.295,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10460.177703,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.382,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15666.516002,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.511,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791445273694,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2982.546414,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.335,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5001.448793,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.4,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8152.367448,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.491,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12082.180955,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.662,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791531380746,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3028.632136,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.33,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5061.655815,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7922.79165,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.505,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11962.298585,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.669,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791617530963,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2416.257566,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.414,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4093.693317,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.489,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6728.219437,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.595,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10395.904281,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.77,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791703886730,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3481.720447,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.287,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6976.703565,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.287,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10913.558231,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.367,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 14771.948043,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.542,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791791783077,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3505.541408,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.285,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7604.088899,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.263,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11506.562039,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.348,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 17473.406772,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.458,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791877297453,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2252.332477,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.444,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4095.029191,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.488,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6736.111717,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.594,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9979.23737,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.802,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1791963137609,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2288.253497,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.437,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4105.644421,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.487,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6733.352151,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.594,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9122.21602,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.877,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1",
          "message": "Fix maintenance when pg_textsearch is preloaded but not installed (#543)\n\nPreloaded utility hooks tried to look up the BM25 access method even in\ndatabases without pg_textsearch, breaking database/schema REINDEX,\nuntargeted VACUUM FULL and CLUSTER, and REASSIGN OWNED.\n\nReturn an empty index list when the access method is absent. Add\nregression coverage before extension installation, with a BM25 index,\nand after dropping the extension in the same session.",
          "timestamp": "2026-10-02T02:27:17Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a5fdfeb1b747475ab2fe8b24abc7602dcb95a5a1"
        },
        "date": 1792049466199,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2181.336469,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.458,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3941.819867,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.507,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6426.521041,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.622,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9627.177277,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.831,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kunal Singh",
            "username": "the-osiris",
            "email": "91742676+the-osiris@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4a05ce2a1f089b9eb29f470e762b8557a7ac8491",
          "message": "Security hardening: Fix NULL crash, DEBUG1 leakage, schema squatting (#558)\n\n## Summary\n\nThree security vulnerabilities have been fixed:\n\n1. **Issue 1: NULL ORDER BY Crash (SIGSEGV)** [CRITICAL]\n- `src/access/scan.c::tp_rescan_process_orderby()` dereferenced ORDER BY\nclause without checking `SK_ISNULL` flag\n   - Now returns graceful error instead of backend crash\n   - Severity: DoS via SIGSEGV\n\n2. **Issue 2: DEBUG1 CTID/Score Leakage Before RLS** [MEDIUM]\n- `src/access/scan.c::tp_gettuple()` logged CTID and BM25 scores\nunconditionally before RLS filtering\n   - Now only logs when `tp_log_scores=ON` (default OFF)\n   - Severity: Information disclosure\n\n3. **Issue 3: Search-Path Type/Operator Squatting** [MEDIUM]\n- `src/planner/hooks.c::lookup_bm25_oids_internal()` used unqualified\n`TypenameGetTypid()`, allowing search-path manipulation\n- Now caches pg_textsearch schema OID and uses qualified\n`GetSysCacheOid2()` lookups\n   - Severity: Type confusion / shadow type injection\n\n## Changes\n\n**Source files modified:**\n- `src/access/scan.c` (2 fixes: SK_ISNULL guard + logging gate)\n- `src/planner/hooks.c` (1 fix: schema OID caching + qualified lookups)\n\n**Regression tests added:**\n- `test/sql/security_null_orderby.sql` (Issue 1)\n- `test/sql/security_debug_rls.sql` (Issue 2)\n- `test/sql/security_schema_squatting.sql` (Issue 3)\n\n## Compatibility\n\n- ✅ Backward compatible (no API changes)\n- ✅ Zero performance impact\n- ✅ Follows PostgreSQL 79-character line wrap convention\n- ✅ All three fixes are defensive-only (error-path guards)\n\n## Testing\n\n- Full `make installcheck` passes with all three tests included\n- Verified on PostgreSQL 15, 16, 17 with assertions enabled\n\n---------",
          "timestamp": "2026-10-15T18:34:51Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4a05ce2a1f089b9eb29f470e762b8557a7ac8491"
        },
        "date": 1792135649042,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2302.926005,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.434,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4212.88404,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.475,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6796.18386,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.589,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10211.731127,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.783,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792221898177,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2882.154138,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.347,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4990.800753,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.401,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8058.693674,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.496,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12135.715329,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.659,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792308340473,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2925.420551,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.342,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5051.939602,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.396,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8149.27818,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.491,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12122.411943,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.66,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792395776531,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2337.925582,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.428,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4403.220053,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.454,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7009.64916,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.571,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9180.302602,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.871,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792481360754,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3356.687984,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.298,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6683.041651,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.299,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10190.386378,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.393,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 14391.190186,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.556,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792567903857,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3269.438758,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.306,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6644.491984,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.301,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10633.068826,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.376,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 16064.644219,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.498,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792654351650,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2274.350491,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.44,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4157.043102,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.481,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6784.020005,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.59,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8757.647224,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.913,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792740800591,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2325.581318,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.43,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4123.452466,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.485,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6726.998873,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.595,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10089.343156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.793,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792826808027,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3338.766368,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.3,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6932.943386,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.288,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10403.172521,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.384,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15686.429615,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.51,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1792913132666,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3410.741362,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.293,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6689.246607,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.299,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10221.451703,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.391,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15173.423096,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.527,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1793002354558,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1704.672671,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.587,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3305.326841,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.605,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5772.379479,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.693,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7520.747709,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.064,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1793086531787,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2270.982046,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.44,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4285.773835,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.467,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6814.993339,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.587,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8961.178285,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.893,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1793172272070,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2709.593582,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.369,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5066.938074,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6927.250673,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.577,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12407.234098,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.645,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1793258676456,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3447.566646,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.29,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6236.571018,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.321,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9608.141494,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.416,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 13900.910633,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.576,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "4efe5248464eb20c8c2545b6d6fd5dfa20609b41",
          "message": "test: avoid TCP port collisions in recovery tests (#567)\n\n## Summary\n\nCloses #566.\n\nMove `compaction_recovery.sh` and `standby_reclaim.sh` to private, short\nUnix-socket directories with TCP listeners disabled. This removes their\ndependency on fixed TCP ports without reintroducing workspace\nsocket-path length limits.\n\n## Failure mechanism\n\nIn the affected CI runs, PostgreSQL could not bind the configured IPv4\nlocalhost port but successfully started on IPv6. `pg_ctl start -w`\ntherefore reported success, while the scripts’ subsequent connections to\n`127.0.0.1` failed with `Connection refused`.\n\nThe original socket owner is unknown. An ephemeral-port collision is\nplausible, but this change does not depend on that hypothesis: these\ntests no longer open TCP listeners.\n\nEvidence:\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902192\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38963119105/job/117182902089\n-\nhttps://github.com/timescale/pg_textsearch/actions/runs/38966039790/job/117193204020\n\n## Changes\n\n- Add opt-in `REPL_SOCKET_ONLY=1` support to the shared replication\nhelpers.\n- Allocate a private `/tmp/pgts-repl.XXXXXX` directory at primary setup,\nexport it as `PGHOST`, and configure `listen_addresses` to be empty.\n- Let standbys inherit the socket-only transport through\n`pg_basebackup`; remove the owned directory after node shutdown during\ncleanup.\n- Enable this mode in the two affected recovery scripts. Other callers\nretain their existing transport settings.\n- Add a no-server harness regression test covering\nprimary/cascading-standby configuration, unique directories, default and\nexplicit TCP modes, preservation of caller-owned directories, and\nfailure cleanup/status propagation. Run it through the existing\nSQL/local/injection test targets.\n\n## Validation\n\nValidated in isolated Linux aarch64 Podman containers using PostgreSQL\n18.4 built with assertions, debugging, and injection points enabled:\n\n- Built and installed PostgreSQL, the extension, and its injection-point\ntest module.\n- Bound IPv4 TCP ports `55438`, `55439`, `55464`, and `55465` without\nlistening. Both recovery scripts from unmodified `main` reproduced the\noriginal bind-conflict/connection-refused failure.\n- Both complete patched recovery scripts passed with all four TCP ports\nstill occupied; no private socket directories leaked.\n- `make installcheck`: **all 92 SQL tests passed**, including\ninjection-point tests, plus prerequisite harness/compression/benchmark\nchecks.\n- `make` passed.\n- `make format-check` passed using CI’s pinned `clang-format 21.1.8`.\n- New harness test passed locally; Bash syntax checks, its ShellCheck\ncheck, and `git diff --check` passed.\n\nThe full regression run used a disposable tmpfs-backed database after an\ninitial attempt exhausted the nearly-full Podman VM disk during\n`parallel_build`. The successful rerun completed the entire suite.\nTemporary validation containers were removed; no unrelated\ncontainers/images or existing database clusters were modified.\n\nNo extension C code or SQL behavior changes.",
          "timestamp": "2026-10-16T21:56:27Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/4efe5248464eb20c8c2545b6d6fd5dfa20609b41"
        },
        "date": 1793344996340,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3404.091513,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.294,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7442.242167,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.269,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11715.706099,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.341,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15440.269496,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.518,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793431134717,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3548.80728,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.282,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6953.84218,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.288,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11417.141767,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.35,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 16213.1509,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.493,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793517656591,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3506.606329,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.285,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7209.733836,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.277,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11591.118913,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.345,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15698.661239,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.51,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793604251091,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3524.02227,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.284,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7076.455329,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.283,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11368.437921,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.352,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 16340.201016,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.49,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793690505088,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3535.925787,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.283,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7058.317199,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.283,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11395.500624,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.351,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 16283.955769,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.491,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793776861774,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3520.267996,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.284,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6838.286156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.292,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10166.863756,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.393,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15734.129912,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.508,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793863266348,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2484.106159,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.403,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4409.593984,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.454,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7192.908081,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.556,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10026.34183,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.798,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1793949598067,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3579.474155,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.279,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 6559.321924,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.305,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11125.935748,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.36,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 16025.065622,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.499,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1794035886477,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2443.708917,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4249.765648,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.471,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6921.274043,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.578,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10262.25745,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.78,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1794122493670,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2285.654684,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.438,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4122.73928,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.485,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4949.587275,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.808,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 5357.723015,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.493,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Raphael Fakhri",
            "username": "RaphaelFakhri",
            "email": "rjf11@mail.aub.edu"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "09a66ace3c318201f7f5fce198fd3becadb831d2",
          "message": "Quantize memtable document lengths in BM25 index scans (#575)\n\n## Problem\n\nThe BM25 index scan scores memtable rows with their exact document\nlength. Segments and the standalone `<@>` operator use the\nfieldnorm-quantized length (`decode_fieldnorm(encode_fieldnorm(len))`),\nand `bm25_text_bm25query_score` notes that it does this so the operator\nmatches index scans.\n\nFor documents longer than 39 tokens the two lengths differ, so the top-k\nheap ranks memtable rows by scores that differ from the scores the query\nreports. `ORDER BY col <@> q LIMIT n` can return rows out of score order\nor leave out better-scoring rows until the memtable is spilled. After\n`bm25_spill_index()` the same query returns the correct top N.\n\nFixes #557. Also covers #573, which reports the same root cause.\n\n## Approach\n\nApply the same fieldnorm encode/decode to the memtable document length\nin `score_memtable_single_term()` and in the multi-term memtable scorer\nin `src/scoring/bmw.c`, before the score enters the top-k heap. Stored\nlengths, corpus statistics, and the on-disk format are unchanged, so no\nreindex is needed.\n\n## Tests\n\n- Adds a case to `test/sql/bmw.sql`: two memtable documents where the\nexact lengths rank doc 2 first and the quantized lengths rank doc 1\nfirst. The ordered index scan must return the same order before and\nafter `bm25_spill_index()`.\n- Updates `test/expected/strings.out`: the `log_scores` notice for the\n23,614-character document now reports `-4.2254`, the same score the\nquery returns for that row. The old expected value `-4.2077` came from\nthe exact-length path.\n- Without the `bmw.c` change, `make installcheck REGRESS=\"bmw strings\"`\nfails both tests. With it, both pass.\n- `make installcheck` on PostgreSQL 17.11: all 82 tests pass.\n- The reproduction script from #557 now reports no missing rows and 0\norder violations before the spill. Without the change it reports 2\nmissing rows and 7 order violations.\n- `clang-format` 21.1.8 (the CI version) reports no changes under\n`src/`.\n\n## User-visible effects\n\nIndex scans over unspilled data return the same top N, in the same\norder, as a sequential scan or a scan after a spill. Scores logged with\n`pg_textsearch.log_scores` for memtable rows longer than 39 tokens now\nmatch the scores the query returns.",
          "timestamp": "2026-10-30T20:32:24Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/09a66ace3c318201f7f5fce198fd3becadb831d2"
        },
        "date": 1794208864159,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2475.029861,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.404,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4457.371452,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.449,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7306.116692,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.547,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9590.633866,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.834,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e78372cd82287245d8e550908a2c64e265fdf573",
          "message": "Resolve the planner score stub by OID in the extension namespace (#596)\n\n## Summary\n\n`make_stub_funcexpr()` resolved `bm25_get_current_score()` with an\nunqualified `LookupFuncName()`, so the planner looked up its own helper\nthrough the **querying role's `search_path`**. A role with `CREATE` on a\nschema that precedes the extension schema could define its own\nzero-argument `bm25_get_current_score()` and have it planned into, and\nexecuted by, any BM25 `ORDER BY` query run by any user with that\n`search_path`, with that user's privileges.\n\nThis resolves the stub once in `lookup_bm25_oids_internal()` with a\n`PROCNAMEARGSNSP` syscache lookup pinned to the extension namespace OID,\nalongside the type and operator lookups that #558 already moved off\n`search_path`, and caches it in `BM25OidCache`. A `PROCOID` invalidation\ncallback keeps the cached OID current across drop/recreate.\n`make_stub_funcexpr()` now takes the cache and returns `NULL` when the\nOID is invalid, leaving the original expression in place.\n\nBecause a syscache lookup performs no ACL check, this also fixes #595: a\nname-based lookup (qualified or not) requires the querying role to hold\n`USAGE` on the extension schema, which breaks readers querying through\nan owner's view. That role can now run the index-ordered query with the\nextension schema absent from `search_path` and without `USAGE` on it.\n\n## Relationship to #565\n\nSupersedes the stub-lookup commit of #565 by @the-osiris, which\nschema-qualified the name instead. The namespace-OID approach closes the\nsame `search_path` hole and the USAGE problem in one change, and lets\nthe security fix land independently of the RLS and PG17 work in that PR.\nThe `extension_schema_oid` caching idea is from #565; credited as\nco-author. After this merges, #565 will conflict in\n`make_stub_funcexpr()`; taking `main`'s version resolves it.\n\n## Tests\n\n`test/sql/schema.sql`, inside the existing hostile-`search_path` block:\n\n- A shadow `bm25_shadow.bm25_get_current_score()` earlier in\n`search_path` that `RAISE`s if ever planned in. On unpatched `main` this\n**is invoked**: `ERROR: shadow bm25_get_current_score invoked`. `EXPLAIN\nVERBOSE` now shows `bm25_real.bm25_get_current_score()`.\n- A reader with `SELECT` on a `public` view over an indexed table,\n`search_path = public`, and `has_schema_privilege('bm25_real','USAGE') =\nfalse`, runs the view. On `main`: `function bm25_get_current_score()\ndoes not exist`.\n\nFull `make installcheck` 82/82 on PG 18.6 debug/assert; clang-format\n21.1.8 clean.\n\nCloses #595. Addresses finding 2 of Linear AGE-975.\n\nCo-authored-by: Kunal Singh <91742676+the-osiris@users.noreply.github.com>",
          "timestamp": "2026-11-10T01:26:58Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e78372cd82287245d8e550908a2c64e265fdf573"
        },
        "date": 1794295278020,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2378.908071,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4325.540711,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.462,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6865.161969,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.583,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8926.352454,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.896,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "01d637c0313609631713e32ed29c9b56e0b6fb2e",
          "message": "Drop pg_attribute_unused() from static inline helpers in dump.h (#599)\n\n## Summary\n\n`test-pg19-beta (gcc)` fails on the ubuntu-26.04 runner (GCC 15):\n\n```\n.//src/debug/dump.h:35:1: error: 'maybe_unused' attribute ignored [-Werror=attributes]\n   35 | pg_attribute_unused() dump_init_file(DumpOutput *out, FILE *fp)\n```\n\nPostgreSQL 19 defines `pg_attribute_unused()` as C23 `[[maybe_unused]]`.\n`dump.h` put it between the return type and the function name, a\nposition where a standard attribute does not appertain to the\ndeclaration, so GCC 15 ignores it and `-Werror=attributes` turns that\ninto an error. GCC 13 on the 24.04 image accepted it silently.\n\nThe attribute was never doing anything: neither GCC nor Clang warns\nabout unused `static inline` functions defined in a header (verified\nwith `-Wall -Wextra -Wunused-function` on a TU that includes `dump.h`\nand uses nothing from it). Remove it from the five sites.\n\nNon-gating job (`all-tests-passed` excludes PG19 beta), so not blocking\nanything, but it should be green. Builds clean on PG18.6; `preload\ndropped basic` regressions pass locally. Depends on #598 for the rest of\nCI to run.",
          "timestamp": "2026-11-10T21:09:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/01d637c0313609631713e32ed29c9b56e0b6fb2e"
        },
        "date": 1794381598700,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2959.586864,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.338,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4975.914053,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.402,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8402.117596,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.476,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12558.757742,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.637,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "01d637c0313609631713e32ed29c9b56e0b6fb2e",
          "message": "Drop pg_attribute_unused() from static inline helpers in dump.h (#599)\n\n## Summary\n\n`test-pg19-beta (gcc)` fails on the ubuntu-26.04 runner (GCC 15):\n\n```\n.//src/debug/dump.h:35:1: error: 'maybe_unused' attribute ignored [-Werror=attributes]\n   35 | pg_attribute_unused() dump_init_file(DumpOutput *out, FILE *fp)\n```\n\nPostgreSQL 19 defines `pg_attribute_unused()` as C23 `[[maybe_unused]]`.\n`dump.h` put it between the return type and the function name, a\nposition where a standard attribute does not appertain to the\ndeclaration, so GCC 15 ignores it and `-Werror=attributes` turns that\ninto an error. GCC 13 on the 24.04 image accepted it silently.\n\nThe attribute was never doing anything: neither GCC nor Clang warns\nabout unused `static inline` functions defined in a header (verified\nwith `-Wall -Wextra -Wunused-function` on a TU that includes `dump.h`\nand uses nothing from it). Remove it from the five sites.\n\nNon-gating job (`all-tests-passed` excludes PG19 beta), so not blocking\nanything, but it should be green. Builds clean on PG18.6; `preload\ndropped basic` regressions pass locally. Depends on #598 for the rest of\nCI to run.",
          "timestamp": "2026-11-10T21:09:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/01d637c0313609631713e32ed29c9b56e0b6fb2e"
        },
        "date": 1794468043289,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2418.10761,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.414,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4284.745582,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.467,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6652.315993,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.601,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9813.646616,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.815,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "01d637c0313609631713e32ed29c9b56e0b6fb2e",
          "message": "Drop pg_attribute_unused() from static inline helpers in dump.h (#599)\n\n## Summary\n\n`test-pg19-beta (gcc)` fails on the ubuntu-26.04 runner (GCC 15):\n\n```\n.//src/debug/dump.h:35:1: error: 'maybe_unused' attribute ignored [-Werror=attributes]\n   35 | pg_attribute_unused() dump_init_file(DumpOutput *out, FILE *fp)\n```\n\nPostgreSQL 19 defines `pg_attribute_unused()` as C23 `[[maybe_unused]]`.\n`dump.h` put it between the return type and the function name, a\nposition where a standard attribute does not appertain to the\ndeclaration, so GCC 15 ignores it and `-Werror=attributes` turns that\ninto an error. GCC 13 on the 24.04 image accepted it silently.\n\nThe attribute was never doing anything: neither GCC nor Clang warns\nabout unused `static inline` functions defined in a header (verified\nwith `-Wall -Wextra -Wunused-function` on a TU that includes `dump.h`\nand uses nothing from it). Remove it from the five sites.\n\nNon-gating job (`all-tests-passed` excludes PG19 beta), so not blocking\nanything, but it should be green. Builds clean on PG18.6; `preload\ndropped basic` regressions pass locally. Depends on #598 for the rest of\nCI to run.",
          "timestamp": "2026-11-10T21:09:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/01d637c0313609631713e32ed29c9b56e0b6fb2e"
        },
        "date": 1794554482094,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2109.45725,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.474,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4043.424516,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.495,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6704.702429,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.597,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9605.694482,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.833,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "01d637c0313609631713e32ed29c9b56e0b6fb2e",
          "message": "Drop pg_attribute_unused() from static inline helpers in dump.h (#599)\n\n## Summary\n\n`test-pg19-beta (gcc)` fails on the ubuntu-26.04 runner (GCC 15):\n\n```\n.//src/debug/dump.h:35:1: error: 'maybe_unused' attribute ignored [-Werror=attributes]\n   35 | pg_attribute_unused() dump_init_file(DumpOutput *out, FILE *fp)\n```\n\nPostgreSQL 19 defines `pg_attribute_unused()` as C23 `[[maybe_unused]]`.\n`dump.h` put it between the return type and the function name, a\nposition where a standard attribute does not appertain to the\ndeclaration, so GCC 15 ignores it and `-Werror=attributes` turns that\ninto an error. GCC 13 on the 24.04 image accepted it silently.\n\nThe attribute was never doing anything: neither GCC nor Clang warns\nabout unused `static inline` functions defined in a header (verified\nwith `-Wall -Wextra -Wunused-function` on a TU that includes `dump.h`\nand uses nothing from it). Remove it from the five sites.\n\nNon-gating job (`all-tests-passed` excludes PG19 beta), so not blocking\nanything, but it should be green. Builds clean on PG18.6; `preload\ndropped basic` regressions pass locally. Depends on #598 for the rest of\nCI to run.",
          "timestamp": "2026-11-10T21:09:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/01d637c0313609631713e32ed29c9b56e0b6fb2e"
        },
        "date": 1794640816911,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2706.779374,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.369,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4657.611262,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.429,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7422.555101,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.539,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11981.217735,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.668,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "01d637c0313609631713e32ed29c9b56e0b6fb2e",
          "message": "Drop pg_attribute_unused() from static inline helpers in dump.h (#599)\n\n## Summary\n\n`test-pg19-beta (gcc)` fails on the ubuntu-26.04 runner (GCC 15):\n\n```\n.//src/debug/dump.h:35:1: error: 'maybe_unused' attribute ignored [-Werror=attributes]\n   35 | pg_attribute_unused() dump_init_file(DumpOutput *out, FILE *fp)\n```\n\nPostgreSQL 19 defines `pg_attribute_unused()` as C23 `[[maybe_unused]]`.\n`dump.h` put it between the return type and the function name, a\nposition where a standard attribute does not appertain to the\ndeclaration, so GCC 15 ignores it and `-Werror=attributes` turns that\ninto an error. GCC 13 on the 24.04 image accepted it silently.\n\nThe attribute was never doing anything: neither GCC nor Clang warns\nabout unused `static inline` functions defined in a header (verified\nwith `-Wall -Wextra -Wunused-function` on a TU that includes `dump.h`\nand uses nothing from it). Remove it from the five sites.\n\nNon-gating job (`all-tests-passed` excludes PG19 beta), so not blocking\nanything, but it should be green. Builds clean on PG18.6; `preload\ndropped basic` regressions pass locally. Depends on #598 for the rest of\nCI to run.",
          "timestamp": "2026-11-10T21:09:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/01d637c0313609631713e32ed29c9b56e0b6fb2e"
        },
        "date": 1794727189399,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2513.610201,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.398,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4209.219719,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.475,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7084.69907,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.565,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10929.84411,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.732,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "01d637c0313609631713e32ed29c9b56e0b6fb2e",
          "message": "Drop pg_attribute_unused() from static inline helpers in dump.h (#599)\n\n## Summary\n\n`test-pg19-beta (gcc)` fails on the ubuntu-26.04 runner (GCC 15):\n\n```\n.//src/debug/dump.h:35:1: error: 'maybe_unused' attribute ignored [-Werror=attributes]\n   35 | pg_attribute_unused() dump_init_file(DumpOutput *out, FILE *fp)\n```\n\nPostgreSQL 19 defines `pg_attribute_unused()` as C23 `[[maybe_unused]]`.\n`dump.h` put it between the return type and the function name, a\nposition where a standard attribute does not appertain to the\ndeclaration, so GCC 15 ignores it and `-Werror=attributes` turns that\ninto an error. GCC 13 on the 24.04 image accepted it silently.\n\nThe attribute was never doing anything: neither GCC nor Clang warns\nabout unused `static inline` functions defined in a header (verified\nwith `-Wall -Wextra -Wunused-function` on a TU that includes `dump.h`\nand uses nothing from it). Remove it from the five sites.\n\nNon-gating job (`all-tests-passed` excludes PG19 beta), so not blocking\nanything, but it should be green. Builds clean on PG18.6; `preload\ndropped basic` regressions pass locally. Depends on #598 for the rest of\nCI to run.",
          "timestamp": "2026-11-10T21:09:47Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/01d637c0313609631713e32ed29c9b56e0b6fb2e"
        },
        "date": 1794814065916,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2383.031882,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4253.343543,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.47,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7020.829618,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.57,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9618.648493,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.832,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "7da7da58acaee9996c7c84aca02488419a5d93fb",
          "message": "Validate BM25 index relation types in query input (#607)\n\nReject tables and non-BM25 indexes when resolving explicit index names,\nand validate stored index OIDs under lock before standalone scoring.\nBinary COPY and replication preserve query values without catalog\nvalidation, including references to dropped indexes.\n\nPreserves partitioned BM25 indexes and queries without an explicit\nindex, with regression coverage for name validation, binary round-trips,\nand use-time rejection.\n\nPorts #514, originally contributed by @pavankrishna13, onto current\nmain.\n\n---------\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-11-17T04:52:08Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/7da7da58acaee9996c7c84aca02488419a5d93fb"
        },
        "date": 1794900072832,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2345.82706,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.426,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4209.133932,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.475,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6814.914217,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.587,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9090.67345,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.88,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "John Pruitt",
            "username": "jgpruitt",
            "email": "jgpruitt@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d28c76594ca854995bb6e8b223d0505f0fb41714",
          "message": "Fix document-length truncation in single-term segment scoring (#588)\n\n## Summary\n\nFixes #587.\n\nSingle-term segment scoring currently reads the decoded fieldnorm length\nthrough a `uint16` iterator field. A 70,000-token document quantizes to\n65,560, which is then truncated to **24**. This inflates its score and\ncan return the wrong top-N rows after a spill.\n\n- Widen `TpSegmentPosting.doc_length` to `uint32`, matching\n`decode_fieldnorm()`.\n- Remove the narrowing casts in both the next and seek iterator paths.\n- Update the packed-size assertion and comments from 14 to 16 bytes;\nmember offsets remain unchanged.\n- Add a focused `bmw_long_documents` SQL regression.\n\n## Regression coverage\n\nThe fixture includes a short document and documents with 65,559, 65,560,\nand 70,000 tokens. Distinct padding tokens avoid PostgreSQL's per-lexeme\nposition-count cap.\n\nIt checks:\n\n- A sequential-scan reference and the actual ordered-index plan.\n- Single- and multi-term top-1 selection before and after spilling.\n- Internal segment scores against independently evaluated `<@>` scores,\nwith a floating-point tolerance.\n- Both compressed and uncompressed segment blocks.\n\nAgainst unmodified main, the new regression fails at the single-term\ntop-1 and score-consistency checks in both segment configurations. The\nmulti-term checks continue to pass.\n\n## Compatibility and scope\n\n`TpSegmentPosting` is the current **in-memory iterator output**, not the\npersisted block-posting format. This changes neither stored fieldnorms\nnor the disk format, so no reindex or migration is required. The normal\nserver restart after replacing the extension library still applies.\n\nRelated: #573 and #575. This is the separate, pre-existing segment\ntruncation bug, not the memtable raw-versus-quantized-length mismatch.\nThe fix is based on main and does not depend on #575.\n\n## Validation\n\nLocally on PostgreSQL 18.6, ARM64, debug/assert-enabled, UTF-8:\n\n- [x] Build succeeded.\n- [x] `make installcheck`: **all 83 SQL regressions passed**, including\nBoolean/prefix, VACUUM, compression, and BMW tests.\n- [x] `make format-check` passed with clang-format 21.1.8.\n- [x] Confirmed the new regression fails at the expected assertions with\nthe unmodified main binary.\n- [x] Created and spilled the original two-document reproduction with\nthe old binary, then restarted with the fixed binary and verified\ncorrect top-1 selection and scores **without rebuilding the index**.",
          "timestamp": "2026-11-18T04:04:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d28c76594ca854995bb6e8b223d0505f0fb41714"
        },
        "date": 1794986455004,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2917.898514,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.343,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5053.521914,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.396,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8436.324681,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.474,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12461.428292,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.642,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "me1t0ut",
            "username": "me1t0ut",
            "email": "45817393+me1t0ut@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "8923a5ba16df2731627dfbde6f6e3b62e5b8273b",
          "message": "Fix session-lock cleanup after RLS DDL acquisition errors (#606)\n\nFixes #605\n\n## Problem\n\nIf protected DDL acquires the stable RLS guard and then times out\nacquiring the extension-object lock, a caught PL/pgSQL exception can\nleave the first session lock held after successful outer commit. Other\nsessions' protected BM25 DDL remains blocked.\nThe guard uses PostgreSQL’s standard session-level heavyweight object\nlocks because it must survive internal commits during CREATE INDEX\nCONCURRENTLY and REINDEX CONCURRENTLY. This PR makes acquisition\nexception-safe by unwinding partial acquisitions while preserving outer\nownership, preventing a caught error from leaving a lock that survives\nsuccessful commit and, on the tested PostgreSQL 17.4 non-assert build,\nbackend exit.\n\n## Fix\n\nMake both session-lock acquisitions exception-safe: finish core\nlock-wait cleanup, release any newly granted session acquisition, and\nunwind the stable acquisition if the second stage fails. Preserve\ninherited lock ownership and the existing stable-to-extension lock\norder, nested nonblocking policy, and concurrent-index internal-commit\nbehavior.\n\nExtend the existing RLS shell regression with caught timeouts at each\nstage, subsequent DDL and backend exit, plus a caught nested-error case\nthat verifies outer protection through commit and complete release\nafterward.\n\n## Verification\n\n- Stock PostgreSQL 17.4: full `make installcheck` (82/82) and complete\nRLS DDL locking shell suite.\n- Stock PostgreSQL 18.3 with assertions and injection points: full `make\ninstallcheck` (92/92) and complete RLS DDL locking shell suite.\n- The new shell regression fails on unmodified upstream at the\nretained-lock assertion after the second acquisition times out.\n- In each major, eight additional cases cover repeated lock timeouts and\nexplicit cancellation at both stages, same-backend reuse, peer DDL and\nclean backend exit.\n- `make format-check`, `bash -n`, and `git diff --check`.",
          "timestamp": "2026-11-19T01:33:54Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/8923a5ba16df2731627dfbde6f6e3b62e5b8273b"
        },
        "date": 1795072827076,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3196.22239,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.313,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5370.820148,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.372,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8141.86262,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.491,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12660.888518,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.632,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "653014d4f6e2e63a60323701aea5e8ad7c9d87f9",
          "message": "Fix hang after a failed memtable cache allocation (#615)\n\nFixes #591.\n\nA failed shared-memory allocation while building the memtable cache\ncould hang the backend forever and block writers on the index.\n`dsm_create()` raises `ERROR` with DSA and dshash LWLocks still held;\nthe cold build's `PG_CATCH` then cleared the cache and self-deadlocked\non them. Both apply paths also released LWLocks after `errfinish()`\nreset the interrupt holdoff count, which is an assertion failure in\ndebug builds.\n\n- Build and catch-up no longer clean up while unwinding. They keep the\ncache cursor invalid until the walk completes, abort releases the locks,\nand the next apply drops the partial cache before admission checks.\n- A new term's string and posting list are allocated before its\nstring-table entry is inserted, so other backends never see a partially\ninitialized key. Allocations not yet inserted are freed by the next\ncache clear.\n- `cache_error_injection` fails allocations during cold builds and\ncatch-ups, then checks that the partial cache is dropped, results are\ncorrect, and writes proceed.\n\nValidation: PG18 debug/injection SQL suite (94/94) and the multi-backend\ncache shell tests; PG17 release SQL suite (83/83). With the postmaster's\nfile-size limit forcing a real `dsm_create()` failure, `main` hangs both\nthe query and a concurrent `INSERT` on `tapir_global_dsa`; with this\nchange the query errors, the insert succeeds, and the cache rebuilds\nonce space is available.",
          "timestamp": "2026-11-20T04:20:03Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/653014d4f6e2e63a60323701aea5e8ad7c9d87f9"
        },
        "date": 1795159328793,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2243.987119,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.446,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4849.311176,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.412,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8421.214783,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.475,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10758.461861,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.744,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "5419bfb287762ea5a9a3a867d954a601ddcf56bc",
          "message": "Fix big-endian bitpack decoding in segment compression (#619)\n\nNormalize compressed posting-list loads on big-endian platforms so\ndocument IDs and frequencies decode correctly.\n\nReplaces #550.",
          "timestamp": "2026-11-20T18:16:22Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/5419bfb287762ea5a9a3a867d954a601ddcf56bc"
        },
        "date": 1795245581943,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2475.318979,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.404,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4271.979797,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.468,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6276.776841,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.637,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9159.094396,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.873,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "5f715d72d1eab7d57b204458175f0325b94ade60",
          "message": "Fix partition-local scoring with parent BM25 indexes (#618)\n\nUse each row's leaf-partition statistics when scoring through a parent\nBM25 index, including implicit queries and nested partitions. Preserve\nparent-only permissions and ordered index scans; error when partition\ncontext is unavailable.\n\nFixes #552.",
          "timestamp": "2026-11-22T04:28:34Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/5f715d72d1eab7d57b204458175f0325b94ade60"
        },
        "date": 1795331948660,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3643.383676,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.274,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7497.046201,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.267,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11308.630428,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.354,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 16703.16215,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.479,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kerem Urhan",
            "username": "walsykerem",
            "email": "walsykeremurhan@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "a07c9ba6c8e001a8abffdb21b4bdea5b884b3b11",
          "message": "Move operand cap check before Boolean term dedup (#620)\n\nMove the 64-operand cap check before Boolean term dedup.\n\n`tp_boolean_execute` called `tp_boolean_extract_terms` first. A\nparameterized `@@` query with more than 64 exact operands ran an O(N^2)\ndedup, about 5e9 memcmps at N=100000, before returning the limit error.\nThe check now uses the existing `tp_boolean_query_exact_operand_count`\nhelper. Error code, message and accepted queries are unchanged.\n\nVerified: 3 rounds fail on original and pass on fix. One source file\nchanged, +9/-6. Behavior and exported symbols match the original. Docker\nPostgreSQL 17: SQL output identical, installcheck 83/83 on both builds,\n23/23 upgrade edges rc=0, final version 1.6.0-dev.\n\nPre-existing issue, not from this change: a continuous 0.0.1 to\n1.6.0-dev upgrade stops at 0.6.1 to 1.0.0 with `ERROR: function\nbm25_summarize_index(text) does not exist`. Original and fixed behave\nthe same. Individual edges all pass.\n\nCo-authored-by: walsykerem <walsykerem@users.noreply.github.com>\nCo-authored-by: Todd J. Green <tjgreen@gmail.com>",
          "timestamp": "2026-11-23T04:56:08Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/a07c9ba6c8e001a8abffdb21b4bdea5b884b3b11"
        },
        "date": 1795418573565,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2480.352,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.403,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4224.997798,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.473,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7266.610787,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.55,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10534.950876,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.759,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "8827063c73f53fd90433dd6371db53c13d0a9c59",
          "message": "Release v1.6.0 (#626)\n\nFinalize v1.6.0 version references and SQL filenames, with release and\nupgrade notes and the linear `1.5.0 -> 1.5.1 -> 1.6.0` upgrade path.\n\nStrengthen upgrade coverage with exact version checks, fresh-install\ncatalog parity, partition-local `text`/`text[]` scoring, and fail-fast\nclean installs.\n\nVerified on PostgreSQL 17/18: all 87 SQL regressions, all 17 historical\nupgrade paths, storage matrices (including strict 1.5.1 upgrades),\nquoted\nschemas, and negative checks.",
          "timestamp": "2026-11-23T16:58:58Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/8827063c73f53fd90433dd6371db53c13d0a9c59"
        },
        "date": 1795504821823,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2486.361364,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.402,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4258.815069,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.47,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7328.296127,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.546,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10558.052675,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.758,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1795591252688,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3568.650726,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.28,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7233.639725,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.276,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 11253.236445,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.355,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 14569.998652,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.549,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1795677656983,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3478.89596,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.287,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7044.330814,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.284,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10038.092275,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.398,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 14235.33553,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.562,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1795764081893,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2514.438005,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.398,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4509.87552,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.443,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7282.379047,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.549,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10679.110261,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.749,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1795850297086,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2479.870139,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.403,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4481.665737,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.446,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7210.732702,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.555,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10590.997689,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.755,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1795936742149,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1870.285265,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.535,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3666.13392,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.546,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7464.738037,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.536,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9767.467229,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.819,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1796023474308,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2512.006265,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.398,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4301.214636,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.465,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7348.614584,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.544,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10520.57849,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.76,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1796110160970,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2596.340403,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.385,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4590.569086,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.436,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7503.478232,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.533,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10797.117604,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.741,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1796196548645,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2524.35262,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.396,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4439.367768,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.451,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 4699.755258,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.851,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 5011.496522,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.596,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "193ba06642321f3550ab8098c51912aed1d5b39b",
          "message": "Restore cached BM25 scores for correlated filters (#637)\n\nRestore index-score reuse for verified plain correlated lookups. Nested\nscans, opaque callbacks, external parameter hooks, and unsafe InitPlans\nretain standalone scoring.\n\nThe issue reproducer drops from ~81 ms to ~1.7 ms locally, with\nunchanged rows, ordering, and four-decimal scores.\n\nFixes #636.",
          "timestamp": "2026-11-25T00:40:01Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/193ba06642321f3550ab8098c51912aed1d5b39b"
        },
        "date": 1796283020625,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2498.365707,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.4,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4668.282096,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.428,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8419.310704,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.475,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10178.025021,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.786,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "khan",
            "username": "aikhanjum",
            "email": "ajumashukurov@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "cd215ad0e1941ca79cbf859bf35e686bcecf57ad",
          "message": "fix: check the partial index predicate first in parallel builds (#641)\n\nFixes #593.\n\n## Problem\n\nThe parallel build worker in `src/access/build_parallel.c` called\n`FormIndexDatum()` on every heap row and only then checked the partial\nindex predicate. A partial expression index paid for its expression on\nrows it would never index. Build time grew with the table instead of\nwith the indexed rows, and an expression that is only valid for the\nindexed rows could fail the build.\n\nThe serial build never had this problem. `table_index_build_scan()` goes\nthrough `heapam_index_build_range_scan()`, which checks the predicate\nbefore it calls `FormIndexDatum()`.\n\n## Change\n\nCheck the predicate first in the worker's scan loop, in the same order\nas the serial build. Rows outside the index skip the expression. The\nindexed documents are the same, and nothing changes in the serial path\nor on disk.\n\n## Tests\n\nNew regression test `parallel_build_partial_expr`. It builds a partial\nindex on an IMMUTABLE expression that raises for any row outside the\npredicate, over 200,000 rows with 200 inside the predicate. The serial\nbuild and the parallel build both index the same 200 rows. Like\n`parallel_build_hot_root`, the expected output includes `launched 2 of 2\nrequested workers`, so a run that falls back to the serial path fails\ninstead of passing.\n\n| Check | main | this branch |\n|---|---|---|\n| `parallel_build_partial_expr` | fails, a worker raises `index\nexpression evaluated for tenant 2` | passes |\n| `make installcheck` | | 88 of 88 pass |\n| `make format-check` | | passes |\n| Repro from #593, serial build | 150 ms | 172 ms |\n| Repro from #593, parallel build with 2 workers | 26,988 ms | 176 ms |\n\nThe timings come from the reporter's script in #593, run on macOS arm64\nwith PostgreSQL 18.7, with a `VACUUM` and `CHECKPOINT` after the load so\nboth builds start from the same state. Both builds index 200 documents\non both branches.\n\n## Validation\n\nPostgreSQL 18.7 (Homebrew) on macOS arm64, Apple clang, a scratch\ncluster with `shared_preload_libraries = 'pg_textsearch'` and the\nsettings CI uses.\n\n```\nmake PG_CFLAGS=\"-Werror -Wno-error=unused-parameter\"   # builds clean\nmake install\nmake installcheck                                      # All 88 tests passed\nmake installcheck REGRESS=parallel_build_partial_expr  # without the fix: 1 of 1 tests failed\nmake format-check                                      # clang-format 21.1.8, check passed\n```\n\nTwo `installcheck` prerequisites needed help on macOS.\n`test-segment-io-limits` needs `CPATH=/opt/homebrew/opt/gettext/include`\nto find `libintl.h` with Homebrew's NLS build.\n`test-build-memory-benchmark` was skipped with `make -o\ntest-build-memory-benchmark` because one of its cases needs Linux\n`/proc`. It fails the same way on an untouched `main` checkout. The\nother prerequisites passed.\n\n## Not verified\n\n- PostgreSQL 17 and 19. Only 18.7 ran locally.\n- Linux and MSVC builds, the sanitizer jobs, and the injection-point\nsuites.\n- The shell suites (`make test-shell`, replication, recovery). The\nchange does not touch storage, WAL, the memtable cache, compaction or\nreclaim.\n- The TimescaleDB hypertable cases that CI runs on 17 and 18.\nTimescaleDB was not installed locally.\n\nAI assistance (Claude Code) was used to investigate the issue, write the\nfix and tests, and run the validation.\n\n🤖 Generated with [Claude Code](https://claude.com/claude-code)\n\nCo-authored-by: Aikhan Jumashukurov <117706338+aikhanj@users.noreply.github.com>\nCo-authored-by: Claude Opus 5.5 <noreply@anthropic.com>\nCo-authored-by: Todd J. Green <tjgreen@gmail.com>",
          "timestamp": "2026-12-04T00:11:51Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/cd215ad0e1941ca79cbf859bf35e686bcecf57ad"
        },
        "date": 1796368891591,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2441.094768,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.41,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3651.50185,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.548,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6627.193516,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.604,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8321.715462,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.961,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796455154046,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2604.698013,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.384,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4724.37782,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7363.839355,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.543,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10959.011142,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.73,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796541495630,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3034.850656,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.33,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5709.001337,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.35,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9467.088133,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.423,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 13366.80303,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.598,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796628293158,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 1543.703175,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.648,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 2374.407059,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.842,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 5895.868579,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.678,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 7435.484143,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 1.076,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796714534880,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2201.073027,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.454,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 3974.088316,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.503,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7578.08241,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.528,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 8587.34876,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.932,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796801017279,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2463.579156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.406,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4446.261082,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.45,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7441.039505,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.538,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11317.065771,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.707,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796887341697,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2860.025681,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.35,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5026.097526,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.398,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7879.493153,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.508,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11950.70561,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.669,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1796973813229,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2472.984138,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.404,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4343.845317,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.46,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6438.210748,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.621,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9505.304872,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.842,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1797060000335,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2508.668712,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.399,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4431.843761,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.451,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7299.787518,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.548,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10521.130772,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.76,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1797146425852,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2456.989721,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.407,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4593.809276,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.435,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7343.693178,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.545,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10719.228429,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.746,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "e3ca20b3d40ad0319f506c1998966b8dfcfcbf01",
          "message": "Reject direct SQL reads from the BM25 score stub (#647)\n\nThe legacy zero-argument score stub is SQL-callable but can expose a\nscore before heap visibility and RLS filtering. Reject direct\nzero-argument calls while retaining planner-injected score reuse,\nincluding the binary-only upgrade fallback.\n\nAdds an RLS regression and updates tests to assert through score\nexpressions.",
          "timestamp": "2026-12-04T22:49:39Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/e3ca20b3d40ad0319f506c1998966b8dfcfcbf01"
        },
        "date": 1797233556354,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2443.857138,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.409,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4175.660046,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.479,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6708.774616,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.596,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9967.843824,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.803,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "d5ccd966fe33d5969008027bfbf466a69bf3a918",
          "message": "Add 1.6.1 to the 1.7.0-dev upgrade chain (#639)\n\nRoute upgrades through `1.6.0 -> 1.6.1 -> 1.7.0-dev`, keeping the\nupgrade chain linear and both install manifests in sync.\n\nIncludes the released 1.6.1 upgrade SQL, release history and upgrade\nnotes. Adds 1.6.1 to the download-based upgrade matrices now that its\nrelease assets are published.",
          "timestamp": "2026-12-14T17:59:26Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/d5ccd966fe33d5969008027bfbf466a69bf3a918"
        },
        "date": 1797319402723,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2569.508063,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.389,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4714.285669,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.424,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7559.856188,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.529,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10893.505997,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.734,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kunal Singh",
            "username": "the-osiris",
            "email": "91742676+the-osiris@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "ece38b84ada406980e693ada4f7cde87cee7d826",
          "message": "Resolve BM25 text search configs by name after pg_upgrade (#658)\n\npg_upgrade doesn't preserve the OIDs of PostgreSQL's built-in text\nsearch configurations, and they change between major versions. BM25\nindexes store the config they were built with as `text_config_oid` in\nthe metapage and use that OID for every insert, query, and VACUUM\nrebuild. After a major-version upgrade it can point at a different\nconfig, or at nothing.\n\nI ran into this while testing major-version upgrades with v1.6.0 on PGDG\nbuilds:\n\n- 17 → 18: `english` is OID 13240 on 17, and on 18 that OID is `basque`.\nThe index keeps working but tokenizes with basque, so a ranked query for\n`runs` no longer matches `running`. There's no error, just wrong or\nempty results.\n- 18 → 19: the old OID doesn't exist on 19, so queries and inserts fail\nwith `cache lookup failed for text search configuration 13248`.\n- `simple` (3748) is the only built-in config whose OID stays put, which\nis likely why the existing tests never caught this.\n- REINDEX fixes both cases, since the `text_config` reloption still\nholds the name.\n\n## Approach\n\n- The metapage also stores the schema-qualified config name\n(`text_config_schema` and `text_config_name`, appended after\n`capabilities`). `TP_METAPAGE_VERSION` stays at 9. The name field sits\nabove the `pd_lower` of pages written by earlier releases, where the\nbytes are always zero, so an empty name marks an index built before this\nchange.\n- Build stores the name as the catalog resolved it, so `'English'` is\nstored as `pg_catalog.english`.\n- A new `tp_resolve_index_text_config()` replaces direct reads of\n`metap->text_config_oid` in `to_tpvector` (insert and scan), standalone\nscoring, the Boolean config check, cost estimation, and the pre-V5\nVACUUM rebuild. It resolves in this order:\n1. a custom-config OID (>= `FirstNormalObjectId`) that still exists, so\nrenaming a config on the same cluster keeps working;\n  2. the stored name;\n3. for an older index, its built-in OID, but only if that config still\nmatches the `text_config` reloption;\n  4. otherwise an error with a REINDEX hint.\n- Planning never raises this error. For Boolean `@@` queries the cost\nestimate disables the BM25 path when the config can't be resolved, and\nthe seq scan returns correct rows.\n- `bm25_summarize_index()` prints a `text_config:` line with the stored\nname, or `legacy` for older indexes.\n\n## Compatibility\n\n- No metapage version bump. Older v9 binaries (tested with v1.6.0) can\nread and write indexes built with this change on the same cluster, and\nthe stored name survives their writes.\n- Indexes built before this change need a REINDEX after `pg_upgrade`\nunless they use `simple`. Until then, queries and inserts fail with a\nREINDEX hint instead of silently using the wrong config, and so does a\nVACUUM that has to rebuild a pre-V5 segment.\n- Behavior change: an older index on a built-in config whose\n`text_config` was changed or reset with `ALTER INDEX` and never rebuilt\nnow fails until it's REINDEXed. Today it silently keeps the build-time\nconfig.\n- UPGRADING.md documents this, including schema-qualified names for\ncustom configs and the remaining edge cases.\n\n## Tests\n\nAdded:\n- `text_config_identity`: stored name and case folding, standalone\nscoring, a custom config used by a role without USAGE on its schema,\nrename, and drop.\n- `text_config_remap_injection`: a new test-module helper,\n`pg_textsearch_test_set_text_config()`, forges a remapped OID. The test\ncovers named and older indexes through queries, inserts, force merge,\nBoolean planning, and pre-V5 VACUUM.\n- `test/scripts/pg_upgrade_text_config.sh` and a\n`pg-upgrade-text-config` job in `upgrade-tests.yml`. The job builds an\nindex with the real v1.6.0 release, then runs an actual `pg_upgrade` for\n17 → 18 and 18 → 19 with named, custom-config, and unlogged indexes.\n\nRan locally:\n- `make installcheck`, including the injection tests, on 17.10, 18.7,\nand 19.0 built with `--enable-injection-points`: 102/102 on each.\n- `make test-shell`, `make test-recovery`, and `make test-replication`\non 18.7.\n- `pg_upgrade_text_config.sh` for 17 → 18 and 18 → 19.\n- `-Werror` builds on 17, 18, and 19 with no new warnings, and\nclang-format 21.1.8 is clean.\n\n## Overlap with #656\n\n#656 (multi-field indexes) moves the metapage to v10 and appends\nper-field descriptors at the same offset this change uses. Each\n`TpFieldDescriptor` also stores its own `text_config_oid`, so\nmulti-field indexes will hit the same upgrade problem. Whichever PR\nlands second will need a rebase, and the per-field configs will need the\nsame by-name resolution.\n\nLeft for follow-ups: a `pg_depend` link from the index to its config,\nand moving config resolution out of the per-index LWLock.",
          "timestamp": "2026-12-15T20:10:55Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/ece38b84ada406980e693ada4f7cde87cee7d826"
        },
        "date": 1797405596056,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2914.339185,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.343,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4923.793156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.406,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7199.326473,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.556,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11346.466631,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.705,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kunal Singh",
            "username": "the-osiris",
            "email": "91742676+the-osiris@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c636671d8be0805065c95f7cfb67df0d334b0c88",
          "message": "Add optional manual pg_textsearch review skill (#657)\n\n## Summary\n\nAdd an optional, repository-owned skill for manually reviewing\npg_textsearch changes in Copilot. It complements existing reviewers; it\ndoes not replace them or claim better review quality.\n\n- Invoke `/pg-textsearch-reviewer` with the requirement, target branch\nor PR, and local-change scope. `disable-model-invocation: true` requires\nmanual invocation.\n- Ground reviews in complete net diffs and concrete build, analyzer,\nplanner, scoring, memory, WAL, reclaim, privilege, upgrade, and\ncompatibility invariants.\n- Require actionable, source-backed findings and an explicit account of\nevidence and coverage limits.\n- Before returning findings, apply a short in-place critique: recheck\nbase/head evidence, seek counter-evidence and alternative explanations,\nexpose conditions and runtime uncertainty, recalibrate\nseverity/actionability, then retain, qualify, or withdraw. Optional\ntest-coverage suggestions are not production defects.\n\nThe skill instructs read-only inspection: no edits, builds, tests,\ndatabase access, delegation, remote comments, approvals, or merges.\nThese are instructions, not enforced tool permissions or a sandbox. No\nautomatic triggers, workflow, bot, or agent wrapper is added.\n\n## Validation\n\n- Checked supported repository skill location and frontmatter against\nthe official VS Code documentation.\n- Checked name/directory consistency, manual-invocation metadata,\ndescription length, formatting, source anchors, whitespace, and\nsingle-file scope.\n- Native manual invocation of the pre-checklist skill was live-tested in\nCopilot CLI 1.0.124. VS Code UI discovery remains untested; the skill\ndocuments how to check discovery.\n- The new final critique checklist received text/frontmatter and diff\nchecks, not a new reviewer-quality run.\n- No extension builds or tests were run: this change adds only review\ninstructions.\n\n## Matched pilot (exploratory, source-only)\n\nBoth reviewers used `gpt-6.1-sol` with `high` reasoning on the same\nthree frozen public cases, with fresh contexts and account memory\ndisabled. PAW used its full single-model, multi-stage/delegated review\nworkflow, including critic and final feedback response, with local-only\nfeedback and no hosted reviews/comments. The pilot exercised the skill\n**before** this final critique checklist was added.\n\n| Case | Reviewed base | Reviewed head |\n| --- | --- | --- |\n| A: #637 initial revision | `8cba8a2859ebc0d30042197f6fceba7b2e69ba8c`\n| `c7d9db2f3a61f753f5e0d5439d20fbe677aedec2` |\n| B: #637 intermediate revision |\n`8cba8a2859ebc0d30042197f6fceba7b2e69ba8c` |\n`99f53fcc8bd637896c900af0d5963202936ebe91` |\n| C: #620 clean-control candidate |\n`151848ace3f015a456ca6d3b2e3a19ed69983d30` |\n`e18ff97a307b116716d5cb3720fd0c66429afd9e` |\n\nPreliminary source-matched observations:\n\n- The skill identified the predeclared E2 (unchecked cross-type btree\noperator-family support callbacks) and E3 (unchecked hashed-SubPlan\nsupport callbacks) families on both A and B. These are two families\nrepeated across correlated revisions, not four independent defects.\n- PAW did not identify E2/E3 in its finalized feedback. It surfaced a\nseparate plausible, conditional enclosing-domain-check callback finding\non A that still needs further independent validation. This is neither a\nconfirmed PAW false positive nor a validated runtime defect.\n- PAW B retained an optional inner-IndexOnlyScan coverage assertion\nsuggestion, not a production correctness defect.\n- Both reviewers returned no actionable finding on C. This bounded\ncontrol result is not proof of bug absence.\n\nFor the two bug cases A/B, accepted-run medians were:\n\n| Measure | Skill | Full PAW workflow |\n| --- | --- | --- |\n| Submitted-prompt-to-final elapsed | about 5:09 | about 40:31 (about\n8x) |\n| Native metered AIU | 33.48 | 371.29 (about 11x) |\n\nElapsed times exclude startup, failed setup/retry attempts, and idle\nlauncher time. AIU values come from the accepted runs' native meters,\nnot estimated dollar costs. PAW's full multi-stage/delegated workflow\ndoes substantially more work: this is **not a like-for-like estimate of\nthe cost of adding a short critique checklist**. No reviewer-quality or\ncost result is claimed for the new checklist itself.\n\n**Limitations:** tiny convenience sample; A/B are correlated revisions\nof one PR; known-report-contaminated case selection and source\nadjudication; possible historical/training contamination; source-only\ninspection with no tests or runtime reproductions. Independent\nadjudication of every claim is not complete. These observations are not\nproof of general superiority or statistically meaningful recall.\n\n---------\n\nCo-authored-by: Todd J. Green <tjgreen@gmail.com>",
          "timestamp": "2026-12-16T10:02:16Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c636671d8be0805065c95f7cfb67df0d334b0c88"
        },
        "date": 1797491928286,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2632.292604,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.38,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4432.729761,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.451,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 6789.144729,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.589,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9897.398156,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.808,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kunal Singh",
            "username": "the-osiris",
            "email": "91742676+the-osiris@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "c636671d8be0805065c95f7cfb67df0d334b0c88",
          "message": "Add optional manual pg_textsearch review skill (#657)\n\n## Summary\n\nAdd an optional, repository-owned skill for manually reviewing\npg_textsearch changes in Copilot. It complements existing reviewers; it\ndoes not replace them or claim better review quality.\n\n- Invoke `/pg-textsearch-reviewer` with the requirement, target branch\nor PR, and local-change scope. `disable-model-invocation: true` requires\nmanual invocation.\n- Ground reviews in complete net diffs and concrete build, analyzer,\nplanner, scoring, memory, WAL, reclaim, privilege, upgrade, and\ncompatibility invariants.\n- Require actionable, source-backed findings and an explicit account of\nevidence and coverage limits.\n- Before returning findings, apply a short in-place critique: recheck\nbase/head evidence, seek counter-evidence and alternative explanations,\nexpose conditions and runtime uncertainty, recalibrate\nseverity/actionability, then retain, qualify, or withdraw. Optional\ntest-coverage suggestions are not production defects.\n\nThe skill instructs read-only inspection: no edits, builds, tests,\ndatabase access, delegation, remote comments, approvals, or merges.\nThese are instructions, not enforced tool permissions or a sandbox. No\nautomatic triggers, workflow, bot, or agent wrapper is added.\n\n## Validation\n\n- Checked supported repository skill location and frontmatter against\nthe official VS Code documentation.\n- Checked name/directory consistency, manual-invocation metadata,\ndescription length, formatting, source anchors, whitespace, and\nsingle-file scope.\n- Native manual invocation of the pre-checklist skill was live-tested in\nCopilot CLI 1.0.124. VS Code UI discovery remains untested; the skill\ndocuments how to check discovery.\n- The new final critique checklist received text/frontmatter and diff\nchecks, not a new reviewer-quality run.\n- No extension builds or tests were run: this change adds only review\ninstructions.\n\n## Matched pilot (exploratory, source-only)\n\nBoth reviewers used `gpt-6.1-sol` with `high` reasoning on the same\nthree frozen public cases, with fresh contexts and account memory\ndisabled. PAW used its full single-model, multi-stage/delegated review\nworkflow, including critic and final feedback response, with local-only\nfeedback and no hosted reviews/comments. The pilot exercised the skill\n**before** this final critique checklist was added.\n\n| Case | Reviewed base | Reviewed head |\n| --- | --- | --- |\n| A: #637 initial revision | `8cba8a2859ebc0d30042197f6fceba7b2e69ba8c`\n| `c7d9db2f3a61f753f5e0d5439d20fbe677aedec2` |\n| B: #637 intermediate revision |\n`8cba8a2859ebc0d30042197f6fceba7b2e69ba8c` |\n`99f53fcc8bd637896c900af0d5963202936ebe91` |\n| C: #620 clean-control candidate |\n`151848ace3f015a456ca6d3b2e3a19ed69983d30` |\n`e18ff97a307b116716d5cb3720fd0c66429afd9e` |\n\nPreliminary source-matched observations:\n\n- The skill identified the predeclared E2 (unchecked cross-type btree\noperator-family support callbacks) and E3 (unchecked hashed-SubPlan\nsupport callbacks) families on both A and B. These are two families\nrepeated across correlated revisions, not four independent defects.\n- PAW did not identify E2/E3 in its finalized feedback. It surfaced a\nseparate plausible, conditional enclosing-domain-check callback finding\non A that still needs further independent validation. This is neither a\nconfirmed PAW false positive nor a validated runtime defect.\n- PAW B retained an optional inner-IndexOnlyScan coverage assertion\nsuggestion, not a production correctness defect.\n- Both reviewers returned no actionable finding on C. This bounded\ncontrol result is not proof of bug absence.\n\nFor the two bug cases A/B, accepted-run medians were:\n\n| Measure | Skill | Full PAW workflow |\n| --- | --- | --- |\n| Submitted-prompt-to-final elapsed | about 5:09 | about 40:31 (about\n8x) |\n| Native metered AIU | 33.48 | 371.29 (about 11x) |\n\nElapsed times exclude startup, failed setup/retry attempts, and idle\nlauncher time. AIU values come from the accepted runs' native meters,\nnot estimated dollar costs. PAW's full multi-stage/delegated workflow\ndoes substantially more work: this is **not a like-for-like estimate of\nthe cost of adding a short critique checklist**. No reviewer-quality or\ncost result is claimed for the new checklist itself.\n\n**Limitations:** tiny convenience sample; A/B are correlated revisions\nof one PR; known-report-contaminated case selection and source\nadjudication; possible historical/training contamination; source-only\ninspection with no tests or runtime reproductions. Independent\nadjudication of every claim is not complete. These observations are not\nproof of general superiority or statistically meaningful recall.\n\n---------\n\nCo-authored-by: Todd J. Green <tjgreen@gmail.com>",
          "timestamp": "2026-12-16T10:02:16Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/c636671d8be0805065c95f7cfb67df0d334b0c88"
        },
        "date": 1797578509654,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3076.242291,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.325,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5703.659982,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.351,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 9521.344031,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.42,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 13652.459379,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.586,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "62cc3901158e31d657304e9c3f53f3ad7f32f4c8",
          "message": "Reject non-BM25 relations in bm25_spill_index and bm25_force_merge (#668)\n\n`bm25_spill_index()` and `bm25_force_merge()` accept any index the\ncaller owns. Given a B-tree, GIN, or hash index, they read its block 0\nas a BM25 metapage and fail with an internal error:\n\n```\nERROR:  Tapir index metapage is corrupted for index \"t_pkey\": expected magic 0x5450494D, found 0x00053162\n```\n\nThat reads like real corruption and is reported as SQLSTATE XX000. Given\na partitioned BM25 index, they reach `ReadBuffer` on a relation with no\nstorage, which hits `Assert(RelFileNumberIsValid(...))` in\nassertion-enabled builds.\n\nBoth now reject such relations before opening index state, with the same\nmessages the compaction API already uses (`bm25_compact()`,\n`bm25_level_counts()`, ...):\n\n- `\"...\" is not a bm25 index` (SQLSTATE 42809) for other access methods\nand non-index relations\n- `\"...\" is a partitioned bm25 index` (42809) with a hint to use a\npartition index\n\n### Testing\n\n- New cases in `compaction.sql` for a B-tree index, a table, and a\npartitioned BM25 index. Before the fix they produced the internal error\nand a backend crash (PG 18, cassert).\n- `make installcheck`: all 102 tests pass on PG 18. `make format-check`\npasses.\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-12-19T01:32:57Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/62cc3901158e31d657304e9c3f53f3ad7f32f4c8"
        },
        "date": 1797664552606,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3116.014917,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.321,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 5366.043848,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.373,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 8581.912134,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.466,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 12892.261326,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.621,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "62cc3901158e31d657304e9c3f53f3ad7f32f4c8",
          "message": "Reject non-BM25 relations in bm25_spill_index and bm25_force_merge (#668)\n\n`bm25_spill_index()` and `bm25_force_merge()` accept any index the\ncaller owns. Given a B-tree, GIN, or hash index, they read its block 0\nas a BM25 metapage and fail with an internal error:\n\n```\nERROR:  Tapir index metapage is corrupted for index \"t_pkey\": expected magic 0x5450494D, found 0x00053162\n```\n\nThat reads like real corruption and is reported as SQLSTATE XX000. Given\na partitioned BM25 index, they reach `ReadBuffer` on a relation with no\nstorage, which hits `Assert(RelFileNumberIsValid(...))` in\nassertion-enabled builds.\n\nBoth now reject such relations before opening index state, with the same\nmessages the compaction API already uses (`bm25_compact()`,\n`bm25_level_counts()`, ...):\n\n- `\"...\" is not a bm25 index` (SQLSTATE 42809) for other access methods\nand non-index relations\n- `\"...\" is a partitioned bm25 index` (42809) with a hint to use a\npartition index\n\n### Testing\n\n- New cases in `compaction.sql` for a B-tree index, a table, and a\npartitioned BM25 index. Before the fix they produced the internal error\nand a backend crash (PG 18, cassert).\n- `make installcheck`: all 102 tests pass on PG 18. `make format-check`\npasses.\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-12-19T01:32:57Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/62cc3901158e31d657304e9c3f53f3ad7f32f4c8"
        },
        "date": 1797751109845,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2531.747429,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4444.575494,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.45,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7331.392034,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.546,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10649.183643,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.751,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Kunal Singh",
            "username": "the-osiris",
            "email": "91742676+the-osiris@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "868746173a59775c3d09607b9289a91efcbe6801",
          "message": "Add controlled multi-dataset benchmark comparisons and reliable reporting (#659)\n\n## What this does\n\nAdds manual **base-versus-PR benchmark comparisons**: same runner/corpus\nper pair, isolated PostgreSQL clusters, correctness checks before\ntiming, three warm passes, and result summaries/artifacts. Also fixes\nlegacy metric extraction and failure/publication handling.\n\nDefaults now match nightly: **full MS MARCO (8,841,823 passages) + 100K\nSimple Wikipedia**. Cranfield and 10K performance benchmarks are\ndeprecated; explicit debug/smoke selection and historical nightly series\nremain intact.\n\n## Run it\n\nReview both upstream commits, then use the harness branch (`main` after\nmerge):\n\n```bash\ngh workflow run benchmark.yml --repo timescale/pg_textsearch --ref <harness-branch> \\\n  -f benchmark_suite=compare \\\n  -f compare_base=<base-SHA> -f compare_head=<PR-head-SHA>\n```\n\nOptional `publish_comparison=true` requests a PR comment. Builds remain\nread-only; a separate trusted reporter writes comments. **Reporter\nactivation/live bot-write verification requires deployment to `main`.**\n\n## Evidence and limits\n\n- [Default comparison\npassed](https://github.com/timescale/pg_textsearch/actions/runs/49771625695):\nMS MARCO **2h10m34s**, Wikipedia **13m20s**; both reports independently\nrecomputed. Tested code: `064414a0` vs main `c636671d`; subsequent\ncommit only documents the evidence.\n- 25 tests and both workflow lint checks pass. Default jobs retain\n300-minute step / 330-minute job limits; full English Wikipedia exceeds\nthe runner disk budget.\n- Report-only, not a speedup/regression verdict: fixed base-first order,\none build/arm, uncalibrated noise. Larger-workload correctness uses\neight full-corpus oracles plus returned-score checks and all-query\nparity—not exhaustive standalone top-K validation of all 800 queries. No\nextension runtime changes.\n\nDetails and measured resource costs:\n[`benchmarks/README.md`](benchmarks/README.md).",
          "timestamp": "2026-12-21T03:57:10Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/868746173a59775c3d09607b9289a91efcbe6801"
        },
        "date": 1797837669769,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2580.106952,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.388,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4199.14935,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.476,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7384.336762,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.542,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11531.733597,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.694,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "1ff4a442ad4a0a797fd1045d04abe837b43e0334",
          "message": "Stabilize the higher-level compaction regression (#672)\n\nThe [PG18.1 sanitizer\njob](https://github.com/timescale/pg_textsearch/actions/runs/50910048710/job/157152118302)\nfailed in the `merge` regression, without a sanitizer report from\npg_textsearch. I reproduced the same segment layout by pausing the final\ninsert halfway through: autovacuum spilled the first half, and the\nexplicit spill left a second small L0 segment. Compaction correctly\nmerged that L0 pair instead of advancing to L1.\n\nDisable autovacuum for the fixture table, assert the intended\nfive-L0/four-L1 setup, and verify that one step merges L1 without\nchanging L0. No production code changes.\n\nVerified the mid-insert reproduction before and after the fix, all 96\nPostgreSQL 18.4 SQL regressions, and `merge` and `compaction` on\nPostgreSQL 18.1 with ASan/UBSan and randomized allocations (Clang 18's\nadditional function-type check was suppressed).",
          "timestamp": "2026-12-21T23:35:55Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/1ff4a442ad4a0a797fd1045d04abe837b43e0334"
        },
        "date": 1797923937723,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2533.807025,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.395,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4556.87441,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.439,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7302.388426,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.548,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 10609.147682,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.754,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "794a198fc979d61713a3960a274f11f026255d98",
          "message": "Generalize Boolean pushdown for ranked queries (#629)\n\nAllow ordered BM25 scans with independent Boolean predicates and ranking\nterms,\nincluding prepared queries and zero-score matches.\n\nPreserve BMW pruning and bound candidate traversal. Constant predicates\nthat\nBMW cannot filter (unanchored prefix or weighted operands, or more than\n64\noperands) keep unordered plans. Add regressions for nested predicates,\nruntime\nkeys, and storage transitions.",
          "timestamp": "2026-12-22T23:37:56Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/794a198fc979d61713a3960a274f11f026255d98"
        },
        "date": 1798010355902,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2495.29348,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.401,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4283.50015,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.467,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7321.672114,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.546,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 9799.54532,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.816,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "25544c4f1f4d31a742b8fa85bf868470aa822ede",
          "message": "Release v1.7.0 (#676)\n\nFinalize v1.7.0 version references and SQL filenames, with the README\nversion-history entry and finalized UPGRADING notes. The upgrade path is\n`1.6.1 -> 1.7.0`.\n\nAudited `pg_textsearch--1.6.1--1.7.0.sql` against the diff of the 1.6.1\nand 1.7.0 install scripts; every new type, function, operator, and\noperator-family registration is covered.\n\nVerified on PostgreSQL 17/18: all 96 SQL regressions (`-Werror`), plus\nthe cross-database registry, multi-index, and segment WAL recovery shell\ntests.\n\nCo-authored-by: Todd J. Green <1738591+tjgreen42@users.noreply.github.com>",
          "timestamp": "2026-12-24T01:05:23Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/25544c4f1f4d31a742b8fa85bf868470aa822ede"
        },
        "date": 1798096830488,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 3555.334162,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.281,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 7143.248059,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.28,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 10939.617271,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.366,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 15890.958308,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.503,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "580faeaf0b0d6d955ddadf658eab24914e67208b",
          "message": "Keep Cranfield queries for the ParadeDB concurrent benchmark (#680)\n\nThe ParadeDB Cranfield concurrent-insert setup dropped\n`cranfield_paradedb_queries` without recreating it, so the follow-up\nquery step failed. The failure was hidden by `psql | tee` until #659\nmade workflow steps run with `pipefail`; the nightly\n`paradedb-benchmark` job has failed since 12-21.\n\nKeep the queries in the setup script, as the pg_textsearch concurrent\nsetup already does.\n\nVerified with a dispatched `paradedb`/`cranfield` run on this branch:\nall Cranfield steps, including concurrent insert queries, pass.",
          "timestamp": "2026-12-24T19:37:55Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/580faeaf0b0d6d955ddadf658eab24914e67208b"
        },
        "date": 1798183105106,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2550.565677,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.392,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4605.871876,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.434,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7452.572956,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.537,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11085.331469,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.722,
            "unit": "ms"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Todd J. Green",
            "username": "tjgreen42",
            "email": "tjgreen@gmail.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "580faeaf0b0d6d955ddadf658eab24914e67208b",
          "message": "Keep Cranfield queries for the ParadeDB concurrent benchmark (#680)\n\nThe ParadeDB Cranfield concurrent-insert setup dropped\n`cranfield_paradedb_queries` without recreating it, so the follow-up\nquery step failed. The failure was hidden by `psql | tee` until #659\nmade workflow steps run with `pipefail`; the nightly\n`paradedb-benchmark` job has failed since 12-21.\n\nKeep the queries in the setup script, as the pg_textsearch concurrent\nsetup already does.\n\nVerified with a dispatched `paradedb`/`cranfield` run on this branch:\nall Cranfield steps, including concurrent insert queries, pass.",
          "timestamp": "2026-12-24T19:37:55Z",
          "url": "https://github.com/timescale/pg_textsearch/commit/580faeaf0b0d6d955ddadf658eab24914e67208b"
        },
        "date": 1798269502814,
        "tool": "customBiggerIsBetter",
        "benches": [
          {
            "name": "pg_textsearch INSERT TPS (c=1)",
            "value": 2566.756785,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=1)",
            "value": 0.39,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=2)",
            "value": 4672.828813,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=2)",
            "value": 0.428,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=4)",
            "value": 7441.441993,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=4)",
            "value": 0.538,
            "unit": "ms"
          },
          {
            "name": "pg_textsearch INSERT TPS (c=8)",
            "value": 11104.531581,
            "unit": "tps"
          },
          {
            "name": "pg_textsearch INSERT latency (c=8)",
            "value": 0.72,
            "unit": "ms"
          }
        ]
      }
    ]
  }
}
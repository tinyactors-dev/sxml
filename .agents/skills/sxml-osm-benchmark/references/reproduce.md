# Reproduce the OpenStreetMap storage benchmark

Work from the repository root on Linux. Use a static Release build and the same compiler and flags for comparisons across SXML commits. The fresh-process runner uses `taskset`, `posix_fadvise`, `mincore`, and `/proc`. It also needs Python 3, a C compiler, SQLite, and Expat. Keep several GiB free when including the full retained and XML/EXI page variants. Give each run a fresh results directory.

- Use the saved PBF snapshots and verify the resulting XML against the published hashes. A current Geofabrik download is a new workload when its hash differs. Record its hash, timestamp and byte count. Preserve OSM attribution. [Dataset provenance and Luxembourg hashes](../../../../tests/bench/instructions/osm/README.md#dataset) · [Monaco hash](../../../../tests/bench/instructions/osm/storage/README.md#reproduce-the-retained-query-comparison-on-linux)
- Pin an available logical CPU, as shown by `taskset -pc $$`. Record the CPU, OS, compiler, SQLite and Expat versions, build flags, source revision, and binary hashes. Use the same input, query, lookup schedule, and cache protocol across variants.
- To reproduce the historical timings, check out the measured revision `b5ac9b99a` or record the revision being compared. The first release containing the example was `v0.5.0`.

## Fresh-process SQLite and SXML

Set `inputs` to an absolute directory containing `monaco.osm` and `luxembourg.osm`. Set `results` to a new absolute directory, `build` to the absolute CMake build directory, and `cpu` to an allowed logical CPU. The example uses its existing drivers, with one measured SQLite import and one measured SXML projection build per dataset.

```sh
set -eu
suite="$PWD/tests/bench/instructions/osm/storage"
mkdir -p "$results"
cmake --preset release -B "$build"
cmake --build "$build" --target sxml_cli sxml_osm_projection sxml_osm_query
cc -O3 -Wall -Wextra -Werror "$suite/sqlite-bench.c" -lsqlite3 -lexpat -o "$results/sqlite-bench"

for dataset in monaco luxembourg; do
  dataset_out="$results/$dataset"
  store="$dataset_out/projection"
  db="$dataset_out/osm.sqlite"
  mkdir -p "$store"
  python3 "$suite/measure-memory.py" "$dataset_out/sqlite-import" -- taskset -c "$cpu" \
    "$results/sqlite-bench" import "$db" "$inputs/$dataset.osm"
  python3 "$suite/make-ids.py" "$db" "$dataset_out/ids.txt" 32
  (
    cd "$store"
    python3 "$suite/measure-memory.py" --plain-output "$dataset_out/projection-build" -- taskset -c "$cpu" \
      "$build/apps/sxml-osm-projection" "$inputs/$dataset.osm"
  )
  du --apparent-size --bytes --summarize "$db" "$store" > "$dataset_out/store-bytes.tsv"
  python3 "$suite/compare-fresh.py" --sxml "$build/apps/sxml" \
    --sqlite "$results/sqlite-bench" --sqlite-db "$db" --sqlite-page-metrics \
    --projection "$store" --projection-native "$build/apps/sxml-osm-query" \
    --hit "$(head -1 "$dataset_out/ids.txt")" --output "$dataset_out/fresh" \
    --cpu "$cpu" --warm-runs 11 --cold-runs 7
done
```

On hosts with only the SQLite runtime library, replace `-lsqlite3` with `-l:libsqlite3.so.0`. Use the recorded `ids.txt` when repeating an existing run. To smoke-test, run Monaco only with one warm and one evicted invocation. Use the full repeat counts for comparison.

Keep each dataset's `fresh/samples.tsv`, `fresh/summary.tsv`, `fresh/reads.tsv`, answers and logs, plus both import directories, the store byte totals, and the ID list. Check `resident_before` in the samples. If eviction leaves pages resident, report the affected rows as eviction attempts and retain their counts.

The script times the direct importer. For application startup measurements that include validation and generation publication, time the [example's normal wrapper](../../../../examples/indexed-pages/README.md#project-a-fixed-set-of-fields) in a separate run. Report SQLite's transaction and durability settings alongside this choice.

## Other benchmark entry points

| Question | Existing procedure |
| --- | --- |
| How do prepared queries behave after loading once? | [Retained native SXML and SQLite comparison](../../../../tests/bench/instructions/osm/storage/README.md#reproduce-the-retained-query-comparison-on-linux) |
| What memory does each engine need during import or loading? | [Import memory protocol](../../../../tests/bench/instructions/osm/storage/README.md#measure-import-memory-separately) |
| Can a one-pass raw XML transform answer this with low memory? | [Streaming XSLT](../../../../tests/bench/instructions/osm/storage/README.md#streaming-queries-on-raw-xml) |
| What happens when ranges come through buffers, mappings, or a Wasm host? | [Portable snapshot and host batching](../../../../tests/bench/instructions/osm/storage/README.md#reproduce-the-portable-snapshot) |
| How do full-record pages or fresh BaseX processes compare? | [XML/EXI pages and BaseX database](../../../../tests/bench/instructions/osm/storage/README.md#indexed-pages-from-a-fresh-process) |
| Where does native execution spend its instructions? | [BaseX and SXML phase controls](../../../../tests/bench/instructions/osm/README.md#what-the-counters-cover) · [Performance workflow](../../../../docs/PERFORMANCE.md) |

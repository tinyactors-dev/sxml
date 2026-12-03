# OpenStreetMap snapshot and retained-query benchmark

The native SXML driver parses the full XML document with the direct reader,
disables source locations, and releases the input bytes after parsing. It
runs the same XQueries with the default heap or with the public document
allocator backed by private mapped scratch files. The scratch allocator
uses files for allocations of at least 1 MiB. SQLite imports a relational
projection with Expat, builds a covering tag index, and uses a 256 MiB SQLite
page cache. The drivers consume the complete result inside the timed
region and write it afterward. The verifier compares the output bytes.

The [design constraints and benchmark contract](DESIGN.md) describe what
the application can prepare and what the comparison measures. The
[benchmark skill](../../../../../.agents/skills/sxml-osm-benchmark/SKILL.md)
provides a repeatable workflow for future runs.

## Results

Median wall time per retained query on one Intel Xeon Platinum 8370C
logical CPU. Values are in milliseconds. Each engine ran three warmups
and seven measured evaluations per shape. The last row is a separate
point-lookup run with 128 distinct requests, including misses, repeated
once after warmup. SQLite was version 3.46.1.

| Query | Monaco mapped SXML | Monaco SQLite | Luxembourg mapped SXML | Luxembourg SQLite |
| --- | ---: | ---: | ---: | ---: |
| Inventory | 0.00135 | 0.0112 | 0.00137 | 1.286 |
| Highway classes | 0.00645 | 0.248 | 0.140 | 9.646 |
| Way-to-node join | 0.486 | 0.199 | 0.487 | 4.089 |
| Integer ID scan | 0.166 | 0.964 | 22.988 | 127.454 |
| Node ID lookup | 0.00357 | 0.00432 | 0.00468 | 0.00693 |
| Node ID lookup, 128 requests | 0.00214 | 0.00417 | 0.00318 | 0.00460 |

In the 128-request run, Luxembourg's 95th-percentile lookup took
5.50 µs in mapped SXML and 5.17 µs in SQLite.

The grouping and limited-join paths cache reusable input columns and
witness prefixes in the owning document. Inventory can reuse counts.
The integer scan evaluates its arithmetic predicate on every call. SXML's
cold timings below cover XML loading. Some query indexes are built during
warmup. SQLite setup covers XML import and index creation. Operating
system caches were not explicitly flushed between runs.

| Setup wall time | Monaco | Luxembourg |
| --- | ---: | ---: |
| SXML heap load | 0.443 s | 24.63 s |
| SXML mapped load | 0.242 s | 37.12 s |
| SQLite import and index creation | 0.273 s | 24.15 s |

The mapped Luxembourg tree occupied up to 4.01 GiB of private scratch
files.
In the separate snapshot experiment, the portable ID column
also returned 43,897 through ordinary XQuery. Reopening and importing
that mapped column took 27 ms and a retained scan took 24.6 ms median.
The buffered run imported its input in 94 ms, published a new column
in 72 ms, and scanned in 26.8 ms median. These are sample native-host
timings. Publication includes no power-loss durability guarantee.

## Reproduce the retained-query comparison on Linux

This needs a static SXML Release build, Python 3, SQLite and Expat, and
the two uncompressed OSM extracts. Keep several GiB free for scratch
and SQLite. Supply an available CPU in `cpu` and absolute paths for
`inputs` and `results`. The dataset provenance and Luxembourg hash are
in the parent benchmark. The Monaco extract was 10,302,980 bytes with
SHA-256 `8086dff777e35a1272d31a5641db4aece265336a8a54642f8386a6e0c2865532`.
[Dataset notes](../README.md)

```sh
suite=tests/bench/instructions/osm/storage
cpu=2
mkdir -p "$results" "$results/scratch"
"$suite/build-sxml.sh" "$PWD" "$build" "$results/sxml-bench" direct
cc -O3 -Wall -Wextra -Werror "$suite/sqlite-bench.c" -lsqlite3 -lexpat -o "$results/sqlite-bench"

for dataset in monaco luxembourg; do
  baseline="$results/sqlite/$dataset"
  extra="$results/lookup-sqlite/$dataset"
  mkdir -p "$baseline" "$extra"
  db="$baseline/osm.sqlite"
  taskset -c "$cpu" "$results/sqlite-bench" import "$db" "$inputs/$dataset.osm" > "$baseline/setup.tsv"
  python3 "$suite/make-ids.py" "$db" "$baseline/ids.txt" 32
  taskset -c "$cpu" "$results/sqlite-bench" run "$db" "$baseline" 3 7 > "$baseline/sqlite.tsv"
  python3 "$suite/make-ids.py" "$db" "$extra/ids.txt" 128
  cp "$extra/ids.txt" "$extra/repeat.txt"
  cat "$extra/repeat.txt" >> "$extra/ids.txt"
  taskset -c "$cpu" "$results/sqlite-bench" lookup "$db" "$extra" 128 128 > "$extra/sqlite.tsv"
done

python3 "$suite/verify.py" "$results/sxml-bench" "$inputs" "$results/sqlite" "$results/heap" --cpu "$cpu"
python3 "$suite/verify.py" "$results/sxml-bench" "$inputs" "$results/sqlite" "$results/mapped" --cpu "$cpu" --scratch "$results/scratch"
python3 "$suite/verify.py" "$results/sxml-bench" "$inputs" "$results/lookup-sqlite" "$results/lookup-mapped" \
  --cpu "$cpu" --scratch "$results/scratch" --lookup-only --warmup 128 --count 128
```

On hosts with only the SQLite runtime library, the driver can use
`-l:libsqlite3.so.0` in place of `-lsqlite3`.
The generated lookup schedule is shared by the two engines in each run.
Use the recorded `ids.txt` files to reproduce the exact measured lookups.

## Measure import memory separately

| Process peak RSS | Monaco | Luxembourg |
| --- | ---: | ---: |
| SQLite through XML import | 4.30 MiB | 4.13 MiB |
| SQLite through index creation and analysis | 5.63 MiB | 6.25 MiB |
| SQLite retained queries, separate process | 3.12 MiB | 103 MiB |
| SXML full XML load, heap | 65.8 MiB | 4.57 GiB |
| SXML full XML load, mapped scratch | 65.6 MiB | 4.57 GiB |

SQLite's import streams XML into a relational projection. Its finished
database took 3.44 MiB on disk for Monaco and 326 MiB for Luxembourg.
SXML keeps the complete XML tree. For Luxembourg, sampled peak
anonymous RSS fell from 4.57 GiB with the heap to about 757 MiB with
mapped scratch. The mapped pages account for most of its total RSS.

The memory runner records the Linux process high-water mark (`VmHWM`)
at phase boundaries and samples anonymous and file-backed RSS every
5 ms. SQLite reports the cumulative peak after import and again after
the secondary index and analysis are complete. SXML reports its peak
after parsing and dropping the raw input buffer. Peak RSS includes
resident mappings. Filesystem page cache accessed through ordinary
file reads and writes lies outside process RSS.

```sh
dataset=luxembourg
osm="$inputs/$dataset.osm"
python3 "$suite/measure-memory.py" "$results/sqlite-setup-rss" -- taskset -c "$cpu" \
  "$results/sqlite-bench" import "$results/new-$dataset.sqlite" "$osm"
SXML_BENCH_QUERY=setup python3 "$suite/measure-memory.py" "$results/sxml-heap-setup-rss" -- taskset -c "$cpu" \
  "$results/sxml-bench" "$osm" "$results" "$suite/.." 0 0
SXML_BENCH_QUERY=setup SXML_BENCH_SCRATCH="$results/scratch" \
  python3 "$suite/measure-memory.py" "$results/sxml-mapped-setup-rss" -- taskset -c "$cpu" \
  "$results/sxml-bench" "$osm" "$results" "$suite/.." 0 0
```

## Streaming queries on raw XML

These are complete CLI runs on regular files. Times include compiling the
stylesheet, reading and processing the input, and writing the result.
Peak RSS is the highest Linux `VmHWM` sampled at 5 ms intervals. Each
streaming result was checked against the corresponding SQLite response.
Inventory maintains three counters. Highway grouping maintains a map
from class to count. The ID scan maintains a running count and each
lookup answers one key per invocation.

| One-shot streaming query | Monaco wall time | Monaco peak RSS | Luxembourg wall time | Luxembourg peak RSS |
| --- | ---: | ---: | ---: | ---: |
| Integer ID scan | 0.236 s | 6.26 MiB | 21.42 s | 6.61 MiB |
| Inventory | 1.14 s | 8.47 MiB | 102.84 s | 9.46 MiB |
| Highway classes | 0.559 s | 6.52 MiB | 19.84 s | 6.61 MiB |
| Node ID lookup, hit | 0.612 s | 6.27 MiB | 37.23 s | 6.43 MiB |
| Node ID lookup, miss | 0.524 s | 6.29 MiB | 38.35 s | 6.33 MiB |

These are individual measurements on the benchmark machine. Counts and
grouping used CPU 2, and lookups used CPU 3. A preliminary
`xsl:fork` inventory and `xsl:for-each-group` variant used about 4 GiB
of RSS on Luxembourg. The measured inventory and grouping above use
`xsl:iterate` and fit in under 10 MiB.

The way-to-node join needs access to earlier nodes after it discovers
references in later ways. A streaming version can use a second pass or
an index to resolve those references. The retained-query benchmark
uses the full document for that shape.

```sh
dataset=luxembourg
osm="$inputs/$dataset.osm"
for query in id-scan inventory highway-classes; do
  python3 "$suite/measure-memory.py" --plain-output "$results/stream-$query" -- taskset -c "$cpu" \
    "$build/apps/sxml" transform --direct-xml "$suite/streaming-$query.xsl" "$osm"
done
id=$(head -1 "$results/sqlite/$dataset/ids.txt")
python3 "$suite/measure-memory.py" --plain-output "$results/stream-lookup" -- taskset -c "$cpu" \
  "$build/apps/sxml" transform --direct-xml "--param=id=$id" "$suite/streaming-lookup.xsl" "$osm"
```

## Reproduce the portable snapshot

```sh
"$build/apps/sxml" transform --direct-xml "$suite/streaming-id-export.xsl" "$inputs/luxembourg.osm" |
  python3 "$suite/pack-ids.py" "$results/luxembourg.image"
node "$suite/probe.mjs" "$results/luxembourg.image"

cc -O3 -Wall -Wextra -Werror -Iinclude "$suite/column-query.c" \
  -Wl,--start-group "$build/libsxml.a" "$build"/grammars/*.a \
  "$build/third_party/libsxml_tree_sitter.a" "$build/third_party/mpdecimal/libsxml_mpdecimal.a" \
  -Wl,--end-group -lm -o "$results/column-query"
"$results/column-query" "$results/luxembourg.image" 16 buffered "$results/luxembourg.sxml-i64"
"$results/column-query" "$results/luxembourg.sxml-i64" 0 mapped
```

The example image starts with a 16-byte envelope that holds a magic value
and a row count. The published file contains the raw little-endian integer
section. The host chooses how to find and identify a section before
passing it to the library.

## Indexed pages from a fresh process

The [indexed-pages example](../../../../../examples/indexed-pages/README.md)
builds application-owned XML or EXI pages from the same raw OSM input.
The benchmark uses 512 keyed records per page in both formats. Page
ranges hold bounds per element name. The join uses a per-page count of
primary ways and resolves the selected references in batches by page.

### Build and query results

| Prepared store | Monaco build | Monaco stored | Luxembourg build | Luxembourg stored | Luxembourg peak build RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| SXML XML pages | 3.04 s | 9.70 MiB | 219 s | 742 MiB | 172 MiB |
| SXML EXI pages | 2.44 s | 3.51 MiB | 186 s | 278 MiB | 200 MiB |
| SQLite projection | 0.273 s | 3.44 MiB | 24.15 s | 326 MiB | 6.25 MiB |
| BaseX database | 3.76 s | 17.4 MiB | 43.99 s | 1.34 GiB | 787 MiB |

SXML build times include payload construction, directory construction,
and staging validation. The SXML builds ran with a 64-descriptor limit
and a 512 MiB virtual-memory limit. Files are staged in place and the
temporary flat directory is about 1.1 MiB for Luxembourg. Rebuilding
with a live old generation requires space for both generations. The
SQLite and BaseX build times are from the preceding retained-query
benchmark. BaseX build RSS was sampled in a separate temporary-filesystem
run with a 2 GiB Java heap limit. Databases and projections retain
different information.

| Dataset and query | SQLite warm / evicted | BaseX warm / evicted | XML pages warm / evicted | EXI pages warm / evicted |
| --- | ---: | ---: | ---: | ---: |
| Monaco hit | 3.52 / 4.67 ms | 2.25 / 2.84 s | 24.8 / 26.3 ms | 15.5 / 17.7 ms |
| Monaco miss | 4.82 / 4.52 ms | 2.00 / 2.14 s | 7.66 / 8.08 ms | 7.62 / 8.17 ms |
| Monaco join | 6.16 / 14.5 ms | 3.42 / 3.25 s | 644 / 431 ms | 123 / 141 ms |
| Luxembourg hit | 4.08 / 5.20 ms | 2.18 / 1.92 s | 19.3 / 25.8 ms | 13.6 / 16.4 ms |
| Luxembourg miss | 3.30 / 4.48 ms | 1.97 / 1.89 s | 9.82 / 21.0 ms | 11.8 / 12.1 ms |
| Luxembourg join | 10.1 / 198 ms | 2.37 / 3.49 s | 2.04 / 2.11 s | 2.74 / 1.55 s |

These are medians from sequential runs pinned to one logical CPU. The
EXI Luxembourg warm join varied from 1.53 to 2.91 s. The Monaco SQLite
join kept up to 72 of 881 file pages resident after eviction advice.
The other final eviction runs had no resident store pages at the
prelaunch check. BaseX timings include Java startup, so the earlier
retained-query comparison is the place to compare warmed engines.

| Luxembourg EXI query | Root bytes | Directory blocks and bytes | Payload pages and bytes | Peak RSS |
| --- | ---: | ---: | ---: | ---: |
| Hit | 18,579 | 1 / 7,865 | 1 / 19,809 | 9.73 MiB |
| Miss | 18,579 | 0 / 0 | 0 / 0 | 8.91 MiB |
| Join | 18,579 | 51 / 393,264 | 108 / 2,686,416 | 45.7 MiB |

The hit reads about 45 KiB from a 278 MiB store. The XML hit opens the
same directory and a 53,652-byte payload page. The XML join opens the
same pages as EXI and reads 6,636,876 payload bytes. Both page codecs
returned full records that were deep-equal to BaseX on the tested hits.
SQLite, BaseX, and both SXML codecs agreed on every measured coordinate
lookup, miss, and join. SQLite's Luxembourg peak process RSS in those
fresh runs was 1.83 MiB for a lookup and 4.25 MiB for the join.

For each query, an untimed invocation primes the filesystem cache.
The runner then starts five fresh processes. Three more launches follow
per-file cache-eviction advice. It checks residency with Linux
`mincore` before each of those launches and reports remaining resident
pages. The operating system, executables, and Java runtime are outside
that eviction. Treat rows with residual resident pages as eviction
attempts. Each engine prints the complete response, including the
process startup, query compilation, and output. BaseX runs as a fresh
JVM with an existing on-disk database. SQLite uses the native driver
with an existing on-disk database.

The lookup timing uses the ID and the two exact coordinates as the
common result. The application can also return the full record, including
its children. The join timing compares the five fields in the original
OSM query. The read ledger lists bytes in the manifest, selected
directory blocks, and selected payload pages. Optional
`--trace` records successful read syscall bytes on hosts that allow
`strace`. Those counts omit memory-mapped data accesses and are collected
in separate, untimed invocations.

### Reproduce a build and comparison

Set `dataset` to `monaco` or `luxembourg`. In addition to the tools
above, the comparison needs Java, the BaseX 13.1 jar, and an existing
BaseX database named `osm` with an attribute index covering `id,k,v`.
Use the unpacked XML file and run the store builds on a local filesystem.

```sh
pages="$PWD/examples/indexed-pages"
dataset=luxembourg
osm="$inputs/$dataset.osm"

for codec in xml exi; do
  store="$results/$dataset-$codec"
  mkdir -p "$store"
  (
    ulimit -n 64
    python3 "$suite/measure-memory.py" --plain-output "$results/$dataset-$codec-build" -- taskset -c "$cpu" \
      "$build/apps/sxml" transform --direct-xml --result-directory="$store" --output="$store/entries.xml" \
      --param=page-size=512 "--param=codec=$codec" --param=profile=osm "$pages/build.xsl" "$osm"
  )
  python3 "$suite/measure-memory.py" --plain-output "$results/$dataset-$codec-directory" -- taskset -c "$cpu" \
    "$build/apps/sxml" transform --result-directory="$store" --output="$store/index.xml" \
    "$pages/directory.xsl" "$store/entries.xml"
  rm "$store/entries.xml"
  (cd "$pages" && "$build/apps/sxml" xquery --allow-file-access \
    "--param=manifest=file://$store/index.xml" validate.xq)
done

id=$(head -1 "$results/sqlite/$dataset/ids.txt")
python3 "$suite/compare-fresh.py" --sxml "$build/apps/sxml" \
  --sqlite "$results/sqlite-bench" --sqlite-db "$results/sqlite/$dataset/osm.sqlite" \
  --basex-jar "$basex_jar" --basex-dbpath "$basex_dbpath" \
  --xml "$results/$dataset-xml" --exi "$results/$dataset-exi" \
  --hit "$id" --output "$results/$dataset-fresh" --cpu "$cpu"
```

The example's normal wrapper runs these transforms and validation, then
publishes the generation. The benchmark times the transform on its own
and can keep both output directories for repeated tests.

## Fixed-width projection from a fresh process

The fixed-width example stores the same OSM facts as the SQLite
projection used above. It writes node IDs and coordinates, way IDs in
source order, way references and tags, and relation IDs. For the join
it indexes all primary ways in source order. The SQLite schema indexes
every way tag by key and value. The comparison covers node lookup and
one join over the indexed subset. Arbitrary XML record queries still
use the original XML or the XML/EXI pages.

| Dataset and query | SQLite warm / evicted | SXML native warm / evicted | SXML XQuery warm / evicted |
| --- | ---: | ---: | ---: |
| Monaco hit | 3.73 / 4.69 ms | 4.54 / 4.87 ms | 8.25 / 8.59 ms |
| Monaco miss | 3.40 / 4.62 ms | 5.07 / 7.10 ms | 7.34 / 8.43 ms |
| Monaco join | 4.42 / 14.02 ms | 4.38 / 8.70 ms | 15.61 / 19.07 ms |
| Luxembourg hit | 3.75 / 5.02 ms | 4.74 / 5.80 ms | 8.81 / 12.98 ms |
| Luxembourg miss | 3.72 / 6.73 ms | 3.92 / 5.11 ms | 7.56 / 9.10 ms |
| Luxembourg join | 12.12 / 239.56 ms | 7.59 / 28.12 ms | 19.48 / 50.43 ms |

Every answer matched the SQLite driver. Each median covers 11 fresh
warm processes or seven fresh processes after store eviction. All
evicted stores had zero resident file pages at the prelaunch check.
Both SXML runs use the same files. The native runner resolves ranges
through the public storage API and evaluates the result expression in
XPath. The XQuery version uses the CLI and the EXPath file and binary
functions. The native timings start at executable launch and exclude
the optional Python wrapper.

| Dataset | SQLite build / store | SXML build / store | SXML build peak RSS |
| --- | ---: | ---: | ---: |
| Monaco | 0.273 s / 3.44 MiB | 0.190 s / 2.02 MiB | 1.63 MiB |
| Luxembourg | 24.15 s / 326 MiB | 15.00 s / 187.68 MiB | 1.88 MiB |

SXML build times measure the streaming importer. SQLite build times
include import and index transactions. The example's separate
validation and pointer update add process startup and filesystem
metadata operations. Publication uses an atomic pointer update on the
local filesystem and makes no power-loss durability guarantee. Peak
SQLite importer RSS on Luxembourg was 6.25 MiB. Fresh native SXML took
up to 4.11 MiB for a lookup and 4.54 MiB for a join across the two
datasets. The corresponding SQLite peaks were 1.83 MiB and 4.25 MiB.

| Dataset and query | SXML range calls | SXML range bytes | SQLite cache misses | SQLite missed page bytes |
| --- | ---: | ---: | ---: | ---: |
| Monaco hit | 3 | 4,160 | 4 | 16,384 |
| Monaco miss | 1 | 64 | 4 | 16,384 |
| Monaco join | 86 | 108,000 | 73 | 299,008 |
| Luxembourg hit | 3 | 8,288 | 5 | 20,480 |
| Luxembourg miss | 1 | 4,192 | 5 | 20,480 |
| Luxembourg join | 216 | 379,184 | 1,322 | 5,414,912 |

Read metrics come from separate invocations. SXML counts the bytes its
positioned callback delivers. SQLite counts pager misses multiplied
by its 4 KiB page size. Neither figure measures physical disk I/O or
includes kernel readahead.

### Reproduce the projection comparison

Build the current SQLite driver and prepare the baseline as in the
retained-query section above. With the same `build`, `cpu`, `inputs`,
`results`, and `suite` variables:

```sh
cmake --build "$build" --target sxml_cli sxml_osm_projection sxml_osm_query
projection_suite=$(cd "$suite" && pwd)
for dataset in monaco luxembourg; do
  store="$results/$dataset-projection"
  mkdir -p "$store"
  (cd "$store" && python3 "$projection_suite/measure-memory.py" --plain-output \
    "$results/$dataset-projection-build" -- taskset -c "$cpu" \
    "$build/apps/sxml-osm-projection" "$inputs/$dataset.osm")
  id=$(head -1 "$results/sqlite/$dataset/ids.txt")
  python3 "$suite/compare-fresh.py" --sxml "$build/apps/sxml" \
    --sqlite "$results/sqlite-bench" --sqlite-db "$results/sqlite/$dataset/osm.sqlite" \
    --sqlite-page-metrics --projection "$store" --projection-native "$build/apps/sxml-osm-query" \
    --hit "$id" --output "$results/$dataset-projection-fresh" --cpu "$cpu" --warm-runs 11 --cold-runs 7
done
```

The [example wrapper](../../../../../examples/indexed-pages/README.md#project-a-fixed-set-of-fields)
adds validation and generation publication for normal application use.

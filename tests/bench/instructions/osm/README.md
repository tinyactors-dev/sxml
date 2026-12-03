# OpenStreetMap in SXML and BaseX

The same XQuery files run against the same uncompressed OSM XML document.
Each query returns a deterministic text result. The runner compares the
entire result before writing the benchmark row.

| Query | Work |
| --- | --- |
| `inventory.xq` | Count top-level nodes, ways, and relations. |
| `highway-classes.xq` | Find highway tags on ways, group them by value, and sort the counts. |
| `resolve-way-nodes.xq` | Take the first 32 primary ways in document order, resolve their distinct node references, and sum the exact coordinates as a checksum. The output reports missing references implicitly through the distinct and resolved counts. |

## Dataset

The Luxembourg extract used to set up the benchmark has 790,647,911 bytes
of XML after conversion with Osmium 1.18.0. Its source is the snapshot for
replication sequence 4986 at 2026-12-01T20:58:13Z. Monaco makes a smaller
smoke test. The benchmark also accepts any well-formed OSM XML extract.
Data © OpenStreetMap contributors, available under ODbL. [Geofabrik Luxembourg extracts](https://download.geofabrik.de/europe/luxembourg.html) · [OpenStreetMap copyright](https://www.openstreetmap.org/copyright)

```sh
curl -fL https://download.geofabrik.de/europe/luxembourg-latest.osm.pbf -o luxembourg.osm.pbf
osmium cat -f osm -o luxembourg.osm luxembourg.osm.pbf
sha256sum luxembourg.osm.pbf luxembourg.osm
```

The `latest` link moves. Save the original PBF if you want to reproduce a
run exactly. These are the recorded SHA-256 values for this snapshot.

```text
9a11e97a74239ea37fa6689285d76763356f5fd2b12475c25c988c044f8464c7  luxembourg.osm.pbf
25d9af70e1774166785a214d0e71a5e89b30ac6c58f3a629525f690539314bbe  luxembourg.osm
```

## Run

Use a Release SXML build, Valgrind with development headers, BaseX 13.1,
and a JDK such as OpenJDK 21. The BaseX jar used here has SHA-256
`07841f974ff82cae19ff6e97a8d247ed276a4b0694279c76244482a04fbbd49d`.
Set `JAVA_HOME` so the runner can find the JNI headers. [BaseX 13.1 jar](https://repo.maven.apache.org/maven2/org/basex/basex/13.1/basex-13.1.jar)

From the repository root, with `basex_jar` set to the jar's path, run:

```sh
cmake -S tests/bench/instructions -B build/instructions -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/instructions --target sxml_basex_compare

suite=tests/bench/instructions/osm
driver=build/instructions/sxml_basex_compare
OSM_BENCH_PHASE=verify SXML_BENCH_BASEX_WARMUP=0 \
  "$suite/run.sh" luxembourg.osm osm-verify "$driver" "$basex_jar"
"$suite/run.sh" luxembourg.osm osm-eval "$driver" "$basex_jar"
OSM_BENCH_PHASE=prepare \
  "$suite/run.sh" luxembourg.osm osm-prepare "$driver" "$basex_jar"
OSM_BENCH_PHASE=load \
  "$suite/run.sh" luxembourg.osm osm-load "$driver" "$basex_jar"
OSM_BENCH_PHASE=batch-costs \
  "$suite/run.sh" luxembourg.osm osm-costs "$driver" "$basex_jar"
```

Each run creates a new results directory with a TSV summary, input and
binary hashes, settings, and each engine's raw output and logs.
`OSM_BENCH_WORKLOAD` selects one filename stem. The evaluation run
defaults to three warm-up evaluations on the loaded document and one
measured evaluation per engine. Use `SXML_BENCH_BASEX_WARMUP`,
`SXML_BENCH_SXML_WARMUP`, and `SXML_BENCH_EVALUATIONS` to change those
settings. `BASEX_HEAP` defaults to `6g`. The runner raises SXML's step
limit for large scans.

For larger extracts, `OSM_BENCH_PHASE=batch` loads the document once per
engine and records individual Callgrind profiles for all selected
queries. It runs inventory, highway classes, then way-node resolution
in both engines. Each query gets its own preparation and warm-up, and
the document can retain its indexes and caches between workloads. Use
`evaluate` to compare queries with separately loaded documents.

## What the counters cover

- **Evaluate.** Each engine loads the XML into memory and prepares the
  query before measurement. Callgrind counts native instructions used
  for evaluation, including any query-time index construction that was
  deferred until the measured call. Neither engine uses a persistent
  database in this comparison. BaseX receives a fresh query processor
  after warm-up while retaining the loaded document. Compare these
  counts alongside preparation. BaseX can resolve parts of a query
  against the bound document during optimization.
- **Prepare.** Compile one query over an already loaded document.
  BaseX binds the document and optimizes the query within the measured
  region. The SXML compiler receives the query without a context item,
  which is supplied when its compiled query is evaluated.
- **Load.** Each engine reads the bytes before measurement. The measured
  region parses those bytes and builds the in-memory document. This
  phase includes no XQuery or file reads.
- **Batch costs.** Measure one load and then prepare each query on
  that document without evaluating it. Each region gets its own
  count and file. Later preparation regions share the process warmed
  by the load and earlier preparations.
- **Verify.** Execute the queries with Callgrind disabled and compare
  the resulting bytes. This is a practical first check on a new large
  extract.

Callgrind adds substantial overhead to a gigabyte-scale XML load. Its
instruction counts cover the measured regions, including Java code
executed by the VM, with JVM startup and work outside the markers
excluded. These counts describe the selected workload and warm-up
settings and do not estimate elapsed time.

## Smoke results

On the 10,302,980-byte Monaco extract, SXML at `74ea9803c` and BaseX
13.1 on OpenJDK 21 returned identical results for all three queries.
These Callgrind counts cover one measured evaluation after one
warm-up per engine.

| Evaluation | SXML instructions | BaseX instructions |
| --- | ---: | ---: |
| Inventory | 10,503,634 | 22,047 |
| Highway classes | 95,293,926 | 71,484,040 |
| Resolve way nodes | 3,556,472,564 | 142,590,975 |

Separate fresh-process runs measured 8,671,932,773 load instructions
in SXML and 3,762,852,846 in BaseX. Preparing the inventory query used
780,947 instructions in SXML and 1,079,299,991 in BaseX. Preparation
also includes JVM initialization triggered inside the phase. These
rows and the warmed evaluation rows describe different starting states.

## Luxembourg verification

All three results matched byte for byte on the 790,647,911-byte extract
using the uninstrumented verification phase. The document contains
4,262,521 nodes, 614,474 ways, and 7,270 relations. The reference query
resolved all 210 distinct node IDs from its 32 sampled primary ways.
The Callgrind results above are from Monaco.

## Optimized Monaco evaluation

The optimizations batch named child counts, fuse filtered grouping into
a register scan, and hash string probes once for an XML attribute filter.
Both engines used the same query files and the same Monaco input. The
evaluation counts exclude loading and query preparation and use one
warm-up per engine.

| Evaluation | Previous SXML | Updated SXML | BaseX 13.1 |
| --- | ---: | ---: | ---: |
| Inventory | 10,503,634 | 11,397 | 22,047 |
| Highway classes | 95,293,926 | 16,696,903 | 71,484,040 |
| Resolve way nodes | 3,556,472,564 | 118,857,561 | 142,590,975 |

Every result matched byte for byte. The Monaco XML SHA-256 is
`8086dff777e35a1272d31a5641db4aece265336a8a54642f8386a6e0c2865532`.

## Bounded scan and join-key projection

SXML at `8bff85e48` stops the way scan at the requested prefix and
reads candidate node IDs directly from the arena cursor. The batch
profiles used one evaluation after one warm-up per workload. BaseX
13.1 and SXML returned identical text in all three workloads.

| Monaco evaluation | SXML instructions | BaseX instructions |
| --- | ---: | ---: |
| Inventory | 11,406 | 23,726 |
| Highway classes | 16,561,030 | 79,460,413 |
| Resolve way nodes | 17,923,442 | 147,038,580 |

With zero warm-up evaluations, inventory used 2,680,505 instructions
in SXML and 239,808 in BaseX. SXML populated its child counts during
that first evaluation. The BaseX plan showed that it folded the
inventory result to a string during preparation, outside the
evaluation region.

The same build and warm-up policy produced the following batch
instruction counts on the Luxembourg snapshot. Each result matched
the corresponding BaseX result byte for byte.

| Luxembourg evaluation | SXML instructions | BaseX instructions |
| --- | ---: | ---: |
| Inventory | 11,215 | 23,726 |
| Highway classes | 1,332,591,913 | 4,289,192,771 |
| Resolve way nodes | 1,166,484,103 | 11,354,847,647 |

The earlier SXML build without the bounded scan and join-key
projection used 8,948,906,772 instructions for way-node resolution
on the same extract.

The `batch-costs` profiles measured loading and preparation on the
same Luxembourg snapshot. Each engine read the XML bytes before
the measured load and used one loaded document for all preparations.

| Luxembourg phase | SXML instructions | BaseX instructions |
| --- | ---: | ---: |
| Load XML | 649,265,937,497 | 250,050,857,628 |
| Prepare inventory | 787,168 | 1,082,731,237 |
| Prepare highway classes | 824,535 | 36,315,104 |
| Prepare way-node resolution | 1,732,712 | 35,958,895 |

BaseX binds the document during preparation. Its first preparation
also includes JVM initialization triggered by the compiler.

## Repeated queries against SQLite

The Luxembourg comparison uses the direct XML reader and the library's
public XQuery API. Three warm-up calls precede seven timed calls with the
same document and prepared query. The SQLite program uses prepared
statements, an integer primary key for nodes, and a covering
`(k, v, way)` index over tags. It retains the imported database. The node
lookup binds a different ID on each call and includes misses. The
arithmetic scan counts IDs divisible by 97. All answers match.

| Query | SXML | SQLite 3.46.1 |
| --- | ---: | ---: |
| Inventory | 1.2 µs | 3.10 ms |
| Arithmetic scan | 24.2 ms | 115 ms |
| Highway classes | 35.7 ms | 9.98 ms |
| Resolve way nodes | 0.86 ms | 4.20 ms |
| Node ID lookup | 4.3 µs | 6.6 µs |

The XSD run declares node IDs as required `xs:long` attributes and attaches
their validated types while parsing. Its repeated scan takes 25.1 ms.
Validation and loading take 28.4 s, including file read. The untyped run
loads in 22.4 s. SQLite's relational import and index construction take
24.1 s. The first two calls can pay for building the reusable SXML
projections and postings. For example, the first two way-resolution calls
take 0.83 s and 2.36 s before the warm calls reach their sub-millisecond
median. The timed grouping still reads group keys and counts matches
from the filtered postings.

The index blocks use offsets, node numbers, inline text, and packed
values. Their ownership stays with the immutable arena tree and memory
comes from its optimization allocator. These structures can be made
relocatable without changing query semantics. A host that needs mmap
storage would still need a format and a storage lifetime contract.

For retained-query wall times against SQLite and the native heap, mapped
scratch, and portable snapshot examples, see the [storage benchmark](storage/README.md).

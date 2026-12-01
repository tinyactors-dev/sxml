# sxml and BaseX on XMark

This comparison uses four XQuery reports over the 3.4 MiB XMark auction
fixture vendored with the QT4 tests. The reports return a person name by
ID, extract auctions above a price, count items by location, and join
people to their purchases. Both engines materialize the result as one
string. The comparison checks the full output byte for byte.

Both drivers count three evaluations of the same query over an already
loaded document. They use Callgrind's `Ir` event on native x86-64. sxml
reuses the compiled query and creates a fresh evaluation context for each
execution. BaseX receives three separately prepared query processors in
the main comparison, giving it fresh path caches on each execution while
retaining its compiled plan and storage indexes. A second mode reuses a
single BaseX query processor to measure the benefit of retaining its
path cache.

The sxml driver releases each result in the measured region. A JNI
library written in C brackets the BaseX calls, after 24 warm-up
evaluations in HotSpot. Java counts cover the calling thread. Startup,
parsing, query compilation, the index build, serialization, and deferred
Java GC work are outside the count. The in-memory BaseX plans use an
attribute predicate for the lookup and a `HashFilter` for the join.
The indexed lookup uses a temporary BaseX database and its attribute index.

## Reproduce

Use BaseX 13.1 with OpenJDK 21, a native C compiler, and Callgrind.
The [BaseX 13.1 jar](https://repo.maven.apache.org/maven2/org/basex/basex/13.1/basex-13.1.jar)
used here has SHA-256
`07841f974ff82cae19ff6e97a8d247ed276a4b0694279c76244482a04fbbd49d`.

From the repository root, build the benchmark and set `basex_jar` to the
jar path and `JAVA_HOME` to the JDK with the JNI headers.

```sh
cmake -S tests/bench/instructions -B build/instructions -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/instructions --target sxml_basex_compare
suite=tests/bench/instructions/basex
fixture=third_party/qt4tests/app/XMark/XMarkAuction.xml
results=$(mktemp -d)
javac -cp "$basex_jar" -d "$results" "$suite/BaseXBench.java"
cc -O3 -shared -fPIC -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" \
  "$suite/markers.c" -o "$results/libmarkers.so"

for query in lookup extract group join; do
  valgrind --tool=callgrind --collect-atstart=no \
    --callgrind-out-file="$results/sxml-$query.callgrind" \
    build/instructions/sxml_basex_compare "$suite/$query.xq" "$fixture" \
    > "$results/sxml-$query.txt"
  valgrind --tool=callgrind --instr-atstart=no --collect-atstart=no \
    --callgrind-out-file="$results/basex-$query.callgrind" \
    java -Duser.home="$results" -Djava.io.tmpdir="$results" -Xbatch \
    -XX:+UseSerialGC -XX:ActiveProcessorCount=1 -Xms128m -Xmx128m \
    -XX:+UnlockDiagnosticVMOptions -XX:-ImplicitNullChecks \
    -XX:ErrorFile="$results/hs_err_pid%p.log" -XX:-CreateCoredumpOnCrash \
    -cp "$results:$basex_jar" BaseXBench "$suite/$query.xq" "$fixture" \
    "$results/libmarkers.so" > "$results/basex-$query.txt"
  cmp "$results/sxml-$query.txt" "$results/basex-$query.txt" || exit
done
rg '^totals:' "$results"/*.callgrind
```

Append `indexed` to the last argument list for the indexed BaseX lookup.
Pass `-Dsxml.benchmark.plan=true` to Java to inspect its plan on stderr.
Pass `-Dsxml.benchmark.keepPathCache=true` to reuse a single Java query
processor with its warm path cache.
Read the Callgrind `totals:` row. Starting and stopping instrumentation
with the JNI markers can leave the `summary:` row empty or zero.

The large catalog contains 32 copies of the 764 person records, with
distinct IDs. The last copy retains the original target ID. Generate it
outside the measured region and use it in place of the XMark fixture for
`lookup.xq`.

```sh
build/release/apps/sxml xquery --context-item="$fixture" "$suite/make-catalog.xq" \
  > "$results/catalog.xml"
```

## Results

sxml is the checkout with shared traversal fusion, built with Clang
22.1.8 using `-O3 -DNDEBUG`. BaseX is 13.1 on OpenJDK 21.0.13 with
explicit null checks enabled to keep the warmed JIT stable under
Callgrind 3.24.0. The outputs matched byte for byte in all rows.

| XMark query | sxml instructions | BaseX in-memory instructions | sxml ÷ BaseX |
|---|---:|---:|---:|
| Person ID lookup | 11,951,106 | 2,792,978 | 4.28× |
| Auction extraction by price | 23,852,398 | 7,329,200 | 3.25× |
| Group items by location | 40,941,958 | 16,474,951 | 2.49× |
| Join people to purchases | 74,962,724 | 24,445,502 | 3.07× |

| ID lookup setup | 764 people | 24,448 people |
|---|---:|---:|
| sxml loaded document | 11,951,106 | 367,247,856 |
| BaseX loaded document, fresh evaluation | 2,792,978 | 82,177,761 |
| BaseX with an attribute index, fresh evaluation | 517,561 | 365,932 |
| BaseX with the warm path cache on the same query processor | 68,480 | 68,304 |

Inclusive counts under sxml's axis-step evaluator account for 27–39%
of the instructions across the four XMark workloads. The join also
spends about 20% under the filter-index step, which builds and probes
the evaluation's index. On the separate fused graph workload,
`map:merge` accounts for 157.7 million of 333.7 million instructions,
including 108.2 million under persistent-map insertion. These scopes
can overlap.

## Optimization series

Each column counts three native C evaluations of the same compiled query
over the same already parsed tree. One uncounted evaluation precedes the
three measured evaluations. New document indexes and cached path results
are populated during the measured evaluations. Each of the four reports
still produces the same bytes as BaseX.

| XMark query | Shared traversal baseline | Compiled paths | Document attribute index | String hash joins | Adaptive path cache |
|---|---:|---:|---:|---:|---:|
| Person ID lookup | 11,951,106 | 12,000,516 | 4,294,674 | 4,294,674 | 4,294,751 |
| Auction extraction by price | 23,852,398 | 23,598,753 | 23,217,396 | 23,217,396 | 22,989,194 |
| Group items by location | 40,941,958 | 41,111,293 | 40,559,287 | 40,559,287 | 40,586,592 |
| Join people to purchases | 74,962,724 | 74,106,954 | 72,612,469 | 66,161,196 | 65,328,550 |

Use the optional fourth argument `2` to warm the document index or path
cache before counting. For the path-only workload, use `path.xq` with
the XMark fixture. It counts the 764 names selected by
`/site/people/person/name`. The catalog lookup uses the generated
24,448-person fixture.

| Workload | Baseline | Build or fill during measurement | Already warm |
|---|---:|---:|---:|
| XMark person ID lookup | 11,951,106 | 4,294,751 | 84,140 |
| Catalog person ID lookup | 367,247,856 | 4,927,780 | 72,482 |
| XMark person-name path count | 6,363,192 | 2,489,970 | 485,789 |

The lookup baselines are from the shared traversal commit. The path
count baseline is from the string-hash commit immediately before the
path cache. The warm lookup still creates a fresh dynamic context for
each evaluation. Its attribute index belongs to the loaded tree.

The compiled path covers consecutive named child steps and a possible
terminal attribute step on a singleton arena XML node. The document
attribute index handles a named child filtered by direct, codepoint
string equality against an untyped attribute. The child-name summary
can rule out a missing step. General expressions, typed attribute
comparisons, and other collations keep their usual evaluation rules.
String joins use byte-checked hash buckets, with numeric and node
comparisons using the ordered index. The path cache stores up to eight
paths per tree, with up to 2,048 node numbers per path. It observes
nontrivial paths twice before serving a cached result and reconstructs
XDM node references on each hit.

## Handwritten arena join

The arena control runs the report in `join.xq` directly over the same
loaded SXML XML tree. It walks purchases once, groups them by buyer ID,
and walks people in document order. A purchase contributes at most one
count for a given buyer ID, including when that ID occurs twice in the
purchase. Both the query and the control produce an XDM string inside
the counted region. The driver serializes separately to check the full
result. Parsing, query compilation, name initialization, and
serialization are outside the counts.

- `arena-fresh` rebuilds the buyer counts and reads the person IDs on
  every evaluation.
- `arena-reuse` builds buyer counts during the first evaluation and
  reads the person IDs from the arena for each report.
- `arena-project` also keeps a flat array of borrowed person ID views
  in document order. It still looks up the count for each person and
  constructs a new output string on every evaluation.

To reproduce with the same `suite`, `fixture`, and `results` variables
as above, generate two additional fixture sizes outside measurement.

```sh
build/release/apps/sxml xquery --context-item="$fixture" \
  --param=copies=1 --param=divisor=4 "$suite/scale-join.xq" > "$results/join-small.xml"
build/release/apps/sxml xquery --context-item="$fixture" \
  --param=copies=4 --param=divisor=1 "$suite/scale-join.xq" > "$results/join-large.xml"

for input in "$results/join-small.xml" "$fixture" "$results/join-large.xml"; do
  label=$(basename "$input" .xml)
  valgrind --tool=callgrind --collect-atstart=no \
    --callgrind-out-file="$results/$label.xquery.cg" \
    build/instructions/sxml_basex_compare "$suite/join.xq" "$input" 1 \
    > "$results/$label.xquery.txt"
  for mode in arena-fresh arena-reuse arena-project; do
    valgrind --tool=callgrind --collect-atstart=no \
      --callgrind-out-file="$results/$label.$mode.cg" \
      build/instructions/sxml_basex_compare "$suite/join.xq" "$input" 1 "$mode" \
      > "$results/$label.$mode.txt"
    cmp "$results/$label.xquery.txt" "$results/$label.$mode.txt" || exit
  done
done
rg '^totals:' "$results"/*.cg
```

The scaled fixtures keep the contents of the person and purchase
elements, suffix their join IDs per copy, and contain the two sections
the join reads. The original fixture is used as supplied. A warm-up
count of `1` puts index or projection preparation outside the three
measured evaluations for the reuse modes. Use `0` to include first use.

| People / purchases | XQuery | C rebuilding counts | C reusing counts | C reusing counts and projected IDs |
|---|---:|---:|---:|---:|
| 191 / 72 | 13,439,514 | 1,185,437 | 484,607 | 294,138 |
| 764 / 288 (original XMark) | 65,328,552 | 4,928,302 | 2,207,245 | 1,159,834 |
| 3,056 / 1,152 | 263,397,369 | 18,685,507 | 8,128,513 | 5,108,452 |

Each entry counts three evaluations with Callgrind 3.24.0 and Clang
22.1.8 at `-O3 -DNDEBUG`. Every control matched the XQuery byte for
byte. The original fixture also matched the BaseX result. An additional
fixture verified repeated buyer IDs in one purchase, absent and empty
IDs, namespaced elements, and non-ASCII IDs.

On original XMark, including preparation in the first of the three
evaluations costs **3,112,630** instructions for `arena-reuse` and
**2,436,276** for `arena-project`. Flat projection avoids repeated
navigation without retaining the final report. The two node-description
functions account for 62% of the fresh C run and 45% of the run with
warm buyer counts. Once IDs are projected, the main costs are looking
up counts, appending bytes, and making the final XDM string.

## Consumer demand controls

The prior join control can also run the grouping and extraction
reports. These controls reuse the hash table, arena navigation and
output construction. They exercise two choices a compiler could make
without caching document data between evaluations.

- Grouping can keep counts per location or also keep each group's
  compact member node numbers. Both controls group and sort the same
  keys. Use `arena-group-counts` and `arena-group-items` with `group.xq`.
- Extraction can read all three return fields for every auction or read
  item and buyer only after the price test passes. Use
  `arena-extract-eager` and `arena-extract-late` with `extract.xq`.

Run the same C driver with the original XMark fixture and one warm-up,
as in the arena join experiment. The specialized modes are controls for
their matching queries. They assume the fixture's untyped XML, flat
singleton projected fields, unsigned decimal prices, and codepoint
collation. All three construct a new XDM string inside the measured
region. All outputs match the XQuery byte for byte and also match
the original BaseX outputs.

| Original XMark, three evaluations | XQuery | C control | C with downstream requirement |
|---|---:|---:|---:|
| Join people to purchases | 65,328,552 | — | 5,014,975 |
| Group items by location | 40,586,594 | 7,819,649 | 7,619,299 |
| Extract auctions by price | 22,988,845 | 7,149,244 | 4,433,944 |

The count-only grouping saves **2.6%** relative to keeping compact
member IDs inside the same C implementation. The roughly **5.3×**
difference from XQuery also includes differences in navigation,
dispatch, and data representation. The grouping control isolates
compact node-number storage. The XQuery comparison includes additional
tuple and group member construction.

Late extraction saves **38.0%** relative to reading every field in C.
A small additional fixture checked that the late control skips
projection for a rejected auction with duplicate buyer elements. The
late control and XQuery produced identical bytes, and the eager
control rejected the duplicate. Arena node descriptions account for
60% of the grouped-count control and 63% of the late extraction control.

The current compiler already shows the benefit of a bounded consumer
on this fixture. Wrapping the following FLWOR in `exists(...)` took
552,660 instructions. Wrapping it in `count(...) gt 0` took 13,245,682.
Both return `true` for this input. The first can stop at its witness.

```xquery
for $auction in /site/closed_auctions/closed_auction
where xs:decimal($auction/price) ge 100
return $auction
```

## Existing IR experiment

The control used the same loaded XMark document, one uncounted warm-up
and three measured evaluations. A scratch build first passed `count`
through a single-use binding to its indexed filter. The next variant
accepted the existing string index's exact count for a whole-predicate
equality and a singleton codepoint probe. Other probes still evaluated
the predicate and counted selected items. The last variant added an
exact-name cursor for arena child and attribute axes to the same build.
These were separate builds of the current IR and evaluator.

| Three evaluations | Stock | Count at filter | Exact index count | Exact count and narrow axes | Handwritten C control |
|---|---:|---:|---:|---:|---:|
| Join | 65,328,552 | 63,981,542 | 53,083,705 | 44,220,865 | 5,014,975 |
| Grouping | 40,586,594 | — | 40,602,906 | 30,622,971 | 7,619,299 |
| Extraction | 22,989,187 | — | 22,999,321 | 15,947,089 | 4,433,944 |

A source-level XQuery rewrite grouped auctions once by distinct buyer
keys per auction, built a map of counts with `map:merge`, and probed it
in people order. It took **67,864,992** instructions on the stock build.
This tests the same algorithm through existing XDM operators. The C
control uses a table of counters and builds no tuple groups or temporary
XDM maps.

All benchmark reports matched the stock XQuery and BaseX bytes. The
scratch variants also matched the stock evaluator on empty probes,
duplicate keys and probes, mixed numeric/string probes, and a filter
whose results had a second reader. The rewritten query matched the
original on both XMark and a small fixture with duplicate, missing, and
empty IDs. The evaluator sources were restored after the experiment.

## Register extraction

Run `sxml_basex_compare` without an arena control mode to measure the
normal XQuery entry point. The compiler selects the register plan for
`extract.xq`. This is the same report and fixture as above, with three
evaluations after one warm-up, counted by Callgrind. The larger fixture
is the four-copy document produced by `scale-join.xq`.

| Fixture | Ordinary XQuery | Register plan | BaseX in memory |
|---|---:|---:|---:|
| XMark, 288 closed auctions | 22,989,187 | 1,273,567 | 7,329,200 |
| Four copies, 1,152 closed auctions | 91,632,207 | 4,947,721 | — |

The original report matches BaseX byte for byte. The larger report
matches the ordinary evaluator byte for byte. The trace contains the
register executor for both inputs. The earlier handwritten C control
uses full node descriptions; the register plan uses the narrower arena
cursor.

## Register VM roadmap benchmarks

Use the same C comparison driver and fixtures. Query compilation selects
the physical plans through the normal entry point. The original reports
match BaseX. For the larger grouping input, copy the regions four times
with SXML. The larger join input is the four-copy `scale-join.xq` fixture.

```sh
build/release/apps/sxml xquery --context-item="$fixture" \
  --expression='<site><regions>{ for $copy in 1 to 4 return /site/regions/* }</regions></site>' \
  > "$results/groups-large.xml"
```

| Workload, three evaluations | Ordinary evaluator | Register VM build |
| --- | ---: | ---: |
| XMark extraction | 22,989,187 | 1,359,901 |
| XMark grouping | 40,586,594 | 2,501,590 |
| XMark join | 65,328,552 | 3,531,059 |
| XMark person-name lookup | 4,294,753 | 4,295,539 |
| Four-copy grouping | — | 7,871,923 |
| Four-copy join | 263,397,369 | 14,113,392 |
| Quarter-size join | 13,439,514 | 970,066 |
| Join with duplicate, empty and missing keys | — | 96,544 |

The person-name lookup keeps ordinary IR. The scaled and duplicate-key
reports match the ordinary evaluator byte for byte. The filtered
existence query above took 39,610 instructions with the register VM.
The path count `count(/site/regions/*/item)` took 303,007 instructions;
a preceding build before loop-tail fusion took 328,165.

For the index test, write
`count(/site/people/person[@id = "person0"])` as a text-output query.
Pass warm-up count `0` to include first use or `2` to measure a warm
index. These runs took 4,432,749 and 28,783 instructions, respectively.
The same input and predicate with `exists` took 29,913 instructions
starting cold, with early scans and the same three-evaluation window.

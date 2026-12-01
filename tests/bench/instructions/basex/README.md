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

# Choose a pipeline for your workload

Keep the flexibility you need at the stages that need it. Simplify the stages whose inputs, queries, or output are predictable.

## Start with the dominant cost

| Workload | Start with | Measure |
| --- | --- | --- |
| One small query over a local file | [CLI XPath](/reference/cli/xpath) | Cold startup, parse, total elapsed time |
| Many different queries on the same document | [Retained tree](/guide/execution) | Parse once, retained bytes, per-query cost |
| Same query over many documents | Compile once in [C](/guide/c) or [JavaScript](/guide/javascript) | Compilation separately from evaluation and serialization |
| Large input with a forward projection | [Sequential reader and builder](/guide/streaming) | Peak import memory, data processed, output bytes |
| Large data with frequent lookups over a stable shape | [Prepared storage](/guide/storage) | Import cost and memory, query latency by shape, storage size |
| Source analysis across many files | [Tree-sitter and XQuery](/guide/source-code) | Parse cache invalidation, grammar coverage, cross-file analysis cost |
| Interactive browser tools | [Wasm in a worker](/guide/javascript) | Cold download, warm latency, main-thread responsiveness |

## Compare alternatives fairly

A relational database is useful when stable relational keys and managed persistence are central requirements. A retained XML tree is valuable for document order, mixed content, namespaces and exploratory requests. A prepared XML projection can satisfy a narrow lookup workload with range reads. Compare equivalent results and report cold import, retained footprint and warm queries separately. The [reproducible OSM benchmark](https://github.com/tinyactors-dev/sxml/tree/40b1982cfb68bdfc03d502bf0b4a114ec7dc08d4/tests/bench/instructions/osm) covers indexed queries, SQLite, and streaming import. The [interactive dataset](/playground/) is a smaller way to examine the shape of the queries.

## Benchmark handoff

Report exact commits, data checksums, capability settings, query outputs, and cold or warm conditions. Include representative scans, selective lookups and empty results. Measure allocator and process memory at import and evaluation. Use instruction counts when isolating a change in evaluator work and wall time when testing an end-to-end cold or warm workload.

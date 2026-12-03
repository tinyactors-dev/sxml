# OSM benchmark design and constraints

SXML should keep ad hoc XML processing flexible and let applications
prepare compact data for workloads they run repeatedly. The OSM experiments
test where that choice can deliver SQLite-class query latency and what it
costs to build and read the prepared data. The reference targets are Monaco
for quick checks and Luxembourg for scale. The fresh-process projection
used a working target of at most 2× SQLite's median on every measured
shape and cache state, with exact answer parity. This target applies to
that experiment. It does not define a release gate for every SXML query.

## Data and execution

- **Keep full XML available.** The XML tree supports arbitrary XPath,
  XQuery, and XSLT. Optimizations must preserve observable XDM behavior,
  including identity, document order, namespaces, lexical values, types,
  and errors. A plan may use an index or projection only when it can
  satisfy the query from the available facts. Fall back when the proof
  is missing. A normal retained tree remains queryable with either its
  default allocator or a host-provided document arena.
- **Let applications choose the format.** Use XML or independent EXI
  pages when record fidelity matters, selecting the EXI preservation
  options the application needs. A fixed-width projection is appropriate
  for known fields. The example retains node IDs and exact coordinates,
  way IDs in source order, references and tags, and relation IDs. Node
  tags, relation members, and general XML metadata still need the
  original XML or an appropriate XML/EXI store. Version and validate
  custom layouts in the application. An address-stable mapped tree
  lives with its process and can contain process-local pointers.
- **Keep streaming first-class.** Sequential input, including stdin,
  goes through the byte reader. A caller can fold builder events,
  validate where the parser supports it, or use streamable XSLT.
  Operations that revisit earlier records need a replayable source,
  an application index, or caller-authorized spooling. Preserve XML
  parser limits, DTD handling, and host-controlled external resolution.
- **Use schema facts where they are proven.** Validated types can support
  exact numeric representation and narrower comparisons. A schema
  declaration alone does not establish that the current bytes were
  validated or that lexical values can be discarded. Bind derived data
  to the relevant source generation and schema. In the OSM projection,
  integer coordinates follow an explicit application contract and the
  importer checks that representation.
- **Reuse the shared runtime.** Improve traversal, consumer demand,
  producer resumption, planner choices, and query-time indexes in the
  shared IR and evaluator when the semantics apply across XPath, XQuery,
  and XSLT. Aim to skip work before optimizing individual operations.
  Keep a narrowly scoped application projection in the example and
  promote mechanisms to the core when other workloads can use them.
  Measure index construction, cache growth, and fallback costs as well
  as hot-path gains. The implementation target for this work is the C
  runtime and its Wasm build. A compile-to-JavaScript backend was set
  aside for these experiments.

## Storage and host boundaries

- Core code gets memory from the caller or an SXML allocator and
  delegates I/O to host callbacks. Hosts own filesystem and network
  access, path resolution, mapping, worker policy, and durability. The
  CLI exposes the library's capabilities
  through its host adapters. Native embedders, WASI, and browser Wasm
  can provide different adapters without changing the query contract.
- A positioned reader pins an immutable generation with a known extent.
  Validate every range against that extent. Copying is the portable
  path. A host may lend stable bytes with a release token. Budget both
  copied and borrowed payloads. Treat pending, short reads, cancellation,
  and terminal failures according to the reader contract. A pending
  callback must not keep a destination address across suspension.
- Stage a new generation privately, validate it, and publish it
  atomically under the host's contract. Existing readers keep their own
  generations. Separate visible publication from power-loss durability,
  preserve old generations until readers release them, and resolve an
  uncertain publication before retrying. The example's local pointer
  update makes no power-loss durability guarantee. Its store is trusted,
  immutable input after publication.
- SQLite informs the design through its B-tree, pager, and VFS
  separation. The SXML storage interface supplies bounded ranges and
  staged publication. Format evolution, locking, transactions, and
  recovery belong to the application or its chosen backend. The
  application can use XSLT to generate a layout and XQuery to query it,
  or provide native code for a tightly specified workload.

## Measurement and reporting

| Claim | What to measure |
| --- | --- |
| One-off processing | Record the complete raw XML streaming run, including input and output, without charging an unused store build to it. |
| Prepared-store import | Time parse and projection or database import, record index cost and peak importer RSS, and disclose which validation, transactions, and publication steps are included. |
| Retained query | Load or import separately. State which preparation, indexes, caches, and warm-ups are retained. Measure repeated requests with the same key schedule. |
| Fresh query | Launch a new process per sample. Report warm filesystem cache and store eviction separately. Check page residency after eviction advice. This protocol leaves executables and the OS running and does not simulate reboot. |
| Evaluator or compiler change | Use native C instruction counts with phase boundaries. Compare equivalent work and charge any recurring preparation, conversion, or index creation to the relevant phase. |
| Memory or I/O improvement | Record peak process RSS for import and queries, mapped or scratch file footprint, finished store bytes, and available range/page counters. Distinguish anonymous and file-backed RSS when possible. OS cache and physical disk I/O are separate. |

Compare identical answer bytes before counting a sample. The prepared
projection checks one hit, one miss, and the join over the first 32
primary ways in document order, resolving distinct references and
checking resolved count and coordinate totals. Retained-query and raw
streaming controls cover additional shapes. The native runner and
standalone XQuery use the same fixed-width data. Keep their timings
visible separately, as well as any full XML/EXI or BaseX variants.
BaseX startup and database preparation depend on whether the JVM and
database are retained. Label the mode.

Keep the exact data hashes, compiler build, CPU affinity, cache
residency, sample counts, raw timing and answer files, and store
configuration. Compare SXML callback bytes with SQLite pager-miss
bytes as logical access measurements. They omit kernel readahead and
do not establish physical disk traffic. Report build time, memory,
storage size, and residual query gaps alongside speedups. Especially
distinguish the benchmark's query-specific primary-way index from
SQLite's general way-tag index. Both layouts retain the compared
facts, with different indexed capabilities.

## Supporting references

- [Benchmark results, controls, and commands](README.md)
- [Data provenance and evaluator phase boundaries](../README.md)
- [Repeatable agent workflow](../../../../../.agents/skills/sxml-osm-benchmark/SKILL.md)
- [C embedder guide and storage callback contracts](../../../../../docs/STORAGE_INTERFACE.md)
- [Storage design studies and SQLite VFS references](../../../../../docs/QUERY_STORAGE.md)
- [Schema used for the typed OSM ID experiment](osm-integer-ids.xsd)
- [Application-owned XML, EXI, and fixed-width layouts](../../../../../examples/indexed-pages/README.md)
- [Performance investigation method](../../../../../docs/PERFORMANCE.md)

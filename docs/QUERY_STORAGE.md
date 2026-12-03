# Storage for reusable XML queries

This is a design for review. The experiment uses the 790,647,911-byte
Luxembourg OSM extract and counts nodes whose integer ID is divisible by 97.
The answer is 43,897. The native harness uses the performance branch's
direct reader and prepares the XQuery once. The streaming run uses the
same arithmetic predicate in a streamable XSLT mode.

## What occupies memory

The prior XSD-validated run peaked at 4.33 GiB RSS. Its schema declares
the node ID as `xs:long`, and the harness retains the complete annotated
tree with source locations disabled. The prior 6.69 GiB untyped run did
retain locations. Those two figures alone cannot isolate the effect of
validation.

On the Linux x86-64 build the compiler lays out a stored node in 56 bytes
and a source location in 32 bytes. At 66,121,620 stored nodes, those
payloads account for about 3.45 GiB and 1.97 GiB respectively when locations
are enabled. The arena also stores text, namespaces, other metadata, and
optional acceleration data. RSS includes resident input bytes at load time.

The SQLite database is 326.18 MiB on disk, including the indexes used by
the benchmark. It stores a projection of the XML needed for these queries.
It omits most node tags, relation members, unrelated attributes, and XML
representation details. SQLite used about 103 MiB process RSS in the
repeated-query control. The disk footprint, process RSS, and OS file
cache are distinct quantities.

## Measured alternatives

The four tree runs each evaluated three warm-ups and seven timed calls.
The harness drops the source buffer or view once the tree has been built.
RSS is the process high-water mark. Anonymous and file-backed memory
were also sampled during execution, so those separate maxima need not
occur at the same instant.

| Execution | Peak RSS | Load or one-pass time | Warm query median |
| --- | ---: | ---: | ---: |
| Heap input, locations retained | 6.54 GiB | 28.77 s | 22.87 ms |
| Heap input, locations disabled | 4.57 GiB | 18.93 s | 22.50 ms |
| Mapped XML input, locations disabled | 4.57 GiB | 20.38 s | 24.59 ms |
| Mapped XML input, XSD validation, no locations | 4.25 GiB | 31.51 s | 22.35 ms |
| Streamed CLI XSLT | 9.50 MiB | 19.17 s | |

Mapping the raw XML shifted about 0.63 GiB from anonymous RSS to
file-backed pages at peak. The full XML tree still dominates memory.
The ordinary XQuery CLI already compiles before loading. Its automatic
location policy can omit locations when the compiled query does not
need them. A library host that parses before compiling can opt out with
`SXML_SOURCE_LOCATION_POLICY_NEVER` when it does not need source locations.

A second native experiment streamed the node IDs out of SXML and packed
them into a fixed-width, little-endian column. The image has a 16-byte
header and 4,262,521 signed 64-bit entries. It occupies 32.52 MiB. Streaming
and packing the image took 32.03 s through a text pipe. A standalone C
reader mapped the image read-only and got the same answer in 10.31 ms
median, with 33.0 MiB peak RSS. The reader exercises a sealed image and
one integer scan. It has no XML tree, XQuery execution, or Wasm runtime.

## Library design

Keep the sequential byte-reader interface for parsing and streaming.
A second, optional host interface should let reusable query data acquire
bounded byte ranges of an immutable image. SQLite's VFS is a useful
reference for the boundary between the engine and the host. The SXML
interface can start with immutable reads and explicit view lifetimes.
The EXPath File interface already covers operations invoked from a query.
It remains a separate capability.

Begin with data that is already mostly relocatable. Typed columns,
attribute postings and node IDs can use fixed-width values and relative
offsets. Each image section needs its encoding, bounds and version
checked when it opens. A stored name or schema type must have a stable
image identifier that can be resolved into the current processor's
registry. A resolved tree node remains valid for the lifetime promised
by the tree API. A page cache or mapped region must pin borrowed bytes
for as long as that contract allows the caller to read them.

The in-memory arena and a future compact full-tree image need separate
measurements from workload-specific projections. A general image must
preserve document order, node identity, lexical values, namespace
bindings, and schema annotations. A projected image can omit fields
when the compiler proves the workload cannot observe them. The generic
evaluator and register operators should use the same validated views so
a storage change does not lose the fast path.

| Host | Initial implementation |
| --- | --- |
| Native library | Caller-owned memory and borrowed byte ranges through host operations |
| CLI | Native file mapping for a sealed image, with an ordinary buffered reader as fallback |
| Browser Wasm | Buffers in linear memory and an optional bounded host-backed cache, with storage access through the application or worker |
| WASI | Buffered host file ranges when permitted by the runtime, with the same in-memory option |

A browser host can use OPFS or another storage system for a backing
store. Its asynchronous reads and ownership should be handled outside
the synchronous evaluator or through an explicit suspension boundary.
Native pointers and file descriptors stay out of an image.

## Execution strategy

- Use the existing streaming path for a single forward pass. Report the
  chosen execution mode so CLI callers can tell whether a query retained
  a tree.
- Use small projected structures for repeated relational work when the
  compiler knows the observed fields. For example, a join over a
  reopenable source can collect selected way references and resolve them
  in a second pass, or reuse a compact node index. A non-rewindable input
  needs an explicit spool policy for plans that require replay.
- Retain the full tree when the program needs general navigation, node
  identity or a complete result tree. Separate the hot structural fields
  from optional source locations and large values before attributing
  gains to file-backed storage.
- Apply the same rule to schema validation. Type annotations and selected
  typed values can stream, while document-scoped keys, references, or
  assertions can require additional state.

The next implementation slice would expose a sealed, bounded typed
column to an existing register operator with both memory-backed and
native mapped hosts. Compare build time, stored bytes, first query,
repeated queries, anonymous versus file-backed RSS, and output parity.
Then add one ordered posting-list operator and verify it through the
library, CLI, and Wasm before choosing a public storage interface.

[SQLite VFS](https://www.sqlite.org/vfs.html) · [SQLite memory-mapped I/O](https://www.sqlite.org/mmap.html)

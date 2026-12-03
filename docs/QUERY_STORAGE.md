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

## What SQLite's VFS teaches us

SQLite separates physical layout, page management, and host I/O. The
B-tree defines the format. The pager fetches and manages pages and owns
transaction and recovery semantics. The VFS supplies host operations.
Different connections can use different implementations, and SQLite can
wrap an implementation to trace or inject failures. It also exposes a
separate page-cache interface. For SXML, the corresponding separation is
the image format, the component that manages cached and borrowed ranges,
and the host that supplies bytes. Cache and format decisions belong
above the host interface. [Architecture](https://www.sqlite.org/arch.html) · [VFS](https://www.sqlite.org/vfs.html) · [Page cache interface](https://www.sqlite.org/c3ref/pcache_methods2.html)

| What the implementation exposed | Consequence for SXML |
| --- | --- |
| SQLite made `xFetch` and `xUnfetch` optional and falls back to copying reads. Its mmap documentation describes workload-dependent speed, signals on mapped I/O failure, and platform-specific truncation behavior. [Memory-mapped I/O](https://www.sqlite.org/mmap.html) | Make a checked copying read the portable path. A mapping is an optional borrowed view with an explicit lifetime. Restrict mappings to stable sources the host can guarantee will stay intact. A read-only mapping alone cannot guarantee that. |
| SQLite's corruption notes describe lost POSIX locks, incompatible locking protocols, and unreliable sync. WAL improves concurrent reads and writes but ordinarily relies on same-host shared memory. The `immutable=1` option drops locking and change detection by trusting a promise about the file. [Corruption cases](https://www.sqlite.org/howtocorrupt.html) · [WAL](https://www.sqlite.org/wal.html) · [Immutable URI option](https://www.sqlite.org/uri.html#uriimmutable) | Pin a specific immutable generation for every read session. A URL, pathname or read-only handle can refer to changing content. Model writing, publishing, and reclaiming generations explicitly before selecting an API. |
| SQLite's browser team documents different OPFS adapters for concurrency and performance. The `opfs` proxy requires cross-origin isolation headers for its shared-memory bridge. The faster `opfs-sahpool` has tighter concurrency limits. Roy Hashimoto's `wa-sqlite` experiments show how worker support, browser APIs, and locking strategies change those trade-offs. [SQLite Wasm persistence](https://sqlite.org/wasm/doc/trunk/persistence.md) · [Hashimoto's implementation notes](https://github.com/rhashimoto/wa-sqlite/discussions/315) | Treat immediate completion and suspended I/O as different outcomes of a read. Account for worker cancellation, quota, and cross-tab access from the start. Keep ordinary browser reads possible without a synchronous bridge or deployment headers. |
| Phiresky's read-only HTTP VFS shows that indexed queries can fetch a tiny part of a static database. The author also reports the trade-off between request overhead and transferred bytes. Enberg and coauthors studied moving the async boundary into a SQLite-style executor to let a runtime schedule useful work while reads are pending. [HTTP VFS author report](https://phiresky.github.io/blog/2021/hosting-sqlite-databases-on-github-pages/) · [Asynchronous I/O paper](https://penberg.org/papers/penberg-edgesys24.pdf) | Give the range manager room to coalesce and prefetch. Put suspension at a point where the executor owns its state. Measure cold request counts, bytes, cancellation latency and time to first result, along with warm throughput. |

## Storage model for review

### Images and publication

An image can contain a complete compact tree, a derived projection, or
an index tied to a specific tree generation. A reusable image needs an
explicit format version, stable document and section identities, and
validation of lengths, offsets, encoding and schema identifiers.
Projections declare the data they cover. The planner must prove the
consumer only needs that data. Full images preserve document order,
identity within an open snapshot, lexical values, namespace bindings
and observable schema information. Updates and new schema annotations
must not reuse stale projections.

Build in private storage or spill to a bounded temporary store. Seal
and validate the result before publishing a new generation. Readers
hold their generation for the duration of a query, including suspended
queries and live node handles. Publication switches which generation
new readers open. Reclaim old storage after its last reader releases
it. A failed build leaves the last published generation accessible.

The host must distinguish successful publication from durability
across a crash or power loss. Temporary images can be rebuildable.
Durable publication depends on the host's data and metadata commit
guarantees. A future requirement for independent writers to modify a
shared tree in place would need a separate transaction and recovery
design. Snapshot replacement covers complete rebuilds and leaves room
for later copy-on-write sections.

### Range management and host I/O

The core owns logical ranges, the cache budget, pin accounting, and
fallbacks. A host opens a specific generation with a known extent and
provides positional reads into caller-owned storage. It can optionally
lend stable ranges. A view carries a lifetime or release token. It
cannot survive eviction, remapping, or Wasm memory growth unless the
backend guarantees it. Existing XDM values that outlive a page access
need owned data or a longer-lived pin that counts toward the budget.
Track memory needed to build an image too, including temporary copies.

The executor needs to distinguish completion, a pending read, EOF or a
short read, and a terminal error. Cancellation must release any
outstanding I/O and pins. Eviction must stop at live pins, and the
executor needs a defined response when its budget cannot accommodate
them. Check offsets and lengths before issuing I/O. On HTTP, bind all
reads to the same immutable URL or strong version validator and reject
a version change. Treat truncation of mapped content as a backend
failure case when selecting a mapping policy.

| Host | Expected path |
| --- | --- |
| Native library | Caller-owned buffers and a host-provided positional reader. A mapping-capable host may lend stable views. |
| CLI | Select the execution mode according to the compiled query and the source. Files may support rereads, while stdin remains sequential. Use bounded temporary storage only when the caller's policy allows spooling. |
| Browser Wasm | Read through buffers in linear memory, with a bounded cache and a resumable request path. OPFS and HTTP are host choices. Multi-tab readers keep separate snapshot lifetimes. |
| WASI | Use permitted file ranges or caller buffers. Mapping and durable publication are host capabilities. |

## How to exercise the design

Test the same reader and writer contract before freezing it. Run a
streamed arithmetic scan on stdin, a two-pass join on a replayable
source, and the repeated join and grouping against a published image.
Use native buffered files, native mapped files, and a browser Worker
with delayed reads. Also exercise a complete tree containing namespaces,
source locations, and schema annotations. Streaming validation can
carry types as events arrive. Document-wide keys and assertions may
need retained state.

Use a fault-injection host early, as SQLite does. Exercise short reads,
disk or quota exhaustion, cancellation during a pending read, eviction
while nodes are live, and a source version changing mid-query. Interrupt
publication between stages and reopen with a second reader. Confirm
that each reader sees one complete generation. Compare peak anonymous
and file-backed memory, temporary and published bytes, cold and warm
latency, and answer parity. [SQLite I/O and crash testing](https://sqlite.org/testing.html#anomaly_testing)

The typed column remains a useful first test fixture. It exercises only
one layout and one operator. Pin lifetimes, publication, bounded
memory, and resumability need coverage alongside it before we choose
public C signatures or promise a stable image format.

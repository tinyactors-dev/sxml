# Public storage interface

This design separates three concerns. The sequential XML byte reader
continues to serve streams. A snapshot source supplies positioned data
from one immutable generation. A private writer stages and publishes a
new generation. A cache or evaluator can compose these interfaces using
its own storage format and memory budget.

## Evidence behind the choices

On the 34,100,184-byte Luxembourg ID image, a Node host copied from an
open file into a fixed WebAssembly memory window and scanned the signed
64-bit values. Each run returned 43,897 matches. At 4 KiB, 64 KiB, and
1 MiB per read it issued 8,326, 521, and 33 requests respectively. Median
wall times were about 438 ms, 81 ms, and 40 ms on this host. The scan was
JavaScript reading linear memory, so these are host and batching results,
not timings for the SXML Wasm engine. Native mapping in the earlier study
gave a 10.3 ms median for the same scan.

The publication probe opens the old generation, replaces the current
pathname, then opens it again. The old handle reads the old bytes and
the new handle reads the new bytes. This was tested on the native Linux
host. It demonstrates the reader lifetime model. Other hosts can
implement it with versioned assets and a separate manifest.

## Reader contract

An open snapshot has a host-owned owner, a store-local generation ID,
and an immutable 64-bit extent. Binding to a verified generation is a
condition of opening it. Every request is checked against that extent
before any host call. The storage layer has no path resolution or
network authority of its own.

A reader takes one bounded range and produces one lease. An optional
borrow operation can supply a stable view, or decline so the reader
uses positioned copying. A lease holds whatever host pin is needed.
Consuming or discarding it releases the pin. The reader retains the
snapshot until all its operations are finished. A client with a cache
must count both borrowed and copied bytes against its own budget.

A copying read may deliver a prefix, signal a pending ticket with no
bytes, or report a terminal failure. A host may complete work in a
worker or callback, but only copies to the supplied buffer during the
positioned-read call. On resumption the core passes the ticket and the
remaining range. The host can cancel an outstanding ticket. This avoids
keeping a native or Wasm memory address in an asynchronous callback.
There is one operation per reader and independent readers can overlap
within the host's supported concurrency. The sequential byte reader
keeps its existing contract. The snapshot reader does not implicitly
spool a non-seekable input.

Read readiness is separate from sxml_status. End of file inside an
advertised snapshot range is a read error. A new generation is never
opened implicitly during retry. The core can batch adjacent ranges so
a host need not issue one request per logical row.

## Writer contract

A host supplies a private staging handle. Writes append complete spans
or report an error before acknowledging them. Publication includes the
generation the writer started from. The operation must either publish
the complete staged generation, report a conflict/other known failure,
or report an uncertain outcome. Readers who already acquired an old
generation remain valid. The host decides whether it can also promise
persistence across power loss. An uncertain publication requires
checking the store's current generation before retrying.

Opening a private writer, choosing a destination, selecting whether
durability is required, and resolving uncertain publication are host
operations. The streaming producer can be driven by a worker. A future
asynchronous write path can keep a bounded pending chunk outside the
serializer and acknowledge it before resuming the producer.

## First integration

The first consumer is an immutable typed projection. Give the evaluator
a bounded sequence of ranges and keep the generic XDM entry point
available when a projection does not cover the query. A native CLI
may offer zero-copy views and a buffered Wasm host can supply the same
sections by copying. Compare full query results, then track cold
build and load, warm latency, peak anonymous memory, and retained
storage independently. The public source interface deliberately
does not make the prototype ID-column encoding an interchange format.

# C embedder guide to streaming and storage

This design separates three concerns. The sequential XML byte reader
continues to serve streams. A snapshot source supplies positioned data
from one immutable generation. A private writer stages and publishes a
new generation. A cache or evaluator can compose these interfaces using
its own storage format and memory budget.

## Choose an entry point

| What the application needs | C entry point |
| --- | --- |
| Fold XML input into records as it arrives | `sxml_xml_parser_parse_reader()` in [xml.h](../include/sxml/xml.h) and `sxml_byte_reader` in [processor.h](../include/sxml/processor.h) |
| Keep a queryable XML tree, with a separate allocation policy for large documents | `sxml_processor_parse_document()` and `sxml_processor_configuration.document_allocator` in [processor.h](../include/sxml/processor.h) |
| Open a bounded byte range in a prepared generation | `sxml_storage_reader_create()`, `begin()`, and `poll()` in [storage.h](../include/sxml/storage.h) |
| Bind a prepared integer column to XPath or XQuery | `sxml_storage_integer_import_create()` and `poll()` in [storage.h](../include/sxml/storage.h) |
| Publish newly prepared data | `sxml_storage_writer_create()`, `output()`, and `publish()` in [storage.h](../include/sxml/storage.h) |

Link the CMake target `sxml`. The host supplies any file, network,
mapping, and publication operations through callbacks. It chooses the
format and indexes and resolves which generation to open. The same API
can sit over native positioned I/O, a mapped region, or a Wasm host that
copies into linear memory.

## Process XML as it arrives

Supply a reader that fills the front of the provided buffer and sets
`is_end` on its final reply. Keep the reader and builder state alive for
the call. The builder receives events incrementally and can write
directly to private staging, as in the
[OSM importer](../examples/indexed-pages/osm-projection.c).

```c
#include "sxml/processor.h"
#include "sxml/xml.h"

sxml_status project_xml(sxml_xml_parser *parser, const sxml_byte_reader *reader,
                       sxml_tree_builder builder, sxml_diagnostic *diagnostic) {
    const sxml_xml_parse_request parse = {
        .diagnostic = diagnostic,
        .uses_direct_reader = true,
    };
    const sxml_xml_reader_parse_request request = {
        .parse_request = &parse,
        .reader = reader,
    };
    return sxml_xml_parser_parse_reader(parser, &request, builder);
}
```

The call drives the reader synchronously. A late I/O error, a parse
error, or a builder failure can follow events already delivered.
Publish staged results only after success. The null entity resolver
leaves external subsets and entities unread. Parser limits still apply
and this entry point does not support DTD validation.

For applications that need node identity and arbitrary XDM traversal,
parse into a document instead. The optional document allocator supplies
writable, address-stable memory for that tree and its document-owned
indexes. Its state must outlive the processor and every tree it
allocated, including trees the caller retains beyond processor
destruction. A mapped scratch arena has that same lifetime.

## Read from an immutable snapshot

For a synchronous host, the following function borrows one range,
passes it to a consumer, then releases the reader. A host whose
callback can return pending should keep the reader alive across
event-loop turns as described below.

```c
#include "sxml/storage.h"

sxml_status consume_range(sxml_allocator allocator, sxml_storage_source source,
                          sxml_storage_range range, size_t byte_budget,
                          sxml_status (*consume)(void *, sxml_byte_view),
                          void *state) {
    sxml_storage_reader *reader = NULL;
    const sxml_storage_reader_configuration configuration = {
        .source = source, .maximum_bytes = byte_budget};
    sxml_status status =
        sxml_storage_reader_create(allocator, &configuration, &reader);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    status = sxml_storage_reader_begin(reader, range);
    if (status == SXML_STATUS_OK) {
        sxml_storage_read_result result;
        status = sxml_storage_reader_poll(reader, &result);
        if (status == SXML_STATUS_OK) {
            status = result.is_ready ? consume(state, result.bytes)
                                     : SXML_STATUS_INPUT_OUTPUT_FAILED;
        }
    }
    sxml_storage_reader_destroy(reader);
    return status;
}
```

Set `source.generation` to a nonzero store-local ID and
`source.byte_count` to the immutable extent. A ready view is valid
until `clear()` or `destroy()`. Consume or copy it before either call.
For repeated reads, keep the same reader and call `clear()` between
ranges. The [native OSM runner](../examples/indexed-pages/osm-projection-query.c)
uses this pattern to reuse open snapshots and bind selected values to
XPath. Callbacks that return a pending ticket must supply `cancel`.
When `poll()` succeeds with `is_ready == false`, wait for the host to
signal progress and poll again on the same reader. Cancel outstanding
work by clearing or destroying the reader.

### Bind selected values to a query

For a contiguous section of headerless little-endian signed 64-bit
integers, create an import with the processor's item heap from
`sxml_processor_get_item_heap()`. Pass the selected range and a read
window of at least eight bytes. Poll until ready and take the owned
`sequence` from the result. Destroy the import to release the source.
Bind the sequence through the XPath or XQuery evaluation request and
release it with `sxml_sequence_release()` after use. The read window
bounds one batch. The complete result still needs room in the item
heap. For mixed-width records, decode the fields you need into ordinary
XDM values as the native runner does.

## Stage and publish

The caller opens a private staging handle and supplies `append`,
`publish`, and `close` callbacks. The writer takes ownership of that
handle on successful creation. Its output stream can accept serializer
output or bytes produced by the application.

```c
sxml_status publish_bytes(sxml_allocator allocator, sxml_storage_sink sink,
                          sxml_byte_view bytes, uint64_t byte_budget,
                          sxml_storage_publish_request request,
                          sxml_storage_publication *outcome) {
    *outcome = SXML_STORAGE_NOT_PUBLISHED;
    sxml_storage_writer *writer = NULL;
    const sxml_storage_writer_configuration configuration = {
        .sink = sink, .maximum_bytes = byte_budget};
    sxml_status status =
        sxml_storage_writer_create(allocator, &configuration, &writer);
    if (status != SXML_STATUS_OK) {
        sink.operations->close(sink.state, *outcome);
        return status;
    }

    status = sxml_output_stream_write(sxml_storage_writer_output(writer), bytes);
    if (status == SXML_STATUS_OK) {
        status = sxml_storage_writer_publish(writer, request, outcome);
    }
    sxml_storage_writer_destroy(writer);
    return status;
}
```

This helper expects a valid sink and a nonnull outcome pointer. The
host compares `expected_generation` with its current generation
at publication. Zero means the destination is absent. Use a distinct,
nonzero `new_generation`. Inspect the outcome even if status is an
error. A conflict lets the caller start over against the current
generation. With an unknown outcome, resolve the store's current state
before retrying and keep any possibly published data intact. The
[storage tests](../tests/storage_test.c) include in-memory examples of
the reader and writer callbacks.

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

## Implemented integrations

The public storage module can read and write a contiguous section of
little-endian signed 64-bit integers. Import takes a bounded window
and produces an ordinary XDM integer sequence. A query can bind and
evaluate the sequence after the source has been released. The format
holds column values. The host supplies section metadata, opens the
generation, and defines the format of any surrounding manifest.

The processor also accepts an optional allocator for the address-stable
arena used by parsed XML documents. The benchmark host uses it to give
large arena allocations private native scratch mappings. The tree and
its indexes remain queryable through the normal XDM interface. Their
internal layout contains process-local addresses, so those scratch
files have the lifetime of the owning document.

Applications can send sequential input directly to a tree builder
through `sxml_xml_parser_parse_reader()`. A builder can consume XML
events without constructing a tree. The application supplies the
existing byte reader, chooses its output format, and discards any
staged output if reading or parsing fails.

All five retained-query answers matched SQLite on Monaco and Luxembourg.
The portable column gave the same Luxembourg count with both mapped and
buffered input. The public storage tests also passed when built for
WASI and executed under Node. [Public header](../include/sxml/storage.h) ·
[Benchmarks and reproduction steps](../tests/bench/instructions/osm/storage/README.md)

## Application-owned indexed pages

The indexed-pages example keeps its page layout and directory in XSLT
and its access plan in XQuery. It works with XML and EXI pages through
the command line. The publication wrapper stages the generation and
switches a local pointer after validation. The example can evolve its
layout independently of the public storage callbacks.

The same example includes a fixed-width projection for repeated OSM
lookup and join workloads. The importer folds sequential events into
rows and range directories. The native reader selects row ranges using
the public snapshot callbacks and binds the results to XPath. The
XQuery version reads the same layout through EXPath binary and file
functions.
[Example and tutorial](../examples/indexed-pages/README.md)

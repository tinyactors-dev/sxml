# Application-owned indexed pages

Build a reusable store from XML, then read the pages a query needs. An
XSLT stylesheet writes the pages and their directory. An XQuery module
uses that directory to select pages before opening them. The formats are
part of this example. The example uses the normal SXML CLI and Python
3.10 or later for process orchestration.

## Look up a record

Run these commands from this example directory with `sxml` on your
`PATH`. Use `--sxml /path/to/sxml` before the subcommand when using a
specific build.

```sh
python3 indexed-pages.py build inventory.xml inventory-store --key sku --page-size 1
python3 indexed-pages.py query inventory-store lookup --name part --id 700 --metrics
```

The query returns both parts with SKU 700 and identifies the two pages
it opened. Drop `--metrics` to print just the XML result. Use
`--namespace` along with `--name` for namespaced elements. Keys are
integer-valued, unqualified attributes. Record elements are direct
children of the input document element. Records without the configured
attribute are skipped. The example keeps duplicates in document order.

## Build EXI pages and run a join

```sh
python3 indexed-pages.py build osm.xml osm-store --codec exi --profile osm --page-size 3
python3 indexed-pages.py query osm-store lookup --id 102
python3 indexed-pages.py query osm-store join --metrics
```

The join finds up to 32 primary ways in document order and resolves their
distinct node references. The OSM profile puts a primary-way count in
each directory entry. The query opens just enough way pages, groups the
node references by candidate page, and decodes each selected page once.
The sample has a missing reference, so the join reports three distinct
references and two resolved nodes.

Build the same source with `--codec xml` to inspect the page contents as
plain XML. The EXI codec uses the default EXI preservation options. Those
preserve element and attribute names by expanded name, values, and
ordinary text. Use XML pages for applications that need original prefixes,
comments, or processing instructions, or define the EXI fidelity options
in the stylesheet. Pages are reconstructed documents, so callers should
define any semantics they require for original document-level metadata,
ancestors, or base URIs.

## Store layout and publication

Each generation contains a root `index.xml`, directory blocks named
`directory-0.xml`, and payload files named `page-0.xml` or `page-0.exi`.
The root records the format version, codec, key attribute, and profile.
Each directory block describes up to 64 payload pages. The root and
the directory blocks carry inclusive key bounds per expanded element
name, so a lookup can skip a whole directory block. EXI payload pages
are independent streams. Keeping input order lets the streaming builder
hold one batch at a time without sorting the full source. Well-clustered
inputs yield selective ranges. Widely overlapping ranges can make a
lookup read many pages. Directory construction, staged file bookkeeping,
and any single unusually large record also use memory.

A build stages files in a private directory on the destination
filesystem. SXML completes the transformation, then a validation query
checks the directory and verifies that the referenced page files exist
and are nonempty. The wrapper moves the completed generation into place
and atomically replaces the `CURRENT` pointer. Each query resolves that
pointer once. Pass `--generation` with an earlier generation name to
query that generation explicitly. A failed build leaves `CURRENT`
untouched. Concurrent publishers each complete a separate generation.
The last successful pointer replacement becomes current.

The example assumes a local filesystem with atomic same-filesystem
replacement and trusted store contents. It does not claim power-loss
durability or coordinate reclamation of old generations. Keep generations
that readers may still be using. A forcibly killed build may leave a
private staging directory to remove. A damaged page selected at query
time raises an error if it cannot be decoded or has the wrong number of
records.

For large inputs, measure index and payload size, build and query memory,
and the pages each query actually opens. Page size trades off directory
overhead, compression, and the cost of decoding extra records. The
[OpenStreetMap benchmark](https://github.com/tinyactors-dev/sxml/tree/main/tests/bench/instructions/osm/storage)
contains the Monaco and Luxembourg comparison and reproduction steps.

## Project a fixed set of fields

When an application repeatedly needs the same fields, it can also write
them into fixed-width rows. This example keeps node IDs and coordinates,
way IDs, references and tags, and relation IDs. A secondary index lists
primary ways in document order. Node coordinates are signed integers in
units of 0.0000001 degree.

Native release archives include both example executables in this
directory. With a checkout, build the executables alongside the CLI.

```sh
cmake --build /path/to/build --target sxml_cli sxml_osm_projection sxml_osm_query
python3 indexed-pages.py --sxml /path/to/build/apps/sxml \
  build-projection osm.xml osm-projection --builder /path/to/build/apps/sxml-osm-projection
python3 indexed-pages.py --sxml /path/to/build/apps/sxml \
  query-projection osm-projection join
python3 indexed-pages.py --sxml /path/to/build/apps/sxml \
  query-projection osm-projection lookup --id 102 --runner /path/to/build/apps/sxml-osm-query
```

The importer reads XML events sequentially and stages its files before
publication. Each range directory entry gives the minimum and maximum
ID in its page or block. Sorted unique IDs allow binary search. Other
inputs scan all candidate ranges and preserve duplicate IDs in source
order. The join groups references by page so one range can resolve
multiple references. The XQuery version also coalesces nearby ranges.

The default query runs the example's XQuery over EXPath binary and file
functions. The optional native runner uses the same files through SXML's
snapshot reader and passes the selected values to XPath for
aggregation. Both produce the same results. The native executable
can also be run directly from a published generation directory. Set
`SXML_PROJECTION_METRICS=1` to print file names, requested bytes, and
range call counts to standard error.

Keep the source XML or the XML/EXI pages for arbitrary record queries
and data outside this projection. The example's binary layout belongs
to the application. Treat its files as trusted, immutable input after
publication. See the [benchmark and reproduction steps](../../tests/bench/instructions/osm/storage/README.md#fixed-width-projection-from-a-fresh-process).

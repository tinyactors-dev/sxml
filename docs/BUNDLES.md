# Multi-language application bundles (`.fast`)

This document describes the architecture for packaging, streaming, inspecting,
mounting, and running multi-language SXML applications as `.fast` bundles —
combining precompiled `.sxmlc` programs (XPath 4.0, XQuery 4.0, XSLT 4.0, ISO
Schematron) with data documents (XML, EXI, JSON, text, binary, schemas) in one
portable, self-contained file.

Under the hood, a `.fast` file is a POSIX `ustar` archive (gzip-compressed by
default, or uncompressed when requested for zero-copy `mmap` or embedded C
arrays) whose first entry is `fast.xml` — much like `.jar` is a ZIP
archive under the hood. The underlying `tar` + `gzip` framing is an
implementation detail and is not surfaced in the CLI or user-facing APIs.

## Why

A single `.sxmlc` container (`docs/BYTECODE.md`) solves cold-start compilation
for one compilation unit and its static same-language dependencies (`import
module` in XQuery, `xsl:include`/`xsl:import` in XSLT, `sch:include`/`extends`
in Schematron). Real SXML applications, however, span multiple languages and
static data assets:

- An XQuery module orchestrates a workflow, calls `fn:transform()` on one or
  more XSLT stylesheets, validates inputs against Schematron or XSD schemas,
  and looks up reference tables via `fn:doc()`, `fn:json-doc()`, or
  `fn:collection()`.
- Shipping such an application into a CLI binary, a WebAssembly module, an iOS
  app, or an Android/JVM service today requires distributing loose `.sxmlc`
  files alongside data files and hand-writing a custom `sxml_resource_resolver`
  in every host language.
- Inside a running program, `fn:transform` (`stylesheet-location`) and `fn:doc`
  currently expect source XML text from the resolver, recompiling stylesheets
  and re-lexing static reference documents on every run.

## Design principles

1. **Standard `ustar` tar + optional RFC 1952 gzip under the `.fast` extension.**
   No bespoke outer container format: standard `tar` tooling can still inspect
   or debug `.fast` files directly, while users only see `.fast`. Compressed
   `.fast` is the default, giving cross-file DEFLATE compression across shared
   URIs, type names, and XML boilerplate; `--uncompressed` keeps every entry
   payload 512-byte aligned for zero-copy `mmap` and embedded C/WASM views.
2. **Manifest first (`fast.xml`).**
   The first tar entry is always `fast.xml`. Placing it first means a
   streaming reader sees the full URI map, entrypoint declaration, entry kinds,
   and required optional features after inflating only the first few kilobytes —
   enabling fail-fast compatibility checks, streaming inspection without reading
   the rest of the archive, and selective loading that discards unwanted entries
   as they stream past.
3. **Go `io.Pipe`-style stream composition.**
   Every stage operates over SXML's two existing streaming interfaces —
   `sxml_byte_reader` (pull input, `include/sxml/processor.h`) and
   `sxml_output_stream` (push output, `include/sxml/serialize.h`) — with bounded
   working memory (a 32 KiB sliding window for DEFLATE/inflate, one 512-byte
   header buffer for tar) and zero `malloc`/`free` (all memory through
   `sxml_allocator`, D71).
4. **The resolver is the runtime mount point.**
   `sxml_resource_resolver` already intercepts every `fn:doc`, `fn:json-doc`,
   `fn:unparsed-text`, `fn:collection`, `fn:uri-collection`, `fn:transform`,
   `fn:load-xquery-module`, and `SCHEMA_DOCUMENT` lookup. A mounted
   `sxml_bundle` simply implements `sxml_resource_resolver` (with an optional
   fallback resolver for external resources), and the runtime recognizes
   `SXMLC\0` bytecode and `$EXI` binary XML payloads returned by any resolver.

## How data travels

### Write pipeline (streaming push over `sxml_output_stream`)

```text
entries (manifest + .sxmlc + EXI/XML/JSON/text)
  -> sxml_tar_writer        (512-byte ustar headers + padded payloads)
  -> [sxml_gzip_writer]     (optional: RFC 1952 header + incremental DEFLATE + CRC-32/ISIZE)
  -> sxml_output_stream     (file, stdout, memory buffer, WASM chunk callback, OutputStream)
```

No seeking is required: `sxml_bundle_write` emits `fast.xml` first, then
each entry's header and payload bytes directly into the sink.

### Read pipeline (streaming pull over `sxml_byte_reader`)

```text
sxml_byte_reader            (file, stdin, byte view, HTTP chunk stream, InputStream)
  -> sxml_auto_gzip_reader  (peeks 2 bytes: passes through raw .tar or wraps in sxml_gzip_reader)
  -> sxml_tar_reader        (yields {path, byte_count, entry_reader} one entry at a time)
  -> sxml_bundle_inspect    (reads entry #1 fast.xml and stops immediately)
  -> sxml_bundle_open       (reads fast.xml, retains kept entries, skips unwanted entries)
```

For an uncompressed `.tar` opened from a borrowed `sxml_byte_view`, `sxml_bundle`
stores direct zero-copy slices into the caller's buffer without copying entry
payloads.

### Runtime resolution pipeline

```text
XQuery / XSLT / Schematron execution
  ├─ fn:transform(map { 'stylesheet-location': 'urn:app:invoice.xsl', ... })
  │    -> resolver returns SXMLC\0 bytes from bundle
  │    -> sxml_xslt_transform_function detects SXMLC\0 -> sxml_program_load_stylesheet
  ├─ fn:doc('urn:app:rates.xml')
  │    -> resolver returns XML or EXI bytes from bundle
  │    -> sxml_processor_document_loader detects EXI -> sxml_processor_parse_exi_document
  ├─ fn:json-doc('urn:app:config.json') / fn:unparsed-text('urn:app:rules.ixml')
  │    -> resolver returns UTF-8 bytes from bundle
  └─ fn:collection('urn:app:rules/') / fn:uri-collection('urn:app:rules/')
       -> bundle matches all entries whose logical URI starts with that prefix
```

## Incremental DEFLATE and RFC 1952 gzip

Previously, `src/inflate.c` and `src/deflate.c` operated only on complete
in-memory `sxml_byte_view` buffers (`sxml_inflate`, `sxml_deflate`, raw RFC 1951
for EXI compression alignment). To compose compression cleanly with streaming
tar, files, and host I/O without double-buffering, this architecture adds:

1. **Incremental inflater (`sxml_inflater`, `src/deflate_internal.h` / `src/inflate.c`):**
   - Resumable state machine across RFC 1951 block boundaries (block header,
     stored block length/data, dynamic Huffman header + code lengths, Huffman
     symbol/match decoding, and pending match copy).
   - Fixed 32 KiB circular history window (`SXML_DEFLATE_WINDOW_BYTE_COUNT`) so
     back-references work across arbitrary output chunk sizes without retaining
     earlier decompressed output.
   - Pull adapter (`sxml_inflate_reader`): wraps any `sxml_byte_reader` into a
     new `sxml_byte_reader` yielding inflated bytes on demand, stopping cleanly
     at the final DEFLATE block without over-consuming trailing bytes (or
     exposing unused input bytes for trailer verification).
2. **Incremental deflater (`sxml_deflater`, `src/deflate_internal.h` / `src/deflate.c`):**
   - Push adapter (`sxml_deflate_writer`): wraps any `sxml_output_stream` into a
     new `sxml_output_stream` (plus explicit `finish` call). Buffers up to one
     block window (32 KiB sliding history + lookahead), runs the same LZ77 +
     optimal stored/fixed/dynamic Huffman block encoder as `sxml_deflate`, and
     flushes each completed block straight into the downstream `sxml_output_stream`.
3. **RFC 1952 gzip framing (`src/gzip_internal.h` / `src/gzip.c`):**
   - **CRC-32 (ISO 3309 / IEEE 802.3):** incremental `sxml_crc32_update(crc, view)`
     shared with `.sxmlc` container checksums.
   - **`sxml_gzip_writer`:** writes the 10-byte RFC 1952 header (`1f 8b 08 00 ...`),
     streams incoming bytes through `sxml_deflater` while updating CRC-32 and
     `ISIZE` (mod 2^32), and on `finish` flushes the final DEFLATE block plus
     the 8-byte trailer (`CRC32 || ISIZE`).
   - **`sxml_gzip_reader`:** parses and validates the RFC 1952 header (including
     optional `FEXTRA`, `FNAME`, `FCOMMENT`, `FHCRC`), streams decompressed bytes
     from `sxml_inflater` while updating CRC-32 and `ISIZE`, and verifies the
     8-byte trailer at end-of-stream (failing with `SXML_STATUS_MALFORMED_INPUT`
     on CRC or length mismatch).
   - **`sxml_auto_gzip_reader`:** peeks the first two bytes of an underlying
     `sxml_byte_reader`; if they are `0x1F 0x8B`, delegates transparently to
     `sxml_gzip_reader`, otherwise replays those bytes and passes the stream
     through unchanged.

Both the existing whole-buffer `sxml_inflate` and `sxml_deflate` remain intact
for EXI and share the exact same Huffman/LZ77 tables and RFC 1951 validation
rules.

## Manifest format (`fast.xml`)

Every bundle starts with a UTF-8 XML entry named `fast.xml` in namespace
`urn:sxml:fast:1`:

```xml
<bundle xmlns="urn:sxml:fast:1" version="1" name="orders-app" base-uri="urn:app:">
  <entrypoint uri="urn:app:main.xq" language="xquery"/>
  <requires feature="xslt-transform"/>
  <requires feature="exi"/>
  <entries>
    <entry path="programs/main.xq.sxmlc"       uri="urn:app:main.xq"       kind="xquery"     encoding="sxmlc"/>
    <entry path="programs/invoice.xsl.sxmlc"   uri="urn:app:invoice.xsl"   kind="xslt"       encoding="sxmlc"/>
    <entry path="programs/order.sch.sxmlc"     uri="urn:app:order.sch"     kind="schematron" encoding="sxmlc"/>
    <entry path="programs/total.xpath.sxmlc"   uri="urn:app:total.xpath"   kind="xpath"      encoding="sxmlc"/>
    <entry path="data/tax-rates.exi"           uri="urn:app:tax-rates.xml" kind="xml"        encoding="exi"/>
    <entry path="data/config.json"             uri="urn:app:config.json"   kind="json"       encoding="raw"/>
    <entry path="data/schema/order.xsd"        uri="urn:app:order.xsd"     kind="schema"     encoding="raw"/>
  </entries>
</bundle>
```

### Entry attributes

| Attribute | Required | Meaning |
|---|---|---|
| `path` | yes | Exact POSIX path of the entry inside the `tar` archive (no `..`, no leading `/`). |
| `uri` | yes | Logical URI by which the runtime resolves this entry (`fn:doc`, `fn:transform`, `bundle.read`, etc.). Relative URIs resolve against `bundle/@base-uri`. |
| `kind` | yes | One of `xpath`, `xquery`, `xslt`, `schematron`, `xml`, `json`, `text`, `binary`, `schema`, `ixml`, `timezone-data`, `collation-data`, `locale-data`. |
| `encoding` | no | `sxmlc` (for precompiled programs), `exi` (for EXI-encoded XML documents), or `raw` (default). |
| `phase` | no | Optional default Schematron phase when compiling from source manifest. |
| `media-type` | no | Informational MIME type for inspection and tooling. |

### Source build manifest (`sxml bundle`)

The same XML schema can also be used as an authoring input to `sxml bundle`:
entries with `source="..."` point to source files on disk, and `sxml bundle`
compiles `.xpath`/`.xq`/`.xsl`/`.sch` into `.sxmlc` (and optionally encodes
`kind="xml"` entries to EXI when `--exi` or `encoding="exi"` is set), writes the
rewritten `fast.xml` first, and streams the compiled payloads into a
`.fast` file (compressed by default, or uncompressed with `--uncompressed`, or
emitted as a C byte array with `--format=c`).

## Runtime fast paths (any resolver)

1. **`fn:transform` (`src/xslt_transform_function.c`):**
   When `stylesheet-location` resolves via `SXML_RESOURCE_KIND_XSLT_MODULE` (or
   `stylesheet-text` is absent) and the returned `SXML_RESOURCE_FORM_BYTES`
   starts with the 6-byte `SXMLC\0` magic, `fn:transform` loads the precompiled
   stylesheet directly via `sxml_program_load_stylesheet` instead of reparsing
   XML and compiling XSLT from source.
2. **`fn:doc` (`src/processor.c`):**
   When `SXML_RESOURCE_KIND_XML_DOCUMENT` returns `SXML_RESOURCE_FORM_BYTES`
   starting with the 4-byte EXI Cookie `$EXI` (EXI 1.0, section 5.2) and the
   processor has `sxml_exi_feature` enabled, `sxml_loader_take_resource` decodes
   it via `sxml_processor_parse_exi_document` instead of running the XML parser.

Because both hooks sit inside core's resolver intake, they work identically for
`sxml_bundle` AND for any host-provided custom resolver.

## API concepts across layers

### C API (`include/sxml/bundle.h`)

- `sxml_bundle_inspect(request, info)` — reads only `fast.xml` from a
  `sxml_byte_view` or `sxml_byte_reader` (auto-detecting compressed vs
  uncompressed `.fast` streams)
  and stops immediately; returns bundle name, entrypoint URI/language, required
  features mask, and entry count/descriptors.
- `sxml_bundle_open(request, &bundle)` — opens from a borrowed `sxml_byte_view`
  (zero-copy when uncompressed) or streaming `sxml_byte_reader`, with an optional
  entry filter callback (`bool (*include)(void *state, const sxml_bundle_entry_info *entry)`)
  so unwanted entries are skipped during streaming decompression.
- `sxml_bundle_destroy(bundle)` — releases bundle memory.
- O(1) / O(log N) inspection & access: `sxml_bundle_get_info`,
  `sxml_bundle_entry_count`, `sxml_bundle_get_entry`, `sxml_bundle_find_uri`,
  `sxml_bundle_read_entry`.
- `sxml_bundle_make_resolver(bundle, fallback)` — returns an
  `sxml_resource_resolver` backed by the bundle (with optional fallback resolver
  for external URIs), answering single resources (`XML_DOCUMENT`, `TEXT`,
  `BINARY`, `XSLT_MODULE`, `XQUERY_MODULE`, `SCHEMA_DOCUMENT`, etc.) and prefix
  collections (`COLLECTION`, `URI_COLLECTION`).
- Streaming writer (`sxml_bundle_write(request)`): takes entry list +
  manifest metadata + target `sxml_output_stream` + compression mode
  (`SXML_BUNDLE_COMPRESSION_NONE` / `SXML_BUNDLE_COMPRESSION_GZIP`) and streams
  the complete archive out in one pass.

### CLI (`apps/sxml/`)

- `sxml bundle [SOURCE]` — package a directory (reading `fast.xml` if present, or scanning files and deriving `fast://<name>/` and entrypoint `main.*`/`index.*`/lone program), a `fast.xml` manifest, a single source file, or explicit `--entry=URI=FILE` flags. Defaults output to `<name>.fast` (or `<name>.c` / `<name>` for `--format=c|c-app|exe`) when `SOURCE` is given. Supports `[--uncompressed] [--executable] [--exi] [--format=fast|c|c-app|exe] [--embed-sxml] [--sdk=DIR] [--cc=COMPILER] [--symbol=NAME] [-o FILE] [--force]`.
- `sxml bundle inspect <app.fast> [--format=text|json|xml]`
- `sxml run <app.fast> [--entry=URI] [--param=NAME=VALUE]... [input.xml]`
- `sxml <app.fast> [input.xml]` (implicit `run` when the first operand is a bundle file; enables `#!/usr/bin/env sxml`)

## Executable bundles

An SXML application bundle can be executed directly in three ways, trading off
artifact size, portability, runtime dependencies, and dynamic compilation:

| Mode | Command | Runtime dependency | Portability | Dynamic compilation / CLI |
|---|---|---|---|---|
| **Shebang `.fast`** | `sxml bundle --executable -o app.fast` | `sxml` on `PATH` | Cross-OS & cross-arch (one file, ~hundreds of bytes–KB) | Uses installed `sxml` |
| **VM-only native binary** | `sxml bundle --format=exe -o app` (or `--format=c-app`) | None (libc + libm only) | Native ELF / Mach-O / PE | Precompiled VM + required optional features only (D227 strips unused optional features) |
| **Full SXML native binary** | `sxml bundle --format=exe --embed-sxml -o app` | None (libc + libm + libdl) | Native ELF / Mach-O / PE | Full SXML compilers & features + `SXML_BE_SXML=1` CLI escape hatch |

### 1. Transparent shebang (`.fast --executable`)

Passing `--executable` with `--format=fast` prepends `#!/usr/bin/env sxml\n`
before the bundle stream and marks the output file `0755`:

- **Direct kernel execution:** Running `./app.fast invoice.xml` invokes
  `sxml ./app.fast invoice.xml`. In `apps/sxml/main.c`, when `argv[1]` is not a
  built-in command or option and probes as a bundle file (leading `#!`, gzip
  `0x1F 0x8B`, or `fast.xml` header), `sxml` prepends `run` before CLI
  dispatch. This avoids GNU-only `env -S` and works identically on Linux,
  macOS, and BSD.
- **Transparent to every reader:** `sxml_bundle_open` and `sxml_bundle_inspect`
  (`src/bundle.c`) skip an optional leading `#!...\n` line (bounded at 512
  bytes) on both borrowed `sxml_byte_view` inputs (preserving zero-copy offsets
  for uncompressed bundles) and streaming `sxml_byte_reader` inputs. Every C
  caller, `sxml bundle inspect`, `sxml run`, and every language binding
  (JavaScript/WASM, Swift, Kotlin) opens executable `.fast` files without
  special-casing.

### 2. Compiled native executables (`--format=c-app` and `--format=exe`)

Instead of appending payloads onto an existing `sxml` binary (which breaks
Mach-O code signatures on macOS, prevents dead-code stripping, and requires
platform-specific executable self-seeking), `sxml bundle` emits a short C11
program embedding the bundle as a `static const uint8_t` array in `.rodata`
and compiles it with the system C compiler (`--cc`, `$CC`, or `cc`).

The build stages an SDK directory (`cmake --build ... --target sxml_sdk`,
located automatically at `<dir-of-sxml>/../sdk` or overridden via `--sdk=DIR` /
`$SXML_SDK`) containing public headers and two merged static archives:

- **`sdk/lib/libsxml_vm.a` (default VM-only mode):**
  The generated `main.c` (~120 lines) opens the embedded bundle (zero-copy when
  built with `--uncompressed`), registers only the `sxml_*_feature()`
  constructors matching the bundle's `required_optional_features_mask`, and
  calls only `sxml_program_load_{xpath|xquery|xslt|schematron}` — never
  `sxml_*_compile`. Because `sxml_all_optional_features()` lives in its own
  translation unit (`src/optional_feature_all.c`, D227) and `src/bundle.c` maps
  feature names without referencing feature definitions, the linker strips
  every unused optional feature (`exi`, `source-code` / all 11 Tree-sitter
  source grammars, `full-text`, `localization` / CLDR, `uca-collation` / DUCET,
  `timezone-database`, `html`, `invisible-xml`, `xslt-transform`, etc.) cleanly
  out of the final binary.
  *(Note: `fn:load-xquery-module` in the standard function library still links
  the XQuery grammar; gating or splitting dynamic module loading is a separate
  future optimization.)*
- **`sdk/lib/libsxml_full.a` (`--embed-sxml` mode):**
  The generated `main.c` (~15 lines) embeds the bundle bytes and calls
  `sxml_embedded_bundle_main()` (`sxml/embedded_app.h`,
  `apps/sxml/embedded_bundle_main.c`). The resulting native executable is both
  the application and a complete `sxml` runtime:
  - Normal invocation (`./app [options] [input.xml]`) mounts the embedded bundle
    on a full-featured SXML processor with every compiler and optional feature
    available (supporting dynamic `fn:transform`, `xsl:evaluate`, `--entry=URI`,
    `--method=...`, `--param=...`, `--allow-file-access`, etc.).
  - Setting `SXML_BE_SXML=1` in the environment (`SXML_BE_SXML=1 ./app ...`)
    forwards `argv` straight to the embedded `sxml` CLI — mirroring Bun's
    `BUN_BE_BUN=1` escape hatch.

```sh
# 1. Portable shebang executable (~hundreds of bytes–KB, needs `sxml` on PATH)
sxml bundle --name=orders --base-uri=urn:orders/ --entrypoint=main.xq --exi \
  --executable --entry=main.xq=src/main.xq --entry=fmt.xsl=src/fmt.xsl -o orders.fast
./orders.fast invoice.xml

# 2. Minimal VM-only native binary (zero runtime deps, unused optional features stripped)
sxml bundle --name=orders --base-uri=urn:orders/ --entrypoint=main.xq --exi \
  --uncompressed --format=exe --entry=main.xq=src/main.xq --entry=fmt.xsl=src/fmt.xsl -o orders
./orders invoice.xml

# 3. Full embedded-SXML native binary (app + full SXML compilers + SXML_BE_SXML=1 CLI)
sxml bundle --name=orders --base-uri=urn:orders/ --entrypoint=main.xq --exi \
  --format=exe --embed-sxml --entry=main.xq=src/main.xq --entry=fmt.xsl=src/fmt.xsl -o orders-full
./orders-full invoice.xml
SXML_BE_SXML=1 ./orders-full xpath '20 + 22'
```

### Host shim & bindings (`bindings/host/`, JS/WASM, Swift, Kotlin)

- Stateless `Sxml.inspectBundle(bytes)` -> `BundleInfo`
- `Bundle` handle (`Sxml.openBundle(bytes)` / `processor.openBundle(bytes)`)
  with `info`, `entries`, `read(uri)`, `loadExpression(uri)`, `loadQuery(uri)`,
  `loadStylesheet(uri)`, `loadSchematron(uri)`, and `processor.mount(bundle)`
  (or `new Processor({ bundle })`).

## Sequenced implementation tasks

1. **Task 1 (this document):** Record the architecture, stream pipeline,
   manifest schema, and task sequence in `docs/BUNDLES.md`.
2. **Task 2 — Incremental DEFLATE + RFC 1952 gzip:**
   Add `sxml_inflater` / `sxml_inflate_reader` (`src/inflate.c`),
   `sxml_deflater` / `sxml_deflate_writer` (`src/deflate.c`), and
   `sxml_gzip_reader` / `sxml_gzip_writer` / `sxml_auto_gzip_reader` + shared
   incremental `sxml_crc32_update` (`src/gzip.c`, `src/gzip_internal.h`).
   Verify against all `tests/deflate/` vectors at 1-byte, 7-byte, and block
   chunk sizes plus gzip round-trip and corruption tests.
3. **Task 3 — Streaming `ustar` tar + runtime resolver fast paths + `sxml_bundle` C API:**
   Add `src/tar.c` / `src/tar_internal.h`, teach `fn:transform` (`SXMLC\0`) and
   `fn:doc` (`$EXI`) to load precompiled payloads from resolvers, implement
   `include/sxml/bundle.h` and `src/bundle.c` (manifest parser/writer,
   fail-fast `inspect`, filtered streaming `open`, `sxml_bundle_write`, and
   `sxml_bundle_make_resolver`), and add `tests/bundle_test.c`.
4. **Task 4 — CLI (`sxml bundle`, `sxml run`) + host shim & bindings:**
   Add `sxml bundle` (compile + pack `.fast` / C, `inspect`) and
   `sxml run`, then expose `Bundle` across `bindings/host/` (`api.xml`),
   JavaScript/WASM, Swift, and Kotlin with end-to-end tests.

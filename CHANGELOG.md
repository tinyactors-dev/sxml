# Changelog

All notable changes to sxml. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions
follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html). Before
1.0.0, a minor version may change or remove a declaration, and a
decision record (`docs/DECISIONS.md`) always says so. The steps for a
release are in `docs/RELEASE.md`.

## [0.7.1] - 2026-12-11

sxml 0.7.1 makes embedding sxml in C, Swift, and Kotlin drop-in simple through
GitHub Releases with no CMake required, and adds Swift and Kotlin guides and
API references to `sxml.tinyactors.dev`.

### Added

- **Drop-in C amalgamation and prebuilt C library archives**:
  - Umbrella public header `include/sxml.h` covering the complete C17 API.
  - `sxml-amalgamation-0.7.1.tar.gz` (`sxml.h` + `sxml.c`, SQLite-style) for
    one-command `cc -std=c17 -O2 main.c sxml.c -lm`.
  - Platform archives `sxml-lib-0.7.1-<target>.tar.gz`/`.zip` for Linux,
    macOS, and Windows (`x86_64` and `aarch64`) shipping both merged static
    (`libsxml.a`) and symbol-isolated shared (`libsxml.so` / `libsxml.dylib` /
    `libsxml.dll`) libraries.
- **Kotlin GitHub Release packages**:
  - Self-loading JVM JAR (`sxml-0.7.1-jvm.jar`) bundling native JNI libraries
    for Linux, macOS, and Windows (`x86_64` and `aarch64`) plus the UCA
    collation table, extracted and loaded automatically with no
    `-Djava.library.path`.
  - Android library (`sxml-0.7.1.aar`) with 16 KB-aligned native libraries for
    `arm64-v8a`, `armeabi-v7a`, `x86_64`, and `x86`.
- **Swift GitHub Release packages**:
  - Apple package (`sxml-swift-0.7.1-apple.zip`) and standalone
    `CSxmlHost-0.7.1.xcframework.zip` covering macOS (`arm64` + `x86_64`),
    iOS (`arm64`), and iOS Simulator (`arm64` + `x86_64`).
  - Linux host archives (`sxml-swift-0.7.1-x86_64-linux.tar.gz`,
    `sxml-swift-0.7.1-aarch64-linux.tar.gz`) with merged `libsxml_host.a` and
    a relocatable `sxml_host.pc` for zero-CMake SwiftPM builds.
- **Website documentation and API references**:
  - Rewrote `/guide/c` around the two-file amalgamation and prebuilt static and
    shared library archives with automatic version expansion from `version.h`.
  - Added `/guide/swift`, `/guide/kotlin`, `/reference/swift/`, and
    `/reference/kotlin/`, and added **Swift API** and **Kotlin API** to the
    `/reference/` sidebar.

## [0.7.0] - 2026-12-11

sxml 0.7.0 adds portable linear register bytecode (`.sxmlc`) across XPath 4.0,
XQuery 4.0, XSLT 4.0, and ISO Schematron, a streaming disassembler (text, JSON,
and XML), and multi-language `.fast` application bundles with convention-based
packaging, transparent POSIX shebang execution, standalone native binary
compilation (VM-only and `--embed-sxml`), and one-call bundle execution across
C, JavaScript/WASM, Swift, and Kotlin. `SXML_API_VERSION` is now 0.7.0.

### Added

- **Portable precompiled bytecode (`.sxmlc`, `include/sxml/program.h`)**:
  linear register bytecode compiler, verifier, VM, and format-2 binary container
  for XPath 4.0, XQuery 4.0, XSLT 4.0, and ISO Schematron (`*_save` / `*_load`
  and `sxml_program_image_inspect`), eliminating source reparsing and lowering
  at runtime.
- **Bytecode inspection and streaming disassembler**: read-only `sxml_program_view`
  getters and streaming `sxml_program_disassemble` emitting human-readable text,
  JSON, or XML across C, CLI (`sxml compile --disassemble`), and the JavaScript,
  Swift, and Kotlin bindings.
- **Multi-language `.fast` application bundles (`include/sxml/bundle.h`)**:
  streaming incremental DEFLATE/RFC 1952 gzip and POSIX `ustar` archive reader
  and writer with `fast.xml` (`urn:sxml:fast:1`, `fast://`) manifest first for
  fail-fast streaming inspection, selective entry loading, zero-copy uncompressed
  views, and `sxml_bundle_resolver` mounting with runtime fast paths for
  precompiled `.sxmlc` stylesheets (`fn:transform`) and `$EXI` XML documents
  (`fn:doc`).
- **CLI `sxml compile`, `sxml bundle`, and `sxml run`**:
  - `sxml compile` precompiles programs to `.sxmlc` or C byte arrays and
    disassembles compiled images.
  - `sxml bundle [SOURCE]` packages a directory (reading `fast.xml` if present
    or auto-discovering files and deriving `fast://NAME/` and entrypoint
    `main.*` / `index.*` / lone program), a `fast.xml` manifest, a single source
    file, or explicit `--entry=URI=FILE` flags, with `sxml bundle inspect`.
  - `sxml run` executes a bundle's entrypoint (or `--entry=URI`) with `--param`,
    and passing a `.fast` file directly to `sxml` dispatches implicitly to `run`.
- **Executable `.fast` bundles**:
  - `--executable` prepends `#!/usr/bin/env sxml` and marks `.fast` files
    executable (`0755`); every C and binding reader transparently skips a leading
    shebang line.
  - `--format=c-app` and `--format=exe` generate and compile standalone native
    executables in default VM-only mode (stripping unused optional features at
    link time) or `--embed-sxml` mode (embedding the full SXML engine, compilers,
    and a `SXML_BE_SXML=1` CLI escape hatch), backed by the staged `sxml_sdk`
    target.
- **Host ABI & language bindings (`bindings/host/api.xml`, JS/WASM, Swift, Kotlin)**:
  exposed program save/load/inspect/disassemble, bundle inspect/open/mount/write,
  and one-call `Processor.runBundle` across JavaScript, Swift, and Kotlin.
- **User-facing documentation**: added the `/guide/bundles` website guide,
  `program` and `bundle` C API reference modules, glossary entries, refreshed
  CLI help snapshots (`compile`, `bundle`, `run`), CLI README sections, and
  binding README recipes.

### Changed

- **XSLT runtime decoupling**: lowered all XSLT templates, functions, global
  variables, whitespace-stripping rules, and parameter-document serialization
  parameters into a single IR unit at compile time so loaded `.sxmlc`
  stylesheets require no runtime AST.
- **Optional-feature link isolation**: split `sxml_all_optional_features()` into
  its own translation unit (`src/optional_feature_all.c`) so VM-only native
  executables omit unreferenced optional features (CLDR, EXI, source-code,
  full-text, XSLT) at link time.

### Fixed

- Eliminated per-unit bytecode table over-allocation in the register bytecode
  compiler.

## [0.6.0] - 2026-12-10

sxml 0.6.0 adds the `graph:*` graph analysis module, the `lex:*` compiled
multi-mode DFA lexer module, string-scanning optimizations, spec-driven
host bindings, and Kotlin/Swift feature parity. `SXML_API_VERSION` is now
0.6.0.

The XP40 suite passed 32,805 of 32,841 cases run (99.9%), including 39
cases counted as passes with a different error code. All 198 cases in the
XPath torture slice passed.

### Added

- **Graph analysis (`graph:*`, `urn:sxml:graph`)**: optional feature
  (`sxml_feature_graph`) providing directed graph algorithms over XDM maps
  and arrays: strongly connected components (`graph:scc`), topological sort
  (`graph:topological-sort`), reachability and paths (`graph:reachable`,
  `graph:shortest-path`), dominators and dominance frontiers
  (`graph:dominators`, `graph:dominance-frontiers`, `graph:dominates`),
  breadth-first/depth-first traversals, and worklist fixpoint iteration
  (`graph:fixpoint`).
- **Compiled multi-mode DFA lexer (`lex:*`, `urn:sxml:lex`)**: optional
  feature (`sxml_feature_lex`) compiling rule tables into single-pass DFAs
  with push/pop mode stacks (`lex:compile`, `lex:tokenize`, `lex:scan`,
  `lex:next`).
- **String-scanning and regex performance**: zero-copy XDM string slices,
  UTF-8 byte-offset checkpoints for O(1) indexed character access,
  `memchr`-accelerated substring search, and first-byte alternation
  dispatch in the regex engine.
- **Spec-driven host ABI (`bindings/host/api.xml`)**: XSD 1.1 schema,
  XQuery linter, Clang-backed `c-api/1` header verifier (`host_api_check`),
  and generated enums, constants, and wasm32 struct layouts for
  JavaScript, Kotlin, and Swift.
- **Kotlin and Swift binding parity**: added `SourceLocationPolicy`,
  `stepLimit`, EXI 1.0 encoding/decoding, ISO Schematron compilation and
  validation, and shared `bindings/host/api.json` conformance scenario
  tests in both Kotlin and Swift, plus pinned local Java, Kotlin, and Swift
  toolchains in `mise.toml`.
- **Website documentation**: generated function reference pages for
  `graph:*` and `lex:*`, a Concepts & Host API guide generated from
  `bindings/host/api.xml` with handle ownership diagram and struct tables,
  and on-site source viewers for `sxml_host.h` and `api.xml`.

### Fixed

- Fixed 32-bit WebAssembly `size_t` codepoint count sizing for string
  slices and lexer offsets.
- Bound optional feature namespace prefixes consistently across host
  bindings and forwarded `source_location_policy` in Swift's
  `Processor.init`.

## [0.5.1] - 2026-12-09

The XP40 suite passed 32,805 of 32,841 cases run (99.9%), including 39
cases counted as passes with a different error code. All 198 cases in the
XPath torture slice passed.

### Fixed

- Editing an XML document with an updating `sxml xquery` command now keeps the
  CDATA boundaries in surviving text, including adjacent and empty sections.
  XPath still sees the same text nodes. `fn:put` with default serialization
  parameters also preserves the sections in its XML output.
- `sxml xquery --preserve-cdata` preserves CDATA for copy-modify and other
  non-updating XML results. `sxml serialize --preserve-cdata` also supports
  reading and writing a document with its CDATA sections intact.

## [0.5.0] - 2026-12-03

sxml 0.5.0 adds host-controlled streaming and snapshot storage for C
embedders. `SXML_API_VERSION` is now 0.5.0.

The application-owned OSM projection matched SQLite on all measured
lookups and joins. On Luxembourg, the native runner's join took
28 ms after store eviction, compared with 240 ms for SQLite. See the
[workload, results, and reproduction steps](https://github.com/tinyactors-dev/sxml/blob/v0.5.0/tests/bench/instructions/osm/storage/README.md#fixed-width-projection-from-a-fresh-process).

The refreshed XP40 suite passed 32,805 of 32,841 cases run (99.9%),
including 39 cases counted as passes with a different error code. The
XPath torture slice passed all 198 cases.

### Added

- The experimental `--direct-xml` reader is available for CLI
  streaming transforms and XML checks.
- The public C storage API supports bounded range reads from immutable
  snapshots and staged publication through host callbacks. The processor
  can use a separate allocator for its document arena.
- An indexed-pages example builds application-owned XML or EXI pages
  with XSLT, then uses XQuery to open the pages needed for a lookup or
  join. The example is included in release archives.
- The public XML parser can deliver builder events directly from a
  host byte reader. The indexed-pages example uses it to build a
  fixed-width OSM projection that can be queried through XQuery or a
  native runner using SXML's snapshot reader and XPath.
- The [C embedder guide](docs/STORAGE_INTERFACE.md) documents how to
  connect host I/O, manage snapshot and XDM lifetimes, and publish
  prepared data.

### Fixed

- The CLI closes each completed XSLT secondary result stream while its
  output remains staged. Large transforms can write more result documents
  than the host allows open files.
- Small constructed XML trees allocate additional node-segment pointers
  only as they grow. This keeps transformations that retain many small
  trees within their existing memory budgets.

### Changed

- XPath, XQuery, and XSLT use additional register execution paths for
  XML traversal and query-time joins, with resumable producers and
  index selection for supported query shapes.
- The website's XML-authored book builds a workbook compiler with sxml.
  Its generated app, workbook, and local MCP tool share one calculation.

## [0.4.0] - 2026-11-30

The function reference covers all 305 functions in the pinned F&O 4.0
catalog. Across its four catalogs and sxml extensions, the reference
records 408 complete functions. It preserves test failures and explains
audited fixture discrepancies case by case.

In the recorded XP40 run, 32,805 of 32,841 run cases passed under the
suite's counting convention, including 39 unexpected error codes. The
remaining 36 failed. See [Conformance](docs/CONFORMANCE.md) for the raw
counts and [the function reference](https://sxml.tinyactors.dev/reference/)
for the function-level audit.

### Added

- `fn:generate` produces finite sequences or bounded prefixes of unbounded
  sequences. `fn:update` edits copies of XML trees, JNodes, maps and arrays.
- `fn:collection` and `fn:uri-collection` accept the F&O 4.0 options map,
  including member selection, content type, validation, and error handling.

### Changed

- Single-consumer cursors let `fn:generate` skip items during positional reads
  and stop at the first prefix mismatch. `fn:scan` yields accumulators as
  `fn:take-while` requests them.
- The collection resolver interface (D336) can enumerate ordered URI and
  media-type pairs. Rebuild C clients against the updated
  `sxml_resource_request` and `sxml_resource` layouts. Prepared sequence
  responses remain available for lookups that do not require member URIs.
  `SXML_API_VERSION` is now 0.4.0.

- **Clang is the compiler sxml is checked with** (D334): the `debug-gcc`
  preset is removed and the `release` preset builds with Clang.

### Fixed

- `fn:generate` can stop at a bound computed at runtime by a positional
  predicate, `subsequence`, `slice`, `items-at`, or `starts-with-subsequence`.

- Every byte of an XPath AST node is defined, so two ASTs of one
  expression are equal in optimized builds too (`xslt_value_template`
  failed in release).

- Schema validation preserves the source locations on the input tree.
  Dynamic XSLT errors use stable source names and report the relevant
  expression or instruction.
- XPath and XQuery functions handle two-argument `replace`, pre-epoch
  timestamps, ordinary items passed to `jvalue`, the `but with` operator,
  out-of-range partial-application positions, named record types, and
  declared collation option types.
- XSLT selects visible modes, recognizes both `apply-templates` arities,
  passes non-streamed grouping context into called templates, clears the
  output URI in dynamic function calls, keys named regex groups by name
  in XSLT 4.0, and requires `xsl:version` on simplified literal result
  stylesheets. System properties include the XSLT namespace and capability flags.
- EXPath File uses the `dir` keyword for directory listing, creates missing
  parent directories on move, preserves explicit trailing separators, and
  suppresses byte order marks when appending to non-empty files.
- Scientific `fn:format-number` scales subnormal floats and doubles before
  rounding and keeps mantissas normalized at powers of ten.

## [0.3.0] - 2026-11-27

EXI 1.0 and Canonical EXI (Phase 8, D333): every alignment, compression
with sxml's own DEFLATE, schema-informed grammars, the options in the
header and self-contained elements, through the C API, the processor
(`exi:serialize`, `exi:parse`, the output method `exi:exi`), the `sxml`
command and the JavaScript package. `SXML_API_VERSION` is 0.3.0.

### Added

- **EXI 1.0** (D333): the Efficient XML Interchange format of the W3C,
  read and written by sxml's own codec, with its own DEFLATE for the
  compression alignment. `include/sxml/exi.h` declares the encoder over
  trees, the decoder of tree builder events and the reader of the EXI
  options document; every alignment (bit-packed, byte-alignment,
  pre-compression, compression), every fidelity option, fragments,
  blocks and the string table limits. The streams sxml writes are byte
  for byte those of EXIficient 1.0.4, the reference implementation
  (DEFLATE output aside, which EXIficient decodes to the same
  documents); `tests/exi` holds the golden streams. Schema-informed
  grammars come from a compiled XSD (`sxml_schema`): typed values,
  `xsi:type` and `xsi:nil`, strict and non-strict grammars, and the
  built-in XSD types alone (an empty schemaId, EXI 1.0, 5.4).
  The header carries the cookie and the options document when asked
  (`sxml_exi_header_options`), and a decoder reads a stream's own
  options from it. **Canonical EXI** (W3C Recommendation 2018):
  `sxml_exi_canonicalization`, with `omitOptionsDocument` and `utcTime`.
  **Self-contained elements**: `self_contained_elements` of the encode
  request. Of the 5,589 golden checks, the six sxml fails are cases
  where EXIficient is wrong (`tests/exi/oracle-deviations.txt`).
- **EXI through the processor** (D333): the optional feature `exi`, in
  every build (D272); the functions `exi:serialize` and `exi:parse` in
  the namespace `urn:sxml:exi`, bound to the prefix `exi` in the `sxml`
  command and the JavaScript package, with the stream's options written
  as the EXI options document (`header` in
  `http://www.w3.org/2009/exi`); the output method `exi:exi`, from an
  XQuery output declaration, `xsl:output` and `xsl:result-document`;
  `sxml_processor_parse_exi_document`; and `schemaId` through the
  resource resolver (`SXML_RESOURCE_KIND_EXI_SCHEMA`). `name.h` gains
  `SXML_NAMESPACE_EXI` and `SXML_NAMESPACE_EXI_FORMAT`, `serialize.h`
  `SXML_SERIALIZATION_METHOD_EXI` and the parameters' `exi_parameters`.
- **`sxml encode` and `sxml decode`** (D333), and `--input-format=exi`
  on `sxml xpath`, `sxml xquery` and `sxml transform`, each with the EXI
  options as flags (`--alignment`, `--preserve`, `--fragment`,
  `--strict`, `--block-size`, `--value-max-length`,
  `--value-partition-capacity`, `--self-contained`, `--schema`); `sxml
  encode` also takes `--include-cookie`, `--include-options`,
  `--include-schema-id`, `--canonical`, `--omit-options-document`,
  `--utc-time` and `--self-contained-element=NAME`. The book has a chapter,
  "Compact XML with EXI".
- **`Processor.encodeExi` and `Processor.parseExi`** in the JavaScript
  package (D333), with the stream's options as an `ExiOptions` object,
  and their calls in the host shim.

### Changed

- **The tree-sitter functions are `tree-sitter:parse` and
  `tree-sitter:languages`** (D307), in the namespace
  `urn:sxml:tree-sitter`, which the `sxml` command and the JavaScript
  package bind to the prefix `tree-sitter`. They replace
  `sxml:parse-code` and `sxml:code-languages`, which are removed; the
  signatures, options and documents are the same. The errors are
  `tree-sitter:unknown-language` and `tree-sitter:invalid-query`. A
  stylesheet declares `xmlns:tree-sitter="urn:sxml:tree-sitter"`.
  `name.h` gains `SXML_NAMESPACE_TREE_SITTER`.

## [0.2.0] - 2026-10-22

The first public release (D47, D104, D138): XML and HTML parsing,
XPath 4.0, XQuery 4.0 (Phase 3, D161), XSLT 4.0 (Phase 4, D169), XSD 1.1
with schema awareness (Phase 5, D182) and the deferred features of
Phase 7 (D183, D237). The public headers in `include/sxml/` are stable,
and `SXML_API_VERSION` is 0.2.0. The `sxml` command comes as an archive
for Linux, macOS and Windows on x86_64 and AArch64 and for WASI, and
installs with mise (`mise use -g github:tinyactors-dev/sxml`).

### Added (Phase 7)

- **Streamed html and xhtml output** (D297): a streamed transformation
  with `method="html"` or `method="xhtml"` and `indent="no"` is written
  as it is made, in bounded memory, byte for byte as before; with
  indentation (the default for these methods in XSLT) the result tree
  is still built, since indentation looks at all of an element's
  children.

- **Collections in the `sxml` command** (D298): `fn:collection("dir")`
  gives the XML documents of a directory, sorted by name, and
  `fn:uri-collection` their URIs; `?select=`, `recurse=yes` and
  `on-error=ignore` choose the files, and `--collection=DIR` on `xpath`,
  `xquery` and `transform` names the default collection.

- **Long streams** (D295): a streamed transformation with
  `method="text"` is written as it is made, in bounded memory, like the
  xml method (it used memory growing with the square of the output); a
  long text node of any tree is built in linear time and memory; each
  element a streamed document reads grants 500 evaluation steps, so
  long streams run within the default step limit; and the JavaScript
  package's `createProcessor({ maximumEvaluationStepCount })` sets the
  limit.

- **Streaming in the JavaScript package** (D294): `serializeTo`,
  `XQuery.runTo` and `transform({ output, resultDocumentOutput })` write
  serialized output to a sink a chunk at a time instead of returning a
  string, with adapters for text (UTF-8 across chunk borders), WHATWG
  and Node.js streams; a resolver may answer an XML document with an
  iterable of chunks, and `transform({ streamedSource })` streams the
  principal source, so a large transformation runs in about 11 MB of
  module memory.

- **Invisible XML for large inputs** (D290): regular rules whose XML is
  their text are compiled with the grammar into automata and read in
  one step, item sets are made only where items are, the input is read
  as UTF-8 in place, and the parse tree keeps only what the XML shows:
  a 100 MB log parses in about 6 s and 1.2 GB (the log needs about
  10 MB of memory for each MB, most of it the XML tree), within the
  default step limit.

- **Fast Invisible XML** (D283): the Earley parser of `fn:invisible-xml`
  uses one character of lookahead, Leo items for right recursion and
  compiled codepoint classes, and simplifies grammars when compiling, so
  unambiguous grammars parse in linear time (1 MB in under 0.6 s);
  grammar errors give line and column or name the rule; failure
  documents list expected sets once, sorted. The book has a part on
  Invisible XML.
- **Source code as XML** (D285): `sxml:parse-code` (namespace
  `urn:sxml`, optional feature `sxml_source_code_feature()`) parses JSON,
  JavaScript (with JSX), Python, C, CSS, HTML and Go with vendored
  tree-sitter grammars into documents whose elements are the named
  nodes of the syntax tree, with `field` and `highlight` attributes from
  each grammar's highlights query, and `sxml:code-languages()`. The
  `sxml` command binds the prefix `sxml`. `name.h` gains
  `SXML_NAMESPACE_SXML`.
- **More source code languages** (D288): TypeScript, TSX, Markdown and
  its inline grammar; the locals query (references take their
  definition's highlight) and the injections query (code inside code is
  parsed with its own language, option `injections`). Hosts register
  their own tree-sitter languages (`sxml_source_code_language`,
  `sxml_processor_configuration.source_code_languages`,
  `sxml_source_code_check_language`; tree-sitter language ABI 13 to 15),
  and `sxml xpath`, `xquery` and `transform` load one from a shared
  library with `--code-language=LIBRARY`.
- **tree-sitter WebAssembly languages in JavaScript** (D293):
  `Sxml.loadCodeLanguage({ wasm, name, highlights, locals, injections,
  injectionRegex })` loads a grammar's `tree-sitter-NAME.wasm`, as
  `tree-sitter build --wasm` writes it, into the package's `sxml.wasm`,
  and `createProcessor({ codeLanguages })` gives it to processors.
  `sxml.wasm` exports its function table, stack pointer and the C
  functions tree-sitter allows external scanners. The package binds the
  prefix `sxml`.
- **Optional features** (`processor.h`, D189): a processor names the
  features it uses (`sxml_optional_feature`), so a program links only
  those; without one, the feature's single rejection place gives the
  specification's error (D162). `sxml_all_optional_features()` names
  them all. Large data comes from the host through the resolver (D184):
  the DUCET and CLDR files, TZif zones, Full Text stop words and
  thesauri.
- **Streaming XSLT** (D212, D219, D223, D228, D231, D233, D236):
  streamability analysis with XTSE3430, streamed xsl:source-document,
  streamable modes and template rules, accumulators, xsl:iterate,
  xsl:fork, xsl:merge over streamed inputs, capture="yes", a streamed
  principal source and result (`xslt.h`), and a byte reader resource
  form (`processor.h`): `sxml transform` sums 1,000,000 orders in
  11 MB. supports-streaming is true.
- **The XQuery Update Facility 3.0** and the 4.0 draft's additions
  (D187, D205): every updating expression, copy-modify, fn:put and
  revalidation, through an update sink (`xquery.h`); `sxml xquery
  --allow-put`.
- **XQuery and XPath Full Text 3.0** (D214, D235): every selection,
  match option and positional filter, Snowball stemmers for en, de, fr,
  it, es and nl, stop words, thesauri and scores.
- **fn:parse-html and fn:html-doc** (D201, D218): the WHATWG tokenizer
  and tree construction, encoding sniffing and every legacy decoder.
- **fn:invisible-xml** (D215) over an Earley parser.
- **fn:transform** (D203) and **xsl:evaluate** (D196).
- **EXPath Binary** (D198) and **EXPath File** (D200, a file system in
  `processor.h`; `sxml xpath` and `sxml xquery --allow-file-access`).
- **UCA collations** with CLDR tailorings (D213, D220); **IANA time
  zones** for fn:civil-timezone and the formatting functions' places
  (D209); **languages and calendars** in the formatting functions:
  names, ordinals and spell-out for en, de, fr, it, es, nl; the BE, JE,
  OS and AH calendars (D221).
- **XML 1.1 input** (D195) and **DTD processing** (D199, D210, D211): the
  external subset, external entities, attribute defaults and DTD
  validation (an optional feature).
- **XSLT 1.0 behaviour** and XPath 1.0 compatibility mode (`xpath.h`,
  D197, D206), EXSLT common; **disable-output-escaping** (D188).
- **The JavaScript package** compiles XQuery, XSLT and schemas (D216).
  It is one module, `sxml.wasm`, with every language and every optional
  feature but EXPath File (D272); `sxml-full.wasm` is no longer built,
  and the package's `./sxml-full.wasm` export names `sxml.wasm`.
- **fn:load-xquery-module** in XPath and XSLT too (F&O 4.0, 18.2; D272).
- **The sxml command** writes files: `--output`, `--force`,
  `--result-directory`, `--method=csv` (D217).
- Performance (D222, D224, D229, D232): XML parsing in bounded segments
  (100 MB in 98 MB), filter indexes for joins, 25 MB/s parsing.
- Conformance at 9c5b1ba (`docs/CONFORMANCE.md`): XP40 99.5 %, XQ40
  99.5 %, XT40 94.8 % of the in-scope cases; XSD 99.9 %; the iXML suite
  886 of 907, html5lib tree construction 1,749 of 1,753, xmlconf
  2,237 of 2,237.

### Added (Phases 3 to 5)

- **XSD 1.1 validation** (`schema.h`, D165): schemas compiled once from
  schema documents given as text, as parsed nodes or through the
  resolver, with every document they include, import, redefine or
  override; every XSD 1.0 structure and the XSD 1.1 additions (open
  content, conditional inclusion, assertions, type alternatives,
  override, inheritable attributes), identity constraints, all built-in
  datatypes and facets. The validator is a tree builder filter: the
  parser feeds it while parsing, or `sxml_schema_validate_node`
  validates an existing node into a typed copy. Errors carry the XSD
  constraint name and a description of what failed; a report sink gets
  all of them (D170 to D178).
- **Schema awareness** (D174, D179): in-scope schemas for XPath through
  the static context; XQuery's `import schema` and `validate`; XSLT's
  `xsl:import-schema`, validation and type attributes,
  default-validation, input-type-annotations and typed modes;
  schema-element() and schema-attribute() tests, casts and constructor
  functions for schema types, fn:xsd-validator, and the xsd-validation
  option of fn:parse-xml and fn:document.
- **`sxml validate`** checks documents against a schema, with
  `--mode=lax` and `--format=json` (`docs/CLI.md`, D176).
- **Schema location hints** (D278): `sxml_schema_configuration` gains
  `schema_location_hint_node` (additive; the zero item follows none), so
  the xsi:schemaLocation and xsi:noNamespaceSchemaLocation hints of an
  instance join the assembly through the resolver, for namespaces the
  schema does not have yet. fn:xsd-validator, fn:doc, fn:doc-available,
  fn:parse-xml and XSLT's fn:document honour use-xsi-schema-location
  (it raised FODC0009 before), and `sxml validate --use-schema-location`
  follows each FILE's hints; `--schema` is then optional.
- **XInclude** (D286): the xinclude option of fn:doc, fn:doc-available,
  fn:parse-xml and XSLT's fn:document processes xi:include elements
  (documents, text, fallbacks; with trust-external; xpointer is not
  supported); it raised FODC0013 before. fn:format-integer and
  xsl:number number with the Japanese ideographic numerals (U+4E00).
- XSD conformance (`docs/CONFORMANCE.md`): the W3C XSD test suite in
  scope 99.9 %; schema-aware XQ40 81.5 %, schema-aware XT40 64.6 %.

- **XSLT 4.0** (`xslt.h`): stylesheets compiled once from text or
  through the resolver, with their included and imported modules, used
  packages (xsl:use-package, xsl:override, visibility) and static
  parameters, and run many times on the shared IR and evaluator (D112,
  D157). Template rules, modes and patterns; sequence constructors,
  literal result elements and the node instructions; xsl:choose,
  xsl:iterate, xsl:try, xsl:fork; sorting and grouping
  (xsl:for-each-group, xsl:merge); keys, xsl:number, xsl:analyze-string;
  stylesheet functions with caching; accumulators; whitespace stripping;
  xsl:message and xsl:assert; output definitions, character maps and
  result documents, delivered raw, as trees or serialized to a result
  document handler (a collector is built in). The invocation kinds are
  apply-templates, call-template and call-function. Content streams into
  the constructor it builds (D166). Schema awareness, streaming and
  backwards-compatible behaviour are not supported yet (D162: Phase 5 and
  Phase 7), each refused in one place with the error XSLT 4.0 gives;
  xsl:evaluate raises XTDE3175 (dynamic evaluation is optional).
- **`sxml transform`** applies a stylesheet to a document, or calls an
  initial template, with `--initial-mode`, `--initial-template`,
  `--param` and `--method`; modules and documents are read from local
  files relative to the stylesheet (`docs/CLI.md`).
- XSLT conformance (`docs/CONFORMANCE.md`): XT40 in scope 91.5 %, every
  core test set 88 % or more.

- **XQuery 4.0** (`xquery.h`): main and library modules with their
  prologs (namespaces, defaults, variables, functions, options, decimal
  formats, context value declarations), module import through the
  processor's resolver, cyclic imports, fn:load-xquery-module, FLWOR with
  group by, order by and window clauses, direct and computed node
  constructors, try/catch, switch and typeswitch, output declarations and
  output:parameter-document. Queries compile once and evaluate many
  times on the shared IR and evaluator, as XPath does (D106, D146).
- **Serialization 4.0** for queries: `sxml_xquery_query_get_serialization_parameters`
  gives the parameters the prolog declares.
- **`sxml xquery`** runs a query file or `--expression` with
  `--context-item`, `--param` and `--method`; library modules are read
  from local files (`docs/CLI.md`).
- Conformance (`docs/CONFORMANCE.md`): XQ40 in scope 97.2 %, XQ-only
  98.8 %, serialization methods 433 of 508; XP40 in scope 97.1 %.

### Changed

- The examples in the help of the `sxml` command name the Latch draft
  of the book (`draft.xml`, `draft.xsd`, `outline.xsl`,
  `requirements.xq`) instead of `books.xml`.
- `xquery.h` is no longer provisional (D161): it changes only as the
  other public headers do. XQuery's default for omit-xml-declaration is
  still the owner's choice (D146) and may change with a record.
- `xslt.h` is no longer provisional (D169): it changes only as the other
  public headers do.
- `schema.h` is no longer provisional (D182): it changes only as the
  other public headers do.
- XSLT's xsl:import-schema and validation attributes are supported now
  (they raised XTSE1650 and XTSE1660, D162), and fn:system-properties
  says schema-aware.
- **XSLT stylesheets no longer see XPath's predeclared prefixes** (D261):
  as XSLT 4.0 (5.3.1) says, a stylesheet knows the namespaces it declares
  (natively or with fixed-namespaces) and xml, nothing else. A stylesheet
  that writes `xs:integer`, `map:get` or `math:pi()` without declaring
  the prefix now fails with XPST0081 (in an expression or an `as` type)
  or XTSE0280 (in a name attribute such as `mode`); declare it
  (`xmlns:xs="http://www.w3.org/2001/XMLSchema"`) or write
  `fixed-namespaces="#standard"`. XPath and XQuery keep theirs. Casts of
  strings to xs:QName at run time follow the same rule (D262):
  `xs:QName($name)` with `$name` = `'fn:x'` raises FONS0004 unless the
  stylesheet declares fn.
- **QNames in instances resolve with the instance's namespaces only**
  (D271): `xsi:type="xs:string"`, or a value of type xs:QName, in an
  element that does not declare the prefix `xs` is invalid
  (cvc-elt.4.1, cvc-datatype-valid), where XPath's predeclared prefixes
  used to fill in; a defaulted attribute or element value is read with
  the namespaces of the schema document that gives the default.
- `sxml xquery` and `sxml xpath`: `fn:collection` and
  `fn:uri-collection` raise FODC0002 for a relative URI too (it ended
  with exit 4 and `SXML_STATUS_INVALID_ARGUMENT`; D271).
- `sxml xquery`: a dynamic error raised in a library module names the
  module's file, as a static error does (D271).
- `sxml xpath`, `sxml xquery` and `sxml transform` write fn:trace and
  fn:message output to standard error (D271); it was dropped.
- The document of `--context-item` (and the input of `sxml transform`
  and `sxml serialize`) has its file URI as document URI and base URI
  (D271).

### Fixed

- `sxml:parse-code` compiles each language's queries once per call
  (D306). It compiled the injected language's queries again for every
  injection, so Markdown, whose inline grammar is injected into every
  paragraph, took some 30 s for each MB; it takes about 1 s now.

- `sxml validate` and the validator: an identity-constraint field whose
  value is not valid for its type is reported as invalid (and, for a
  key, as a key field without a value) instead of ending validation
  with `SXML_STATUS_DYNAMIC_ERROR` (exit 4).
- XSLT: a stylesheet parameter's supplied value (`sxml transform
  --param`, or an xs:untypedAtomic binding through the API) is converted
  to the parameter's `as` type, a built-in or a schema type, with
  XTTE0590 when it cannot be (XSLT 4.0, 9.5); it stayed
  xs:untypedAtomic.
- XSLT streaming (D302): a text value template in `xsl:text` read a
  streamed node's content as empty (`{count(trace)}` gave 0); it is now
  assessed as XSLT Streaming 4.0 says and streams. `xsl:iterate` and
  `xsl:for-each-group` (group-adjacent, group-starting-with,
  group-ending-with, without `xsl:sort`) over a streamed path run in
  bounded memory instead of building the selected nodes first, and
  `xsl:break` ends the iteration's reading of nodes. `//x` in a template
  whose focus is not the document node is XTSE3430, as the draft says,
  instead of building the document.
- XPath and XQuery: a filter in a child path from several origins, as
  in `/spans/span[@parent = $span/@id]` inside a loop, is indexed like
  `//span[...]` (D302): 21.9 s to 0.3 s over 16,000 spans.

### Added (Phases 0 to 2)

- **XDM 4.0 value model**: items, sequences, nodes, maps, arrays,
  function items and JNodes. They come from a reference-counted item heap,
  and a name pool and a type registry go with it. The memory comes from
  caller-supplied allocators, and no part of sxml recurses in C (D71).
- **XML 1.0 parser**, built on tree-sitter. It parses into any tree
  builder, with namespaces, DTD entities, encodings and bounded entity
  expansion.
- **XPath 4.0**: the full syntax, compiled to a shared intermediate
  representation and run on an evaluator with explicit stacks. Static
  contexts can have namespaces, external variables, decimal formats and
  collations. Dynamic contexts can have a context value, variables,
  available documents, a resource resolver, a clock, a trace sink and
  environment variables.
- **The F&O 4.0 function library**: strings and regular expressions,
  numerics with arbitrary-precision decimals (libmpdec), dates and times
  with formatting, URIs, QNames, hashes, maps, arrays, higher-order
  functions, JSON, CSV, element maps, collations, resources, fn:trace
  and fn:message. Functions D97 lists as non-goals are left out.
- **Serialization 4.0**: the adaptive, XML, XHTML, HTML, text, JSON and CSV
  methods, with fn:serialize's parameter maps and parameter elements.
- **Processor API** (`processor.h`, `xpath.h`, `serialize.h`, `xml.h`) for
  hosts: compile once, evaluate many times, serialize. Resources are read
  only through the host's resolver.
- **`sxml` command-line program**: `sxml check`, `sxml xpath`,
  `sxml xquery`, `sxml serialize` (with `--method`) and `sxml version`
  (`docs/CLI.md`).
- **WebAssembly**: a `wasm` build preset (WASI SDK) that runs the tests
  under Node.js. The JavaScript package `@tinyactors/sxml` (`bindings/javascript/`)
  parses, evaluates XPath with variables and a context, serializes and
  resolves resources in Node.js and in browsers. Its WebAssembly size
  budget is checked by ctest.
- Conformance: the W3C QT4 test suite runs through `sxml-qt4`, and the
  latest results are in `docs/CONFORMANCE.md`.

[Unreleased]: https://github.com/tinyactors-dev/sxml/compare/v0.7.1...HEAD
[0.7.1]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.7.1
[0.7.0]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.7.0
[0.6.0]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.6.0
[0.5.1]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.5.1
[0.5.0]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.5.0
[0.4.0]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.4.0
[0.3.0]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.3.0
[0.2.0]: https://github.com/tinyactors-dev/sxml/releases/tag/v0.2.0

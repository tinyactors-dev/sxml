# Compile XQuery and XSLT applications

The branch-local `./sxml compile` command runs the [XML-authored compiler](compiler/README.md). XQuery lowers application code and emits C and JavaScript. XSLT links the constant pool. Zig produces freestanding Wasm from the generated C.

The [compiler reports](compiler/tests/reports) record cross-target results for this implementation. The separate `./compile-reference` command runs the earlier Python prototype. Its results are documented in the [reference guide](portable/README.md).

The [argument parser package](../argv-example/application.xml) declares its input as an array of words. Its [XQuery module](../argv-example/portable/parse.xqm) reads the argument syntax, iXML grammar and projection stylesheet at build time. Compile this package with the same command as the link checker.

The [Code Mode experiment](../codemode/README.md) adds an import-free Wasm target for grammar-driven resumable machines.

## Run the application compiler

Use a matching SXML build, C17 compiler and archiver for native output. The Wasm target uses Zig. Running the JavaScript example requires Node.

```sh
make setup
make demo
make check
```

The demo compiles the sitemap membership query to all three targets and executes a missing-link check in JavaScript. The [compiler guide](compiler/README.md) links the XQuery and XSLT passes and the conformance reports for the public command.

## Historical document-membership experiment

The remainder of this page describes the earlier Python specialization of a single document query. Its explicit build target is `make demo-reference`.

[examples/unresolved.xq](examples/unresolved.xq) is the application's only source. It accepts a document node and returns the strings of unresolved citation references, in document order. The scratch compiler produces a freestanding native C archive and its header. The generic example host reads XML on stdin and prints the resulting sequence as a JSON array.

## Run

From this directory in the shared workspace, the built example can be run directly.

```sh
build/citations/run < ../boundary-compile/tests/citations/article.xml
# ["missing"]
```

To rebuild, use a C17 compiler, ar, Python 3, Make, CMake, Ninja, Clang and the Expat development headers. The frontend bridge needs the headers and static libraries from the same SXML revision. This workspace has the build tools under /workspace/.tinyactors-dev/bin.

```sh
export PATH=/workspace/.tinyactors-dev/bin:$PATH
make setup
make demo-reference
make check-reference
```

`make setup` builds SXML in a private directory. For an existing **matching** build use `make frontend SXML_BUILD=/absolute/path/to/build`. The bridge uses SXML's internal IR API and is tied to that source layout. The application and generated library have no link dependency on the bridge.

```sh
./compile-reference examples/unresolved.xq --out build/citations
cc -std=c17 -O2 -Ibuild/citations host.c build/citations/libquery.a -lexpat -o build/citations/run
nm -u build/citations/libquery.a
```

## From query to native code

1. [frontend.c](frontend.c) calls SXML's XQuery AST builder and module compiler with the processor's static context. It exports the relevant instructions of the checked, optimized unit to `frontend.xml`. Slots identify bindings. Named steps carry expanded names, and function targets identify resolved built-ins. Source locations survive this pass.
2. [specialize.py](specialize.py) follows let-bound slots, composes map and step operations, checks the singleton conversion for the probe, and recognizes a conditional returning the probe string or the empty sequence. It requires an independent sequence of attribute strings, general equality and codepoint collation. A document-order operation can disappear for the accepted paths because each element and named attribute is visited once in order. A redundant indexed prefilter can disappear when its focus and predicate match the final conditional.
3. The resulting `plan.xml` identifies both paths, the polarity of membership and the treatment of absent attributes. [compile-reference](compile-reference) instantiates a shared C implementation with those constants and reuses the hash-set storage from the earlier collections experiment. Both selector evaluation and the membership loop execute in the library. There is no application-specific stylesheet, caller-provided list of keys, or query-specific parser.
4. The [ABI](query.h) takes expanded element names, depth, and named attribute values from the host. A one-pass source can contain forward references. The implementation therefore owns distinct definition keys and retains probe strings in order until the document is complete. It emits borrowed string spans to the consumer and releases its state on drop. Expected time is linear in input/event and string processing plus output, with ordinary hash-table behavior. Storage grows with unique keys and all probe occurrences.

The generated `query.c` can be inspected or recompiled with the headers in its output directory. The native archive imports only boundary_alloc and boundary_free. The sample host supplies them, parses the document with Expat, and serializes results. It passes generic element events independently of the query.

## Scope and evidence

The supported selectors start from one external document, select a named document child, then its named children or descendants, and select one named attribute. The selected names, namespaces, comparison operand order, and probe polarity may vary. [examples/listed.xq](examples/listed.xq) exercises positive membership with namespace-qualified names and direct-child definitions.

A missing attribute on the index side contributes zero items. A missing probe attribute becomes the empty string via fn:string. Equality is exact over well-formed UTF-8. Duplicate definitions do not change membership. Duplicate probes retain their multiplicity and order. The declared document must be bound; an absent binding yields XPDY0002, and an incompatible binding yields XPTY0004. A host supplying the low-level event ABI is responsible for a valid document traversal and XDM string values. The XML example host has no external entity resolver.

[test.py](test.py) compares results to the SXML public XQuery API executing the unchanged query with an actual document binding. It tests forward references, missing and empty attributes on both sides, duplicate uses, namespace scoping, Unicode, XML escapes, an index resize, generated nested documents, an independently shaped query, source renaming, and input errors. Examples outside the specialization profile fail compilation, including a value comparison where cardinality changes the semantics. Malformed XML is a host parse error before result delivery.

This is a standalone native-backend experiment for one resolved-plan family. General XQuery and XSLT lowering, integration into the production SXML CLI, and throughput measurement remain open.

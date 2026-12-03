# Stateful collections

The collection profile gives an exported WIT resource named string sets, ordered iteration over input lists, conditional membership tests, and record construction. The package can provide a program document directly or compute it from a private vocabulary with a query or stylesheet.

The compiler gets parameter scopes, list element types and result fields from the XML interface. It checks the program against [program.xsd](program.xsd), verifies field names and types, and lowers loops and set operations into freestanding C. Resources own their keys. Returned lists own their strings. String comparisons use the exact UTF-8 bytes, including length. Sets grow per instance, and each call emits records in program order. The existing compiler then produces a static archive, a component and standalone JS.

## Two packages

The [link stylesheet](../links/check.xsl) creates a set in the constructor and returns a missing-link record for each absent canonical target. The existing website host extracts hyperlinks, resolves URLs and handles same-origin policy. Its packaging alongside the JS library preserves the original offline audit entry point.

The [citation program](../citations/check.xml) starts with an empty set. Each definition checks membership before inserting its key. Each citation checks membership without mutating state. Both methods return typed findings. Multiple define calls share one bibliography. A fresh resource starts a new bibliography.

The [document stylesheet](../citations/document.xsl) adapts an XML article to these two methods. Definition IDs and citation references are case-sensitive strings. Ordinals count definitions and citations together in document order, starting at one. Feed all definitions first to support forward references. Output lists duplicate definitions first and unresolved citations second, preserving order within each group. The raw XML parsing and this host-side transform run in SXML.

## Reproduce

From the boundary-compile directory:

```sh
. /tmp/sxml-boundary-env
./compile links --out build/links
./compile citations --out build/citations
node examples/check-citations.mjs tests/citations/article.xml
python tests/collection_apps.py
```

The example exits 1 on findings. Its forward citation to knuth resolves. It reports the duplicate definition of knuth at ordinal 4 and the unresolved citation missing at ordinal 2.

The test checks the [freeze manifest](../tests/collections-freeze.sha256) before rebuilding the citation program from a copy of the compiler. Independent XQuery oracles provide expected call results. The native caller links the archive, checks owned result strings, and counts live allocations. The Wasm test instantiates a transpiled component with WebAssembly enabled. The standalone JS test disables WebAssembly before loading the module.

## Current limits

This profile accepts a single exported resource with a constructor, one or more list-returning methods, string sets, flat records with string, bool and u32 fields, and lists of strings or records. It handles a selected XML operation vocabulary. Host calls, arbitrary XQuery or XSLT specialization, and automatic lowering of the argument scanner and HTTP/2 state machine remain open. The JS backend still passes through the component and wasm2js toolchain.

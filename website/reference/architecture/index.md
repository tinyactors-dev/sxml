# Architecture

SXML is a portable C library. XPath, XQuery, and XSLT have their own
front ends and share an evaluator and the XDM value model. The CLI
and Wasm bindings supply the host services the core needs.

| Layer | Responsibility |
| --- | --- |
| Readers and parsers | Turn XML into builder events or a retained tree. The streaming interfaces can consume events as they arrive. |
| Language front ends | Parse and resolve names, types, and bindings before lowering into the shared intermediate representation. |
| Planning and execution | Use proven types, order, and cardinality to choose traversal, indexing, and register execution paths. General evaluation covers query shapes outside those paths. |
| XDM and storage | Preserve XML node identity and order alongside sequences, maps, and arrays. Hosts can also supply bounded reads from immutable snapshots and choose their own storage layout. |
| Host adapters | Supply allocation, I/O, and resource resolution for native applications, the CLI, and Wasm. |

## Follow a query

An XPath such as `exists(/osm/node[@id = $id])` asks whether any
matching node exists. The planner can use that demand to stop after
the first match. A retained tree can support a suitable index for
repeated requests. A sequential source can scan until it has enough
information to answer. Each path must preserve the observable result
and error behavior.

- [Try queries over Estonia’s OpenStreetMap data](/playground/)
- [Build a compiler from grammar to native object](/book/c-compiler)
- [Read the C embedder guide](https://github.com/tinyactors-dev/sxml/blob/main/docs/STORAGE_INTERFACE.md)
- [Read the benchmark methods and results](https://github.com/tinyactors-dev/sxml/tree/main/tests/bench/instructions/osm)

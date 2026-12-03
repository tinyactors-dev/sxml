# SXML documentation

Query an XML file, run a transformation in the browser, or build SXML into an application. Start with the environment and workload you have.

## Choose how to run it

| I want to… | Start here |
| --- | --- |
| Inspect XML, run a stylesheet, or validate a file in a script | [CLI commands](/reference/cli/) |
| Run a query in a browser, Node.js, or a worker | [JavaScript guide](/guide/javascript) |
| Embed SXML and control allocation, I/O, and value lifetimes | [C guide](/guide/c) |
| Try a real dataset without installing anything | [Estonia map playground](/playground/) |
| Build a compiler from a familiar input | [Let’s Build a Compiler](/book/) |

## Follow the data

[Explore the architecture map](/reference/architecture/). It follows input from readers and parsers, through compilation and execution, to serialized output.

- [Execution and XDM](/guide/execution) explains what you can bind, reuse, and return.
- [Streaming](/guide/streaming) explains when to work a chunk at a time.
- [Snapshot storage](/guide/storage) covers reusable, indexed projections.
- [Source code and grammars](/guide/source-code) covers tree-sitter and iXML.
- [Validation](/guide/validation) covers XSD, DTD, and Schematron.
- [Formats and output](/guide/formats) covers EXI and XDM serialization.
- [Hosts and resource policy](/guide/hosts) covers allocators, limits, and resolution.
- [Workload recipes](/guide/workloads) brings the choices together.

## Find an API or language construct

Terms with a dotted underline open a short definition. You can also browse the [full glossary](/guide/glossary).

[Public C API](/reference/c/) · [JavaScript and TypeScript API](/reference/javascript/) · [CLI](/reference/cli/) · [Language and function references](/reference/)

The [documentation index for agents](/llms.txt) links to the API inventories, downloads, and implementation contracts. The View on GitHub links in the API references open the declaration in the commit that built the site.

# SXML documentation

Query an XML file, run a transformation in the browser, or embed SXML into a C, JavaScript, Swift, or Kotlin application. Start with the environment and workload you have.

## Choose how to run it

| I want to… | Start here |
| --- | --- |
| Inspect XML, run a stylesheet, or validate a file in a script | [CLI commands](/reference/cli/) |
| Run a query in a browser, Node.js, or a worker | [JavaScript guide](/guide/javascript) |
| Embed SXML in C with two files or a prebuilt library | [C guide](/guide/c) |
| Embed SXML in a macOS, iOS, or Linux Swift app | [Swift guide](/guide/swift) |
| Embed SXML in a JVM or Android Kotlin app | [Kotlin guide](/guide/kotlin) |
| Try a real dataset without installing anything | [Estonia map playground](/playground/) |
| Build a compiler from a familiar input | [Let’s Build a Compiler](/book/) |

## Follow the data

[Explore the architecture map](/reference/architecture/). It follows input from readers and parsers, through compilation and execution, to serialized output.

- [Concepts & Host API](/guide/concepts) covers the eight shared handles (Processor, Value, Bundle, and five compiled program types), threading and lifetime rules, and the shared contract across bindings.
- [Execution and XDM](/guide/execution) explains what you can bind, reuse, and return.
- [Streaming](/guide/streaming) explains when to work a chunk at a time.
- [Snapshot storage](/guide/storage) covers reusable, indexed projections.
- [Source code and grammars](/guide/source-code) covers tree-sitter and iXML.
- [Validation](/guide/validation) covers XSD, DTD, and Schematron.
- [Formats and output](/guide/formats) covers EXI and XDM serialization.
- [Hosts and resource policy](/guide/hosts) covers allocators, limits, and resolution.
- [Application bundles (.fast)](/guide/bundles) packages precompiled programs and data into one portable or executable file.
- [Workload recipes](/guide/workloads) brings the choices together.

## Find an API or language construct

Terms with a dotted underline open a short definition. You can also browse the [full glossary](/guide/glossary).

[Public C API](/reference/c/) · [JavaScript and TypeScript API](/reference/javascript/) · [Swift API](/reference/swift/) · [Kotlin API](/reference/kotlin/) · [CLI](/reference/cli/) · [Language and function references](/reference/)

The [documentation index for agents](/llms.txt) links to the API inventories, downloads, and implementation contracts. The View on GitHub links in the API references open the declaration in the commit that built the site.

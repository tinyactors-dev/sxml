# Compile an XML-authored application

The [XML-authored compiler](../compiler/README.md) is the public compile path. This guide documents the Python reference implementation and its historical conformance measurements. Use `../compile-reference` to reproduce its checked frontend.

The application supplies its boundary layouts and an ordinary XQuery module or XSLT stylesheet. A domain language can also supply an iXML grammar, schemas and a query that generates the module. The compiler specializes the resulting source to the declared layouts, lowers it to word operations, and emits freestanding C and standalone JavaScript. Zig can compile the same C to core WebAssembly.

## Run it

From the repository root, build the compiler bridge and its matching SXML engine with CMake, Ninja, Clang, Python 3 and Make. Generating all targets also needs a C17 compiler, ar and Zig. The JS examples use Node 24.

```sh
cd spikes/applications/query-compile
make setup
export SXML="$PWD/build/sxml/apps/sxml"
./sxml compile ../argv-example/portable --target all --out build/portable/argv --emit-ir --explain
node --input-type=module -e 'import {run} from "./build/portable/argv/app.mjs"; console.log(run(["-v","--jobs=04","a b"]))'
```

This returns an empty diagnostic code, verbose mode, four jobs and file ordinal 3. The last argument is one word. A package directory selects its application.xml or app.xml. The prototype launcher handles the compile subcommand and forwards other commands to the SXML engine selected by the environment. The production SXML executable has its own CLI.

| Artifact | Use |
|---|---|
| `app.c`, `app.h`, `libapp.a` | Link a native caller with `cc -Ibuild/portable/argv main.c -Lbuild/portable/argv -lapp -o app`. |
| `app.mjs` | Call `run(value)` for a decoded result, or `runWords(arena, input)` for the packed ABI. This module runs with the WebAssembly global disabled. |
| `app.wasm` | Instantiate a core Wasm module. The default configuration has no imports. Its exports include memory, the heap base, initialization and the query entry. |
| `interface.json` | Inspect the reachable public record layouts and entry argument/result types. |
| `semantic.xml` | Inspect the SXML functions, slots, operands, source locations and template rules selected by the checked frontend with `--emit-ir`. |
| `lowered.xml` | Inspect the structured word IR produced by `--emit-ir`. Generated-source packages also write their ordinary module to `source.xqm`. |

For a native stdin/stdout host, the tests include a complete example that reads a binary argument frame and writes the result arena. The host owns transport and allocation. The archive has no libc or SXML imports. [Native example](tests/native.c)

## From source to machine code

1. SXML parses the original module or checks the stylesheet. The manifest declares a concrete shape for each helper and the public entry. For instance, an `array(*)` parameter can bind to an array of fixed records containing strings and integers. The unboxed specialization uses these helper declarations. The checked frontend needs the public layouts and derives internal calls from the loaded unit. [Application schema](application.xsd)
2. Values declared static are evaluated using SXML during the build. They can come from real queries over schemas, XML tables, grammars or stylesheets. A package can also run an XSLT preparation step and an XQuery source generator. The generated module passes through the same frontend as a handwritten query. [DWARF generator](../../boundary-compile/dwarf/portable/reader/generate.xq)
3. The frontend lowers expressions compositionally. A map lookup becomes a fixed field load, a conditional becomes a branch, a FLWOR becomes nested loops, and a tail self-call becomes a loop with simultaneous argument replacement. One shared optimization recognizes repeated general equality against a loop-invariant string sequence. It builds a hash table on the first probe and compares code points to resolve collisions. This applies to the site checker and document queries. [Frontend](frontend.py) · [Membership pass](membership.py)
4. Both emitters consume the same verified IR. To run an additional trusted XSLT pass, give the launcher `--pass portable/fold-add-zero.xsl`. Passes compose in command-line order. The verifier checks operands, register scope, function arity, branch and loop structure, and return paths after each pass. A pass author is responsible for preserving source semantics and the ABI. [Example rewrite](fold-add-zero.xsl) · [Verifier](verify.py)

This uses the first Futamura projection as an engineering model. The grammar, stylesheet, function bodies and static tables are known when the application is built. Input bytes, words and guest programs stay dynamic. The Code Mode artifact can therefore contain an evaluator specialized to a guest **language** and still run a new guest **program** without a compiler on the host. The separately inspectable stages serve the purpose of nanopasses. Each backend receives the same control and storage decisions.

## What was exercised

| Application | Inputs and result on the portable path |
|---|---|
| [Argument parser](../../argv-example/portable/app.xml) | Words to options or an indexed diagnostic. A portable XQuery scanner uses configuration derived from the existing argument package, including its numeric grammar. Compared with SXML and the earlier generated scanner, including a 20,000-flag input. |
| [Sitemap checker](../../sitemap-link-checker/portable/app.xml) | Canonical sitemap keys and page links to ordered findings. The offline site adapter parses HTML and normalizes URLs; the compiled query makes the membership decision. The 655-page audit reproduced the saved report exactly, including all nine missing links. |
| [Citation checker](../examples/portable/citations/app.xml) | Definitions and references to duplicate-definition and unresolved-citation diagnostics. Compared with the previous bibliography resource. |
| [External-document queries](../examples/unresolved.xq) | The existing unresolved-citation and namespaced catalog main modules compile unchanged for a preorder document boundary. The host parses XML once. The library implements named child, descendant and attribute paths, order and deduplication for the supported axes. A nested matching-ancestor test checks that a descendant appears once. |
| [HTTP/2 protocol](../../boundary-compile/h2/portable/protocol/app.xml) | Chunks and explicit connection state to frames, protocol events or an error. Frame policies come from wire.xml. Ordinary XQuery implements HPACK integer/string and Huffman decoding, the dynamic table, table updates, fragmentation, padding and message validation. The original protocol suite exercises 1,031 chunk splits and bytewise delivery. A second test compares framing at 1,146 splits. |
| [DWARF reader](../../boundary-compile/dwarf/portable/reader/app.xml) | The existing reader.xml, form table and expansion stylesheet generate a module through an iXML grammar for cursor expressions. The compiled reader consumes section spans with 64-bit bases, and returns ordered events followed by the terminal status. The suite compares full traces, including exact values beyond JavaScript's safe integer range, a sparse address above 4 GiB, malformed objects and an added form. The earlier WIT reader exposes paged callbacks and pull iteration. |
| [Code Mode](../../codemode/portable/source/app.xml) | Guest source, a value and a trusted continuation to a result, tool request or failure. The original iXML grammar and lowering stylesheet specialize the in-artifact parser and instruction lowering. The original control module supplies the transition table. XQuery implements dispatch, values, lexical bindings and iteration. Both deployment programs run from source with the old VM as an independent behavioral oracle. |
| [Held-out meter](tests/variation.py) | A new two-octet vocabulary changes field order using a static XML layout. All targets agree after both layouts and after a user-supplied IR stylesheet. |

The old applications retain their original WIT, callback and CLI contracts. The portable builds use a common arena ABI. The crosschecks compare their observable data through adapters.

## Execution and memory contract

The native ABI has two calls. `app_init(words, capacity)` installs constants and returns the first free word. Pack the typed input above that point, update word zero to the first free offset, then call `app_run(words, capacity, input)`. Both capacity and offsets are in 32-bit words. Result zero can be a valid scalar. Check arena word one for the status before reading the result.

The public types `u32`, `bool` and `f32` occupy one immediate word. An `f32` contains its IEEE binary32 bits. An `f64` is an offset to two words containing the IEEE binary64 bits, low word first. The same rules apply inside sequences and records. A string is a length followed by Unicode code points. A homogeneous sequence or array is a length followed by element words. A record contains one word per field in manifest order. The JS codec performs the same packing used by the C and Wasm tests. Native callers supply well-formed typed inputs and valid pointers. For the main-module document profile, each element carries its 1-based parent index, inclusive last descendant index, expanded name and attributes in document order. Zero names the virtual document parent.

Allocation uses a bump arena per evaluation and immutable values. Reusing the arena reclaims the whole evaluation. Appending to an array copies its existing elements. Make large outputs through sequence builders where possible. Deep non-tail calls are checked and the numeric profile reports overflow, underflow, invalid array bounds and divide-by-zero.

Code Mode declares a 2 MiB initial memory and an 8 MiB Wasm maximum. For standalone JS, use `const runner = app.createRunner({initialMemoryMiB:2,maxMemoryMiB:8})`. For Wasm, pass a fresh instance as the second argument. `runner.run(message)` retries a pure invocation in a larger arena when permitted. A host that needs a fixed 3 MiB session sets both parameters to 3. The tests exercise separate caps, demand growth, and the engine-enforced Wasm ceiling. JS host objects, decoded snapshots and caller inputs live outside that arena.

The host owns tool authorization and continuation custody. The portable evaluator returns requests as data and meters guest dispatch and grammar attempts. Exact fuel accounting, replay-resistant host handles, static guest diagnostics and validation of arbitrary raw ABI buffers differ from the earlier sandbox. The tests establish deployment-program behavior and bounded evaluation memory. A hostile-code deployment needs separate security validation.

## Scope of the compiler

The unboxed specialization covers fixed records, homogeneous collections, bounded word arithmetic and a small set of XSLT sequence constructors. The checked frontend takes SXML's optimized, name-resolved IR and emits ordinary functions, loops and calls. Its private representations include heterogeneous sequences, immutable maps, arrays of sequences, captured values, node handles and signed integers. Only code reachable from the entry and its possible call targets enters the generated artifact. Both routes use the same public arena ABI.

### Compile the checked IR

```sh
./compile-reference examples/checked/integers --frontend checked --target all --emit-ir --explain --out build/checked/integers
node --input-type=module -e 'import {run} from "./build/checked/integers/app.mjs"; console.log(run(["4294967296","2"]))'
```

The example returns strings for the sum, difference, product, integer quotient, remainder, unary negation and comparison. The first is `4294967298`. The inputs enter at run time. Wide integer arithmetic uses decimal digits in the caller's arena. [Integer query](../examples/checked/integers/query.xq)

An application can supply a main module, an imported library entry or a stylesheet. Multiple external parameters bind by local name to fields of one boundary record. An application can supply a complete untyped document as preorder rows through [the Node interface](tree.xml). Kinds 0 through 6 denote document, element, attribute, text, comment, processing instruction and namespace. Parent and inclusive subtree end are one-based; the document has parent zero. Each row supplies the local name, URI and XDM string value. The smaller [element/attribute interface](document.xml) remains available for projected documents. The host supplies well-formed XDM input. A parameter-only stylesheet invoked by initial matching gets an empty host document unless the boundary supplies a document. The Node interface can append an optional `idFlags` field of type `u32` after its existing fields. Bit 0 carries the XDM `is-id` property and bit 1 carries `is-idrefs`. Compiled queries also recognize `xml:id` on untyped trees. Packaged XML documents retain their DTD-declared ID and IDREF attributes. For node type tests, the compiler consults SXML's type registry and tracks whether an element carries `xs:untyped` or `xs:anyType` through constructors and copies. Ordinary unvalidated attributes carry `xs:untypedAtomic`. [Node annotation comparisons](tests/node_annotations.py) External entity resolution during packaging uses the manifest's resource bindings.

`--frontend checked` forces the common semantic route during comparisons. Automatic selection keeps the unboxed route for eligible programs and can retry unsupported expressions through checked IR. Standalone JS tests disable the WebAssembly global, native tests link the archive and Wasm tests verify its import table. [Language comparisons](tests/checked.py) · [Stateful application comparisons](tests/checked_stateful.py)

#A stylesheet source can select a named template or an initial mode at build time. Entry names are NCNames or expanded names such as `Q{urn:site}index`. A mode also accepts `#default` and `#unnamed`. For example:

```xml
<stylesheet source="site.xsl" initial-template="Q{urn:site}index" input="source"/>
```

Supply an atomic static stylesheet parameter in the manifest when its value is known at build time.

```xml
<stylesheet source="site.xsl" initial-template="Q{urn:site}index" input="source">
  <static-param name="Q{urn:site}include-archives" as="xs:boolean" value="true"/>
</stylesheet>
```

SXML binds this value before it reads `use-when` and shadow attributes in the stylesheet and its includes. Parameter names use a local name or `Q{uri}local`. The optional `as` attribute defaults to `xs:string`. For a QName value, use the same expanded-name syntax. The application can still receive its document or other parameters at runtime.

With `input="source"`, the entry receives the boundary document as its principal source and global parameters take their defaults. With `input="none"`, the entry has absent initial focus and uses its declared parameter defaults. The public evaluator still takes one ABI argument, which it ignores in this mode. Omitting `input` keeps the original parameter and document binding conventions. [Invocation tests](tests/sheet_entry.py)

## Coverage and limits

Dynamic XPath source evaluation (`xsl:evaluate`) is excluded from compiled applications. This is a compilation-profile decision. Statically compiled closures and indirect calls execute through generated dispatch. The Code Mode application's own compiled guest parser also executes normally.

The checked backend executes path predicates with focus, node order and identity, stable multi-key sorts, quantified expressions, closures, dynamic lookups, typed boundaries, error catches and stylesheet modes. Computed comments and processing instructions can be constructed and queried. Shallow copies support XML and JSON nodes. Stream, merge and full namespace fixup still need executable rules.

Finite decimals use a signed integer coefficient and a scale stored in the evaluation arena. Arithmetic, comparisons, casts, aggregation, decimal positions, and all nine rounding modes share these operations. Decimal division uses half-even rounding to the default SXML precision of at least 34 significant digits, increasing precision with the sizes of the operands up to the configured default of 10,000. Exhausting the caller's arena is a resource error. Extreme digit limits and all combinations of XDM types have yet to be qualified.

The checked frontend preserves binary32 and binary64 constants, signed zero, subnormals, infinities and NaN. Arithmetic promotes to the common numeric type. XPath 4.0 comparisons use exact magnitude across numeric types. A decimal 0.1 and a binary64 0.1 therefore compare unequal. The integer quotient of two finite binary operands uses their exact values. Lexical conversion rounds to the destination width, including decimal inputs that fall just to one side of a binary32 midpoint. Signed integers also preserve the annotations and value bounds of the twelve built-in XSD integer restrictions when the query observes those types.

The unboxed frontend combines arithmetic on typed float operands into native expressions. The following example subtracts two binary32 readings and then applies a binary64 scale. The subtraction rounds before the multiplication. Running the application with raw 16777216, offset −1 and scale 0.5 yields 8388608. [Query](../examples/checked/calibration/calibrate.xqm) · [Interface](../examples/checked/calibration/app.xml)

```sh
./compile-reference examples/checked/calibration --target all --explain --out build/calibration
node --input-type=module -e 'import {run} from "./build/calibration/app.mjs"; console.log(run({raw:16777216,offset:-1,scale:0.5}))'
```

The JavaScript emitter uses `Number`, `Math.fround` and the ECMAScript math functions. The C emitter uses IEEE `float` and `double` arithmetic and compiler intrinsics for square root and integral rounding. For transcendental functions it emits the reachable binary64 routines and coefficient tables from musl into the generated C file. Core Wasm uses that same file. Each generated archive can link without libm or libc. Recompiling the file uses the IEEE default rounding mode and the build flags `-ffp-contract=off -fno-math-errno -ffreestanding -fno-builtin`. The prototype has been exercised on native x86-64 and wasm32. Transcendental results can differ in their last bit across math libraries. The compiler's tests check catalog assertions separately for each target. [Math lowering](math_functions.py) · [Upstream notices](musl-math/COPYRIGHT) · [Runtime numeric tests](tests/floats.py)

The compiler reads Unicode tables from its linked SXML frontend at build time. Case conversion supports multi-scalar mappings. Normalization supports NFC, NFD, NFKC, NFKD and FULLY-NORMALIZED, including Hangul, canonical reordering and blocked composition. Codepoint, HTML ASCII case-insensitive and Unicode case-insensitive collations can be selected by URI. String search respects original character boundaries when case conversion expands a character. A module's default collation applies to comparisons and sorting. Map keys retain the XDM same-key rules.

Both arities of `fn:parse-json` compile to a scalar reader with an explicit container stack. Runtime options select duplicate handling, escaping, a fallback function, a null value and the numeric representation. Decimal and adaptive formats preserve non-exponent decimal input exactly. The liberal option uses the same RFC 8259 grammar as the linked SXML reader. [JSON lowering](json_values.py) · [Runtime option comparisons](tests/json_options.py)

When a function lookup has a statically known QName and arity, the compiler consults the SXML function table in the original compilation unit. A resolved function item retains its signature and can escape and be called with run-time arguments. Lookup also recognizes declared functions visible to the caller and absent names in the standard function namespaces. Run-time-selected names, schema-defined constructors, and implicit-focus lookups remain open. [Function lookup tests](tests/function_lookup.py)

Lexical QName casts and parsing resolve run-time strings in the namespaces visible at the call site. A named function item retains the bindings at its reference site, including bindings declared by an enclosing direct element constructor. SXML currently has a narrower namespace context for `xs:QName#1`, so a separate expected-result test checks a function that escapes its declaring scope. [QName tests](tests/lexical_qnames.py)

A compiled catch can match a QName, a namespace or a local name. Its error map carries the original QName, caller-supplied description and value, and available source locations. Values retain node identity as they cross a catch or finally clause. Diagnostic wording for built-in operations is implementation-specific. [Runtime catch tests](tests/error_details.py)

The selected QT4 suites exercise expressions from the vendored W3C catalog on all three targets. The runner records each case by name, including unsupported expressions and cases outside its environment, assertion or result adapters. Catalog cases can contain constants. Separate differential tests supply runtime inputs for XQuery and XSLT, compare results with SXML, and exercise errors and boundary values. [QT4 runner](tests/qt4.py) · [Runtime differential tests](tests/coverage.py)

For a constant pattern in `fn:matches`, the build uses SXML’s regex parser and Unicode tables and can specialize alternation, repetition, character classes, anchors, word boundaries and matching flags into a deterministic automaton. Its generated loop reads Unicode scalars from the input, with one state transition per scalar. The compiler bounds transition-table expansion. For backreferences, lookaround, counted loops and patterns that exceed the DFA limit, it emits ordered search code. Case-insensitive backreferences compare Unicode scalars with SXML’s case-variant tables. [Regex lowering](regex_automata.py) · [Cross-target runtime tests](tests/regex_automata.py)

For static patterns, `tokenize`, `replace` and `matching-segments` also compile ordered alternatives and Unicode capture positions. The generated search reuses scratch space when it backtracks and between successive matches. XQuery supplies nominal match records and string or function replacement semantics, including participating named and numbered groups. [Search lowering](regex_search.py) · [XQuery definitions](standard/regex.xqm) · [Runtime tests on all three targets](tests/regex_search.py)

Compiled collation keys use the same three-byte primary weights as SXML for the codepoint, HTML ASCII case-insensitive and Unicode case-insensitive collations. Whole-token matching splits on XML whitespace. Relative collation URIs and UCA tailoring remain open. [Collation key tests](tests/collation_keys.py)

The checked compiler links the XQuery implementation of `fn:serialize` for default XML output and for calls with a known XML or text method and an optional runtime item separator. It traverses nodes, normalizes sequences and nested arrays, and escapes text and attributes in the generated artifact. The JSON method handles maps, array members, nodes, all atomic kinds and serialization errors. It accepts `escape-solidus`, `allow-duplicate-names`, `json-lines` and `indent` with runtime values. Both JSON serialization and `xml-to-json` import the same XQuery string-escaping function. On standalone JS at `fefdce76b`, 66 of 292 QT4 `fn/serialize` cases passed, up from zero at `e42a33783`. There were 154 failures and 72 skips. Other serialization option combinations still require coverage. [Catalog results](tests/reports/serialization-js.xml) [Serialization tests](tests/serialization.py)

User-defined schema types, general regex functions, Unicode Collation Algorithm tailoring, namespace fixup, general resource access and full serialization remain open. The public ABI describes concrete shapes. The generic internal representation adds allocations when the program cannot use the unboxed route.

Performance depends on the residual program. Document tape scans, copying immutable arrays and materializing result batches can dominate their examples. The tests establish semantic agreement for the exercised inputs. Production throughput and latency need workload-specific benchmarks.

### Target selection

The checked frontend recognizes a literal power-of-two divisor in `idiv` and `mod`. A singleton unsigned word takes the shift or mask path. Other operands use the existing exact arithmetic and error rules. Both frontends also specialize division and remainder by a literal power of two in the verified word IR.

The string representation holds one Unicode scalar per word. Codepoint ordering and prefix matching compare contiguous words after checking their extents. A substring or an array slice copies words into the evaluation arena. JavaScript uses `Uint32Array.copyWithin` when forward copying agrees with the built-in's overlap behavior. Freestanding C emits a word loop, which also feeds the wasm32 build. The checked frontend resolves the collation for comparison and search. Unsupported collation URIs raise `FOCH0002` on those calls.

`--explain` lists the selected operations in reachable functions after IR transforms. Counts are static instruction sites. A shared helper can serve many calls. The compiler derives these choices without application annotations.

### Proposed lowering coverage

The [lowering design](lowering-design.xml) assigns a proposed compiler route to the query syntax-tree kinds, the vendored XSLT 4.0 element catalog plus stylesheet AST forms, and the shared SXML IR expression kinds. Names within a rule share a lowering mechanism. Run `python3 portable/tests/lowering_design.py` from the compiler directory to check for missing or duplicate entries against the current checkout. These counts measure design coverage. Executable coverage is measured by compiling programs and comparing their results and errors. IR suboperators, flags, standard function signatures and interactions between constructs require separate semantic tests.

On the checked route, the HTTP/2 streaming test was run with 131,072 arena words and the protocol test with 1,048,576. The earlier unboxed fixtures use 16,384 and 131,072 respectively. These are passing test capacities. The smaller budgets exhausted the general representation during testing. The Code Mode memory limits were identical on both routes.

The vendored XPath Functions and Operators catalog has 334 function entries, and the XSLT catalog has 26 more. Each shared `STATIC_CALL` can name a different one of those functions. Counting a call instruction as implemented says little about library coverage. For example, a fixed regular expression can compile to a state table while a pattern supplied at run time still needs a matcher.

### One measured specialization

A warm synthetic page used 653 sitemap keys, 450 links and 30 missing targets. Every timed call rebuilt the index and returned the findings. With the inputs already packed, the median time per call on this workspace was **4.04 ms in standalone JS**, **2.06 ms in Wasm** and **1.64 ms in native C**. The earlier JS emitter with the sequential membership scan took **110 ms** on the same input. The JS change includes both loop-invariant indexing and module-scope functions. JS and Wasm used elapsed time over five batches of ten calls after warm-up. Native used process CPU time over five batches of 1,000 calls. These figures exclude input packing, result decoding and HTML parsing.

A separate direct comparison on Node 24 used the same two public layouts, 653 keys and 450 links per call, with five warm-up calls and nine timed calls. Median elapsed time was 1.32 ms for the unboxed build and 9.74 ms for checked IR. The calls allocated 6,088 and 96,708 arena bytes respectively, excluding the already packed input and constants. Both produced the same 30 findings. This workload exercises the unboxed build's membership index. It does not measure overall language speed or parsing. [Benchmark](tests/membership_bench.mjs)

## Reproduce the comparisons

```sh
cd spikes/applications/query-compile
export SXML="$PWD/build/sxml/apps/sxml"
python3 portable/tests/all.py
python3 portable/tests/checked.py
python3 portable/tests/checked_stateful.py
python3 portable/tests/target_selection.py
python3 portable/tests/floats.py
python3 portable/tests/qt4.py 'math/math-*' op/numeric-integer-divide op/numeric-mod --report build/qt4-math.json
python3 portable/tests/map_boundary.py
python3 portable/tests/coverage.py
python3 portable/tests/qt4.py fn/characters fn/items-at fn/substring-before-last fn/substring-after-last fn/translate fn/lower-case fn/upper-case fn/parse-integer --report build/qt4-coverage.json
```

For an offline website replay, supply `all.py --site PATH_TO_SITE --baseline PATH_TO_REPORT`. The prototype comparisons rebuild the earlier reference artifacts and use wit-bindgen 0.46, jco 1.16, Node, GCC, objcopy, readelf and Zig 0.14.1. Set `WIT_BINDGEN`, `JCO` and `ZIG` when these tools are outside PATH.

### String-keyed map interfaces

A layout such as `map:seq:u32` carries a map with string keys and sequences of unsigned integers as values. It preserves empty values, missing keys and member boundaries. The checked compiler also supports other atomic keys inside a query. Use `map:T` inside arrays, records or other maps to describe nested boundaries.

```xml
<application>
  <interface entry="run">
    <function name="run" params="map:seq:u32" result="map:seq:u32"/>
    <maps javascript="object" native="host"/>
  </interface>
  <query source="main.xq"/>
</application>
```

Omit `maps` for the defaults. JS accepts a native Map or a plain object with string keys and returns a Map. The `object` setting returns a null-prototype object, including for keys such as `__proto__`. Native and Wasm use caller-owned arena tables by default. A table starts with an entry count followed by one word offset per entry. Each entry holds a string offset and a value encoded according to its declared layout.

With `native="host"`, each boundary map is an opaque 32-bit handle. The compiler declares the reachable operations in `app.h` and lists their names under `maps.imports` in `interface.json`. Core Wasm imports them from `env`. Both callbacks take the arena base, capacity in words and one argument. `app_map_entries` takes a handle and returns an arena table. `app_map_create` takes a table and returns a host handle. Offsets count words from the supplied base. The Wasm base itself is a byte address. Nested maps are handles in their enclosing tables. A provider can append words within capacity by advancing word zero. It can report an error through word one. A host that retains a map beyond evaluation must copy its data before the arena is reused. Keep host state scoped to each evaluation attempt when using retryable arenas.

For a JS caller driving a host-configured Wasm instance, `createRunner({maps:{create,entries}}, instance)` uses those adapters to translate arguments and results. The runner requires `create` for map inputs and `entries` for map outputs. A scalar-only interface can omit both. Each adapter takes a Uint32Array view and a table offset or handle. Native execution and standalone JS examples are in `tests/map_boundary.*`. Internal XDM maps also default to checked arena storage. To supply their backing tables, an application can opt in separately for each target family.

```xml
<maps internal-native="host-table" internal-javascript="host-table"/>
```

For each residual map construction, native C and core Wasm call `app_map_store(words, capacity, entries)`. Standalone JS calls `options.maps.store(words, entries)`, supplied to `createRunner(options)` or `run(input, capacity, options)`. These hooks work with scalar-only public interfaces, nested maps and non-string XDM keys. The input is an arena vector of immutable entry offsets. Each entry contains an opaque XDM key-item offset and value-sequence offset. Return the word offset of an equivalent vector in the current arena. A provider can retain the original table, intern equivalent tables, or allocate another layout in its own storage and expose an arena view. Preserve the entries and their associations for the evaluation. The generated code performs XDM same-key comparison and validates the returned span. The compiler can bake constant maps into the artifact. The emitted interface lists the callbacks actually required by the executable. [Provider tests](tests/map_storage.py)

## Bundled resources

A literal URI supplied to `doc`, `doc-available`, `unparsed-text`, `unparsed-text-lines`, `unparsed-text-available`, `unparsed-binary` or `json-doc` can resolve to a file packaged with the app. Relative references use the calling module's static base URI. At runtime, `doc` and `doc-available` can select any manifest resource or document discovered through a literal read. Repeated reads preserve XDM identity for equivalent options. A closed options map can request DTD validation, external entities, XInclude, or whitespace stripping during packaging. Declare companion resources using their resolved logical URIs. [Offline document tests](tests/document_reads.py)

For another logical URI, add a binding in the application's interface.

```xml
<resource uri="https://example.test/records" source="data/records.json"/>
```

SXML reads the file at build time. The compiled library contains the data and runs offline. Each evaluation loads each XML document on first use. Repeated calls with the same resolved URI return the same document node. `document-uri()` returns its logical URI. XML bundles support untyped documents without DTDs, including stylesheet whitespace preparation. JSON parser options can still depend on input at evaluation time. Content changes take effect after recompilation. A runtime URI can also select a manifest resource for the one-argument text, line, availability and binary readers and either arity of `csv-doc`. A function item retains its defining module’s base URI. Retrieval and decoding errors are catchable. [Runtime resource tests](tests/packaged_text.py) · [Offline bundle test](tests/resources.py)

## XSLT catalog checks

Run a vendored stylesheet with its published document and assertion. The driver requires Python with lxml. It imports the original stylesheet into a private initial mode, evaluates the assertion against the result, and checks the same assertion independently with SXML running the original stylesheet. The C and Wasm runs use their generated libraries, and the standalone JS run disables WebAssembly.

```sh
python3 portable/tests/xslt40.py insn/copy copy-0101 copy-0102 copy-0103
python3 portable/tests/xslt40.py insn/iterate iterate-001 iterate-002 iterate-003 iterate-015
```

The driver accepts named template invocations, absent or single principal documents, raw result sequences, and tree results. It checks compound XPath and XML assertions, string values, types, counts and expected errors. The reference evaluator observes the boolean before serialization. For principal packages the driver checks the external entry separately and includes the observer as a stylesheet module. Static error cases require a matching diagnostic from both the original SXML invocation and the checked compiler. Dynamic error cases run the generated artifact with a catch for the published code. The XML adapter checks text, comments, processing instructions and names. Prefix-sensitive fixtures also check in-scope namespace bindings. Other invocations, dependencies and assertions are recorded as skipped. `--report` writes revision-labelled XML. The generic `fn:scan` lowering supplies the accumulator, current item and position used by the XSLT frontend for `xsl:iterate`. Untyped `xsl:copy` evaluates its content when copying an element, document or container JNode. The copy has fresh identity, and a copied JNode retains its key. When copying a subtree, each element receives fresh namespace nodes. The untyped copy lowering distinguishes the four combinations of namespace preservation and inheritance. A copied name retains the binding needed to interpret it, and a descendant can redeclare a prefix. [Namespace tests](tests/computed_namespaces.py) Namespace prefix conflicts and schema validation remain open. [XSLT catalog driver](tests/xslt40.py) · [Copy tests](tests/shallow_copy.py)

A stylesheet with a principal source tree can read that tree from a global initializer. Its optional global parameters take their declared defaults. The frontend binds `current()` in a pattern to the candidate node, including when evaluation enters another predicate. These original catalog cases exercise the bindings on all three backends:

```sh
python3 portable/tests/xslt40.py insn/choose choose-1601 choose-1706
python3 portable/tests/xslt40.py insn/apply-templates conflict-resolution-0501 conflict-resolution-0503 conflict-resolution-0601
```

At `4217b3821`, the standalone JS driver assessed 15 XSLT suites covering 768 cases. It recorded 441 passes, 75 failures and 252 skips. In the nine suites shared with the earlier inventory, 15 failures and 34 skips became passes. Another 26 previously skipped cases produced failures. The report includes the namespace-sensitive copy cases that led to the subsequent subtree-copy changes. [XSLT results by case](tests/reports/stylesheets-selected-js.xml)

For untyped source documents the compiler takes the expanded name tests, declaration order and import precedences for `xsl:strip-space` and `xsl:preserve-space` from SXML's checked stylesheet. It specializes document preparation for the host-supplied tree and packaged `doc()` resources. Mixed text, inherited `xml:space`, node ordering, ancestor string values and freshly constructed trees are covered by differential tests on all three backends. [Document preparation tests](tests/source_whitespace.py)

## Collection conformance

XPath 4.0 map constructors can combine explicit entries, sequences of maps and JNodes. A keyed JNode contributes its key and entire value sequence. A root JNode can contribute maps. Computed keys are atomized and duplicate keys use XDM same-key equality, including across numeric types. The same lowering handles `xsl:map`. Across the three QT4 constructor suites, 66 of 98 cases passed on all three targets at `9309ac392`, with 11 failures and 21 skips. [Constructor catalog results](tests/reports/constructors-all.xml) · [Map construction tests](tests/map_constructor.py)

The compiler links XQuery implementations of `fn:parse-uri` and `fn:build-uri` using the standard `fn:uri-structure-record`. Their inputs can arrive at runtime. The compiler reconciles the named record across the application and its linked library. URI handling includes structured path segments, query parameters with repeated values, UNC paths and the standard port and userinfo options. All 122 vendored cases for parsing and rebuilding URIs passed on C, standalone JS and core Wasm at `8dbe65a58`. [Three-target catalog results](tests/reports/uri-records-all.xml) · [URI record tests](tests/uri_records.py)

Named and structural XDM records retain their type annotation in the compiled application. The checked frontend exports field names, sequence types and declaration order. Record coercion validates surplus fields, fills optional fields and recursively converts values. Predicates distinguish ordinary maps, structural records and named records. [Record tests](tests/record_types.py)

Function conversion for typed arrays and maps converts each member, key and value to its declared type, including nested collections. The generated code reuses the original collection until a conversion changes an entry. Keys that become equal during conversion raise `XPTY0004`. `cast` and `castable` use the lexical namespace context for nested QNames, can project a record from a larger map and report `XQDY0137` for duplicate cast keys. A choice that includes a record type can convert an ordinary map on a function call. [Cast tests](tests/composite_cast.py) [Runtime conversion tests](tests/collection_coercion.py)

The two reports cover all 898 cases in the 46 vendored QT4 map and array suites. At `988d3cbff`, 858 cases passed across all three targets, with 16 failures and 24 skips. All 832 prior passes at `c37911613` still passed. Each report identifies the tested revision, gives per-suite totals and lists every failure and skip with its diagnostic. A pass in the three-target report requires the C, standalone JavaScript and core Wasm results to satisfy the catalog assertion. The runner preserves derived string and integer types. For results such as nodes that share a parent, it evaluates the published assertion against the live values in the compiled application and independently in SXML. [C, JS and Wasm](tests/reports/collections-all.xml) · [Standalone JS](tests/reports/collections-js.xml)

```sh
python3 portable/tests/qt4.py --jobs 3 --target all 'map/*' 'array/*' --report build/collections.xml
```

The runner writes the report after each completed suite. For a longer inventory, add `--resume --timeout 60` to the initial run and its retries. A retry checks the Git revision, target, time budget and per-suite case totals. An isolated timeout is recorded as skipped with its diagnostic. A nonzero exit indicates at least one failed case. The compact XML lists failures and skips. Use a JSON report to record the status of each passing case as well.

## Expressions, operators and constructors

At revision `838b4cf28`, standalone JS passed 15,170 cases across all 251 vendored QT4 suites in `prod`, `op`, `xs` and `math`. The remaining cases include 917 failures and 4,080 skips. On the 250 suites shared with the previous run, 4,005 earlier failures and 1,287 earlier skips now pass. Five earlier passes are now recorded as skips by the standalone prolog adapter. This run includes the ternary-conditional suite and uses a 90-second budget per tool invocation. [Expression inventory](tests/reports/expressions-js.xml)

The QT4 XML assertion adapter compares an expected fragment with the live computed result. It checks element and attribute names, prefixes and in-scope bindings unless the fixture permits alternatives, text, comments, processing instructions, and tree depth. An independent XML parser reads the expected fragment. [Adapter](tests/catalog_xml.py) · [Cross-target checks](tests/catalog_xml_cases.py)

## Standard function inventory

The QT4 driver can wrap a standalone XQuery main module with local functions, variables, namespaces and setters such as `declare boundary-space` and `declare default order`. SXML's parser provides the body byte offset, so comments, Unicode text and semicolons inside constructors are preserved. The measurement helpers use private EQNames. A main query can set `argument="Q{uri}local"` on its `query` element to bind the ABI input to one external variable. The remaining external variables use their declared defaults or raise `XPDY0002` when read. The driver uses this binding for its case selector. External declarations requiring additional fixture values and earlier language versions record their reason for skipping. [Driver regression tests](tests/catalog_prologs.py)

At revision `f541c2d04`, standalone JS passed 12,180 of 17,250 cases across all 240 vendored `fn/*` suites. There were 2,789 failures and 2,281 skips. A case-by-case comparison with `d18a35e35` found 264 additional passes and preserved every previous pass. Both inventories used a 90-second budget per tool invocation. The 150 cases for highest, lowest, index-of-substring, insert-separator and unordered also passed on C and core Wasm. [Function inventory](tests/reports/functions-js.xml) · [Three-target selection results](tests/reports/selection-all.xml)

The standalone JavaScript inventory at `90badefef` covers all 250 suites registered in the vendored XSLT catalog. Of 13,867 cases, 4,176 passed, 1,354 failed and 8,337 were skipped. The report records reasons for skips, including unavailable reference results and unsupported fixture environments. [Complete XSLT inventory](tests/reports/stylesheets-js.xml)

A separate run at `822b18df3` exercised exceptions, node operations and regular expression matching across C, JS and Wasm. All targets passed the same 456 cases, 60 failed, and the earlier environment adapter skipped 258. [Three-target report](tests/reports/functions-selected-all.xml)

```sh
python3 portable/tests/qt4.py --target js --jobs 2 --timeout 45 --resume 'fn/*' --report build/functions-js.xml
```

The largest failing suite in the first inventory was `fn:graphemes`. The compiler now evaluates SXML's Unicode 16 UAX #29 boundary rules at build time and emits a reachable transition table. The regular JS catalog adapter passes 918 cases and skips 271. A dedicated input adapter runs all 1,189 published inputs, including XML 1.1 controls, against their expected cluster boundaries on C, standalone JS and core Wasm. [Runtime grapheme tests](tests/graphemes.py)

At revision `f1e7464bc`, 1,158 of 1,475 cases passed on all three targets across 11 function suites covering graphemes, subsequences, iteration, QName parsing, token matching and collation keys. There were 16 failures and 301 skips. [Three-target portability report](tests/reports/functions-portability.xml)

## Durations

The checked frontend represents `xs:duration`, `xs:yearMonthDuration` and `xs:dayTimeDuration` with signed month and nanosecond totals. Their lexical parser and canonical formatter are XQuery functions linked at build time. Constructors, subtype casts, all six component accessors, comparisons and map key equality use these values on C, JS and Wasm. Day-time and year-month durations support addition, subtraction, ratios and aggregation. Multiplication and division by a numeric factor retain the duration subtype. Months round ties toward positive infinity and nanoseconds round ties to even. The lexical parser uses SXML's nanosecond precision and supported range. [Duration definitions](standard/durations.xqm) · [Runtime differential tests](tests/durations.py)

The six component suites pass all 198 cases on each target. Five comparison suites add 257 passes and 124 skips across the same targets. A separate JavaScript run of the arithmetic suites recorded 319 passes, two failures involving the evaluation clock and 126 skips. [Components and comparisons](tests/reports/durations-all.xml) · [Arithmetic](tests/reports/duration-arithmetic-js.xml)

## Dates and times

The compiler preserves timezone presence, signed years and nanosecond precision for all nine XSD Gregorian types, including `xs:dateTimeStamp` and the five partial dates. The lexical parser, Gregorian day number and canonical formatter are ordinary XQuery. Date and time component accessors, `fn:days-in-month`, `fn:dateTime`, type tests, casts and comparisons share that representation. The portable implicit timezone is UTC. Map keys distinguish timezone absence from an explicit zero offset. [Calendar definitions](standard/calendar.xqm) · [Runtime differential tests](tests/calendar_values.py)

A date, time or dateTime can be shifted by the durations permitted for its type, and subtracting two points produces a day-time duration. Month shifts clamp to the last day of a shorter month. The three timezone adjustment functions use the same Gregorian conversion as `fn:unix-dateTime`. The 4.0 dateTime component functions also accept partial dates and return the empty sequence for missing components. [Arithmetic and timezone differential tests](tests/calendar_arithmetic.py)

The 4.0 function conversion rules relabel a duration when its value fits the requested subtype. For example, a function taking `xs:dayTimeDuration` accepts `xs:duration("PT1S")` and rejects `xs:duration("P1M")`. A dateTime with a timezone can also be relabelled as a dateTimeStamp. The recorded standalone JS temporal run at `9eafbfc78` had 1,176 passes, four failures and 31 skips. Two failures involved duration relabelling, two invoked integer picture formatting. [Pinned catalog run](tests/reports/temporal-js.xml) · [Relabelling tests](tests/temporal_coercion.py)

### Evaluation clock

A query using `current-dateTime()`, `current-date()` or `current-time()` sees one UTC instant throughout an evaluation. The generated JS runner samples the platform clock once, including when an evaluation retries with a larger arena. Pass `{now: 0n}` to replay the Unix epoch or `{now: () => milliseconds}` to supply a clock. A clock-aware contract exposes `clock: "unix-milliseconds"` in `interface.json`.

Freestanding C and Wasm callers pass a signed 64-bit Unix-millisecond value as two words to `app_run_at(words, capacity, input, low, high)`. Hosted C11 callers can use the generated header's `app_run_now` convenience function. The library and Wasm module have no clock imports. Calling the raw `app_run` entry without an instant raises `XPDY0002` if the query reads the clock. JS callers can test this path with `{now: null}`. Queries without a reachable clock operation keep their original ABI. [Clock replay tests](tests/evaluation_clock.py)

## Implementing library functions in XQuery

Installed XQuery modules can supply standard functions for both application languages. SXML checks the module. The compiler links the requested overloads and the private functions and constants they call into the application's checked representation before generating C, JS or Wasm. This uses the same optimizer and target emitters as an application query. A stylesheet calls the standard function by its usual name. The application manifest requires no additional entries.

The same mechanism implements XSLT conditional content. A compiler-provided XQuery module defines the two emptiness rules for `xsl:on-empty`, `xsl:on-non-empty` and `xsl:where-populated`. For example, an empty map suppresses an on-empty fallback, while where-populated discards that map. Nested arrays retain their member boundaries when selected. [Conditional content module](standard/conditional-content.xqm) · [Differential tests](tests/conditional_content.py)

The compiled `fn:path` handles XML and JSON nodes, relative origins, lexical or namespace-qualified names and optional sibling indexes. It uses the same XQuery module for map keys, array positions and XML attributes. `fn:type-of` describes built-in atomic annotations and node kinds, and reports the component types of heterogeneous sequences in order of first appearance. Named schema-derived type annotations still require schema-aware lowering. [Path module](standard/paths.xqm) · [Path tests](tests/paths.py) · [Type tests](tests/type_information.py)

Computed namespace nodes can be inspected on their own or added to elements. The compiler checks reserved bindings, conflicting namespace URIs and the position of namespace nodes within constructed content. [Namespace tests](tests/computed_namespaces.py)

The six integer-formatting, clock, duration-conversion and month-length suites at `e6aa4f3cb` had 187 passes on each target, zero failures and 28 skips. The standalone JS path, type, function declaration and variable declaration run at `c0c262c45` had 408 passes, nine failures and 107 skips. [All-target formatting and time report](tests/reports/format-and-time-all.xml) · [Path, type and prolog report](tests/reports/path-types-prologs-js.xml)

The integer picture module implements both arities of `fn:format-integer`. Dynamic pictures select Unicode decimal digits, regular or irregular grouping, radix 2 through 36, alphabetic and Roman numerals, numbered symbols, or English cardinal and ordinal words. Number words use the English localization fallback. [Integer pictures](standard/integer-pictures.xqm) · [Runtime differential tests](tests/integer_pictures.py)

The string module supplies `fn:pad-string` and `fn:trim-space`. All 59 cases in their two catalog suites pass on C, JS and Wasm. The graph module implements `fn:transitive-closure` in XQuery, taking a caller-supplied function and computing reachability in document order across cycles. The linker checks the application and selected XQuery providers in one SXML type registry. A provider can call a supplied callback or return an anonymous function that captures local variables. Function signatures, variance and record identities remain observable across modules. Provider-level global variables remain open. Application modules continue to use the ordinary language frontend. [String definitions](standard/strings.xqm) · [Graph definition](standard/graph.xqm) · [Cross-language tests](tests/standard_modules.py) · [Graph tests](tests/closure_graph.py)

The compiler links an XQuery implementation of both arities of `fn:xml-to-json`. It validates the XML representation, checks escaped keys for duplicates, preserves the lexical precision of numbers, and supports indentation and solidus escaping. The same provider generates C, JS and Wasm. [Provider](standard/json-xml.xqm) · [Runtime tests](tests/xml_to_json.py)

For `fn:json-to-xml`, the JSON reader preserves object member order, duplicates and the original number spelling. A linked XQuery function constructs the untyped document from those values. Supported options include `retain`, `use-first` and `reject` for duplicate keys, escaping, and a caller-supplied fallback. Asking for schema validation raises `FOJS0004` in the current untyped compiler. [Reader](json_values.py) · [Runtime and validation checks](tests/json_to_xml.py)

At revision `2423a07cb`, standalone JS passed 589 of 742 cases across the six computed XML constructor suites and both JSON/XML conversion suites. There were 32 failures and 121 skips. The two conversion suites contributed 186 passes, two failures and 86 skips. Remaining failures in the conversions involve base URI and the catalog's allowance for an `escaped="0"` attribute on a map. Most skipped JSON-to-XML cases request a schema import in their environment. [Results by case](tests/reports/xml-construction-and-json-js.xml)

Direct `static-base-uri()` calls and escaping function items retain the base URI of the module that defines the call or reference. Across all targets, 17 of 18 cases in the static base URI suite passed and one was skipped. [Cross-module test](tests/static_base.py) · [Catalog results](tests/reports/static-base-all.xml)

The updated subtree copy passed 68 of 165 cases in the standalone JS `insn/copy` suite. There were 24 failures and 73 skips. Twelve previous failures passed, including checked cases that distinguish used and unused namespace bindings. [XSLT copy results](tests/reports/namespace-copy-js.xml)

The compiler also links XQuery definitions of `fn:parts-of-dateTime` and `fn:build-dateTime`. Calendar components cross the module boundary as a standard `fn:dateTime-record`. The linker follows dependencies through private functions, constants and referenced type declarations. All 111 QT4 cases passed on C, JS and Wasm at `d18a35e35`. Thirteen runtime inputs also exercise partial dates, timezones and invalid component combinations. [Calendar record tests](tests/calendar_records.py) · [Three-target catalog](tests/reports/calendar-records-all.xml)

All 134 vendored composite cast and castability cases passed on all three targets at `c0f9065d4`. [Composite cast results](tests/reports/composite-casts-all.xml)

Use `python3 portable/tests/xslt40.py "insn/*" --suite "decl/*" --target js --jobs 3 --timeout 90 --report build/stylesheets.xml` to inventory stylesheet suites. The runner reads the suite paths in the vendored XSLT catalog. Use `"*/*"` to select every registered suite and `--resume` to reuse completed suites from the same revision. Each completed suite updates the XML report. The QT4 runner checks atomic permutations with the reference evaluator’s unordered deep equality, which preserves multiplicities.

The XQuery grouping module implements XQuery `group by` and all six XSLT grouping methods. The checked frontend supplies the grouping keys or pattern matches. The generated code preserves first-appearance order, non-grouping variable sequences and the grouping instructions’ lexical collations. The current by-key algorithm scans previous rows and can take quadratic time. [Grouping implementation](standard/grouping.xqm) · [Runtime XQuery tests](tests/flwor_group.py) · [Runtime XSLT tests](tests/grouping.py)

Computed text, attribute, comment and processing-instruction constructors atomize their content and join the atomic strings with spaces. An empty atomized sequence produces no text node. An empty string produces a zero-length, parentless text node. [Constructor tests](tests/constructor_text.py)

Sliding and tumbling FLWOR windows use ordinary XQuery functions over the input sequence and compiler-generated start and end predicates. The library tracks the current, previous and next items, captures the actual boundary positions, and evaluates predicates only at candidate positions. The runtime differential exercises overlapping windows, incomplete windows with `only end`, empty populations and errors in a predicate. [Window implementation](standard/windows.xqm) · [Window tests](tests/flwor_window.py)

`fn:resolve-uri` applies RFC 3986 path merging and dot-segment removal to runtime strings. It preserves raw percent escapes, empty query and fragment delimiters, and the static base URI of a captured function item. The result has XDM type `xs:anyURI`. [URI resolution tests](tests/resolve_uri.py)

At `fff936ddb`, all 49 applicable QT4 URI resolution cases passed across C, JS and Wasm. The remaining case requires the earlier rule for fragment identifiers in base URIs, which changed in 4.0. [URI resolution catalog](tests/reports/resolve-uri-all.xml)

`fn:highest` and `fn:lowest` compute each key once, scan for the extreme key and return the original items tied with it in input order. They share lexicographic key comparison with sorting. Substring positions count Unicode scalars and include overlapping matches. Sequence separators preserve item identity and member boundaries. [Differential tests](tests/extreme_items.py)

The CSV implementation uses ordinary XQuery to read quoted Unicode fields, normalize newlines, select columns, build rows and generate the standard XML document. The returned `fn:parsed-csv-structure-record` contains a typed `get` closure with its own rows and column index. [CSV module](standard/csv.xqm) · [Cross-target closure tests](tests/csv.py)

Constructed and packaged XML carries its originating base URI when the application observes `fn:base-uri`. Copied nodes inherit the destination parent’s base, and nested `xml:base` values resolve in ancestor order. A host-supplied Node tape can add a string field named `baseUri` after the existing fields. Its document row supplies the origin. [Base URI tests](tests/base_uri.py)

The C and Wasm toolchains use `-O2` by default. Set `SXML_APP_OPT_LEVEL=0` for a faster semantic inventory. The three-target XML report records the optimization level and checks it when resuming.

All 294 applicable cases across `parse-csv`, `csv-doc`, `csv-to-xml` and `base-uri` passed on C, standalone JS and core Wasm at `aa7a94cad`. Two cases requested schema validation and one requested an earlier specification. The native compiler optimization level was zero. [Cross-target catalog](tests/reports/csv-and-base-all.xml)

At `c6736ea1b`, the four QT4 suites for matching, tokenization, replacement and matching-segment records recorded 489 passes, 12 failures and 22 skips across all three targets. The compiler can also propagate closed sequences through string casts, concatenation, string joins and Unicode scalar construction. A pattern built using those operations can take the same compiled path as a literal pattern. [Three-target catalog](tests/reports/regex-search-all.xml) · [Constant propagation](static_strings.py)

For statically resolved patterns, `fn:analyze-string` constructs parentless result elements, nested ordinary captures, separate lookahead groups and non-matching text. The XQuery module computes nesting from both capture intervals and the parentheses in the pattern. The stylesheet frontend uses the same search for `xsl:analyze-string` and supplies each substring's context, position, size and capture map. Five runtime trees and five stylesheet inputs were compared with SXML on all three targets. [XML constructors](standard/regex.xqm) · [Runtime regressions](tests/regex_analysis.py)

`fn:regex` checks a statically known pattern and flags at build time. Its seven-field record includes five independently callable anonymous functions. Each method carries the function signature declared by `fn:compiled-regex-record`. Applications can store methods in maps and arrays, select among compiled patterns at evaluation time and pass a replacement callback. [Record lowering](regex_records.py) · [Retained-method tests](tests/regex_records.py)

All 30 compiled-regex record cases passed across C, standalone JS and core Wasm at `ded312eef`. At `d5d277d5d`, the three suites for matches, replace and analyze-string recorded 423 passes, three failures and 28 skips. The XSLT analyze-string instruction suite recorded 43 passes, 17 failures and eight skips across the same targets. [Regex records](tests/reports/regex-records-all.xml) · [Regex functions](tests/reports/regex-analysis-all.xml) · [Stylesheet instruction](tests/reports/regex-stylesheets-all.xml)

The compiler follows configuration operands through local bindings and direct calls across modules. For acyclic calls it generates one function per distinct static configuration and removes those arguments from the residual function signature. Multiple runtime inputs can use each specialization. The runtime test passes 43 configurations through XQuery functions. [Binding-time analysis](static_parameters.py) · [Cross-module tests](tests/static_parameters.py)

A consecutive integer range consumed by `codepoints-to-string` keeps its bounds through an integer-sequence coercion. The generated code checks whether the interval is contained in a permitted XML 1.1 scalar range before it allocates its result. This makes `FOCH0001` catchable even when an endpoint is larger than the address space. [Range lowering](integer_ranges.py) · [Runtime tests](tests/range_strings.py)

`fn:collation` constructs a UCA URI from a runtime options map. The XQuery definition checks option types and enumerations, serializes booleans and omits empty optional values. Eight runtime inputs check the URI and catchable errors against SXML on all three targets. UCA comparison and tailoring remain open. [Collation options](standard/collations.xqm) · [Runtime tests](tests/collation_options.py)

At `d5d277d5d`, all 138 assessed window-clause cases passed across C, standalone JS and core Wasm, and 20 were skipped. The group-by suite recorded 36 passes, one failure for UCA grouping and three skips. [FLWOR group and window catalog](tests/reports/flwor-group-and-window-all.xml)

Stylesheet key lookup builds the checked stylesheet's index once per evaluation, document and key declaration. Repeated lookups retain node identity. A failed build can be retried, and a circular build raises `XTDE0640`. Composite keys use a trie indexed by XDM atomic map keys, so component boundaries and numeric equality survive lookup. [Index lowering](stylesheet_keys.py) · [Runtime tests](tests/stylesheet_keys.py)

At `9be00dc07`, 97 codepoint construction cases, 186 replacement cases and 65 collation-option cases passed on all three targets. The suites also recorded 10 failures and 39 skips. Some collation comparisons permit an unavailable-collation error. The URI-construction tests independently check the option values. [Three-target catalog](tests/reports/specialized-strings-and-options-all.xml)

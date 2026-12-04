# The XML-authored application compiler

`./sxml compile APP` reads the application manifest and emits a freestanding C archive, standalone JavaScript, or core Wasm. From `spikes/applications/query-compile`, with the matching SXML engine and Zig on the path:

```sh
make setup
./sxml compile ../sitemap-link-checker --target all --emit-ir --out build/site-links
```

The shell driver invokes the installed tools and stages artifacts. SXML's existing native parser exposes the source syntax tree. XQuery checks declared layouts, lowers expressions and control flow to word operations, packs build-time constants, and emits the target functions. An XSLT pass resolves symbolic string constants. A C compiler and archiver produce the archive. Zig compiles the same C source to import-free core Wasm for the default interface. The generated artifacts run independently of SXML.

| Pass | Source |
| --- | --- |
| Read the application and expand interface includes | [manifest.xq](manifest.xq) |
| Translate the supported root-template stylesheet profile | [stylesheet.xqm](stylesheet.xqm) |
| Evaluate closed module globals and allocate their words | [static-query.xq](static-query.xq), [constants.xqm](constants.xqm) |
| Translate checked main queries and verify XDM boundary types | [checked.xq](checked.xq), [layout.xqm](layout.xqm) |
| Infer expression layouts and lower library functions | [program.xq](program.xq), [lower.xqm](lower.xqm) |
| Lower sequence iteration, predicates and effective boolean value | [sequence.xqm](sequence.xqm) |
| Specialize binary32 and binary64 expressions to native target arithmetic | [float.xqm](float.xqm) |
| Specialize map tables by key type and select boundary imports | [maps.xqm](maps.xqm), [maps.xml](maps.xml) |
| Construct and compare document trees | [constructors.xqm](constructors.xqm), [constructed-trees.xml](constructed-trees.xml), [node-equality.xml](node-equality.xml) |
| Resolve the constant pool | [resolve-constants.xsl](resolve-constants.xsl) |
| Emit C and JavaScript from word IR | [emit.xqm](emit.xqm) |

Run [the bootstrap regression](tests/bootstrap.sh) with `SXML` and `ZIG` pointing to the installed tools. It places only the required tools on PATH, compiles two versions of a previously unseen application, and executes each on all three targets. It also compiles a checked main query with an external record and rejects an incompatible declared type.

Use `--emit-ir` on a checked main query to inspect the native SXML frontend's checked unit alongside the XQuery compiler's lowered program. The prototype packages, including HTTP/2, DWARF and Code Mode, build through this compiler. Its catalog reports below identify the tested revision and targets. The earlier Python compiler remains available through the separate [compile-reference](../compile-reference) command for comparison. The public compiler has no fallback to it. Dynamic source evaluation is outside the agreed compilation profile.

For string-keyed tables, `map:u32` declares unsigned integer values and `map:seq:u32` allows a sequence per key. The default table lives in the caller's arena. JavaScript returns a native `Map`. A manifest can select a null-prototype object and host-owned boundary handles with `<maps javascript="object" native="host"/>`. For a top-level input map the generated C header declares `app_map_entries`. For a top-level output map it declares `app_map_create`. The same names appear in the Wasm import section and in `interface.json`. Host handles for nested boundary maps remain a reference-only feature. The [map boundary suite](../portable/tests/map_boundary.py) links a C provider and instantiates Wasm with the corresponding imports.

Run `make check-sequences` to build each expression in [the sequence suite](tests/sequences.xml) as a checked main query and a typed library function. XPath expressions also run as stylesheet selects. The suite compares the results with SXML on empty and nonempty external inputs. It covers nested focus, positional predicates, short-circuit quantifiers, branch cardinality, and unsigned integer ranges.

For statically known function items, the XQuery lowerer specializes the function body at its call site with its lexical bindings. This covers inline functions, returned closures with known definitions, named function references, positional callbacks, and left and right folds over a stable accumulator layout. Unknown runtime function identities and escaping function items still need a runtime representation. The sequence suite exercises the same closures in main queries, library functions and stylesheet expressions.

A stylesheet can select a named entry with `initial-template="Q{urn:demo}start"`, declare `xsl:function` helpers, and use conditionals and `xsl:for-each` over the external parameter. These stylesheets become main queries checked by SXML and lowered by the same XQuery passes. [The named entry regression](tests/named-sheet.xsl) also defines a root rule so the test can detect selection of the wrong entry.

The checked operator pass distinguishes a general comparison over pairs of items from an optional singleton value comparison. Named and wildcard XQuery catch clauses can handle division by zero, cardinality errors and statically named application errors. A handler can read and rethrow `$err:code`. The generated contract lists the error numbers and names.

Sequence type tests and treat expressions specialize by the inferred item layout and check the remaining cardinality at runtime. A conditional whose type test has a proven outcome compiles only the selected branch.

The [QT4 sequence report](tests/reports/qt4-sequences-all.xml) records the public XML compiler at revision `fcf40feee`. It includes every failed and skipped case in the selected suites. From the compiler directory at that revision, with SXML and Zig configured, reproduce it using Bash:

```sh
SXML_APP_OPT_LEVEL=0 python3 portable/tests/qt4.py --assert-in-target --jobs 4 --timeout 20 \
  --report /tmp/qt4-sequences.xml \
  fn/{boolean,count,deep-equal,empty,exactly-one,exists,fold-left,fold-right,foot,for-each,for-each-pair,head,one-or-more,reverse,tail,trunk,zero-or-one}
```

A checked main query can expose several external variables through one record. Give each field the local name of its variable and its wire layout. The compiler checks each declared sequence type, and rejects ambiguous local names. String-keyed map literals can infer their value layout from the query. Array members and map entries can contain empty or multi-item sequences of the inferred item type. Dynamic lookup, removal and functional updates preserve the original collection. Invalid array positions raise `err:FOAY0001` in the evaluator.

The same loop lowering handles array and map callbacks. Array callbacks preserve each member's sequence boundary. Map callbacks receive the key, value, and XQuery 4.0 position. The regression suite exercises empty members, positional callbacks, unequal-length array pairs, fold direction, and map filtering. The [collection baseline](tests/reports/qt4-collections-before-callbacks.xml) records 14 QT4 suites at the revision immediately before callback support.

Checked queries and root-template stylesheets can receive a document through the [preorder row interface](../portable/tree.xml). Rows carry node kind, parent, subtree end, local name, namespace URI, and XDM string value. The evaluator validates the tree structure and assigns a stable identity to every row. XQuery specializes each axis and name test. Paths restore document order and remove duplicate identities. A stylesheet with `input="source"` receives the document as its initial focus. Run `make check-navigation` for comparisons with parsed XML, including namespaces, comments, processing instructions, positional reverse axes, separate document identities, and malformed inputs. This adapter also accepts the optional prefix, base URI and ID flag fields, and validates the flag range. The compiler constructs documents, statically named elements and attributes, and text. It copies subtrees with fresh identities, flattens document children, merges adjacent text and checks attribute placement and duplicates. Structural equality compares expanded names, unordered attributes and child content. Typed annotations, namespace fixup and navigation, and general document serialization require further work.

The [QT4 collection report at revision `8d693a4b8`](tests/reports/qt4-collections-all.xml) covers the same 288 cases as the baseline. From the compiler directory use `SXML_APP_OPT_LEVEL=0 python3 portable/tests/qt4.py --assert-in-target --jobs 4 --timeout 20 --report /tmp/qt4-collections.xml array/{get,put,append,subarray,items,filter,for-each} map/{get,put,remove,contains,items,filter,for-each}` under Bash.

For stylesheets using template rules, the driver requests the native SXML stylesheet unit, including match functions, mode tables and built-in rules. XQuery lowers each selected mode to an internal function and uses SXML's rule order. Recursive `apply-templates` calls carry the focus item, position, size, ordinary parameters and tunnel parameters. The compiler infers a result layout for each reachable mode, including recursive calls. Parameter maps can pass through a mode opaquely. Reading arbitrary values out of these maps requires a richer value representation. An initial mode can be selected by expanded QName. `make check-navigation` executes explicit and current modes, priority conflicts resolved by priority, checked atomization and calls to built-in deep-skip rules. It also builds the original [mode application](../examples/checked/modes/app.xml) with its compact element/attribute interface. The adapter constructs document order including attributes before entering the same node evaluator.

The rule compiler accepts named initial templates with a principal source or an absent context. An XQuery pass resolves transitive local stylesheet imports and includes, including manifest-supplied module URIs. The navigation tests include a named observer that returns a boolean from an imported mode that produces strings.

Internally, homogeneous maps also support unsigned integer, boolean, and QName keys. The XQuery compiler specializes the table helpers for the inferred key type. QName equality compares the namespace URI and local name. Prefixes can differ. The public map codec still exposes string keys. The sequence tests exercise replacement, removal, lookup, equality, and enumeration with non-string keys.

The [W3C XSLT 4.0 template report](tests/reports/xslt40-template-rules.xml) records 2 passes, 73 failures and 21 skips at revision `8d693a4b8`. The harness compiles an observing stylesheet together with each test. Its assertions exercise additional features beyond template selection. Reproduce it with both W3C catalogs installed using the following command.

```sh
SXML_APP_OPT_LEVEL=0 python3 portable/tests/xslt40.py insn/apply-templates --suite insn/call-template \
  --target all --jobs 2 --timeout 15 --report /tmp/xslt40-template-rules.xml
```

For internal maps, either target can select a table provider independently. With `<maps internal-native="host-table" internal-javascript="host-table"/>`, native C and Wasm call `app_map_store(words, capacity, entries)` and standalone JS calls `options.maps.store(words, entries)`. The entries vector contains immutable key/value pair offsets. The provider returns an equivalent vector in the same arena and can change the order of the pairs. The evaluator checks the watermark, returned span and count. The provider is trusted to preserve the key/value associations. The interface lists imports only for reachable constructions. The default arena layout needs no provider. Run `make check-map-storage` to link a native provider, exercise all four configurations on JS and Wasm, and verify missing callbacks, invalid spans, and provider errors.

Lookup on homogeneous sequences of maps and arrays supports wildcard lookup and dynamic sequences of keys. The evaluator processes containers in order, then keys in order within each container. Repeated lookups preserve multiplicity. The same sequence machinery implements invocation of arrays and maps and recursive atomization of array members. The differential suite checks all three source entry points and exercises errors with empty operands.

The [lookup and dynamic-call report](tests/reports/qt4-lookups.xml) records the public compiler at revision `d0344c435`. Across the two complete QT4 suites, 81 cases passed on all three targets, 129 failed, and 17 were skipped. Reproduce with `SXML_APP_OPT_LEVEL=0 python3 portable/tests/qt4.py --assert-in-target --jobs 4 --timeout 20 --report /tmp/qt4-lookups.xml prod/Lookup prod/DynamicFunctionCall`.

The compiler handles boolean constructors, boolean casts and castability after array or node atomization. The [cast pass](casts.xqm) distinguishes an invalid lexical value from an operand that raised an error before conversion. The tests exercise empty input, excess cardinality, signed zero, NaN, constructor references and caught errors.

`make check-prototypes` rebuilds the six portable examples, then exercises the streaming HTTP/2 decoder, Code Mode evaluator and source compiler, arena growth and DWARF readers. The tests use the historical component builders and interpreter as independent oracles. Every application artifact under test is built by the public XML compiler.

The XQuery distinctness pass specializes `distinct-values`, `duplicate-values`, `all-equal` and `all-different` for homogeneous atomic inputs. It emits a linear comparison against the first item for `all-equal` and an open-addressed hash table for the other sequence operations. It preserves first or second occurrence order, handles NaNs and signed zero, and compares QNames by expanded name. Strings support codepoint and HTML ASCII case-insensitive collation when selected statically.

The compiler infers a tagged representation when a sequence, array, conditional or map combines booleans, unsigned integers and strings. A mixed item occupies two arena words for the type and payload. Homogeneous inputs retain their specialized layout. Type tests, equality, effective boolean value, boolean casts and primitive comparisons inspect a tag only when its type is uncertain. Map updates can widen both key and value layouts while preserving the original map. In particular, the keys `1`, `true()` and `"1"` remain distinct. Other heterogeneous combinations still need representations.

`fn:apply` invokes a known function item, array or map using the members of its argument array. Extra members are evaluated and ignored as specified in 4.0. Too few members raise `FOAP0001`. The shared function-conversion pass checks arguments and results, atomizes supported operands and promotes integers to floats or doubles, including sequence-valued arguments.

Checked global variables with materialized initializers are evaluated when demanded. The XQuery linker passes a cache to the generated functions that can read one. Each evaluation owns its cache and its principal source. Initializers share node identity across template invocations. An initializer can catch an error in its own body. An error escaping initialization retains its original code and bypasses handlers around the variable reference. A caught error elsewhere can reclaim arena storage down to the last successful initialization. Run `make check-globals` for native SXML comparisons and error-code checks.

The [full XSLT 4.0 catalog baseline](tests/reports/xslt40-catalog-da70feb13.xml) is pinned to `da70feb13`, before global-variable support. Across all 250 catalog suites the public compiler passed 507 cases on all three targets, failed 5,174 and skipped 8,186. The observer compiles alongside the stylesheet. A failure can originate in either. Skips include harness and environment limitations. Reproduce with `SXML_APP_OPT_LEVEL=0 python3 portable/tests/xslt40.py '*' --target all --jobs 2 --timeout 30 --report /tmp/xslt40-catalog.xml`.

The [mixed collection report](tests/reports/qt4-mixed-collections.xml), pinned to `294317918`, records 217 passes, 385 failures and nine skips across 18 QT4 suites. The same 14 map/array suites measured at `8d693a4b8` now have 103 passes, 181 failures and four skips. To reproduce, use the QT4 collection command above with a 30-second timeout and add `fn/{all-equal,all-different,distinct-values,duplicate-values}`.

A stylesheet manifest may supply an atomic static parameter, for example `<static-param name="Q{urn:config}enabled" as="xs:boolean" value="true"/>`. The [XQuery parameter encoder](stylesheet-parameters.xq) supplies expanded names and typed values to SXML's static checker before it processes `use-when` and included modules. Dynamic parameters use the application boundary in automatic input mode. When the manifest selects a principal source or no source, omitted dynamic parameters use their stylesheet defaults. Run `make check-stylesheet-parameters` to exercise these bindings and rejection of ambiguous or malformed declarations.

Sequences can combine nodes with integers, booleans and strings. The XQuery lowerer keeps node identity through branching, copying, type tests and effective boolean value. Atomization distinguishes untyped atomic values from strings. The library frontend also lowers statically named computed node constructors and relative axis steps. Mixed numeric and untyped comparisons still need general dynamic conversion.

String search accepts the Unicode codepoint and HTML ASCII case-insensitive collations. The compiler lowers `contains`, `starts-with`, `ends-with`, `substring-before` and `substring-after` for optional strings. Prefix and suffix comparisons operate on the input views. General searches use Knuth–Morris–Pratt and release the temporary prefix table before returning. Run `make check-string-search` for Unicode, overlapping matches, dynamic collation selection and repeated searches in a fixed arena.

Across seven [XSLT configuration and dispatch suites](tests/reports/xslt40-parameters.xml), the public compiler at `bbbe9321e` passed 67 cases on all targets, failed 263 and skipped 78. The same cases at the full-catalog baseline passed 43, failed 287 and skipped 78.

On the [second full XSLT 4.0 catalog run](tests/reports/xslt40-catalog-24cde3c05.xml), revision `24cde3c05` passed 687 cases, failed 4,994 and skipped 8,186. That is 180 more passes across the same 250 suites as `da70feb13`. These counts precede the work on static parameters, substring search and node set operators.

The [five QT4 string-search suites](tests/reports/qt4-string-search.xml) at `00bc2f34b` passed 161 cases across all targets, failed 126 and skipped 53. Reproduce with `SXML_APP_OPT_LEVEL=0 python3 portable/tests/qt4.py --assert-in-target --jobs 2 --timeout 30 --report /tmp/qt4-search.xml fn/{starts-with,ends-with,contains,substring-before,substring-after}` under Bash.

Union, intersection and difference lower to a two-pointer merge of ordered, unique node references. Already ordered unique operands reuse their underlying vectors. Node identity is preserved across the operations.

The [pure-call specializer](fold.xqm) evaluates selected F&O functions in SXML when the operand values are known. It retains any dynamic checks needed to produce those values. This includes Unicode normalization, casing, translation, URI escaping and constant substring searches with absolute UCA collation URIs. The search backend supports runtime operands for the codepoint and ASCII case-insensitive collations. A folded call with a recognized dynamic error emits that error at the call site, where an enclosing application handler can catch it.

The [complete QT4 union, intersection and difference suites](tests/reports/qt4-node-sets.xml) at `3b632d8e4` passed 106 cases across all targets, failed 123 and skipped 33.

With pure-call specialization and string constructor lowering, the [same five QT4 suites](tests/reports/qt4-string-search-specialized.xml) at `2f63d4361` passed 265 cases, failed 22 and skipped 53. Every executed substring-before and substring-after case passed. Of the remaining failures, 20 use the evaluation clock, one uses `index-of` and one constructs a collation. Runtime UCA collation search remains a separate capability from folding calls with known arguments.

`index-of` and `atomic-equal` lower to comparisons over atomized operands. Index searches return one-based positions and skip incomparable items. Cross-type numeric equality preserves every bit of a binary32 or unsigned boundary word when comparing it to binary64. The distinctness functions and index searches accept either a static or runtime codepoint or HTML ASCII case-insensitive collation.

The four [QT4 atomic equality and distinctness suites](tests/reports/qt4-atomic-equality.xml) at `d4a632420` passed 129 cases across all three targets, failed 210 and skipped 12. Reproduce with `SXML_APP_OPT_LEVEL=0 python3 portable/tests/qt4.py --assert-in-target --jobs 4 --timeout 30 --report /tmp/atomic.xml fn/{atomic-equal,index-of,distinct-values,duplicate-values}` under Bash.

When a reachable expression needs the evaluation clock, the compiler adds `"clock":"unix-milliseconds"` to the interface. The JS host samples once per evaluation and accepts an explicit instant or callback in `options.now`. C and Wasm expose `app_run_at` with the low and high words of signed Unix milliseconds. Hosted C11 callers can use the generated inline `app_run_now`. Calling the freestanding `app_run` without a clock raises XPDY0002 if a clock expression executes. All projections share a snapshot in UTC. Gregorian decomposition, string formatting and value comparisons are defined in XML and XQuery. Run `make check-clock` for replay against native SXML.

The [clock and string-search catalog](tests/reports/qt4-clock-and-search.xml) at `596e2308c` records eight complete QT4 suites. Across all targets, 308 cases passed, 56 failed, and 53 were skipped. The three clock suites account for 42 passes and 35 failures, including gaps in calendar constructors, duration arithmetic and field extraction.

Dynamic `upper-case` and `lower-case` use the case mappings of the SXML build that generated [case-tables.xml](case-tables.xml). Regenerate these data with `sxml xquery compiler/generate-case-tables.xq > compiler/case-tables.xml` when updating SXML's Unicode version. The XSLT linker resolves each requested table into the constant pool. ASCII maps directly. Other codepoints use binary search, with length-prefixed entries for multi-codepoint results. `make check-case-mapping` compares all 1,112,061 XML 1.1 characters against native SXML on each backend.

At `bc8af0c95` the [five string-search and two case conversion suites](tests/reports/qt4-unicode-and-search.xml) passed 332 cases, failed 10, and skipped 55 across the three targets. On the same five search suites measured before the clock and Unicode work, passes increased from 265 to 284 and failures fell from 22 to three. The remaining cases construct a dynamic collation or parse a date to select a collation.

The [complete XSLT40 catalog at 3b632d8e4](tests/reports/xslt40-catalog-3b632d8e4.xml) records 732 passes, 4,948 failures and 8,187 skips across 250 suites. Each pass includes execution on C, standalone JS and Wasm. The report distinguishes compilation and execution failures from cases the test harness could not assess.

The [QT4 codepoint and case conversion report](tests/reports/qt4-codepoints-and-case.xml) at `c66844283` includes all four suites. Across the three backends 181 cases passed, 15 failed and 15 were skipped. All 55 executed upper- and lower-case cases passed. The remaining failures exercise integer ranges, numeric conversion or aggregation in the surrounding expression.

String, NCName, anyURI and untypedAtomic keys preserve their XDM types in `map:keys` and share codepoint equality for lookup, insertion and removal. In heterogeneous collections the tag carries the type and the payload carries the same immutable codepoint vector. URI casts from text collapse XML whitespace.

The [same four atomic equality and distinctness suites at c5d55a1cc](tests/reports/qt4-typed-text-keys.xml) passed 140 cases, failed 199 and skipped 12. The preceding measurement at `d4a632420` passed 129.

Singleton operations share an XQuery lowering for optional arguments. It checks each argument, preserves an empty result when an argument is absent, and invokes the operation once when all are present. Integer ranges, `codepoint-equal`, `dateTime`, and UTC day, month, hour and minute extraction use this lowering.

The [optional-argument QT4 report](tests/reports/qt4-optional-functions.xml) at `cd358b0f4` covers five complete suites. All 36 `codepoint-equal` cases passed. The three evaluation-clock suites passed 50 cases and failed 27. The codepoints-to-string suite passed 88, failed nine and skipped 13.

Stylesheets with sequence constructors such as `xsl:value-of` use SXML's native checked stylesheet unit. The [simple-content pass](simple-content.xml) removes zero-length text nodes, keeps a singleton item, and joins each run of adjacent nonempty text nodes before a separator is applied. Tagged atomic items and non-text nodes delimit runs. The navigation regressions compare empty, singleton, mixed and multi-codepoint runs with the original transformation.

The [select, predicate and position suites](tests/reports/xslt40-simple-content.xml) at `234cc8ea3` passed seven cases, failed 408 and skipped 11, the same totals as at `3b632d8e4`. Lowering simple content removes one compilation failure in these suites. Other operations in the same stylesheets and their observers still prevent additional end-to-end passes.

For XML document input, both generic `node()` and XML-specific `xnode()` axis tests select the applicable XML nodes. A `jnode()` axis test selects none. The navigation suite checks the latter against the equivalent `node()[. instance of jnode()]` predicate because native SXML currently returns XML children for the direct axis test.

The [XSLT type annotation and copy suites](tests/reports/xslt40-as-and-copy.xml) at `0e6679e79` passed 14 cases, failed 183 and skipped 171. The complete suites include validation, node copying, and observer requirements.

A module can raise a statically named application error with `fn:error`. The linker interns expanded error names, retains existing ABI codes, and publishes the mappings in `interface.json`. Standard errors use their local names there and application errors use `Q{uri}local`. Catch clauses distinguish namespaces and support local-name and namespace wildcards. Run `make check-errors` to compare uncaught codes with the generated manifest across all three targets. Reading arbitrary caught values requires further lowering.

The [QT4 error and try/catch suites](tests/reports/qt4-error-handling.xml) at `5d71ded0b` passed 140 cases on all targets, failed 172 and skipped four. The report includes 58 try/catch failures that reach integer `div`, as well as handlers that read the caught error details.

Mixed sequences and maps retain the XDM types of integer, decimal, float and double keys. Map lookups compare their exact represented numeric values, including a shared equivalence class for NaNs and one for signed zero. QName keys compare the URI and local name. The sequence tests exercise type preservation, arithmetic promotion, lookup, update and removal across all three targets. Mixed numeric distinctness hashes in a common binary64 domain and resolves collisions by exact mathematical comparison. Consequently decimal `0.1` and double `0.1` can occupy separate entries while decimal and binary `0.5` share an entry.

Both query frontends lower XQuery 4.0 `finally` clauses. Successful cleanup preserves the body or handler result, including a pending query error. An error raised during cleanup supersedes that result. Nonempty cleanup raises `XQTY0153`. The sequence tests cover all three paths against native SXML.

The [QT4 key and distinctness report](tests/reports/qt4-numeric-keys.xml) at `06689ff9e` passed 208 cases, failed 261 and skipped 14 across nine complete suites. Every passing case ran on all three targets.

Integer `div` on two unsigned boundary words returns an `xs:decimal`. The XML implementation divides to 34 significant digits, rounds half to even, and checks the divisor before returning a result. Signed and wide integers and decimals use canonical decimal digits for addition, subtraction and multiplication. Decimal and IEEE comparisons track whether the exact decimal lies above, below or exactly on its rounded binary64 value. Signed integer and decimal `div`, `idiv` and `mod` share coefficient long division. Decimal quotients use the native default precision and ties-to-even rule, integer quotients truncate toward zero, and remainders retain the dividend’s sign. Runtime arithmetic on two unsigned boundary words still enforces word bounds. Run `make check-decimals` for 388 cross-target quotients, 269 pairs of decimal operands, 10,000-digit division boundaries, and 2,052 float-to-integer conversions.

The [complete XSLT40 catalog at 234cc8ea3](tests/reports/xslt40-catalog-234cc8ea3.xml) passed 762, failed 4,919 and skipped 8,186 cases across 250 suites. That is 30 additional cross-target passes since the preceding full run. The revision predates the decimal and error-handling changes.

At `729644ccb`, the [same QT4 error and try/catch suites](tests/reports/qt4-errors-and-division.xml) passed 189 cases, failed 123 and skipped four. Previously 140 passed. Catch handlers can now read `$err:code`, retain its prefix across nested handlers, and raise it again. Uncaught names continue to use a single host code per expanded QName. The compiler emits the QName table when a handler observes it.

The [QT4 error suites at 1271c8608](tests/reports/qt4-caught-qnames.xml) passed 223 cases on all targets, failed 89 and skipped four. The try/catch suite alone passed 130, up from 48 before division, cleanup and error-name lowering.

`QName`, `parse-QName` and casts to `xs:QName` accept runtime strings. The compiler specializes XML NCName validation to codepoint range tests. When a prefix requires resolution, the generated code uses the namespace bindings at the source expression. Run `make check-qnames` to compare an XSLT template that rebinds the same prefix at three expressions with native SXML.

The [six QT4 QName function suites](tests/reports/qt4-lexical-qnames.xml) at `7d8ab592f` passed 92 cases, failed 21 and skipped 34. All 19 `parse-QName` cases passed. Other suites exercise computed node construction, conversion and node observers.

Computed element and attribute names can be supplied as QName values or strings. The constructor resolves lexical names in its own static context, applies the default element namespace to unprefixed element names, checks reserved names and normalizes `xml:id` values. The QName scope tests cover both checked main queries and library modules.

At `eb5474d94`, the [QT4 QName, computed element and computed attribute suites](tests/reports/qt4-computed-names.xml) passed 155 cases, failed 128 and skipped 13. Node namespace fixup, copying and serialization continue to affect XML result comparisons.

The argument parser, sitemap checker, citations, HTTP/2, DWARF and Code Mode packages can be compiled by directory. Each root manifest references its typed interface and source relative to its own location. The Code Mode demo loads the generic Wasm artifact. Its trusted host supplies data and mediates tool requests. `make check` builds the actual Code Mode package with Python absent from PATH and runs its deployment example and authorization checks.

The first [complete QT4 run](tests/reports/qt4-catalog-da70feb13.xml) covered all 737 vendored suites at `da70feb13`. It passed 5,916 cases, failed 30,226 and skipped 11,171. The [complete XSLT run at 7421b9f80](tests/reports/xslt40-catalog-7421b9f80.xml) passed 789 cases, failed 4,892 and skipped 8,186 across 250 suites. Each report records the reason for every failure and skip. Both runs tested C, standalone JS and core Wasm.

At `a3e23ea44`, the [seven arithmetic and translation suites](tests/reports/qt4-wide-integer-arithmetic.xml) passed 348 cases, failed 449 and skipped 28. Those suites passed 108 cases at the first full QT4 baseline. The later compiler implements dynamic Unicode translation, lowers floating-point floor and ceiling to JavaScript Math operations and Wasm instructions, and includes a freestanding fallback for C. It preserves the signed result of a floating-point operation that rounds to zero. Signed integer ranges follow the native engine's 64-bit endpoint limit.

The [floating-point parser](radix.xqm) lowers runtime strings, decimals and wide integers to correctly rounded binary32 or binary64. Short inputs use one native IEEE multiply or divide when both operands are exactly representable. The [limb operations](radix.xml) handle longer coefficients, subnormals and rounding ties. The caller can use casts, castability tests or `fn:number`. Run `make check-float-lexical` for lexical and midpoint comparisons across C, JS and Wasm.


The [IEEE formatter](ieee-text.xqm) uses the two exact rounding midpoints to compute the shortest nearest decimal that round-trips to the source precision. Binary32 uses its own interval, including when its value has an exact binary64 representation. `fn:string` selects ordinary or exponential notation, preserves negative zero and spells nonfinite values. Casting to `xs:decimal` uses the same digits, emits an ordinary decimal and raises `FOCA0002` for nonfinite operands. Run `make check-float-text` to compare 2,518 inputs across all targets with SXML. Ordinary builds link the reachable word functions and their constants before emission. A custom `--pass` can still reference the full word library.

Literal `fn:doc` and `fn:doc-available` references resolve against the source module's static base URI. A manifest `resource` can map the logical URI to a local XML file. The XQuery linker parses each referenced document at build time and packs its nodes into the constant pool. Repeated reads of one URI share node identity. Two logical URIs that name the same source file have distinct roots. The compiled targets can navigate the tree, recover its logical document URI and catch a closed resource's lookup error without opening a file. Runtime-selected document URIs still require further lowering. Run `make check-documents` to exercise a checked query, a library and a stylesheet after removing the packaged files.

When document options are statically known, the compiler passes them to SXML's document loader during compilation. It preserves the processor's document identity across equivalent option maps, distinct trees for different stripping policies, and the XDM error when an option is invalid. The [ten-suite QT4 report](tests/reports/qt4-packaged-documents.xml) at `a9ac38fa5` predates support for option maps and records 366 passes, 306 failures and 98 skips on C, JS and Wasm. The same suites passed 16 cases at the first full baseline. All 44 `fn:translate` cases passed.

Library queries can construct elements directly with literal XML syntax. The parser bridge exports the decoded text of attribute fragments, element text and CDATA. The XQuery pass resolves nested namespace bindings, uses the module boundary-space policy, and preserves the boundary between adjacent enclosed expressions. The checked frontend follows the same enclosed-expression convention. For example, `<r>{1}{(2,3)}</r>` has the string value `12 3`. Constructor and focus regressions run through `make check-sequences`.

At `e9ccd3dd9`, the [document and node-function report](tests/reports/qt4-document-options.xml) passed 137 cases, failed 27 and skipped 89. `fn:doc` passed 29 cases and `fn:doc-available` passed 30. The preceding report recorded 16 and 14 respectively.

The [full XSLT40 run at 7aec92451](tests/reports/xslt40-catalog-7aec92451.xml) passed 818, failed 4,862 and skipped 8,187 of 13,867 cases across 250 suites. The preceding full run passed 789. This checkpoint predates sealed document resources and enclosed-expression fixes.

The [QT4 direct-constructor and focus run](tests/reports/qt4-direct-constructors.xml) at `a1332cdad` passed 291 cases on all three targets, failed 176 and skipped 63 across seven suites. The report includes each failed or skipped case and its diagnostic.

Floating-point `idiv` computes the integer quotient of the represented binary values, including a quotient too large for binary64. The [XQuery lowering](binary-division.xqm) uses exact power-of-two scaling and subtraction. For `mod` the JavaScript backend selects the native remainder operator. Freestanding C and core Wasm generate the scaling loop and require no math-library imports. `make check-decimals` compares both operations for 384 runtime operand pairs in binary32 and binary64, including infinities, signed zeros and subnormals.

The [QT4 division report](tests/reports/qt4-division.xml) at `db085c3d0` passed 266 of 416 cases across C, standalone JavaScript and Wasm. The first complete QT4 baseline passed 42 of these cases. All three operator suites ran with no skips. Many of the remaining 150 failures involve constructors for derived integer types.

The [QT4 array report](tests/reports/qt4-array-edits.xml) at `e082e820a` passed 98 of 134 cases across nine suites on all three targets, up from 23 at the first complete QT4 baseline. It includes immutable array edits, split/join, recursive flattening, and signed and wide indexes. Errors identify the remaining gaps, including arrays with mixed atomic and array-valued members.

The [XQuery map merge pass](merge.xqm) implements `map:entries` and string-valued duplicate policies for `map:merge`. A hash index checks XDM key equality, and each combined key collects its input values in order. The generated program can read the policy from an application input. Both operations honor the manifest’s internal map storage choice. Function-valued duplicate policies need further lowering.

The [QT4 map assembly report](tests/reports/qt4-map-assembly.xml) at `246898e96` passed 84 cases, failed 47 and skipped two across five suites. Entry enumeration passed 15 of 17. The larger test that assembles 500,000 entries exceeded the test runner’s arena. The report predates three-argument array and map lookups.

The [collection type-test lowering](collection-types.xqm) checks map key types, value occurrences, array members and nested collection types for `instance of` and `treat as`. Checked XQuery and XSLT resolve the native engine’s type IDs before generating the test. Library modules obtain the same description from their syntax tree. A statically sufficient layout eliminates the corresponding runtime walk.

The [QT4 collection type and lookup run](tests/reports/qt4-collection-types.xml) at `4cc3cf3a1` passed 127 cases, failed 29 and skipped two across six suites. The `map:merge` suite passed 36 cases, up from 20 before nested map and array type tests. Three-argument lookups distinguish an absent key or position from a present empty member.

Hex and Base64 binary values retain separate XDM types and share an immutable vector of octets. The [XQuery codec](binary.xqm) emits lexical validation and canonical formatting for runtime values. The XSLT linker assigns closed byte vectors to the constant pool. `make check-binary` checks both codecs against independent encoders, including NUL and all high bytes, and compares malformed spellings with native SXML.

The [QT4 binary report](tests/reports/qt4-binary.xml) at `cca9bc38c` records 232 passes, 20 failures and 26 skips across the eight binary constructor and comparison suites. All 40 Base64 constructor cases passed on C, JavaScript and Wasm. The accompanying map lookup suite passed 36 cases, failed six and skipped one.

The [full XSLT40 run at a1332cdad](tests/reports/xslt40-catalog-a1332cdad.xml) covered 13,867 cases across all 250 suites on C, JavaScript and Wasm. It passed 851 cases, failed 4,830 and skipped 8,186. This revision predates the array, map and binary work above.

The [comparison pass](operators.xqm) atomizes array members and checks pairs in input order for general comparisons. It casts untyped atomic values using the other operand’s primitive type, including binary values, booleans and QNames in the expression’s namespace scope. Numeric comparisons try the primitive numeric type before the XPath 4.0 double fallback. Value comparisons treat untyped values as strings. Temporal casts from untyped inputs still need lowering.

The [QT4 comparison report](tests/reports/qt4-general-comparisons.xml) at `3f8d9d2c6` passed 811, failed 94 and skipped 252 across 12 suites on all three targets. The general less-than-or-equal suite passed all 76 assessed cases. The four binary ordering suites each gained both the untyped conversion case and the incompatible string case.

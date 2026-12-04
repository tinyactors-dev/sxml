# Code Mode with the XML application compiler

Give the evaluator guest source and a data value. It returns a result, a failure, or a request for a named tool. Only the host can dispatch the request. The compiled XQuery evaluator returns its continuation as typed data. The trusted host keeps that data between calls and supplies a matching ticket when it resumes the guest.

## Try it

From this directory, run `make build` with SXML, a C17 compiler, an archiver and Zig on the path. The demo runs the resulting core Wasm module with Node 24.

```sh
node demo.mjs
node demo.mjs fixed
node demo.mjs --initial-memory-mib 2 --max-memory-mib 8
node demo.mjs --program - --input '{"teams":[{"name":"search"},{"name":"billing"}]}' <<'GUEST'
return input.teams.map(t => t.name);
GUEST
```

The [deployment program](examples/deployments.guest) is the example from the launch post. On release `r17`, the trace includes `listDeployments` and `getOwners` and the result identifies billing/payments and queue/platform. On `fixed`, the result is empty and the trace contains only `listDeployments`. Each example runs in a fresh instance of the same compiled evaluator. The demo uses local fixture tools.

## Rebuild and check

The prototype command builds the C archive, standalone JavaScript and core Wasm from the same [application manifest](application.xml). The demo reads its Wasm module and generated boundary adapter from `build/compiled`.

```sh
../query-compile/sxml compile . --target all --out build/compiled
make check
```

The checks execute the deployment program and a denied tool request on the generated JS and Wasm evaluators. The compiler bootstrap also builds this package with Python absent from its tool path.

## What you author

| Source | Responsibility |
|---|---|
| [app.xml](app.xml) | Select the language sources, input binding and immutable constants. |
| [guest.ixml](guest.ixml) | Define the guest syntax, lexical leaves and the tree seen by the stylesheet. |
| [lower.xsl](lower.xsl) | Give each construct its meaning in a structured stack instruction vocabulary. For example, a filter evaluates its receiver, binds each item, evaluates the predicate, and keeps matching items. |
| [control.xqm](control.xqm) | Define the evaluator's phase changes for start, effect, grant, denial and return. |
| [demo.mjs](demo.mjs) | Supply the application's trusted tool catalog, argument and response validators, caller authorization and implementations. |

The [source generator](portable/source/generate.xq) reads the iXML grammar and stylesheet, and specializes the guest parser and instruction lowering. The [evaluator](portable/evaluator/evaluator.xqm) implements the instruction semantics in XQuery. The [generic compiler](../query-compile/compiler/README.md) lowers that query through the same passes used by HTTP/2 and DWARF.

## Embed the compiled application

```js
import {createRunner} from "./build/compiled/app.mjs";
import {execute} from "./portable/host.mjs";

const module = new WebAssembly.Module(wasmBytes);
const runner = createRunner({initialMemoryMiB: 2, maxMemoryMiB: 8},
                            new WebAssembly.Instance(module, {}));
const event = await execute(runner, guestSource, input, {tools, authorize});
```

For standalone JS, call `createRunner` with the memory options alone. Each call accepts a source or continuation and returns a typed session record. The host adapter validates requests and responses and asks the supplied authorization function before dispatch. The default denies requests. The 2–8 MiB parameter bounds the evaluation arena. JavaScript objects held by the host, including the continuation, use host memory.

## Reference implementation

The earlier [C interpreter](../query-compile/machine/machine.c) and [Python compiler](../query-compile/machine/build.py) provide an independent oracle. Run `make check-reference` for the original machine ABI. The limits and tests below describe that implementation. The [cross-target prototype suite](../query-compile/portable/tests/checked_stateful.py) compares its guest behavior with the XML-compiled application.

### Reference isolation and limits

The guest supplies source and data. The embedder supplies a trusted, prebuilt evaluator and tool handlers. The artifact has zero imports, including WASI. Its linear memory starts at **2 MiB** and the Wasm engine enforces an absolute ceiling of **8 MiB**. Each invocation gets its own instance. Parsing, dispatch, bulk comparisons, collection construction and message encoding consume fuel. Fuel and the request quota survive every suspension.

| Limit | Value |
|---|---|
| Linear memory | 2 MiB default initial size and cap, configurable through 8 MiB |
| Guest source | 8 KiB |
| Scratch port | 16 KiB, shared by source and input on start |
| Fuel | 250,000 default, 2,000,000 maximum |
| Requests | 8 default, 64 maximum |
| Input/output nesting | 48 |
| Instruction slots | 4,096 |
| Lexical slots | 256 |
| Immutable value storage | Values, collection entries and string bytes share the space above the fixed runtime structures and stack |

Pass `initialMemoryMiB` and `maxMemoryMiB` to `start` or `execute`. Both accept values from 2 through 8 in 64 KiB steps (0.0625 MiB). The initial size defaults to 2 and the cap defaults to the chosen initial size. Setting only `maxMemoryMiB: 8` allows growth on demand. Setting both to 4 provisions a fixed 4 MiB session. The VM checks its session cap on each allocation and returns a terminal `limit` error if the allocation cannot fit. Read `session.memoryBytes` for current linear memory size, including while a request is pending.

Raw ABI callers can configure the instance before `start` with `configure_memory(initialPages, maxPages)`, using 64 KiB pages (32–128). It returns 0 on success or -1 on rejection. The existing four-argument `start` uses the 2 MiB default when called directly. Hosts that access exported memory must obtain fresh JavaScript views after entering Wasm, since growth detaches old buffers.

An exhausted quota fails the invocation. Immutable arrays use copying and the arena lasts for one invocation. Long repeated appends can exhaust storage before fuel. Budget measures abstract work rather than elapsed wall time. The embedder controls tenant isolation, handler timeouts, concurrent sessions, upstream response sizes and which data is safe to release. This prototype has had functional and boundary testing; it has not had an independent security audit.

### Reference language and compiler scope

The grammar admits the example's `const` and `let`, assignments, blocks, `if`, `while`, `for … of`, returns, equality, lazy nullish fallback, collection projections and filters, deduplication, record and list construction, indexing and tool awaits. The candidate language uses deterministic semantics with boolean conditions and immutable records/lists. Missing fields yield null. Guest identifiers and source string literals use ASCII. Input and tool data can contain Unicode. General ECMAScript, closures as first-class values and JavaScript coercion are outside the profile.

The grammar backend handles ASCII literals and character classes, hidden rules, grouping, ordered alternatives, repetition and option. It rejects left recursion and nullable repetitions. Alternatives use ordered local choice. Grammars that depend on general iXML ambiguity resolution or later backtracking require another backend. The stylesheet profile admits named element matches, immediate-child selections, lexical captures, `apply-templates`, `for-each` and structured machine operations. Reference tests also run the original grammar and stylesheet through SXML itself and validate the resulting [instruction vocabulary](../query-compile/machine/code.xsd).

### Reference tests

[Runtime tests](test.mjs) cover the two deployment branches, two concurrent continuations, repeated/stale/foreign replies, default denial, argument and response checks, persistent fuel, request and memory quotas, raw ABI validation, Unicode and nested suspensions. They also compare results to independently computed expectations on generated records and run previously unseen guest sources in one compiled module.

[Build tests](tests/build.py) change the grammar, change a stylesheet operation, and change the XQuery control rule. Each edit changes the resulting Wasm behavior. An invalid capability transition is rejected at build time. The final test compiles a separate postfix language with a different grammar and stylesheet using the same backend.

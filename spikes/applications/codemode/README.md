# Code Mode with an import-free Wasm evaluator

Give the evaluator guest source and a data value. It returns a result, a failure, or a request for a named tool. Only the host can dispatch the request. The program counter, lexical slots, iterators, partial results and remaining fuel stay inside the same Wasm instance until the host resumes it.

## Try it

Run from `/workspace/scratch/codemode` with Node 24. The prebuilt module needs no packages or network access.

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

The build uses Python 3, SXML and Zig 0.14.1 as a freestanding C-to-Wasm toolchain. The tests also use Node 24. On the shared machine:

```sh
cd /workspace/scratch/codemode
source /tmp/sxml-boundary-env
export SXML=/tmp/sxml-qspec-build/apps/sxml
make check
```

With those tools on PATH, `make check` is sufficient. The underlying build command is:

```sh
../query-compile/compile app.xml --target wasm --out build
```

## What you author

| Source | Responsibility |
|---|---|
| [app.xml](app.xml) | Select the language sources, input binding and immutable constants. |
| [guest.ixml](guest.ixml) | Define the guest syntax, lexical leaves and the tree seen by the stylesheet. |
| [lower.xsl](lower.xsl) | Give each construct its meaning in a structured stack instruction vocabulary. For example, a filter evaluates its receiver, binds each item, evaluates the predicate, and keeps matching items. |
| [control.xqm](control.xqm) | Define the evaluator's phase changes for start, effect, grant, denial and return. |
| [demo.mjs](demo.mjs) | Supply the application's trusted tool catalog, argument and response validators, caller authorization and implementations. |

The reusable backend has no deployment or ownership operations. It reads iXML's grammar tree from SXML, specializes a named-template subset of XSLT into a lowering function, and evaluates the real XQuery control function for all 25 phase/signal combinations. It validates the transition table against a schema and checks that every effectful transition respects the core capability protocol. The output specializes a freestanding C machine and compiles it to core Wasm. Its parser tables, generated lowering function and transition table are available next to [machine.wasm](build/machine.wasm).

At run time, parsing and program lowering both happen inside Wasm. Syntax nodes occupy a bounded flat array. Generated instructions refer to lexical slots and instruction offsets. The runtime keeps immutable values, a value stack and iterator frames. An `await` can occur inside an expression or a collection traversal. A successful resume pushes a typed value and continues at the following instruction.

The [machine backend](../query-compile/machine/machine.c) supplies the value representation, metering, parser engine, instruction semantics and ABI. The [build driver](../query-compile/machine/build.py) implements the supported grammar and stylesheet profiles. Applications in this profile supply no C. This is a staged compiler plus a handwritten reusable VM. The production SXML CLI and general XQuery/XSLT compilation remain separate work.

## Embed it

```js
import {execute, loadMachine} from "../query-compile/machine/host.mjs";

const module = loadMachine(wasmBytes);
const result = await execute(module, guestSource, input, {
  tools,                       // Map of name -> {accepts, run, returns}
  authorize: request => policy(principal, request.name, request.args),
  initialMemoryMiB: 2,
  maxMemoryMiB: 8,
  fuel: 250_000,
  requests: 8
});
```

Tool authorization defaults to deny. Both validators must return boolean true. The broker supplies frozen decoded arguments, dispatches only after authorization, validates the response, and resumes only the outstanding request. Use the lower-level `start` API to decide interactively. It returns `{session, event}`. A request event carries its name, arguments, ticket and remaining fuel. Call `session.resume(event, value)` or `session.deny(event)`. Request objects are bound to their session and can be consumed once. Done and failed events are terminal.

Boundary values are null, booleans, unsigned 32-bit integers, Unicode strings, arrays and string-keyed records. Records have no prototype or executable members. The raw ABI uses tags and length-prefixed values in a bounded scratch port. Wasm validates message framing, UTF-8, collection sizes and depth. Only a trusted embedder receives the memory export.

## Isolation and limits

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

## Language and compiler scope

The grammar admits the example's `const` and `let`, assignments, blocks, `if`, `while`, `for … of`, returns, equality, lazy nullish fallback, collection projections and filters, deduplication, record and list construction, indexing and tool awaits. The candidate language uses deterministic semantics with boolean conditions and immutable records/lists. Missing fields yield null. Guest identifiers and source string literals use ASCII. Input and tool data can contain Unicode. General ECMAScript, closures as first-class values and JavaScript coercion are outside the profile.

The grammar backend handles ASCII literals and character classes, hidden rules, grouping, ordered alternatives, repetition and option. It rejects left recursion and nullable repetitions. Alternatives use ordered local choice. Grammars that depend on general iXML ambiguity resolution or later backtracking require another backend. The stylesheet profile admits named element matches, immediate-child selections, lexical captures, `apply-templates`, `for-each` and structured machine operations. Reference tests also run the original grammar and stylesheet through SXML itself and validate the resulting [instruction vocabulary](../query-compile/machine/code.xsd).

## Evidence

[Runtime tests](test.mjs) cover the two deployment branches, two concurrent continuations, repeated/stale/foreign replies, default denial, argument and response checks, persistent fuel, request and memory quotas, raw ABI validation, Unicode and nested suspensions. They also compare results to independently computed expectations on generated records and run previously unseen guest sources in one compiled module.

[Build tests](tests/build.py) change the grammar, change a stylesheet operation, and change the XQuery control rule. Each edit changes the resulting Wasm behavior. An invalid capability transition is rejected at build time. The final test compiles a separate postfix language with a different grammar and stylesheet using the same backend.

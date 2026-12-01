# C bootstrap experiment

The goal is to rebuild SXML's C library and CLI with a compiler written
in iXML, XQuery, and XSLT, then use the rebuilt binary to repeat the build.

The first target is x86-64 Linux. The system preprocessor expands headers
and macros. SXML parses the resulting C and resolves its types, then emits
LLVM IR. The existing LLVM backend, assembler, linker, and C runtime
provide native code and linking.

## 1 December 2026 · Starting the experiment

The typedef prototype resolved the same C token sequence as a declaration
or multiplication according to its scope. The next milestone is a complete
SXML translation unit, a native object emitted from our IR, and a mixed
build that exercises it. Each milestone will name the source files and
the checks that passed.

## 1 December 2026 · First translation unit

The compiler built `src/version.c` from its complete preprocessed C,
including the declaration from its header. iXML parsed the function and
its adjacent string literals, XQuery built the IR, and XSLT emitted LLVM
IR. The LLVM backend made the object, which replaced the original object
in the SXML archive.

The resulting CLI reported version `0.4.0` and evaluated
`sum(1 to 5)` to `15`. It also ran the compiler again. The replacement
object and the two mixed CLI executables matched byte for byte. The rest
of each executable still came from the ordinary build.

## 1 December 2026 · Status and calendar arithmetic

The mixed build now replaces three objects. `src/status.c` exercises
enum constants, switch dispatch, short-circuit evaluation, and a
two-field struct returned in registers. `src/calendar.c` adds calls,
loops, compound literals, array access, and structs large enough for
the x86-64 System V ABI to pass and return through memory.

The replacement objects passed SXML's status and date-formatting tests.
A separate C caller compared calendar results from the ordinary and
mixed archives on 41,238 day numbers. All 206,190 lines matched.
The rebuilt CLI then compiled the same sources again. The calendar
object and the two mixed CLI executables matched byte for byte.

## 1 December 2026 · Text output and sorting

The compiler added `src/text_form.c` and `src/sort.c`. These units
exercise pointer arithmetic, stack arrays, `sizeof`, and the ABI for
passing small structs in registers. The sort also makes indirect calls
to a C comparator and calls the system `memcpy`.

The mixed build passed the status, date-formatting, and IR suites. An
independently compiled caller compared the replacement sorter with
`qsort` for every array length from 0 to 257. The elements span several
swap chunks, and the callback crosses the compiler boundary. The query
plan printed by the mixed CLI matched the ordinary CLI. The rebuilt
CLI compiled all five units again with byte-identical objects.

## 1 December 2026 · Clean mixed build and memory management

A fresh CMake build routed the five selected units through SXML and
built the remaining objects with the ordinary compiler. CTest reported
511 passes and two skipped language bindings. The compiler launcher
records which units used SXML and stops the build if any of them fail.

The next mixed build added `src/allocator.c` and `src/memory.c`.
It exercised static function-pointer tables, opaque struct tags,
alignment, and checked arithmetic using LLVM overflow intrinsics.
All 33 memory tests passed, including allocation-failure cases.
The rebuilt CLI compiled all seven selected units again. All seven
objects and the final mixed executables matched byte for byte.

## 1 December 2026 · XML segmentation and text encoding

The clean build with seven replacement units finished with 511 tests
passed and two skipped. The next mixed build added `src/xml_segment.c`
and `src/text_decoding.c`. The latter handles the text decoding that
the compiler itself uses to read its source and grammar.

These units brought in union layout, static assertions, switch
fall-through, and ABI packing for small integer structs with mixed field
sizes. The XML, XPath, binary, and memory suites passed with all nine
objects installed. The CLI then rebuilt all nine units. The resulting
objects and executables matched the first mixed build byte for byte.

## 1 December 2026 · The XML and JSON grammar objects

The compiler built the generated JSON and XML parsers and the
hand-written XML scanner. The XML parser alone is more than 14,000
lines of C. Its initializer tables exercised sparse array designators,
integer union storage, string escapes, and references to external
scanner functions. The compiler assembled the tables from the C source
and lowered the generated lexer states with ordinary branches and labels.

The mixed CLI used these objects to read its own XML intermediates.
The XML, iXML, JSON, and XPath suites passed. The CLI then rebuilt all
twelve selected units, including both parser tables and the scanner.
Every object and the resulting mixed executable matched byte for byte.

## 1 December 2026 · All seven bundled grammars

The clean twelve-unit build passed 511 tests, with two skipped. The
next mixed build linked 32 replacement objects. SXML compiled all
seven bundled grammar parsers and their existing scanners. That
included the generated XQuery parser at more than 573,000 lines of C,
the Earley engine that runs the iXML grammar, and the XQuery entry point
that runs the compiler's lowering pass.

The resulting CLI evaluated XQuery successfully. The XQuery, iXML,
XPath, XML, XSLT, hash, and EXI header suites passed with all 32 objects
installed. The remaining C objects in this build still came from Clang.

A fresh CMake build then compiled the same 32 units through SXML from
an empty build directory. The launcher reported each of the 32 source
paths. The full test run passed 511 tests and skipped two.

## 1 December 2026 · The front end inside the bootstrap

The next mixed CLI linked 53 replacement objects. The new objects
included the iXML front end, the handwritten XPath and XQuery parsers,
the XML tree arena, and the CLI entry point. They exercised external
object references, tagged enums, anonymous unions, and `for` loops
whose initializer can be an assignment.

The iXML, XPath, XQuery, XML, XSLT, serialization, and hash suites
passed against this mix. The CLI parsed a document and summed the
values of two elements in an XQuery smoke test. The next check is to
repeat a clean build with the larger group of objects.

## 1 December 2026 · A clean build with 141 replacement units

A build from an empty CMake directory ran 141 translation units through
SXML and passed 511 tests, with two skipped. A larger mixed build then
linked 184 replacement objects and passed focused tests for the query
and XML front ends, XSLT, serialization, EXI, and the evaluator.

The earlier 32-unit CLI also rebuilt all 32 of its replacement objects.
Those objects and the resulting executable matched byte for byte,
including the generated XQuery parser. The build still uses ordinary
C objects for the units outside each selected set.

## 1 December 2026 · All 273 first-party translation units produced objects

The 251-unit mixed build passed focused tests that included XML, XPath,
XQuery, XSLT, schema validation, EXI, and the evaluator. It included
the CLI platform sources and the twelve generated registry units.

All 273 first-party production translation units have now produced
objects through the compiler at least once. The last group included
the main evaluator, the register VM compiler, and XQuery static
analysis. An independently compiled C caller also checked eight
calling paths across 1,001 inputs, including mixed integer and
floating-point structs and a call that exhausts the SSE registers.

A clean build is now running with a launcher that errors if any
first-party production unit would go through the ordinary C compiler.
The platform libraries, bundled third-party dependencies, and test
executables use the ordinary toolchain.

## 1 December 2026 · The rebuilt evaluator runs its own compiler

A CLI linked from all 273 replacement objects passed focused suites
and ran the bootstrap compiler on five sources, including
`src/ixml.c` and `src/evaluator.c`. It linked those outputs into
another working CLI.

The full suite for the 251-unit build caught an initializer bug.
When a field initializer passed the address of another field to a
function, the compiler's final aggregate store overwrote the function's
write. The compiler now initializes the destination before evaluating
an initializer that references its own object, then stores the fields
individually. The XML whitespace case and all 28 cases in its function
library suite passed after recompiling the affected unit.

## 1 December 2026 · A complete first build

CMake built the CLI from an empty directory with the strict launcher.
The build log accounts for every one of the 273 first-party production
source paths. An XQuery scan of the intermediate syntax trees identified
two units affected by the initializer fix. After recompiling those units,
the rebuilt CLI kept the text under `xml:space="preserve"`.

That executable is now running the compiler in a second empty build
directory. The next checks are the second build's source list, its
executable, and the full test suite.

## 1 December 2026 · The corrected build passes the full suite

The corrected 273-unit CMake build passed 511 tests and skipped two.
It also produced the same executable as the one running the second
build. The full run includes the test for whitespace under
`xml:space="preserve"` that exposed the initializer bug.

## 1 December 2026 · SXML rebuilds itself

The corrected CLI ran the compiler in a second empty CMake directory.
The strict launcher recorded all 273 first-party translation units
again. Each object and the linked CLI matched the corrected first build
byte for byte.

The experiment covers the SXML library, CLI, bundled first-party
grammars, and generated registries on x86-64 Linux. Clang provides the
preprocessor and LLVM backend. The compiler source and commands for
repeating the build are in `spikes/c-bootstrap`.

The second build also passed 511 tests and skipped the two
platform-specific bindings tests.

## 1 December 2026 · Compilation baseline

These are median wall-clock times for three serial source-to-object
builds on an x86-64 Xeon Platinum 8370C with Clang 22.1.8. Each run
starts fresh compiler processes with warm filesystem caches. SXML runs
on the second-stage executable and emits LLVM at `-O0`. Clang compiles
the same C source with each optimization level shown. The timings
include preprocessing and object writes and exclude linking.

| Translation unit | Clang `-O0` | Clang `-O3` | SXML `-O0` | SXML ÷ Clang `-O0` |
| --- | ---: | ---: | ---: | ---: |
| `src/version.c` | 30 ms | 38 ms | 254 ms | 8.4× |
| `src/memory.c` | 49 ms | 109 ms | 1.21 s | 25× |
| `src/ixml_earley.c` | 91 ms | 490 ms | 6.21 s | 68× |
| `src/xpath_parse.c` | 84 ms | 355 ms | 6.04 s | 72× |
| `grammars/xml/src/parser.c` | 135 ms | 196 ms | 45.45 s | 336× |

For the generated XML parser, iXML parsing took 4.02 s, XQuery
lowering 39.62 s, and XSLT emission 1.64 s. The LLVM backend took
86 ms. Lowering accounts for about 87% of the compile on this file.
At the other end, the 110-byte preprocessed version unit spends
152 ms in the lowering subprocess. That is a useful estimate of
the fixed cost for tiny jobs.

Run the comparison with `spikes/c-bootstrap/benchmark.py`, which
reports the per-run measurements as JSON.

## 1 December 2026 · Speed of the generated code

Callgrind 3.24.0 counted native instructions across three verified
evaluations per workload. The measured region includes evaluation and
result release. Fixture creation, compilation, warm-up, and verification
happen outside it. Each variant links the same benchmark driver, host shim,
and third-party archives. Clang rebuilds the same first-party library and
grammar sources. The optimized SXML variant sends the already-emitted LLVM
IR through the LLVM backend with `-O2`.

| Workload | SXML default `-O0` | Clang `-O0` | Clang `-O3` | SXML IR at `-O2` | SXML IR at `-O3` |
| --- | ---: | ---: | ---: | ---: | ---: |
| Dependency graph BFS | 1,318,506,227 | 890,173,196 | 332,803,343 | 350,927,816 | 348,320,258 |
| XML permissions audit | 916,514,685 | 664,481,274 | 245,069,685 | 262,980,855 | 261,267,762 |
| Directory index XSLT | 3,018,080,887 | 2,216,830,150 | 789,111,511 | 837,120,586 | 834,926,254 |
| Inventory validation XSD | 2,469,963,665 | 2,218,918,937 | 780,795,218 | 823,896,917 | 821,430,590 |

Default SXML output executes 1.11–1.48× as many instructions as
Clang `-O0` and 3.16–3.96× as many as Clang `-O3`. Optimizing
the emitted IR brings the counts to within 5.4–7.3% of Clang
`-O3` at `-O2`, and 4.7–6.6% at `-O3`. The same checksums passed in every variant. Reproduce the
comparison with `spikes/c-bootstrap/runtime-benchmark.py`.

## 1 December 2026 · Making the compiler faster to run

We relinked the compiler host with its SXML library and grammar objects
built from the bootstrap's LLVM IR at `-O2`. The C compiler programs
and their output backend stayed the same. The four rebuilt objects
matched the baseline output byte for byte.

| Translation unit | Default host | Host built at `-O2` | Speedup |
| --- | ---: | ---: | ---: |
| `src/version.c` | 254 ms | 200 ms | 1.27× |
| `src/memory.c` | 1.21 s | 361 ms | 3.36× |
| `src/xpath_parse.c` | 6.04 s | 1.37 s | 4.40× |
| `grammars/xml/src/parser.c` | 45.45 s | 7.13 s | 6.37× |

The optimized host takes 5.81 s to lower the XML parser and 0.85 s to
parse it. Clang compiled it at `-O0` in 141 ms in that run. A separate
Callgrind profile of the default lowering subprocess for `src/memory.c`
counted 3.01 billion instructions. Expression dispatch and item lifetime
management recur across the hottest functions. The largest single
function, the check for whether an item has a cell, accounts for 5.1%.

At project scale, Ninja recorded 34 min 37 s to link the earlier
four-job self-rebuild, and 1 min 35 s to build the Clang `-O3`
CLI in a later three-job run. Those runs had different job counts
and concurrent work. The serial translation-unit table above is
the more controlled comparison.

## 1 December 2026 · Reusing the compiler between inputs

Passing the syntax tree and LLVM IR tree in memory through one XQuery
process cut the tree-to-LLVM pipeline by roughly 4–6% for the version,
memory, and XPath parser units. Here the pipeline starts with preprocessed
C, so this measurement includes iXML parsing, XQuery lowering, and XSLT
emission.

Reuse made a larger difference. We gave the optimized host twelve
preprocessed versions of the small version function, each with a
different return value. The median of three runs went from **1.33 s
for twelve processes to 172 ms in one process**, or about **14 ms per
input**. The batch shares one compiled XQuery and one iXML grammar.
All twelve LLVM modules matched the separately produced modules apart
from trailing newlines. Preprocessing, object emission, and linking
are outside this experiment. Run it with
`spikes/c-bootstrap/benchmark-batch.py`.

## Where the open pipeline gives us leverage

- **Use types to choose a cheaper representation.** In a prototype,
  an integer initializer table became a typed payload in the XML IR.
  XQuery resolved the values and XSLT emitted the same LLVM text.
  On the generated XML parser with the optimized host, lowering and
  emission fell from 6.24 s to 5.57 s and the IR shrank from 1.85 MB to
  1.52 MB. This was a targeted prototype. The main compiler keeps its
  general initializer representation.
- **Carry C facts into LLVM.** The typed IR can distinguish stack slots
  whose addresses escape from slots that can go straight into SSA. It
  can also preserve source proofs such as `restrict` and alignment.
  The same XML passes can annotate, inspect, and test those facts
  before emitting LLVM. The matching `-O3` instruction counts leave
  a 4.7–6.6% gap on these workloads.
- **Specialize the lowering queries.** Most of the cost on large
  inputs is evaluating the compiler itself. Compile the closed set of
  type checks, map lookups, and node traversals used by lowering into
  typed register loops. Keep the query and its IR inspectable so a
  change can be checked against the ordinary interpreter.

## How to compete with Clang on edit-to-run latency

I would start with a resident compiler worker. It would keep the
compiled grammar, lowering query, and stylesheet alive, cache
preprocessed headers by macro state and dependencies, and pass native
tree handles between stages. The batch result shows how much process
and query setup that can amortize.

Next I would reuse machine code for unchanged functions. A function's
cache key should cover its body, resolved types and layout, referenced
declarations, and code generation flags. A body-only edit could then
lower one function and update an object or JIT block. Edits to a macro,
layout, or symbol signature would invalidate the functions that depend
on it. An in-process LLVM backend is a reasonable starting point.
A direct x86-64 emitter becomes attractive once profiling shows the
remaining backend cost matters.

The benchmark to beat is a warm edit, rebuild, and run of the same
test against Clang with Ninja and an equivalent cache policy. Include
body edits, header edits, and changes to a type layout. The clean-build
numbers set a different target. Getting close there requires
substantially cheaper parsing and lowering even after making the host
faster.

## 1 December 2026 · The first warm edit-to-run benchmark

The benchmark copies real SXML sources into a temporary directory.
It changes an alignment limit in `memory.c`, the weekday calculation in
`calendar.c`, and an input length check in `xpath_parse.c`. For each edit,
both compilers preprocess the changed C, write new object code, link a new
test executable, and run it against the same independently computed results.
The worker setup happens before the warm trials. The cold source-to-object
measurements are in the compilation baseline above.

These are medians over 21 paired edits on one CPU. The SXML worker reuses the
compiled grammar, queries, stylesheet, declaration scope, and LLVM text for
unchanged functions. It lowers the changed function and then emits the full
translation unit with resident LLVM.

| Edited unit | Clang `-O0` edit to run | SXML edit to run | SXML wins out of 21 |
| --- | ---: | ---: | ---: |
| `memory.c` | 100.2 ms | 97.9 ms | 16 |
| `calendar.c` | 92.8 ms | 93.6 ms | 9 |
| `xpath_parse.c` | 136.1 ms | 321.1 ms | 0 |

LLVM spends 208 ms on the XPath module after the resident frontend has
finished the edit in 26 ms. The next experiment will reuse native code for
unchanged functions.

## 1 December 2026 · Rebuilding only the edited function beats Clang

The resident compiler now emits two native objects. One holds the
unchanged functions and data. The other holds the new version of the
edited function. The linker resolves cross-object references to C
`static` names through unit-specific hidden symbols. Each edit still
preprocesses the complete translation unit and compares its surrounding
bytes with the original. The worker checks that the function declaration
and the set of available definitions still support the edit.

Splitting the object still left about 160 ms of LLVM code generation for
the edited XPath function in a smoke run. Its local parser state contains
thousands of bytes of scratch arrays. The old lowering built the whole
initializer as an LLVM aggregate value. The new lowering clears the
destination with `llvm.memset` and stores the explicit fields in place.
The LLVM stage for the XPath edit now takes 4.3 ms. This lowering also runs
in the cold compiler.

### Warm edit to run

These are medians over 41 paired edits per file on one logical CPU of an
Intel Xeon Platinum 8370C, with Clang and LLVM 22.1.8 on x86-64 Linux. Both
paths compile the changed code, relink with the same test and library
inputs, and run the same checks. The Clang path compiles the changed
translation unit at `-O0`. The SXML path reuses its resident worker and
the native object for the rest of the unit. Trial order alternates.

| Edited unit | Clang edit to run | SXML edit to run | Median paired saving | SXML wins out of 41 |
| --- | ---: | ---: | ---: | ---: |
| `memory.c` | 105.9 ms | 91.7 ms | 14.7 ms | 36 |
| `calendar.c` | 96.6 ms | 87.6 ms | 7.5 ms | 35 |
| `xpath_parse.c` | 144.4 ms | 124.5 ms | 20.7 ms | 37 |

Worker setup took 350 ms, 272 ms, and 1,220 ms respectively. It is
measured separately from the warm trials. This session handles single
function body edits with an identical surrounding preprocessed unit.
Changes that invalidate declarations, type layouts, or other functions
require a full compile. The benchmark uses three workload-specific test
drivers in one executable, with 8,192 alignment queries, 2,049 dates, or
128 XPath inputs per edit.

### Cold source to object

These are medians over five compilations with fresh compiler processes
and warm filesystem caches. SXML uses the optimized bootstrap host.

| Translation unit | Clang `-O0` | SXML | SXML lowering |
| --- | ---: | ---: | ---: |
| `memory.c` | 55.2 ms | 346.8 ms | 188.1 ms |
| `calendar.c` | 43.3 ms | 231.1 ms | 122.8 ms |
| `xpath_parse.c` | 89.6 ms | 1,139.5 ms | 667.7 ms |

Warm relinking takes about 50 ms across all three workloads. Once the
worker is ready, preprocessing takes another 30–37 ms. Cold compilation
has a different cost profile, with XQuery lowering the largest stage
for every measured file.

## 1 December 2026 · Faster cold compilation

The cold launcher now runs iXML, XQuery, and XSLT in one SXML process.
The intermediate XML trees pass directly between stages. The tokenizer
uses a replacement callback and keyed lookup to tag C tokens without
constructing a separate XML tree for the matches. Large flat integer
tables lower to one typed value list when their initializer positions
form nonoverlapping runs. Sparse overlaps, nested designators, and
relocations use the general constant lowering path.

The table gives medians over five fresh-process source-to-object runs,
including preprocessing and native code generation. Each series ran on
one logical CPU, with filesystem caches warm and Clang/LLVM 22.1.8 on
x86-64 Linux. The SXML host uses the optimized bootstrap archives.
Run the same pipeline with `spikes/c-bootstrap/benchmark.py --fused`.

| Translation unit | Clang `-O0` | SXML | SXML frontend |
| --- | ---: | ---: | ---: |
| `src/version.c` | 30.7 ms | 158.3 ms | 101.5 ms |
| `src/memory.c` | 49.5 ms | 279.5 ms | 210.3 ms |
| `src/calendar.c` | 38.4 ms | 199.1 ms | 136.3 ms |
| `src/xpath_parse.c` | 84.4 ms | 888.0 ms | 738.1 ms |
| `grammars/xml/src/parser.c` | 127.4 ms | 5,318.2 ms | 5,194.5 ms |

The same optimized host previously took 1,139.5 ms on the XPath parser
through the staged pipeline. A Callgrind profile of the new memory
frontend counted 1.38 billion instructions. About 37% went to compiling
the compiler's own XQuery modules, mostly parsing their source. That
work is independent of the C input. Preparing the compiler modules at
build time could remove it while leaving each measured C compile cold.

The fused frontend reproduced the staged frontend's LLVM for all 277
compilation entries in the clean bootstrap, covering 273 distinct
first-party sources. The same build passed 511 tests, with Kotlin and
Swift skipped on this runner.

## 1 December 2026 · Preparing the compiler's XQuery syntax at build time

The optional cold compiler host embeds syntax trees for its five XQuery
files. It uses them when the source bytes and parse settings match.
Every C invocation still starts fresh processes and recompiles its input
from scratch. Both SXML builds below produced identical LLVM and native
objects for every trial.

| Translation unit | Clang `-O0` | SXML | SXML with prepared XQuery syntax |
| --- | ---: | ---: | ---: |
| `src/version.c` | 32.2 ms | 170.0 ms | 86.6 ms |
| `src/memory.c` | 50.9 ms | 284.3 ms | 215.2 ms |
| `src/calendar.c` | 41.3 ms | 203.6 ms | 135.5 ms |
| `src/xpath_parse.c` | 87.0 ms | 897.0 ms | 807.2 ms |
| `grammars/xml/src/parser.c` | 130.4 ms | 5,503.1 ms | 5,264.7 ms |

These are medians over seven cold compilations per compiler, rotating
the order on one logical CPU. Build the prepared host with
`spikes/c-bootstrap/build-cold-host.py`. The startup change makes the
largest difference on the smallest units. On the XML parser, tracing
the declaration lowering identifies a single nested union initializer
table that takes 4.7 seconds in the staged pipeline.

## 1 December 2026 · Compute the layout once for a static union table

The compiler previously lowered each record in a static array of unions
to XML and then walked that constant tree to assemble its machine
words. For arrays of small unions and structs with integer fields, it
now computes the member offsets once and packs the explicit initializers
against that layout. The path handles direct designators and positional
union members. Other initializers go through the general lowering path.

In three paired runs on the generated XML parser, XQuery lowering fell
from **4.79 s to 1.27 s** with identical LLVM. The full cold
source-to-object compile now takes **1.73 s** with prepared XQuery
modules, compared with **124 ms** for Clang `-O0` in the same round of
seven measurements. The original optimized host took 7.13 s on this unit
before the cold compilation work.

A separate prototype put Clang preprocessing, the SXML frontend, and
LLVM object generation in one process. It obtained identical
preprocessed C and LLVM in all five workloads. With seven paired
fresh-process runs per workload, the prototype took 57 ms versus
31 ms for Clang on `version.c`, 101 ms versus 38 ms on `calendar.c`,
and 1.59 s versus 123 ms on the generated XML parser. Reducing process
startup helps, while the work inside the SXML frontend remains the
larger cost on substantial inputs.

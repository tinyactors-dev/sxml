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

| Workload | SXML default `-O0` | Clang `-O0` | Clang `-O3` | SXML IR at `-O2` |
| --- | ---: | ---: | ---: | ---: |
| Dependency graph BFS | 1,318,506,227 | 890,173,196 | 332,803,343 | 350,927,816 |
| XML permissions audit | 916,514,685 | 664,481,274 | 245,069,685 | 262,980,855 |
| Directory index XSLT | 3,018,080,887 | 2,216,830,150 | 789,111,511 | 837,120,586 |
| Inventory validation XSD | 2,469,963,665 | 2,218,918,937 | 780,795,218 | 823,896,917 |

Default SXML output executes 1.11–1.48× as many instructions as
Clang `-O0` and 3.16–3.96× as many as Clang `-O3`. Optimizing
the emitted IR brings the counts to within 5.4–7.3% of Clang
`-O3`. The same checksums passed in every variant. Reproduce the
comparison with `spikes/c-bootstrap/runtime-benchmark.py`.

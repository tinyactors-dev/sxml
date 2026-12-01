# C bootstrap experiment

The compiler reads preprocessed C with iXML, resolves declarations and
lowers operations in XQuery, and emits LLVM IR with XSLT. Clang preprocesses
the C and generates native code from the emitted LLVM IR.

The experiment currently targets x86-64 System V on Linux. It assumes
valid preprocessed C and implements the language and ABI features
used by the SXML production units in `units.txt`. The manifest names
generated registry sources relative to each CMake build directory.

Use an ordinary release build as stage 0. The object comparison driver
retains the preprocessed source, syntax tree, XML IR, LLVM IR, and
object in its working directory.

```sh
python spikes/c-bootstrap/bootstrap.py --work /tmp/sxml-mixed \
  --link apps/sxml --link tests/memory_test \
  $(cat spikes/c-bootstrap/units.txt)
/tmp/sxml-mixed/tests/memory_test

python spikes/c-bootstrap/bootstrap.py --sxml /tmp/sxml-mixed/apps/sxml \
  --work /tmp/sxml-mixed-again --link apps/sxml \
  $(cat spikes/c-bootstrap/units.txt)
cmp /tmp/sxml-mixed/apps/sxml /tmp/sxml-mixed-again/apps/sxml
```

For a clean bootstrap build, launch CMake with the compiler launcher
and select the stage 0 binary. Strict mode requires the SXML compiler for
every production unit under `src`, `apps`, `grammars`, or `generated`.
The launcher prints the source path for each compiled unit and saves
preprocessed C and LLVM IR under `bootstrap-ir`. It keeps the syntax tree
and lowering IR in memory. Set `SXML_BOOTSTRAP_KEEP_TREES=1` to save those
XML documents too. CMake uses the ordinary compiler for dependencies
and tests.

```sh
export SXML_BOOTSTRAP="$PWD/build/release/apps/sxml"
export SXML_BOOTSTRAP_REQUIRE_ALL=1
cmake --preset release -B /tmp/sxml-bootstrap-clean \
  "-DCMAKE_C_COMPILER_LAUNCHER=python;$PWD/spikes/c-bootstrap/launcher.py"
cmake --build /tmp/sxml-bootstrap-clean
ctest --test-dir /tmp/sxml-bootstrap-clean --output-on-failure
```

To repeat the build, set `SXML_BOOTSTRAP` to the new executable and
choose an empty CMake build directory.

If the Clang installation uses a private sysroot, reuse the stage 0
build's `SXML_MATH_LIBRARY` location when configuring CMake.

## Measure compilation and generated code

`benchmark.py` times each compiler stage and the Clang comparison. Pass
`--fused` to measure the launcher's single-process frontend. Each sample
starts fresh compiler processes in either mode.
`runtime-benchmark.py` uses the project's Callgrind workloads and
requires a complete strict build and the Valgrind development headers.
The relinked CLI lets you rerun compiler measurements with an optimized
host. The batch benchmark checks twelve distinct LLVM modules against
separate processes.

```sh
python spikes/c-bootstrap/benchmark.py \
  --sxml /tmp/sxml-bootstrap-clean/apps/sxml --work /tmp/sxml-compile-bench \
  src/version.c src/memory.c src/ixml_earley.c src/xpath_parse.c grammars/xml/src/parser.c
python spikes/c-bootstrap/runtime-benchmark.py \
  --build /tmp/sxml-bootstrap-clean --work /tmp/sxml-runtime-bench \
  --variant bootstrap_IR_O2 --link-cli
python spikes/c-bootstrap/benchmark-batch.py \
  --sxml /tmp/sxml-runtime-bench/bootstrap_IR_O2/apps/sxml --work /tmp/sxml-batch-bench
```

### Prepare the cold compiler's modules at build time

The x86-64 Linux experiment can embed syntax trees for its own XQuery
sources in a dedicated SXML executable. Building it requires the
test-built archives and a linker that supports `--wrap`. The host checks
the exact source bytes and parser settings before using a prepared tree.
Each C translation unit starts a fresh process and still runs C
preprocessing, iXML parsing, lowering and object generation in full.

```sh
python spikes/c-bootstrap/build-cold-host.py \
  --build /tmp/sxml-bootstrap-clean \
  --optimized-archives /tmp/sxml-runtime-bench/bootstrap_IR_O2 \
  --output /tmp/sxml-cold-host/apps/sxml

taskset -c "$BENCH_CPU" python spikes/c-bootstrap/benchmark.py \
  --fused --build /tmp/sxml-bootstrap-clean --repeat 7 \
  --sxml /tmp/sxml-cold-host/apps/sxml --work /tmp/sxml-cold-prepared \
  src/version.c src/memory.c src/calendar.c src/xpath_parse.c grammars/xml/src/parser.c
```

Run the same command with the ordinary optimized host to measure the
contribution of the prepared syntax trees.

### Warm edits

The edit benchmark requires a complete Clang/Ninja bootstrap build and
the x86-64 LLVM C API shared library from the same Clang installation.
Use the optimized bootstrap archives produced above for the published
configuration. If the bootstrap build used a compiler outside your
usual `PATH`, add its tooling to `PATH` first. Choose an available
logical CPU to keep the serial trials on the same core.

```sh
python spikes/c-bootstrap/build-worker.py \
  --build /tmp/sxml-bootstrap-clean \
  --optimized-archives /tmp/sxml-runtime-bench/bootstrap_IR_O2 \
  --output /tmp/sxml-warm-worker
taskset -c "$BENCH_CPU" python spikes/c-bootstrap/benchmark-edit.py \
  --build /tmp/sxml-bootstrap-clean --work /tmp/sxml-warm-bench \
  --worker /tmp/sxml-warm-worker --llvm "$LLVM_SHARED_LIBRARY" --samples 41

taskset -c "$BENCH_CPU" python spikes/c-bootstrap/benchmark.py \
  --build /tmp/sxml-bootstrap-clean --work /tmp/sxml-cold-bench --repeat 5 \
  --sxml /tmp/sxml-runtime-bench/bootstrap_IR_O2/apps/sxml \
  src/memory.c src/calendar.c src/xpath_parse.c
```

The warm benchmark runs both paths against each new source edit. It
alternates order, reports compiler, linker and test process time separately,
and counts wins within each pair. The edit worker starts from the original
unit and verifies that the bytes outside the chosen function body are
identical after full preprocessing. It emits one replacement object,
which the linker combines with the cached object for the rest of the unit.
The benchmark fails on unsupported edits or test failures. Use the full
bootstrap pipeline for changes to declarations, macros, or type layouts.

The JSON reports the time to populate each worker's cache separately.
Pass `--whole-object` to re-emit the full native object after incremental
lowering and compare the contribution of the object cache.

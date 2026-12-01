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
intermediate files under `bootstrap-ir`. CMake uses the ordinary compiler
for dependencies and tests.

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

`benchmark.py` times each compiler stage and the Clang comparison.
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

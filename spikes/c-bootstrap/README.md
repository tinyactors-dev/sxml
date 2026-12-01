# C bootstrap experiment

The compiler reads preprocessed C with iXML, resolves declarations and
lowers operations in XQuery, and emits LLVM IR with XSLT. Clang runs
as an unoptimized preprocessor and as the LLVM IR backend. It never
receives C to generate an object for a listed translation unit.

The experiment currently targets x86-64 System V on Linux. It assumes
valid preprocessed C and implements the language and ABI features
needed by the units in `units.txt`. A successful parse alone says
nothing about whether the compiler can lower a unit.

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

For a clean mixed build, launch CMake with the compiler launcher and
select the stage 0 binary explicitly. The launcher compiles every listed
unit through SXML and lets any failure stop the build. The other units
use the ordinary compiler. It prints an SXML bootstrap line for each
replacement and keeps its intermediate files under `bootstrap-ir`.

```sh
export SXML_BOOTSTRAP="$PWD/build/release/apps/sxml"
cmake --preset release -B /tmp/sxml-bootstrap-clean \
  "-DCMAKE_C_COMPILER_LAUNCHER=python;$PWD/spikes/c-bootstrap/launcher.py"
cmake --build /tmp/sxml-bootstrap-clean
ctest --test-dir /tmp/sxml-bootstrap-clean --output-on-failure
```

If the Clang installation uses a private sysroot, reuse the stage 0
build's `SXML_MATH_LIBRARY` location when configuring CMake.

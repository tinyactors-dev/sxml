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

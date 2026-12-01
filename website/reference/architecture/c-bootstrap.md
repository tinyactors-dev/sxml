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

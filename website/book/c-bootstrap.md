<!-- Generated from docs/book/book.xml. -->

# Rebuild the compiler’s host

Start with the normally built SXML executable. Use it to compile `src/version.c`, then replace that object in the library. Run the resulting CLI and compile the same unit again. You now have a small bootstrap experiment with a useful checkpoint at each step.

## Expand the build one boundary at a time

- `status.c` exercises enum constants, switches, and a small struct returned through registers.
- `calendar.c` adds loops, arrays, and a struct passed through memory. Compare results with an independently compiled caller.
- Generated grammar objects exercise large initializer tables, sparse designators, and external scanner calls. Keep the XML IR and LLVM IR from a failing unit so you can find the first incorrect layout.

The experiment eventually rebuilt all 273 first-party production translation units in its measured revision. A second strict build used the first rebuilt CLI as the compiler host. The rebuilt objects matched and each clean build passed 511 tests with two binding tests skipped. Clang and LLVM still provide preprocessing and native code generation. Use [the strict launcher and reproduction commands](https://github.com/tinyactors-dev/sxml/tree/main/spikes/c-bootstrap#c-bootstrap-experiment) to repeat that experiment.

## Measure the work your change can remove

Keep cold source-to-object compilation separate from a resident edit-and-run loop. In the cold experiment, parsing and XQuery lowering still ran for every input. In the warm experiment the compiler reused frontend state and emitted an object for just one edited function, after checking that the surrounding preprocessed unit was unchanged. Declarations or layout changes invalidate that shortcut.

To investigate an optimization, measure preprocessing, parsing, lowering, native code generation, linking, and execution separately. If a single function spends most of its time constructing a large LLVM aggregate, compare that IR with a zeroed allocation followed by stores for the explicit fields. Check object behavior before comparing instructions or elapsed time. The work you skip should show up in the stage you intended to improve.


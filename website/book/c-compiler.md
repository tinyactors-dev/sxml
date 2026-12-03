<!-- Generated from docs/book/book.xml. -->

# Compile one C function

The spreadsheet compiler turned its formula tree into TypeScript. Here the source is C and the target is LLVM IR. Start with one translation unit small enough to trace from the input to the machine code. Then use the same pipeline to rebuild SXML itself.

```c
typedef int score;

score twice_plus_one(score x) {
    return x * 2 + 1;
}
```

## Decide what each pass owns

| Pass | Output | What to check |
| --- | --- | --- |
| Clang preprocesses | C with headers and macros expanded | The compiler sees the same tokens as the reference compiler. |
| iXML parses | A syntax tree | The multiplication sits inside the addition. |
| XQuery resolves and lowers | A typed XML IR | The alias resolves to a 32-bit integer and each operation has typed operands. |
| XSLT emits | Textual LLVM IR | Clang can assemble the IR and an independent caller gets the expected result. |
| LLVM generates code | A native object | The object links with an ordinary C caller. |

The experiment targets x86-64 Linux and its System V ABI. Clang handles preprocessing and the native backend. Between those two stages the grammar, lowering rules, and emitter are SXML programs. Keep the intermediate files while you are learning. A wrong result is easier to diagnose when you can identify the first pass that changes its meaning.

## Start with a test

For `twice_plus_one(20)`, expect 41. Also check a negative input and zero. These cases are small, but they cross the native call boundary and catch a swapped operand or an incorrect return. The [parsing chapter](/book/c-parse) starts with the same file.

[Browse the experiment’s source and bootstrap commands](https://github.com/tinyactors-dev/sxml/tree/main/spikes/c-bootstrap).


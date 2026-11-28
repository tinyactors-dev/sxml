---
title: file:write-binary
outline: [2, 3]
---

# file:write-binary

<span class="ref-badge ref-complete">Complete</span>

Writes bytes to a file. Without `$offset` it replaces the file; with one it overwrites the bytes from that 0-based position, keeps the rest and extends the file when needed.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write-binary)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:write-binary(
  $file as xs:string,
  $value as xs:base64Binary,
  $offset as xs:integer? := ()
) as empty-sequence()
```

## When to use it

Use it for data that is not text: images, archives, bytes built with the `bin:` functions. An `xs:hexBinary` value is accepted as well as an `xs:base64Binary`.

## Examples

### Bytes in, bytes out

```xquery
file:write-binary("data.bin", xs:hexBinary("414243")), file:read-text("data.bin")
```

sxml prints:

```text
"ABC"
```

### Patching in place

```xquery
file:write-binary("data.bin", xs:hexBinary("414243")),
file:write-binary("data.bin", xs:hexBinary("44"), 2),
file:write-binary("data.bin", xs:hexBinary("4546"), 3),
file:read-text("data.bin")
```

sxml prints:

```text
"ABDEF"
```

### The offset cannot leave a gap

```xquery
file:write-binary("data.bin", xs:hexBinary("4142")), file:write-binary("data.bin", xs:hexBinary("43"), 3)
```

raises `err:out-of-range`.

## Notes

- The offset may be at most the file's size; writing at the size appends. A missing file is treated as empty, so only offset 0 works for it.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write-binary)`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

## See also

[file:read-binary](/reference/file/read-binary), [file:append-binary](/reference/file/append-binary), [file:write-text](/reference/file/write-text), [bin:hex](/reference/bin/hex)

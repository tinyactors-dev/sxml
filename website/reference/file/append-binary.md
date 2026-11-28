---
title: file:append-binary
outline: [2, 3]
---

# file:append-binary

<span class="ref-badge ref-complete">Complete</span>

Adds bytes to the end of a file, creating the file if it is missing.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append-binary)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:append-binary($file as xs:string, $value as xs:base64Binary) as empty-sequence()
```

## When to use it

Use it to build a binary file piece by piece, such as records of fixed size made with the `bin:` functions. To change bytes in the middle of a file, use `file:write-binary` with an offset.

## Examples

### Bytes from two calls

```xquery
file:append-binary("data.bin", xs:hexBinary("4142")), file:append-binary("data.bin", xs:hexBinary("43")),
xs:hexBinary(file:read-binary("data.bin"))
```

sxml prints:

```text
xs:hexBinary("414243")
```

### Not into a directory

```xquery
file:create-dir("data"), file:append-binary("data", xs:hexBinary("00"))
```

raises `err:is-dir`.

## Notes

- Either binary type is accepted: `xs:hexBinary` and `xs:base64Binary` hold the same bytes.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:append-binary)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:write-binary](/reference/file/write-binary), [file:read-binary](/reference/file/read-binary), [file:append-text](/reference/file/append-text)

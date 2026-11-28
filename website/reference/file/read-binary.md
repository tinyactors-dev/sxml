---
title: file:read-binary
outline: [2, 3]
---

# file:read-binary

<span class="ref-badge ref-complete">Complete</span>

Reads a file's bytes as an `xs:base64Binary`, all of them or a range given by a 0-based offset and a length.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-read-binary)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:read-binary(
  $file as xs:string,
  $offset as xs:integer? := 0,
  $length as xs:integer? := ()
) as xs:base64Binary
```

## When to use it

Use it for files that are not text, or to inspect a header before deciding how to read the rest: the first bytes tell a PNG from a ZIP. The `bin:` functions take the result apart.

## Examples

### The whole file

```xquery
file:write-text("abc.txt", "ABC"), xs:hexBinary(file:read-binary("abc.txt"))
```

sxml prints:

```text
xs:hexBinary("414243")
```

### A range

```xquery
file:write-text("abcd.txt", "ABCD"),
xs:hexBinary(file:read-binary("abcd.txt", 1, 2)), xs:hexBinary(file:read-binary("abcd.txt", 3)),
xs:hexBinary(file:read-binary("abcd.txt", length := 1))
```

sxml prints:

```text
xs:hexBinary("4243")
xs:hexBinary("44")
xs:hexBinary("41")
```

### Past the end

```xquery
file:write-text("ab.txt", "AB"), file:read-binary("ab.txt", 1, 5)
```

raises `err:out-of-range`.

## Notes

- The range must lie inside the file: a negative offset or length, or one that reaches past the end, raises `file:out-of-range` rather than returning fewer bytes.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:read-binary)`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[file:write-binary](/reference/file/write-binary), [file:append-binary](/reference/file/append-binary), [file:size](/reference/file/size), [file:read-text](/reference/file/read-text), [fn:unparsed-binary](/reference/fn/unparsed-binary)

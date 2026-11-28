---
title: file:read-binary
outline: [2, 3]
---

# file:read-binary

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the binary content of a file.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-read-binary)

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

## Conformance

- **W3C QT4 test suite** (`expath-file (file:read-binary)`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

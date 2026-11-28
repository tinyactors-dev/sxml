---
title: file:write-binary
outline: [2, 3]
---

# file:write-binary

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Writes binary data to a file.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write-binary)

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

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write-binary)`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

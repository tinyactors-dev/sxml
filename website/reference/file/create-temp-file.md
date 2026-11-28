---
title: file:create-temp-file
outline: [2, 3]
---

# file:create-temp-file

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Creates a temporary file.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-temp-file)

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-temp-file)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:create-temp-file(
  $prefix as xs:string? := (),
  $suffix as xs:string? := (),
  $dir as xs:string? := ()
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:create-temp-file)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

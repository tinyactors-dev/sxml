---
title: file:create-temp-dir
outline: [2, 3]
---

# file:create-temp-dir

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Creates a temporary directory.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-temp-dir)

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-temp-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:create-temp-dir(
  $prefix as xs:string? := (),
  $suffix as xs:string? := (),
  $dir as xs:string? := ()
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:create-temp-dir)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 2 not run here

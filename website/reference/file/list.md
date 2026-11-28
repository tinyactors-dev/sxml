---
title: file:list
outline: [2, 3]
---

# file:list

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Lists all files and directories in a given directory.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-list)

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-list)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:list(
  $dir as xs:string,
  $recursive as xs:boolean? := fn:false(),
  $pattern as xs:string? := ()
) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:list)`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

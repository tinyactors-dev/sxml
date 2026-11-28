---
title: file:is-dir
outline: [2, 3]
---

# file:is-dir

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Tests if `$path` points to a directory.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-dir)

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:is-dir($path as xs:string) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:is-dir)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

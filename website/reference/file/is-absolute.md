---
title: file:is-absolute
outline: [2, 3]
---

# file:is-absolute

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Tests if `$path` is absolute.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-absolute)

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-absolute)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:is-absolute($path as xs:string) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:is-absolute)`): 3 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 1 not run here

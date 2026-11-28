---
title: file:copy
outline: [2, 3]
---

# file:copy

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Copies a file or a directory.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-copy)

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-copy)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:copy($source as xs:string, $target as xs:string) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:copy)`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

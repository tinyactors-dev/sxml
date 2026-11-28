---
title: file:move
outline: [2, 3]
---

# file:move

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Moves a file or a directory.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-move)

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-move)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:move($source as xs:string, $target as xs:string) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:move)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

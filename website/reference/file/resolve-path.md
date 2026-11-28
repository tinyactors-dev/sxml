---
title: file:resolve-path
outline: [2, 3]
---

# file:resolve-path

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Transforms a path into a normalized absolute operating system path.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-resolve-path)

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-resolve-path)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:resolve-path($path as xs:string, $base as xs:string? := ()) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:resolve-path)`): 2 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 1 failed, 3 not run here

::: details The specification's examples that fail
```xquery
file:resolve-path('C:/missing/')
```

The specification expects:

```text
'C:\missing\'
```

sxml gives:

```text
FAIL "/tmp/sxml-reference-9r6_jzyk/C:/missing" <> "C:\missing\"
```

:::

---
title: file:append-text
outline: [2, 3]
---

# file:append-text

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Appends a string to a file.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append-text)

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append-text)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:append-text(
  $file as xs:string,
  $value as xs:string,
  $encoding as xs:string? := 'UTF-8'
) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:append-text)`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

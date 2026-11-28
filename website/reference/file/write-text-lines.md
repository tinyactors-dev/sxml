---
title: file:write-text-lines
outline: [2, 3]
---

# file:write-text-lines

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Writes a sequence of strings to a file, each followed by the operating-system-specific line separator.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write-text-lines)

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write-text-lines)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:write-text-lines(
  $file as xs:string,
  $lines as xs:string*,
  $encoding as xs:string? := 'UTF-8'
) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write-text-lines)`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

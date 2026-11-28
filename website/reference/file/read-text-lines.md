---
title: file:read-text-lines
outline: [2, 3]
---

# file:read-text-lines

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the content of a file as a sequence of strings, separated at newline boundaries.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-read-text-lines)

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-read-text-lines)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:read-text-lines($file as xs:string, $options as (xs:string | map(*))? := ()) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:read-text-lines)`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

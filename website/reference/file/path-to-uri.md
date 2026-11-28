---
title: file:path-to-uri
outline: [2, 3]
---

# file:path-to-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Transforms a file system path into a URI.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-path-to-uri)

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-path-to-uri)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:path-to-uri($path as xs:string) as xs:anyURI
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:path-to-uri)`): 2 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 1 not run here

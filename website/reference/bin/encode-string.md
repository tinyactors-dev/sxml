---
title: bin:encode-string
outline: [2, 3]
---

# bin:encode-string

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Encodes a string into a binary value using a given encoding.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-encode-string)

- **Specification:** [EXPath Binary Module 4.0, Text decoding and encoding](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-encode-string)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:encode-string($value as xs:string?, $encoding as xs:string? := 'UTF-8') as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-encode-string`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

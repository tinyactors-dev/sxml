---
title: bin:decode-string
outline: [2, 3]
---

# bin:decode-string

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Decodes a binary value as a string.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-decode-string)

- **Specification:** [EXPath Binary Module 4.0, Text decoding and encoding](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-decode-string)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:decode-string(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $encoding as xs:string? := (),
  $offset as xs:integer? := (),
  $size as xs:integer? := ()
) as xs:string?
```

## Conformance

- **W3C QT4 test suite** (`bin-decode-string`): 79 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

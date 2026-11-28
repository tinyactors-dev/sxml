---
title: bin:infer-encoding
outline: [2, 3]
---

# bin:infer-encoding

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Examines a binary value that encodes a string, to determine the encoding and the start offset of the content.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-infer-encoding)

- **Specification:** [EXPath Binary Module 4.0, Text decoding and encoding](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-infer-encoding)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:infer-encoding(
  $value as (xs:hexBinary | xs:base64Binary),
  $encoding as xs:string? := ()
) as record(encoding as xs:string, offset as xs:integer)
```

## Conformance

- **W3C QT4 test suite** (`bin-infer-encoding`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

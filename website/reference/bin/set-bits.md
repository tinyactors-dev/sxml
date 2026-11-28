---
title: bin:set-bits
outline: [2, 3]
---

# bin:set-bits

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a binary value with selected bits set or cleared.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-set-bits)

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-set-bits)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:set-bits(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $indices as xs:integer*,
  $set as xs:boolean
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-set-bits`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

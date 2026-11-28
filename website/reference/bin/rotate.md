---
title: bin:rotate
outline: [2, 3]
---

# bin:rotate

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Rotates the bits of a binary value left or right.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-rotate)

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-rotate)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:rotate(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $by as xs:integer
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-rotate`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

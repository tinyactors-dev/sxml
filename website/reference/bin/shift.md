---
title: bin:shift
outline: [2, 3]
---

# bin:shift

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Shift the bits of a binary value left or right.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-shift)

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-shift)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:shift(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $by as xs:integer
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-shift`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

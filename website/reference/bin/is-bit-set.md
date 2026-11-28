---
title: bin:is-bit-set
outline: [2, 3]
---

# bin:is-bit-set

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Determines whether a particular bit of a binary value is set.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-is-bit-set)

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-is-bit-set)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:is-bit-set(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $index as xs:integer
) as xs:boolean?
```

## Conformance

- **W3C QT4 test suite** (`bin-is-bit-set`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

---
title: bin:or
outline: [2, 3]
---

# bin:or

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the bitwise OR of two binary values.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-or)

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-or)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:or(
  $value1 as (xs:hexBinary | xs:base64Binary)?,
  $value2 as (xs:hexBinary | xs:base64Binary)?
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-or`): 11 passed, 0 failed, 0 errors, 0 not run

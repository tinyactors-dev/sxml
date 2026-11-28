---
title: bin:insert-before
outline: [2, 3]
---

# bin:insert-before

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Inserts octets at a given point in a binary value.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-insert-before)

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-insert-before)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:insert-before(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $offset as xs:integer,
  $extra as (xs:hexBinary | xs:base64Binary)?
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-insert-before`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

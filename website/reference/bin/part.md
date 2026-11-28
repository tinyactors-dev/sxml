---
title: bin:part
outline: [2, 3]
---

# bin:part

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Selects a specified range of octets from a binary value.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-part)

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-part)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:part(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $offset as xs:integer,
  $size as xs:integer? := ()
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-part`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

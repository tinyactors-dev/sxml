---
title: bin:unpack-double
outline: [2, 3]
---

# bin:unpack-double

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Extracts an `xs:double` value held in IEEE format at the given offset in a binary value.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-double)

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-double)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:unpack-double(
  $value as (xs:hexBinary | xs:base64Binary),
  $offset as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:double
```

## Conformance

- **W3C QT4 test suite** (`bin-unpack-double`): 27 passed, 0 failed, 0 errors, 0 not run

---
title: bin:unpack-float
outline: [2, 3]
---

# bin:unpack-float

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Extract float value stored at the particular offset in binary data.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-float)

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-float)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:unpack-float(
  $value as (xs:hexBinary | xs:base64Binary),
  $offset as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:float
```

## Conformance

- **W3C QT4 test suite** (`bin-unpack-float`): 27 passed, 0 failed, 0 errors, 0 not run

---
title: bin:pack-double
outline: [2, 3]
---

# bin:pack-double

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the 8-octet binary representation of an `xs:double` value.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pack-double)

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pack-double)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:pack-double(
  $value as xs:double,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:base64Binary
```

## Conformance

- **W3C QT4 test suite** (`bin-pack-double`): 26 passed, 0 failed, 0 errors, 0 not run

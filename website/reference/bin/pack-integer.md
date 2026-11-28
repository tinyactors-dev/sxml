---
title: bin:pack-integer
outline: [2, 3]
---

# bin:pack-integer

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the twos-complement binary representation of an integer value as a binary value of a given size.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pack-integer)

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pack-integer)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:pack-integer(
  $value as xs:integer,
  $size as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:base64Binary
```

## Conformance

- **W3C QT4 test suite** (`bin-pack-integer`): 56 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

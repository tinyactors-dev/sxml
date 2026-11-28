---
title: bin:unpack-integer
outline: [2, 3]
---

# bin:unpack-integer

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a signed integer value represented by the `$size` octets starting from `$offset` in the input binary value.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-integer)

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-integer)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:unpack-integer(
  $value as (xs:hexBinary | xs:base64Binary),
  $offset as xs:integer,
  $size as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:integer
```

## Conformance

- **W3C QT4 test suite** (`bin-unpack-integer`): 36 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

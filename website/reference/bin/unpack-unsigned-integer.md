---
title: bin:unpack-unsigned-integer
outline: [2, 3]
---

# bin:unpack-unsigned-integer

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an unsigned integer value represented by the `$size` octets starting from `$offset` in the input binary representation.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-unsigned-integer)

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-unsigned-integer)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:unpack-unsigned-integer(
  $value as (xs:hexBinary | xs:base64Binary),
  $offset as xs:integer,
  $size as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:integer
```

## Conformance

- **W3C QT4 test suite** (`bin-unpack-unsigned-integer`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 1 failed, 0 not run here

::: details The specification's examples that fail
```xquery
bin:unpack-integer(bin:hex('FEFF'), 0, 2, "LE")
```

The specification expects:

```text
65279
```

sxml gives:

```text
FAIL -2 <> 65279
```

:::

---
title: bin:pack-float
outline: [2, 3]
---

# bin:pack-float

<span class="ref-badge ref-complete">Complete</span>

Writes an `xs:float` as its 4-octet IEEE 754 binary form, big-endian unless you ask for little-endian.

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pack-float)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:pack-float(
  $value as xs:float,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:base64Binary
```

## When to use it

Use it for binary formats with 32-bit floating-point fields, such as sensor readings or audio samples. For 64-bit fields use `bin:pack-double`.

## Examples

```xquery
xs:hexBinary(bin:pack-float(1.5))
```

sxml prints:

```text
xs:hexBinary("3FC00000")
```

### 0.1 is rounded to the nearest float

```xquery
xs:hexBinary(bin:pack-float(0.1, "LE"))
```

sxml prints:

```text
xs:hexBinary("CDCCCC3D")
```

## Notes

- A decimal or double argument is converted to `xs:float`, so it can lose precision.

## Conformance

- **W3C QT4 test suite** (`bin-pack-float`): 23 passed, 0 failed, 0 errors, 1 wrong error codes, 0 not run

## See also

[bin:unpack-float](/reference/bin/unpack-float), [bin:pack-double](/reference/bin/pack-double)

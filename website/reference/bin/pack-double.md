---
title: bin:pack-double
outline: [2, 3]
---

# bin:pack-double

<span class="ref-badge ref-complete">Complete</span>

Writes an `xs:double` as its 8-octet IEEE 754 binary form, big-endian unless you ask for little-endian.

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

## When to use it

Use it for binary formats that store 64-bit floating-point numbers. For 32-bit fields use `bin:pack-float`; `bin:unpack-double` reads the value back exactly.

## Examples

```xquery
xs:hexBinary(bin:pack-double(1.5))
```

sxml prints:

```text
xs:hexBinary("3FF8000000000000")
```

### Little-endian

```xquery
xs:hexBinary(bin:pack-double(1.5, "LE"))
```

sxml prints:

```text
xs:hexBinary("000000000000F83F")
```

### Negative zero has its own bits

```xquery
xs:hexBinary(bin:pack-double(-0e0))
```

sxml prints:

```text
xs:hexBinary("8000000000000000")
```

## Notes

- An integer or decimal argument is converted to `xs:double` first.

## Conformance

- **W3C QT4 test suite** (`bin-pack-double`): 24 passed, 0 failed, 0 errors, 2 wrong error codes, 0 not run

## See also

[bin:unpack-double](/reference/bin/unpack-double), [bin:pack-float](/reference/bin/pack-float), [bin:pack-integer](/reference/bin/pack-integer)

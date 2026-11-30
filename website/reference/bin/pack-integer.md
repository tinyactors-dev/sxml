---
title: bin:pack-integer
outline: [2, 3]
---

# bin:pack-integer

<span class="ref-badge ref-complete">Complete</span>

Writes an integer as a two's-complement binary value of a given number of octets, big-endian unless you ask for little-endian.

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

## When to use it

Use it to build binary headers and records: lengths, counts, ids. Negative values are written in two's complement, so the same call serves signed and unsigned fields; read them back with `bin:unpack-integer` or `bin:unpack-unsigned-integer`.

## Examples

### Big-endian by default

```xquery
xs:hexBinary(bin:pack-integer(256, 2))
```

sxml prints:

```text
xs:hexBinary("0100")
```

### Little-endian

```xquery
xs:hexBinary(bin:pack-integer(256, 4, "LE"))
```

sxml prints:

```text
xs:hexBinary("00010000")
```

### Negative numbers

```xquery
xs:hexBinary(bin:pack-integer(-2, 4))
```

sxml prints:

```text
xs:hexBinary("FFFFFFFE")
```

### Too large for the size: the high octets are dropped

```xquery
xs:hexBinary(bin:pack-integer(65537, 2))
```

sxml prints:

```text
xs:hexBinary("0001")
```

## Notes

- There is no overflow check: the value is taken modulo 256 to the power of `$size`. Check the range yourself if a silent wrap would be a bug.
- The order is one of `"most-significant-first"`, `"big-endian"`, `"BE"`, `"least-significant-first"`, `"little-endian"` or `"LE"`; any other string is a type error (`XPTY0004`).

## Conformance

- **W3C QT4 test suite** (`bin-pack-integer`): 54 passed, 0 failed, 0 errors, 2 wrong error codes, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[bin:unpack-integer](/reference/bin/unpack-integer), [bin:unpack-unsigned-integer](/reference/bin/unpack-unsigned-integer), [bin:pack-double](/reference/bin/pack-double), [bin:join](/reference/bin/join)

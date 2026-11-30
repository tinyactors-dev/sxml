---
title: bin:unpack-float
outline: [2, 3]
---

# bin:unpack-float

<span class="ref-badge ref-complete">Complete</span>

Reads an `xs:float` from the 4 octets at a zero-based offset, in IEEE 754 form, big-endian unless you ask for little-endian.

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

## When to use it

Use it to read 32-bit floating-point fields of a binary format. The result is an `xs:float`; cast it to `xs:double` or `xs:decimal` before arithmetic with other numbers if you need to.

## Examples

```xquery
bin:unpack-float(bin:hex("3FC00000"), 0)
```

sxml prints:

```text
xs:float("1.5")
```

### At an offset

```xquery
bin:unpack-float(bin:hex("00 3FC00000"), 1)
```

sxml prints:

```text
xs:float("1.5")
```

### A round trip

```xquery
bin:unpack-float(bin:pack-float(xs:float(0.1)), 0) eq xs:float(0.1)
```

sxml prints:

```text
true()
```

### Fewer than 4 octets

```xquery
bin:unpack-float(bin:hex("3FC000"), 0)
```

raises `err:index-out-of-range`.

## Conformance

- **W3C QT4 test suite** (`bin-unpack-float`): 25 passed, 0 failed, 0 errors, 2 wrong error codes, 0 not run

## See also

[bin:pack-float](/reference/bin/pack-float), [bin:unpack-double](/reference/bin/unpack-double)

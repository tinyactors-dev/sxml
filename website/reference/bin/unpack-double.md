---
title: bin:unpack-double
outline: [2, 3]
---

# bin:unpack-double

<span class="ref-badge ref-complete">Complete</span>

Reads an `xs:double` from the 8 octets at a zero-based offset, in IEEE 754 form, big-endian unless you ask for little-endian.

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

## When to use it

Use it to read 64-bit floating-point fields of a binary format. The data must hold 8 octets from the offset; for 4-octet fields use `bin:unpack-float`.

## Examples

```xquery
bin:unpack-double(bin:hex("3FF8000000000000"), 0)
```

sxml prints:

```text
1.5e0
```

### Little-endian

```xquery
bin:unpack-double(bin:hex("000000000000F83F"), 0, "LE")
```

sxml prints:

```text
1.5e0
```

### Fewer than 8 octets

```xquery
bin:unpack-double(bin:hex("3FF80000"), 0)
```

raises `err:index-out-of-range`.

## Conformance

- **W3C QT4 test suite** (`bin-unpack-double`): 25 passed, 0 failed, 0 errors, 2 wrong error codes, 0 not run

## See also

[bin:pack-double](/reference/bin/pack-double), [bin:unpack-float](/reference/bin/unpack-float), [bin:unpack-integer](/reference/bin/unpack-integer)

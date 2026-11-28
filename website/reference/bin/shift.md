---
title: bin:shift
outline: [2, 3]
---

# bin:shift

<span class="ref-badge ref-complete">Complete</span>

Shifts all the bits of a binary value left (positive `$by`) or right (negative `$by`), filling with zero bits and keeping the length; bits shifted out are lost.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-shift)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:shift(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $by as xs:integer
) as xs:base64Binary?
```

## When to use it

Use it to move bit fields into place or to multiply and divide by powers of two within a fixed width. The value is treated as one big-endian number, so bits cross octet boundaries. When no bit may be lost, use `bin:rotate`.

## Examples

### Across octet boundaries

```xquery
xs:hexBinary(bin:shift(bin:hex("000001"), 17))
```

sxml prints:

```text
xs:hexBinary("020000")
```

### A negative count shifts right

```xquery
xs:hexBinary(bin:shift(bin:hex("F0"), -4))
```

sxml prints:

```text
xs:hexBinary("0F")
```

### Bits shifted out are gone

```xquery
xs:hexBinary(bin:shift(bin:hex("80"), 1))
```

sxml prints:

```text
xs:hexBinary("00")
```

## Notes

- A shift by at least the number of bits gives all zeros of the same length; the empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-shift`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[bin:rotate](/reference/bin/rotate), [bin:and](/reference/bin/and), [bin:or](/reference/bin/or)

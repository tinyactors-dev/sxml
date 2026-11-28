---
title: bin:is-bit-set
outline: [2, 3]
---

# bin:is-bit-set

<span class="ref-badge ref-complete">Complete</span>

Tells whether the bit at a zero-based position is 1. Position 0 is the most significant bit of the first octet.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-is-bit-set)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:is-bit-set(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $index as xs:integer
) as xs:boolean?
```

## When to use it

Use it to read flags from a binary field. The numbering runs from the start of the value, not from the low end of a number: in a two-octet big-endian value, bit 0 of the number is position 15.

## Examples

```xquery
bin:is-bit-set(bin:hex("80"), 0), bin:is-bit-set(bin:hex("80"), 7)
```

sxml prints:

```text
true()
false()
```

### The last bit of two octets

```xquery
bin:is-bit-set(bin:hex("0001"), 15)
```

sxml prints:

```text
true()
```

### Past the last bit

```xquery
bin:is-bit-set(bin:hex("80"), 8)
```

raises `err:index-out-of-range`.

## Notes

- The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-is-bit-set`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:set-bits](/reference/bin/set-bits), [bin:count-bits-set](/reference/bin/count-bits-set), [bin:and](/reference/bin/and)

---
title: bin:rotate
outline: [2, 3]
---

# bin:rotate

<span class="ref-badge ref-complete">Complete</span>

Rotates the bits of a binary value left (positive `$by`) or right (negative `$by`): bits that leave one end come back at the other, and the length stays the same.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-rotate)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:rotate(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $by as xs:integer
) as xs:base64Binary?
```

## When to use it

Use it for algorithms that rotate words, such as hash functions and checksums. Rotating by a multiple of 8 moves whole octets; when the bits that leave should be dropped instead, use `bin:shift`.

## Examples

### Left and right

```xquery
xs:hexBinary(bin:rotate(bin:hex("81"), 1)), xs:hexBinary(bin:rotate(bin:hex("81"), -1))
```

sxml prints:

```text
xs:hexBinary("03")
xs:hexBinary("C0")
```

### By one octet

```xquery
xs:hexBinary(bin:rotate(bin:hex("1234"), 8))
```

sxml prints:

```text
xs:hexBinary("3412")
```

### The count wraps around the bit length

```xquery
bin:rotate(bin:hex("1234"), 16) eq bin:hex("1234")
```

sxml prints:

```text
true()
```

## Notes

- The empty sequence gives the empty sequence, and an empty binary value stays empty.

## Conformance

- **W3C QT4 test suite** (`bin-rotate`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:shift](/reference/bin/shift), [bin:xor](/reference/bin/xor)

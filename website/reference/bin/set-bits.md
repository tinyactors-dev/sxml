---
title: bin:set-bits
outline: [2, 3]
---

# bin:set-bits

<span class="ref-badge ref-complete">Complete</span>

Returns a binary value with the bits at the given zero-based positions set to 1, or cleared to 0 when `$set` is false. Position 0 is the most significant bit of the first octet.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-set-bits)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:set-bits(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $indices as xs:integer*,
  $set as xs:boolean
) as xs:base64Binary?
```

## When to use it

Use it to change flags by position without building a mask for `bin:or` or `bin:and`. The order of the positions does not matter, and a repeated position counts once.

## Examples

### Setting the first and last bit

```xquery
xs:hexBinary(bin:set-bits(bin:hex("00"), (0, 7), true()))
```

sxml prints:

```text
xs:hexBinary("81")
```

### Clearing them

```xquery
xs:hexBinary(bin:set-bits(bin:hex("FF"), (0, 7), false()))
```

sxml prints:

```text
xs:hexBinary("7E")
```

### Every position must exist

```xquery
bin:set-bits(bin:hex("00"), 8, true())
```

raises `err:index-out-of-range`.

## Notes

- No positions returns the value unchanged; the empty sequence as `$value` gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-set-bits`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:is-bit-set](/reference/bin/is-bit-set), [bin:or](/reference/bin/or), [bin:and](/reference/bin/and)

---
title: bin:or
outline: [2, 3]
---

# bin:or

<span class="ref-badge ref-complete">Complete</span>

Returns the bitwise OR of two binary values of the same length: a bit is set in the result when it is set in either argument.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-or)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:or(
  $value1 as (xs:hexBinary | xs:base64Binary)?,
  $value2 as (xs:hexBinary | xs:base64Binary)?
) as xs:base64Binary?
```

## When to use it

Use it to combine flags or to set the bits of a mask. To set individual bits by position, `bin:set-bits` is more direct.

## Examples

```xquery
xs:hexBinary(bin:or(bin:hex("1200"), bin:hex("0034")))
```

sxml prints:

```text
xs:hexBinary("1234")
```

### The lengths must match

```xquery
bin:or(bin:hex("11"), bin:hex("1122"))
```

raises `err:differing-length-arguments`.

## Notes

- If either argument is the empty sequence, the result is the empty sequence. Pad the shorter value with `bin:pad-left` first if the lengths differ.

## Conformance

- **W3C QT4 test suite** (`bin-or`): 11 passed, 0 failed, 0 errors, 0 not run

## See also

[bin:and](/reference/bin/and), [bin:xor](/reference/bin/xor), [bin:not](/reference/bin/not), [bin:set-bits](/reference/bin/set-bits)

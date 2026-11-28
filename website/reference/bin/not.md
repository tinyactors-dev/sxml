---
title: bin:not
outline: [2, 3]
---

# bin:not

<span class="ref-badge ref-complete">Complete</span>

Returns a binary value of the same length with every bit inverted.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-not)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:not($value as (xs:hexBinary | xs:base64Binary)?) as xs:base64Binary?
```

## When to use it

Use it to build the complement of a mask, for example to clear the bits of a mask with `bin:and($value, bin:not($mask))`.

## Examples

```xquery
xs:hexBinary(bin:not(bin:hex("00FF")))
```

sxml prints:

```text
xs:hexBinary("FF00")
```

### Clearing the bits of a mask

```xquery
xs:hexBinary(bin:and(bin:hex("FF"), bin:not(bin:hex("0F"))))
```

sxml prints:

```text
xs:hexBinary("F0")
```

## Notes

- The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-not`): 5 passed, 0 failed, 0 errors, 0 not run

## See also

[bin:and](/reference/bin/and), [bin:or](/reference/bin/or), [bin:xor](/reference/bin/xor), [bin:set-bits](/reference/bin/set-bits)

---
title: bin:bin
outline: [2, 3]
---

# bin:bin

<span class="ref-badge ref-complete">Complete</span>

Builds a binary value from a string of 0 and 1 digits, ignoring whitespace and underscores and padding on the left with zero bits to a whole number of octets.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-bin)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:bin($value as xs:string?) as xs:base64Binary?
```

## When to use it

Use it for bit masks and flag patterns written the way a data sheet shows them, such as `bin:bin("1000_0001")`; combine the result with `bin:and`, `bin:or` or `bin:is-bit-set`.

## Examples

### Groups of four bits

```xquery
xs:hexBinary(bin:bin("1101_0001_1101_0101"))
```

sxml prints:

```text
xs:hexBinary("D1D5")
```

### Short input is padded to a whole octet

```xquery
xs:hexBinary(bin:bin("101"))
```

sxml prints:

```text
xs:hexBinary("05")
```

```xquery
bin:bin("1021")
```

raises `err:non-numeric-character`.

## Notes

- The padding goes on the left, so `bin:bin("1")` is the octet 01, not 80: the string is read as a number, most significant bit first.

## Conformance

- **W3C QT4 test suite** (`bin-bin`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[bin:hex](/reference/bin/hex), [bin:octal](/reference/bin/octal), [bin:is-bit-set](/reference/bin/is-bit-set), [bin:set-bits](/reference/bin/set-bits)

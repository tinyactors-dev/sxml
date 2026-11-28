---
title: bin:octal
outline: [2, 3]
---

# bin:octal

<span class="ref-badge ref-complete">Complete</span>

Builds a binary value from a string of octal digits: each digit becomes three bits, up to two leading zero bits are dropped, and the bits are padded on the left to whole octets. Whitespace and underscores are ignored.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-octal)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:octal($value as xs:string?) as xs:base64Binary?
```

## When to use it

Use it when the data you read is written in octal, such as Unix file modes. For several separate octal numbers, convert each one and join the results: `tokenize($s) =!> bin:octal() => bin:join()`.

## Examples

### Three digits, one octet

```xquery
xs:hexBinary(bin:octal("377"))
```

sxml prints:

```text
xs:hexBinary("FF")
```

### A larger value takes two octets

```xquery
xs:hexBinary(bin:octal("777"))
```

sxml prints:

```text
xs:hexBinary("01FF")
```

### A leading zero is significant

```xquery
xs:hexBinary(bin:octal("0155"))
```

sxml prints:

```text
xs:hexBinary("006D")
```

```xquery
bin:octal("128")
```

raises `err:non-numeric-character`.

## Notes

- The whole string is one number: `bin:octal("177 177")` is not two octets 7F 7F but the bits of `177177` packed together.

## Conformance

- **W3C QT4 test suite** (`bin-octal`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[bin:hex](/reference/bin/hex), [bin:bin](/reference/bin/bin), [bin:join](/reference/bin/join)

---
title: bin:hex
outline: [2, 3]
---

# bin:hex

<span class="ref-badge ref-complete">Complete</span>

Builds a binary value from hexadecimal digits, ignoring whitespace and underscores and adding a leading zero when the digit count is odd. The result is an `xs:base64Binary`.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-hex)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:hex($value as xs:string?) as xs:base64Binary?
```

## When to use it

Use it to write binary constants readably, such as magic numbers or test data: `bin:hex("25504446")` for `%PDF`. Unlike `xs:hexBinary("…")`, it accepts separators and an odd number of digits.

## Examples

### Separators are allowed

```xquery
bin:hex("1122_3F4E")
```

sxml prints:

```text
xs:base64Binary("ESI/Tg==")
```

### An odd digit count gets a leading zero

```xquery
xs:hexBinary(bin:hex("1 FF"))
```

sxml prints:

```text
xs:hexBinary("01FF")
```

### Only hexadecimal digits

```xquery
bin:hex("CAFEX")
```

raises `err:non-numeric-character`.

## Notes

- The result is an `xs:base64Binary`, so sxml prints it in Base64. Cast it with `xs:hexBinary(…)` to see the digits again; the two binary types compare equal with `eq`.
- The empty sequence gives the empty sequence; the empty string gives an empty binary value.

## Conformance

- **W3C QT4 test suite** (`bin-hex`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:bin](/reference/bin/bin), [bin:octal](/reference/bin/octal), [bin:from-octets](/reference/bin/from-octets), [bin:to-octets](/reference/bin/to-octets)

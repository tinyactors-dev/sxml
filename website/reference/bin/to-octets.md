---
title: bin:to-octets
outline: [2, 3]
---

# bin:to-octets

<span class="ref-badge ref-complete">Complete</span>

Returns the octets of a binary value as a sequence of integers from 0 to 255, in order.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-to-octets)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:to-octets($value as (xs:hexBinary | xs:base64Binary)) as xs:unsignedByte*
```

## When to use it

Use it to process bytes with ordinary sequence functions: sum them for a checksum, map them, or format them. `bin:from-octets` goes back.

## Examples

```xquery
bin:to-octets(bin:hex("1122AAFF"))
```

sxml prints:

```text
17
34
170
255
```

### A simple checksum

```xquery
sum(bin:to-octets(bin:encode-string("ABC"))) mod 256
```

sxml prints:

```text
198
```

### An empty binary value has no octets

```xquery
bin:to-octets(bin:hex(""))
```

sxml prints:

```text

```

## Notes

- The argument is required: `bin:to-octets(())` is a type error (`XPTY0004`), not the empty sequence.
- Each integer is an `xs:unsignedByte`. It takes `xs:hexBinary` and `xs:base64Binary` alike.

## Conformance

- **W3C QT4 test suite** (`bin-to-octets`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:from-octets](/reference/bin/from-octets), [bin:length](/reference/bin/length), [bin:part](/reference/bin/part)

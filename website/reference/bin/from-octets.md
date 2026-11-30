---
title: bin:from-octets
outline: [2, 3]
---

# bin:from-octets

<span class="ref-badge ref-complete">Complete</span>

Builds a binary value from a sequence of integers, each one an octet from 0 to 255.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-from-octets)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:from-octets($values as xs:unsignedByte*) as xs:base64Binary
```

## When to use it

The inverse of `bin:to-octets`: compute bytes as numbers, then turn them into a binary value to write, encode or compare.

## Examples

```xquery
xs:hexBinary(bin:from-octets((17, 34, 170, 255)))
```

sxml prints:

```text
xs:hexBinary("1122AAFF")
```

### Codepoints of ASCII text are its UTF-8 octets

```xquery
bin:from-octets(string-to-codepoints("Hi")) => bin:decode-string()
```

sxml prints:

```text
"Hi"
```

### An integer outside 0 to 255

```xquery
bin:from-octets((1, 256))
```

raises `err:XPTY0004`.

## Notes

- The empty sequence gives an empty binary value, not the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-from-octets`): 5 passed, 0 failed, 0 errors, 4 wrong error codes, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:to-octets](/reference/bin/to-octets), [bin:hex](/reference/bin/hex), [bin:join](/reference/bin/join)

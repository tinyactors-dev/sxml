---
title: bin:encode-string
outline: [2, 3]
---

# bin:encode-string

<span class="ref-badge ref-complete">Complete</span>

Encodes a string into binary data in a given encoding, UTF-8 by default, without adding a byte order mark.

- **Specification:** [EXPath Binary Module 4.0, Text decoding and encoding](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-encode-string)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:encode-string($value as xs:string?, $encoding as xs:string? := 'UTF-8') as xs:base64Binary?
```

## When to use it

Use it before writing text into a binary format, hashing or Base64-encoding it, or measuring its size in octets with `bin:length`.

## Examples

```xquery
xs:hexBinary(bin:encode-string("né"))
```

sxml prints:

```text
xs:hexBinary("6EC3A9")
```

### UTF-16 means big-endian, with no mark

```xquery
xs:hexBinary(bin:encode-string("AB", "UTF-16"))
```

sxml prints:

```text
xs:hexBinary("00410042")
```

### A mark only when the string has one

```xquery
xs:hexBinary(bin:encode-string(char(0xFEFF) || "AB", "UTF-16LE"))
```

sxml prints:

```text
xs:hexBinary("FFFE41004200")
```

### A character the encoding cannot hold

```xquery
bin:encode-string("€", "ISO-8859-1")
```

raises `err:conversion-error`.

## Notes

- sxml supports UTF-8, UTF-16, UTF-16BE, UTF-16LE, ISO-8859-1 and US-ASCII; another name raises `unknown-encoding`.

## Conformance

- **W3C QT4 test suite** (`bin-encode-string`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[bin:decode-string](/reference/bin/decode-string), [bin:length](/reference/bin/length), [bin:to-base64url](/reference/bin/to-base64url)

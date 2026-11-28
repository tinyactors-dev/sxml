---
title: bin:infer-encoding
outline: [2, 3]
---

# bin:infer-encoding

<span class="ref-badge ref-complete">Complete</span>

Looks at the start of encoded text for a byte order mark and returns a record of the encoding to decode it with and the offset at which the text begins.

- **Specification:** [EXPath Binary Module 4.0, Text decoding and encoding](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-infer-encoding)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:infer-encoding(
  $value as (xs:hexBinary | xs:base64Binary),
  $encoding as xs:string? := ()
) as record(encoding as xs:string, offset as xs:integer)
```

## When to use it

Use it when you need to know the encoding itself, for example to report it or to decode only part of the data. To get the text, `bin:decode-string` applies the same rules and needs no separate call.

## Examples

### No byte order mark: UTF-8 from offset 0

```xquery
bin:infer-encoding(bin:hex("41 42 43"))
```

sxml prints:

```text
{"encoding":"UTF-8","offset":0}
```

### A little-endian UTF-16 byte order mark

```xquery
bin:infer-encoding(bin:hex("FFFE 4100 4200"))
```

sxml prints:

```text
{"encoding":"UTF-16LE","offset":2}
```

### UTF-16 without a mark is big-endian

```xquery
bin:infer-encoding(bin:hex("0041 0042"), "UTF-16")
```

sxml prints:

```text
{"encoding":"UTF-16BE","offset":0}
```

```xquery
bin:infer-encoding(bin:hex("41"), "EBCDIC")
```

raises `err:unknown-encoding`.

## Notes

- A byte order mark only counts when it fits the encoding you name: with `"ISO-8859-1"`, the octets EF BB BF are three characters and the offset stays 0.
- sxml supports UTF-8, UTF-16, UTF-16BE, UTF-16LE, ISO-8859-1 and US-ASCII. Without a byte order mark or an encoding it assumes UTF-8.

## Conformance

- **W3C QT4 test suite** (`bin-infer-encoding`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[bin:decode-string](/reference/bin/decode-string), [bin:encode-string](/reference/bin/encode-string)

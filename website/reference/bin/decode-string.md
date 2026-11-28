---
title: bin:decode-string
outline: [2, 3]
---

# bin:decode-string

<span class="ref-badge ref-complete">Complete</span>

Decodes binary data as text in a given encoding, UTF-8 by default, optionally only a range of it. A byte order mark at the start chooses the encoding and is skipped, unless the encoding you name rules it out.

- **Specification:** [EXPath Binary Module 4.0, Text decoding and encoding](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-decode-string)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:decode-string(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $encoding as xs:string? := (),
  $offset as xs:integer? := (),
  $size as xs:integer? := ()
) as xs:string?
```

## When to use it

Use it to read text out of binary data: a file read with `file:read-binary`, a decoded Base64 field, a string field of a binary record (with `$offset` and `$size`).

## Examples

```xquery
bin:decode-string(bin:hex("41 42 43"))
```

sxml prints:

```text
"ABC"
```

### The byte order mark decides, and is not part of the text

```xquery
bin:decode-string(bin:hex("FFFE 4100 4200 4300"))
```

sxml prints:

```text
"ABC"
```

### A range, with keyword arguments

```xquery
bin:decode-string(bin:hex("41 42 43"), offset := 1, size := 1)
```

sxml prints:

```text
"B"
```

### Latin-1 is not UTF-8

```xquery
bin:decode-string(bin:hex("E9"), "ISO-8859-1"), bin:decode-string(bin:hex("C3A9"))
```

sxml prints:

```text
"é"
"é"
```

### Octets that are not valid in the encoding

```xquery
bin:decode-string(bin:hex("E9"))
```

raises `err:conversion-error`.

## Notes

- A character that XML does not allow, such as NUL, also raises `conversion-error`: strip it with `bin:part` or work with `bin:to-octets`.

## Conformance

- **W3C QT4 test suite** (`bin-decode-string`): 79 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[bin:encode-string](/reference/bin/encode-string), [bin:infer-encoding](/reference/bin/infer-encoding), [bin:part](/reference/bin/part)

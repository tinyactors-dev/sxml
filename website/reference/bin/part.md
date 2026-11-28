---
title: bin:part
outline: [2, 3]
---

# bin:part

<span class="ref-badge ref-complete">Complete</span>

Returns the octets of a binary value from a zero-based offset, either a given number of them or all the rest.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-part)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:part(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $offset as xs:integer,
  $size as xs:integer? := ()
) as xs:base64Binary?
```

## When to use it

Use it to cut fields out of a binary record or to read a file's magic number: `bin:part($data, 0, 4) eq bin:hex("25504446")` tests for a PDF. To read a number at an offset directly, use `bin:unpack-integer`.

## Examples

### The first four octets

```xquery
xs:hexBinary(bin:part(bin:hex("11223344556677"), 0, 4))
```

sxml prints:

```text
xs:hexBinary("11223344")
```

### Everything from offset 4

```xquery
xs:hexBinary(bin:part(bin:hex("11223344556677"), 4))
```

sxml prints:

```text
xs:hexBinary("556677")
```

### The range must lie inside the value

```xquery
bin:part(bin:hex("1122"), 1, 2)
```

raises `err:index-out-of-range`.

## Notes

- Unlike `fn:subsequence`, the offset counts from 0 and a range past the end is an error, not a shorter result. A negative size raises `negative-size`.

## Conformance

- **W3C QT4 test suite** (`bin-part`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[bin:length](/reference/bin/length), [bin:find](/reference/bin/find), [bin:insert-before](/reference/bin/insert-before), [bin:unpack-integer](/reference/bin/unpack-integer)

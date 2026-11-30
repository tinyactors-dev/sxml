---
title: bin:pad-left
outline: [2, 3]
---

# bin:pad-left

<span class="ref-badge ref-complete">Complete</span>

Returns a binary value with a number of copies of an octet, zero by default, added in front.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pad-left)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:pad-left(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $count as xs:integer,
  $octet as xs:unsignedByte? := 0
) as xs:base64Binary?
```

## When to use it

Use it to bring a big-endian number to a fixed width, for example to pad a value to the size a format expects. It adds `$count` octets; it does not pad to a total length, so compute the count from `bin:length`.

## Examples

```xquery
xs:hexBinary(bin:pad-left(bin:hex("FFFF"), 3))
```

sxml prints:

```text
xs:hexBinary("000000FFFF")
```

### Padding to a width of 8 octets

```xquery
let $v := bin:hex("0102")
return xs:hexBinary(bin:pad-left($v, 8 - bin:length($v), 255))
```

sxml prints:

```text
xs:hexBinary("FFFFFFFFFFFF0102")
```

```xquery
bin:pad-left(bin:hex("FF"), -1)
```

raises `err:negative-size`.

## Notes

- An octet outside 0 to 255 is a type error (`XPTY0004`).

## Conformance

- **W3C QT4 test suite** (`bin-pad-left`): 10 passed, 0 failed, 0 errors, 3 wrong error codes, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[bin:pad-right](/reference/bin/pad-right), [bin:pack-integer](/reference/bin/pack-integer), [bin:insert-before](/reference/bin/insert-before)

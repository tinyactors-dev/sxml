---
title: bin:pad-right
outline: [2, 3]
---

# bin:pad-right

<span class="ref-badge ref-complete">Complete</span>

Returns a binary value with a number of copies of an octet, zero by default, added at the end.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pad-right)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:pad-right(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $count as xs:integer,
  $octet as xs:unsignedByte? := 0
) as xs:base64Binary?
```

## When to use it

Use it for fixed-width fields that are filled at the end, such as a name padded with spaces or NUL octets in a binary record.

## Examples

```xquery
xs:hexBinary(bin:pad-right(bin:hex("FFFF"), 3))
```

sxml prints:

```text
xs:hexBinary("FFFF000000")
```

### A text field padded with spaces

```xquery
bin:pad-right(bin:encode-string("AB"), 3, 32) => bin:decode-string()
```

sxml prints:

```text
"AB   "
```

```xquery
bin:pad-right(bin:hex("FF"), -1)
```

raises `err:negative-size`.

## Conformance

- **W3C QT4 test suite** (`bin-pad-right`): 10 passed, 0 failed, 0 errors, 3 wrong error codes, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[bin:pad-left](/reference/bin/pad-left), [bin:part](/reference/bin/part)

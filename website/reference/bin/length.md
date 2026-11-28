---
title: bin:length
outline: [2, 3]
---

# bin:length

<span class="ref-badge ref-complete">Complete</span>

Returns the number of octets in a binary value.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-length)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:length($value as (xs:hexBinary | xs:base64Binary)) as xs:integer
```

## When to use it

Use it for size checks and to compute offsets for `bin:part` and `bin:find`. The size of encoded text in octets differs from `string-length`, which counts characters.

## Examples

```xquery
bin:length(bin:hex("FFFF"))
```

sxml prints:

```text
2
```

### Octets, not characters

```xquery
string-length("né"), bin:length(bin:encode-string("né"))
```

sxml prints:

```text
2
3
```

## Notes

- The argument is required: `bin:length(())` is a type error (`XPTY0004`).

## Conformance

- **W3C QT4 test suite** (`bin-length`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:part](/reference/bin/part), [bin:to-octets](/reference/bin/to-octets), [fn:string-length](/reference/fn/string-length)

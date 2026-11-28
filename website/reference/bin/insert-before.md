---
title: bin:insert-before
outline: [2, 3]
---

# bin:insert-before

<span class="ref-badge ref-complete">Complete</span>

Returns a binary value with extra octets inserted at a zero-based offset; the octets from the offset on move up.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-insert-before)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:insert-before(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $offset as xs:integer,
  $extra as (xs:hexBinary | xs:base64Binary)?
) as xs:base64Binary?
```

## When to use it

Use it to splice a field into existing data. An offset of 0 puts the extra octets in front and an offset equal to the length appends them; to concatenate several values, `bin:join` is simpler.

## Examples

```xquery
xs:hexBinary(bin:insert-before(bin:hex("FFFF"), 1, bin:hex("00")))
```

sxml prints:

```text
xs:hexBinary("FF00FF")
```

### At the end

```xquery
xs:hexBinary(bin:insert-before(bin:hex("FFFF"), 2, bin:hex("00")))
```

sxml prints:

```text
xs:hexBinary("FFFF00")
```

### Past the end

```xquery
bin:insert-before(bin:hex("FFFF"), 3, bin:hex("00"))
```

raises `err:index-out-of-range`.

## Notes

- An empty `$extra` returns the value unchanged; an empty `$value` gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-insert-before`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[bin:join](/reference/bin/join), [bin:part](/reference/bin/part), [bin:pad-left](/reference/bin/pad-left)

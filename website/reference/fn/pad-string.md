---
title: fn:pad-string
outline: [2, 3]
---

# fn:pad-string

<span class="ref-badge ref-complete">Complete</span>

Extends a value to a given number of characters by adding a padding string at its end, its start or both sides; a value that is already long enough is returned unchanged.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-pad-string)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:pad-string(
  $value as xs:anyAtomicType?,
  $length as xs:integer,
  $options as map(*)? := {}
) as xs:string
```

## When to use it

Use it to align text in fixed-width output, such as a plain-text table or a fixed-width record. To format a number with leading zeros, `format-integer($n, "000000")` also controls the sign and grouping.

## Examples

### Spaces at the end by default

```xquery
pad-string("abc", 6) || "|"
```

sxml prints:

```text
"abc   |"
```

### Leading zeros

```xquery
pad-string(42, 6, { "padding": "0", "side": "start" })
```

sxml prints:

```text
"000042"
```

### A plain-text table

```xquery
for $row in (["Apple", 3], ["Kiwi", 12])
return pad-string($row?1, 8, { "padding": "." }) || pad-string($row?2, 3, { "side": "start" })
```

sxml prints:

```text
"Apple...  3"
"Kiwi.... 12"
```

### It never truncates

```xquery
pad-string("abcdef", 3)
```

sxml prints:

```text
"abcdef"
```

## Notes

- An empty `padding` raises `FORG0001`. A longer padding string is repeated and cut to fit, so padding "x" to 5 with "ab" gives "xabab".
- Lengths count codepoints, not what a terminal shows: a combining accent counts as one character, and wide CJK characters as one.

## Conformance

- **W3C QT4 test suite** (`fn-pad-string`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here

## See also

[fn:format-integer](/reference/fn/format-integer), [fn:format-number](/reference/fn/format-number), [fn:string-length](/reference/fn/string-length), [fn:substring](/reference/fn/substring)

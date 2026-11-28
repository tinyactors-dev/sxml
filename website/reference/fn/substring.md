---
title: fn:substring
outline: [2, 3]
---

# fn:substring

<span class="ref-badge ref-complete">Complete</span>

Returns the part of a string that starts at a given character position, counting from 1, and runs to the end or for a given number of characters.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring(
  $value as xs:string?,
  $start as xs:numeric,
  $length as xs:numeric? := ()
) as xs:string
```

## When to use it

Use it for fixed positions, such as the year of `"2026-11-28"`. When the cut depends on a delimiter, `substring-before` and `substring-after` say what you mean without arithmetic.

## Examples

### From a position, with and without a length

```xquery
substring("2026-11-28", 1, 4), substring("2026-11-28", 6)
```

sxml prints:

```text
"2026"
"11-28"
```

### Positions outside the string are clipped

```xquery
substring("12345", 0, 3), substring("12345", -42, 1 div 0e0)
```

sxml prints:

```text
"12"
"12345"
```

### Fractional arguments are rounded

```xquery
substring("12345", 1.5, 2.6)
```

sxml prints:

```text
"234"
```

### Positions count codepoints

```xquery
substring("😀abc", 2, 1)
```

sxml prints:

```text
"a"
```

## Notes

- The length is not the end position: `substring($s, 3, 2)` is two characters from the third, not characters 3 to 2. A start of 0 with length 3 gives two characters, since positions 0, 1 and 2 are taken and position 0 does not exist.
- An empty value gives `""`, and so does a `NaN` start or length.

## Conformance

- **W3C QT4 test suite** (`fn-substring`): 74 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here

## See also

[fn:substring-before](/reference/fn/substring-before), [fn:substring-after](/reference/fn/substring-after), [fn:string-length](/reference/fn/string-length), [fn:graphemes](/reference/fn/graphemes), [fn:characters](/reference/fn/characters)

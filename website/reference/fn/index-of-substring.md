---
title: fn:index-of-substring
outline: [2, 3]
---

# fn:index-of-substring

<span class="ref-badge ref-complete">Complete</span>

Returns the character position of every place where a substring starts in a string, in ascending order, including overlapping matches; the empty sequence when there is none.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-of-substring)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:index-of-substring($value as xs:string?, $substring as xs:string?) as xs:integer*
```

## When to use it

Use it where you need the position itself, for example to cut with `substring`. To find the first or the last occurrence, take `head` or `foot` of the result. `index-of` is a different function: it finds items in a sequence, not text in a string.

## Examples

### Every occurrence, overlapping ones too

```xquery
index-of-substring("banana", "an"), index-of-substring("banana", "ana")
```

sxml prints:

```text
2
4
2
4
```

### The last separator

```xquery
foot(index-of-substring("2026-09-29", "-"))
```

sxml prints:

```text
8
```

### No match

```xquery
index-of-substring("banana", "x")
```

sxml prints:

```text

```

## Notes

- Comparison is always by codepoint; there is no collation argument, so the match is case-sensitive.
- An empty substring matches at every position from 1 to `string-length($value) + 1`.

## Conformance

- **W3C QT4 test suite** (`fn-index-of-substring`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:index-of](/reference/fn/index-of), [fn:contains](/reference/fn/contains), [fn:substring-before](/reference/fn/substring-before), [fn:substring](/reference/fn/substring), [fn:analyze-string](/reference/fn/analyze-string)

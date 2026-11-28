---
title: fn:contains
outline: [2, 3]
---

# fn:contains

<span class="ref-badge ref-complete">Complete</span>

Tests whether a string contains another anywhere, as a run of characters, by codepoints or under a collation.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:contains(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## When to use it

Use it for plain substring tests. To match a whole word in a list such as a `class` attribute, use `contains-token`; for patterns, use `matches`; for the position of the match, `index-of-substring`.

## Examples

### A substring test

```xquery
contains("banana", "nan"), contains("banana", "NAN")
```

sxml prints:

```text
true()
false()
```

### Filtering nodes

With this document as the context item:

```xml
<books><title>XPath in Practice</title><title>Learning XSLT</title></books>
```

```xquery
//title[contains(., "XSLT")] ! string()
```

sxml prints:

```text
"Learning XSLT"
```

### Ignoring case with a collation

```xquery
contains("Hello World", "world", collation({ "strength": "secondary" }))
```

sxml prints:

```text
true()
```

### The empty string is in every string

```xquery
contains("abc", ""), contains((), "")
```

sxml prints:

```text
true()
true()
```

## Notes

- An empty sequence counts as `""`, so `contains($s, ())` is always true, which can hide a misspelt path in the second argument.
- An unknown collation URI raises `FOCH0002`.

## Conformance

- **W3C QT4 test suite** (`fn-contains`): 82 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:contains-token](/reference/fn/contains-token), [fn:starts-with](/reference/fn/starts-with), [fn:ends-with](/reference/fn/ends-with), [fn:matches](/reference/fn/matches), [fn:index-of-substring](/reference/fn/index-of-substring)

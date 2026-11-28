---
title: fn:starts-with
outline: [2, 3]
---

# fn:starts-with

<span class="ref-badge ref-complete">Complete</span>

Tests whether a string begins with another, by codepoints or under a collation.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-starts-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:starts-with(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## When to use it

Use it for prefixes: URL schemes, identifiers with a namespace prefix, keys of one kind. For a pattern rather than a fixed prefix, use `matches($s, "^...")`.

## Examples

### A prefix test

```xquery
starts-with("tattoo", "tat"), starts-with("tattoo", "att")
```

sxml prints:

```text
true()
false()
```

### Selecting by prefix

With this document as the context item:

```xml
<links><a href="https://example.com/"/><a href="mailto:ada@example.com"/><a href="https://example.org/"/></links>
```

```xquery
count(//a[starts-with(@href, "https:")])
```

sxml prints:

```text
2
```

### Case-insensitive

```xquery
starts-with("HTTPS://example.com", "https:", "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
true()
```

## Notes

- Every string starts with `""`, and an empty sequence counts as `""`: `starts-with((), "a")` is false, `starts-with("a", ())` is true.

## Conformance

- **W3C QT4 test suite** (`fn-starts-with`): 69 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:ends-with](/reference/fn/ends-with), [fn:contains](/reference/fn/contains), [fn:substring-after](/reference/fn/substring-after), [fn:matches](/reference/fn/matches)

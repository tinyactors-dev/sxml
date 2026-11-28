---
title: fn:substring-before
outline: [2, 3]
---

# fn:substring-before

<span class="ref-badge ref-complete">Complete</span>

Returns the part of a string before the first occurrence of a separator, or `""` when the separator does not occur.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring-before(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:string
```

## When to use it

Use it to take the first field of a delimited value, such as the year of a date or the user of an e-mail address. To cut at the last occurrence, use `substring-before-last`; for many fields, `tokenize`.

## Examples

### Up to the first separator

```xquery
substring-before("2026-11-28", "-"), substring-before("ada@example.com", "@")
```

sxml prints:

```text
"2026"
"ada"
```

### No separator, nothing

```xquery
substring-before("abc", "x")
```

sxml prints:

```text
""
```

### Splitting a prefixed name

With this document as the context item:

```xml
<item ref="cat:42"/>
```

```xquery
substring-before(/item/@ref, ":"), substring-after(/item/@ref, ":")
```

sxml prints:

```text
"cat"
"42"
```

## Notes

- A missing separator gives `""`, not the whole string, so it cannot be told apart from a separator at the start. Test with `contains` first when the difference matters.

## Conformance

- **W3C QT4 test suite** (`fn-substring-before`): 59 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:substring-after](/reference/fn/substring-after), [fn:substring-before-last](/reference/fn/substring-before-last), [fn:tokenize](/reference/fn/tokenize), [fn:substring](/reference/fn/substring)

---
title: fn:min
outline: [2, 3]
---

# fn:min

<span class="ref-badge ref-complete">Complete</span>

Returns the smallest of a sequence of comparable atomic values: numbers, strings (by collation), dates, times or durations; `()` for the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-min)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:min(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:anyAtomicType?
```

## When to use it

For the item with the smallest key, such as the cheapest product rather than its price, use `lowest`.

## Examples

```xquery
min((3, 10, 2))
```

sxml prints:

```text
2
```

### Strings use the collation: by codepoint, upper case first

```xquery
min(("apple", "Banana")), min(("apple", "Banana"), "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
"Banana"
"apple"
```

### The earliest date in a document

With this document as the context item:

```xml
<orders><order date="2026-03-01"/><order date="2026-01-15"/></orders>
```

```xquery
min(/orders/order/@date ! xs:date(.))
```

sxml prints:

```text
xs:date("2026-01-15")
```

### The empty sequence gives the empty sequence

```xquery
min(())
```

sxml prints:

```text

```

## Notes

- Untyped values are compared as `xs:double`, so a date in an attribute must be cast to `xs:date` first, as above; uncast, it raises `FORG0001`.

## Conformance

- **W3C QT4 test suite** (`fn-min`): 213 passed, 0 failed, 0 errors, 19 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:max](/reference/fn/max), [fn:lowest](/reference/fn/lowest), [fn:sort](/reference/fn/sort)

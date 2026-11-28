---
title: fn:max
outline: [2, 3]
---

# fn:max

<span class="ref-badge ref-complete">Complete</span>

Returns the largest of a sequence of comparable atomic values: numbers, strings (by collation), dates, times or durations; `()` for the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-max)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:max(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:anyAtomicType?
```

## When to use it

For the item with the largest key, such as the order with the highest total rather than the total itself, use `highest`.

## Examples

```xquery
max((3, 10, 2))
```

sxml prints:

```text
10
```

### Untyped values compare as numbers, strings as strings

With this document as the context item:

```xml
<prices><p>3</p><p>10</p></prices>
```

```xquery
max(/prices/p), max(/prices/p ! string())
```

sxml prints:

```text
1.0e1
"3"
```

### Dates

```xquery
max((xs:date("2026-01-15"), xs:date("2026-03-01")))
```

sxml prints:

```text
xs:date("2026-03-01")
```

### Values of different kinds

```xquery
max((1, "a"))
```

raises `err:FORG0006`.

## Notes

- `NaN` wins: if any value is `NaN`, the result is `NaN`.
- Mixed numeric types are compared by value, but the result keeps its own type: `max((1e0, 2))` is the `xs:integer` 2, not a double.

## Conformance

- **W3C QT4 test suite** (`fn-max`): 216 passed, 0 failed, 0 errors, 16 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:min](/reference/fn/min), [fn:highest](/reference/fn/highest), [fn:sort](/reference/fn/sort), [fn:avg](/reference/fn/avg)

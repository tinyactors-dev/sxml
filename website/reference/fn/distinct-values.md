---
title: fn:distinct-values
outline: [2, 3]
---

# fn:distinct-values

<span class="ref-badge ref-complete">Complete</span>

Removes duplicate atomic values from a sequence, keeping the first of each set of equal values, in the order they first appear.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-distinct-values)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:distinct-values(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:anyAtomicType*
```

## When to use it

Use it for "the different values of": the categories used in a catalog, the customers who ordered. It works on atomized values, so nodes become their string values; to keep whole nodes, group them with `group by` in XQuery or `xsl:for-each-group` in XSLT.

## Examples

```xquery
distinct-values(("b", "a", "b", "c", "a"))
```

sxml prints:

```text
"b"
"a"
"c"
```

### The different values of an attribute

With this document as the context item:

```xml
<orders><order customer="ada"/><order customer="bo"/><order customer="ada"/></orders>
```

```xquery
distinct-values(/orders/order/@customer)
```

sxml prints:

```text
"ada"
"bo"
```

### Numbers are equal across types, strings are not numbers

```xquery
count(distinct-values((1, 1.0, 1e0, "1")))
```

sxml prints:

```text
2
```

### A collation decides which strings are equal

```xquery
distinct-values(("a", "A", "b"), "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
"a"
"b"
```

## Notes

- `NaN` counts as equal to itself here, so several `NaN` values leave one.

## Conformance

- **W3C QT4 test suite** (`fn-distinct-values`): 119 passed, 1 failed, 0 errors, 5 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-distinct-values/cbcl-distinct-values-002c` (XQ40, fail). F&O 4.0 compares numbers by atomic-equal without numeric promotion. The fixture merges distinct binary representations of 333.3.

:::

## See also

[fn:duplicate-values](/reference/fn/duplicate-values), [fn:all-different](/reference/fn/all-different), [fn:index-of](/reference/fn/index-of), [fn:deep-equal](/reference/fn/deep-equal)

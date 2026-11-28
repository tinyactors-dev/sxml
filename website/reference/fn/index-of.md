---
title: fn:index-of
outline: [2, 3]
---

# fn:index-of

<span class="ref-badge ref-complete">Complete</span>

Returns the positions at which a value occurs in a sequence of atomic values, in ascending order; `()` when it does not occur.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:index-of(
  $input as xs:anyAtomicType*,
  $target as xs:anyAtomicType,
  $collation as xs:string? := fn:default-collation()
) as xs:integer*
```

## When to use it

Use it to find where a value is, for example the column of a header in a CSV row, then pick the same position in other rows. To find positions by a condition rather than a value, use `index-where`.

## Examples

```xquery
index-of((10, 20, 10, 30), 10)
```

sxml prints:

```text
1
3
```

### The column of a header

With `$header` bound to:

```xquery
tokenize("sku,qty,price", ",")
```

With `$row` bound to:

```xquery
tokenize("A1,3,9.50", ",")
```

```xquery
$row[index-of($header, "price")]
```

sxml prints:

```text
"9.50"
```

### Values that cannot be compared simply do not match

```xquery
index-of((1, "1", 1.0), 1)
```

sxml prints:

```text
1
3
```

### Nodes are atomized

With this document as the context item:

```xml
<colors><c>red</c><c>green</c></colors>
```

```xquery
index-of(/colors/c, "green")
```

sxml prints:

```text
2
```

## Notes

- The first argument is atomized, so an array contributes its members: `index-of([1, [5, 6]], 6)` is 3.

## Conformance

- **W3C QT4 test suite** (`fn-index-of`): 61 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:index-where](/reference/fn/index-where), [fn:items-at](/reference/fn/items-at), [fn:distinct-values](/reference/fn/distinct-values), [fn:contains-subsequence](/reference/fn/contains-subsequence)

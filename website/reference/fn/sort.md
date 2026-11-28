---
title: fn:sort
outline: [2, 3]
---

# fn:sort

<span class="ref-badge ref-complete">Complete</span>

Sorts a sequence in ascending order, by the items' atomized values or by a key function; strings use a collation, and the sort is stable.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sort(
  $input as item()*,
  $collation as xs:string? := fn:default-collation(),
  $key as (fn($item as item()) as xs:anyAtomicType*)? := fn:data#1
) as item()*
```

## When to use it

Pass `()` as the collation to keep the default and give a key as the third argument: `sort($orders, (), fn($o) { xs:decimal($o/@total) })`. For descending order or several keys with different directions, use `sort-by`; for a comparator function, `sort-with`.

## Examples

```xquery
sort((3, 1, 2))
```

sxml prints:

```text
1
2
3
```

### Untyped values sort as strings

With this document as the context item:

```xml
<prices><p v="10"/><p v="9"/><p v="100"/></prices>
```

```xquery
sort(/prices/p/@v) ! string(), sort(/prices/p, (), fn($p) { xs:integer($p/@v) }) ! string(@v)
```

sxml prints:

```text
"10"
"100"
"9"
"9"
"10"
"100"
```

### A key function

```xquery
sort((1, -2, 5, -10), (), abs#1)
```

sxml prints:

```text
1
-2
5
-10
```

### A case-insensitive collation

```xquery
sort(("b", "C", "a")), sort(("b", "C", "a"), "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
"C"
"a"
"b"
"a"
"b"
"C"
```

## Notes

- Values that cannot be compared, such as a number and a string, raise `XPTY0004`.
- To reverse the order, wrap the call in `reverse`, or use `sort-by` with `"order": "descending"`, which keeps equal items in their original order.

## Conformance

- **W3C QT4 test suite** (`fn-sort`): 50 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 2 not run here

## See also

[fn:sort-by](/reference/fn/sort-by), [fn:sort-with](/reference/fn/sort-with), [fn:reverse](/reference/fn/reverse), [fn:highest](/reference/fn/highest), [fn:lowest](/reference/fn/lowest)

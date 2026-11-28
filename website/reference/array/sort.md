---
title: array:sort
outline: [2, 3]
---

# array:sort

<span class="ref-badge ref-complete">Complete</span>

Returns the members of an array in ascending order of a sort key, by default the member's atomized value, optionally with a collation for strings. Members with equal keys keep their order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:sort(
  $array as array(*),
  $collation as xs:string? := fn:default-collation(),
  $key as (fn($member as item()*) as xs:anyAtomicType*)? := fn:data#1
) as array(*)
```

## When to use it

For descending order or several keys, use `array:sort-by`; for an order no key expresses, `array:sort-with`.

## Examples

```xquery
array:sort([3, 1, 2])
```

sxml prints:

```text
[1,2,3]
```

### A key function

```xquery
array:sort([1, -2, 5, -10], (), abs#1)
```

sxml prints:

```text
[1,-2,5,-10]
```

### Strings by codepoint, or by a collation

```xquery
array:sort(["b", "a", "B"]),
array:sort(["b", "a", "B"], "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
["B","a","b"]
["a","b","B"]
```

### Keys that do not compare

```xquery
array:sort([1, "a"])
```

raises `err:XPTY0004`.

## Notes

- A member that is a sequence is compared item by item, so `()` sorts first: `array:sort([(3, 1), (2, 9), ()])` is `[ (), (2, 9), (3, 1) ]`.

## Conformance

- **W3C QT4 test suite** (`array-sort`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:sort-by](/reference/array/sort-by), [array:sort-with](/reference/array/sort-with), [fn:sort](/reference/fn/sort), [array:reverse](/reference/array/reverse)

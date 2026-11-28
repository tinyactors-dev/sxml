---
title: array:size
outline: [2, 3]
---

# array:size

<span class="ref-badge ref-complete">Complete</span>

Returns the number of members in an array. A member that is a sequence, even an empty one, counts once.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-size)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:size($array as array(*)) as xs:integer
```

## When to use it

`count($array)` is 1 for any array, the array being one item; `count($array?*)` counts the items inside, which is not the same either.

## Examples

### Members, items and the array

```xquery
array:size([1, (2, 3), ()]), count([1, (2, 3), ()]?*), count([1, (2, 3), ()])
```

sxml prints:

```text
3
3
1
```

```xquery
array:size([])
```

sxml prints:

```text
0
```

## Conformance

- **W3C QT4 test suite** (`array-size`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:empty](/reference/array/empty), [map:size](/reference/map/size), [fn:count](/reference/fn/count)

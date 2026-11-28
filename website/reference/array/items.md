---
title: array:items
outline: [2, 3]
---

# array:items

<span class="ref-badge ref-complete">Complete</span>

Returns the members of an array concatenated into one sequence; the boundaries between members are lost.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-items)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:items($array as array(*)) as item()*
```

## When to use it

The same as `$array?*`. It goes one level down only: nested arrays stay arrays (use `array:flatten` for all levels). To keep members apart, use `array:members` or `array:split`.

## Examples

```xquery
array:items([1, (2, 3), [4]])
```

sxml prints:

```text
1
2
3
[4]
```

### An empty member vanishes

```xquery
count(array:items([1, (), 2]))
```

sxml prints:

```text
2
```

## Conformance

- **W3C QT4 test suite** (`array-items`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[array:flatten](/reference/array/flatten), [array:members](/reference/array/members), [array:split](/reference/array/split), [map:items](/reference/map/items)

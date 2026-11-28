---
title: array:flatten
outline: [2, 3]
---

# array:flatten

<span class="ref-badge ref-complete">Complete</span>

Replaces every array in a sequence by its members, at any depth, and returns the resulting flat sequence of items.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-flatten)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:flatten($input as item()*) as item()*
```

## When to use it

Use it to get all leaf values out of nested arrays such as parsed JSON matrices. For one level only, `$array?*` (or `array:items`) is enough; maps are left alone either way.

## Examples

```xquery
array:flatten([1, [2, [3, 4]], (5, [6])])
```

sxml prints:

```text
1
2
3
4
5
6
```

### One level against all levels

```xquery
count([[1, 2], [3]]?*), count(array:flatten([[1, 2], [3]]))
```

sxml prints:

```text
2
3
```

### Maps are not looked into

```xquery
array:flatten([{ "a": [1] }])
```

sxml prints:

```text
{"a":[1]}
```

## Conformance

- **W3C QT4 test suite** (`array-flatten`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:items](/reference/array/items), [array:join](/reference/array/join), [map:find](/reference/map/find)

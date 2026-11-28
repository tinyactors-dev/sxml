---
title: map:items
outline: [2, 3]
---

# map:items

<span class="ref-badge ref-complete">Complete</span>

Returns the values of all entries of a map, in the map's order, concatenated into one sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-items)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:items($map as map(*)) as item()*
```

## When to use it

The same as `$map?*`. Since the values are concatenated, an empty value vanishes and a multi-item value is spread out; use `map:for-each` or `map:entries` when you need to keep values apart.

## Examples

```xquery
map:items({ "a": 1, "b": (2, 3), "c": () })
```

sxml prints:

```text
1
2
3
```

### Summing a map's values

```xquery
sum(map:items({ "pen": 2, "ink": 7 }))
```

sxml prints:

```text
9
```

## Conformance

- **W3C QT4 test suite** (`map-items`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[map:keys](/reference/map/keys), [map:entries](/reference/map/entries), [array:items](/reference/array/items)

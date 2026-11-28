---
title: map:size
outline: [2, 3]
---

# map:size

<span class="ref-badge ref-complete">Complete</span>

Returns the number of entries in a map.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-size)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:size($map as map(*)) as xs:integer
```

## When to use it

`count($map)` is always 1, because a map is a single item: use `map:size` to count its entries.

## Examples

### Entries, not items

```xquery
map:size({ "a": (1, 2, 3), "b": () }), count({ "a": (1, 2, 3), "b": () })
```

sxml prints:

```text
2
1
```

```xquery
map:size({})
```

sxml prints:

```text
0
```

## Conformance

- **W3C QT4 test suite** (`map-size`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[map:empty](/reference/map/empty), [map:keys](/reference/map/keys), [array:size](/reference/array/size)

---
title: map:find
outline: [2, 3]
---

# map:find

<span class="ref-badge ref-complete">Complete</span>

Searches maps and arrays at any depth for entries with a given key and returns all their values as one array, depth first: in entry and member order, each entry's value before the matches nested inside it.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-find)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:find($input as item()*, $key as xs:anyAtomicType) as array(*)
```

## When to use it

Use it to pull a field out of parsed JSON without knowing where it is nested. When you know the path, a lookup such as `$json?items?*?id` is clearer and cheaper, and JNode paths say where a match was found.

## Examples

### At every depth, inside arrays too

```xquery
map:find(({ "id": 1, "kids": [ { "id": 2 } ] }, [ { "id": 3 } ]), "id")
```

sxml prints:

```text
[1,2,3]
```

### Each value is one member, even an empty one

```xquery
map:find({ "a": (), "b": { "a": (4, 5) } }, "a")
```

sxml prints:

```text
[(),(4,5)]
```

### Nothing found

```xquery
map:find(parse-json('{ "x": 1 }'), "y")
```

sxml prints:

```text
[]
```

## Notes

- The result is always an array, so test `array:empty`, not `empty`, for "not found".

## Conformance

- **W3C QT4 test suite** (`map-find`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[map:get](/reference/map/get), [map:contains](/reference/map/contains), [array:flatten](/reference/array/flatten)

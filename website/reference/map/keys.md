---
title: map:keys
outline: [2, 3]
---

# map:keys

<span class="ref-badge ref-complete">Complete</span>

Returns the keys of a map as a sequence of atomic values, in the map's order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-keys)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:keys($map as map(*)) as xs:anyAtomicType*
```

## When to use it

Maps keep their entries in the order they were added, so the keys of a map constructor come back as written. Sort them (`sort(map:keys($m))`) when the output must not depend on how the map was built.

## Examples

### Insertion order

```xquery
map:keys({ "z": 1, "y": 2, "x": 3 })
```

sxml prints:

```text
"z"
"y"
"x"
```

### A new key goes last; replacing a value keeps its place

```xquery
map:keys(map:put(map:put({ "z": 1, "y": 2 }, "a", 3), "z", 0))
```

sxml prints:

```text
"z"
"y"
"a"
```

### Keys keep their types

```xquery
map:keys({ 1: "x", "1": "y" }) ! (. instance of xs:integer)
```

sxml prints:

```text
true()
false()
```

## Conformance

- **W3C QT4 test suite** (`map-keys`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[map:items](/reference/map/items), [map:contains](/reference/map/contains), [map:size](/reference/map/size), [map:for-each](/reference/map/for-each)

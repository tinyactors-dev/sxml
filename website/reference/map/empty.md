---
title: map:empty
outline: [2, 3]
---

# map:empty

<span class="ref-badge ref-complete">Complete</span>

Tells whether a map has no entries.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-empty)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:empty($map as map(*)) as xs:boolean
```

## When to use it

It reads better than `map:size($m) eq 0`. A map is never "empty" as a sequence: `empty({})` is false, because the map itself is one item.

## Examples

```xquery
map:empty({}), map:empty({ "a": 1 })
```

sxml prints:

```text
true()
false()
```

### Not the same as fn:empty

```xquery
map:empty({}), empty({})
```

sxml prints:

```text
true()
false()
```

### An entry whose value is empty still counts

```xquery
map:empty({ "a": () })
```

sxml prints:

```text
false()
```

## Conformance

- **W3C QT4 test suite** (`map-empty`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[map:size](/reference/map/size), [array:empty](/reference/array/empty), [fn:empty](/reference/fn/empty)

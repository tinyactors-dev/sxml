---
title: map:get
outline: [2, 3]
---

# map:get

<span class="ref-badge ref-complete">Complete</span>

Returns the value stored under a key, or the empty sequence (or a default you give) when the map has no such key.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-get)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:get(
  $map as map(*),
  $key as xs:anyAtomicType,
  $default as item()* := ()
) as item()*
```

## When to use it

The lookup operator `$map?key` and `$map("key")` do the same for one map; `map:get` is the form to use with a computed key in a pipeline, or when you need a default.

## Examples

```xquery
map:get({ "pen": 2, "ink": 7 }, "ink")
```

sxml prints:

```text
7
```

### A default for a missing key

```xquery
map:get({ "pen": 2 }, "pad"), map:get({ "pen": 2 }, "pad", 0)
```

sxml prints:

```text
0
```

### The default is not used for a key that is present

```xquery
map:get({ "note": () }, "note", "none")
```

sxml prints:

```text

```

## Notes

- Numeric keys match by value, so `map:get({ 1: "x" }, 1.0e0)` is `"x"`; a string never matches a number.

## Conformance

- **W3C QT4 test suite** (`map-get`): 42 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[map:contains](/reference/map/contains), [map:find](/reference/map/find), [map:put](/reference/map/put), [array:get](/reference/array/get)

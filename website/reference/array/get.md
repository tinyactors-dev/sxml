---
title: array:get
outline: [2, 3]
---

# array:get

<span class="ref-badge ref-complete">Complete</span>

Returns the member at a position, counting from 1. A position outside the array is an error, unless a third argument gives a default to return instead.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-get)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:get($array as array(*), $position as xs:integer) as item()*
```

```xquery
array:get(
  $array as array(*),
  $position as xs:integer,
  $default as item()*
) as item()*
```

## When to use it

`$array(2)` and `$array?2` do the same as the two-argument form. Use `array:get` with a default where a missing member is expected, as in optional columns of a row.

## Examples

```xquery
array:get(["a", ("b", "c")], 2)
```

sxml prints:

```text
"b"
"c"
```

### A default instead of an error

```xquery
array:get(["a"], 2, "none")
```

sxml prints:

```text
"none"
```

### Out of bounds

```xquery
array:get(["a"], 2)
```

raises `err:FOAY0001`.

## Notes

- Positions start at 1: `array:get($a, 0)` is always out of bounds.

## Conformance

- **W3C QT4 test suite** (`array-get`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:head](/reference/array/head), [array:foot](/reference/array/foot), [array:put](/reference/array/put), [map:get](/reference/map/get), [fn:items-at](/reference/fn/items-at)

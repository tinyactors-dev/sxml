---
title: array:remove
outline: [2, 3]
---

# array:remove

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of an array without the members at the given positions; the other members keep their order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-remove)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:remove($array as array(*), $positions as xs:integer*) as array(*)
```

## When to use it

Pair it with `array:index-where` to drop members by a test, or use `array:filter` directly. Unlike `fn:remove`, a position outside the array is an error, not ignored.

## Examples

```xquery
array:remove(["a", "b", "c", "d"], (1, 3))
```

sxml prints:

```text
["b","d"]
```

### No positions, no change

```xquery
array:remove(["a", "b"], ())
```

sxml prints:

```text
["a","b"]
```

### Out of bounds

```xquery
array:remove(["a"], 2)
```

raises `err:FOAY0001`.

## Notes

- A position given twice removes one member: `array:remove(["a", "b"], (1, 1))` is `[ "b" ]`.

## Conformance

- **W3C QT4 test suite** (`array-remove`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[array:filter](/reference/array/filter), [array:index-where](/reference/array/index-where), [array:put](/reference/array/put), [map:remove](/reference/map/remove), [fn:remove](/reference/fn/remove)

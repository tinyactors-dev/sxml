---
title: array:put
outline: [2, 3]
---

# array:put

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of an array with the member at one position replaced by a new value. The array keeps its size.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-put)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:put(
  $array as array(*),
  $position as xs:integer,
  $member as item()*
) as array(*)
```

## When to use it

Arrays are immutable: bind the result. `array:put` cannot grow an array; use `array:append` or `array:insert-before` for that.

## Examples

```xquery
array:put(["a", "b", "c"], 2, ("d", "e"))
```

sxml prints:

```text
["a",("d","e"),"c"]
```

### No new positions

```xquery
array:put([], 1, "x")
```

raises `err:FOAY0001`.

## Conformance

- **W3C QT4 test suite** (`array-put`): 15 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:get](/reference/array/get), [array:insert-before](/reference/array/insert-before), [array:append](/reference/array/append), [map:put](/reference/map/put)

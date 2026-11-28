---
title: array:insert-before
outline: [2, 3]
---

# array:insert-before

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of an array with a new member inserted at a position; the members from that position on move one place up.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-insert-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:insert-before(
  $array as array(*),
  $position as xs:integer,
  $member as item()*
) as array(*)
```

## When to use it

Position 1 prepends, and one past the last member appends, as `array:append` does. The new member is one member even when it is a sequence.

## Examples

```xquery
array:insert-before(["a", "b", "c"], 2, ("x", "y"))
```

sxml prints:

```text
["a",("x","y"),"b","c"]
```

### Prepending

```xquery
array:insert-before([2, 3], 1, 1)
```

sxml prints:

```text
[1,2,3]
```

### Past the end plus one

```xquery
array:insert-before(["a"], 3, "z")
```

raises `err:FOAY0001`.

## Conformance

- **W3C QT4 test suite** (`array-insert-before`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:append](/reference/array/append), [array:put](/reference/array/put), [array:remove](/reference/array/remove), [fn:insert-before](/reference/fn/insert-before)

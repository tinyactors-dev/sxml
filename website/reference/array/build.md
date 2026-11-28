---
title: array:build
outline: [2, 3]
---

# array:build

<span class="ref-badge ref-complete">Complete</span>

Makes an array with one member per input item, each member the result of a function applied to the item (by default the item itself).

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-build)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:build(
  $input as item()*,
  $action as (fn($item as item(), $pos as xs:integer) as item()*)? := fn:identity#1
) as array(*)
```

## When to use it

Use it when each member should be a sequence, which the array constructor `array { }` cannot do: `array { (1 to 3) ! (1 to .) }` flattens into six members, `array:build` keeps three.

## Examples

```xquery
array:build(1 to 3, fn { . * . })
```

sxml prints:

```text
[1,4,9]
```

### Each result, a sequence, is one member

```xquery
array:build(1 to 3, fn { 1 to . })
```

sxml prints:

```text
[1,(1,2),(1,2,3)]
```

### The position as a second argument

```xquery
array:build(("pen", "ink"), fn($item, $pos) { $pos || ". " || $item })
```

sxml prints:

```text
["1. pen","2. ink"]
```

### Without a function: one item per member

```xquery
array:build(("a", "b"))
```

sxml prints:

```text
["a","b"]
```

## Conformance

- **W3C QT4 test suite** (`array-build`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[array:for-each](/reference/array/for-each), [array:of-members](/reference/array/of-members), [map:build](/reference/map/build), [fn:for-each](/reference/fn/for-each)

---
title: array:index-where
outline: [2, 3]
---

# array:index-where

<span class="ref-badge ref-complete">Complete</span>

Returns the positions of the members for which a predicate returns true, in ascending order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-index-where)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:index-where(
  $array as array(*),
  $predicate as fn($member as item()*, $pos as xs:integer) as xs:boolean?
) as xs:integer*
```

## When to use it

Use it to find where matching members are, for example to `array:remove` them or to look up the same positions in a parallel array. To get the members themselves, `array:filter` is direct.

## Examples

```xquery
array:index-where([10, 25, 30], fn { . gt 20 })
```

sxml prints:

```text
2
3
```

### Members that are empty

```xquery
array:index-where([ (), 1, () ], empty#1)
```

sxml prints:

```text
1
3
```

### Removing what matches

```xquery
let $a := ["pen", "", "ink", ""]
return array:remove($a, array:index-where($a, fn { . eq "" }))
```

sxml prints:

```text
["pen","ink"]
```

## Notes

- The predicate may take a second parameter, the position.

## Conformance

- **W3C QT4 test suite** (`array-index-where`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[array:index-of](/reference/array/index-of), [array:filter](/reference/array/filter), [fn:index-where](/reference/fn/index-where)

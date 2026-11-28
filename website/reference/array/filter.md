---
title: array:filter
outline: [2, 3]
---

# array:filter

<span class="ref-badge ref-complete">Complete</span>

Returns an array of the members for which a predicate returns true, in their original order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-filter)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:filter(
  $array as array(*),
  $predicate as fn($member as item()*, $pos as xs:integer) as xs:boolean?
) as array(*)
```

## When to use it

The predicate sees each member whole, so members that are sequences can be tested as sequences, which a filter on the flattened items (`$array?*[...]`) cannot do.

## Examples

```xquery
array:filter([1, 2, 3, 4], fn { . mod 2 = 0 })
```

sxml prints:

```text
[2,4]
```

### Testing members that are sequences

```xquery
array:filter([ (1, 2), (), 3 ], exists#1)
```

sxml prints:

```text
[(1,2),3]
```

### By position

```xquery
array:filter(["a", "b", "c"], fn($m, $pos) { $pos ne 2 })
```

sxml prints:

```text
["a","c"]
```

## Conformance

- **W3C QT4 test suite** (`array-filter`): 18 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:index-where](/reference/array/index-where), [array:for-each](/reference/array/for-each), [fn:filter](/reference/fn/filter), [map:filter](/reference/map/filter)

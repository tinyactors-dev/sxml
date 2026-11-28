---
title: array:for-each-pair
outline: [2, 3]
---

# array:for-each-pair

<span class="ref-badge ref-complete">Complete</span>

Walks two arrays side by side and returns an array of the results of a function called with each pair of members. The result is as long as the shorter array.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-for-each-pair)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:for-each-pair(
  $array1 as array(*),
  $array2 as array(*),
  $action as fn($member1 as item()*, $member2 as item()*, $pos as xs:integer) as item()*
) as array(*)
```

## When to use it

Use it to zip arrays, such as column headers with a row of values.

## Examples

```xquery
array:for-each-pair(["a", "b", "c"], [1, 2], fn($x, $y) { $x || $y })
```

sxml prints:

```text
["a1","b2"]
```

### Headers and a row into a map

```xquery
map:merge(array:for-each-pair(["sku", "qty"], ["P1", 3], map:entry#2)?*)
```

sxml prints:

```text
{"sku":"P1","qty":3}
```

## Notes

- Extra members of the longer array are ignored without an error. The function may take a third parameter, the position.

## Conformance

- **W3C QT4 test suite** (`array-for-each-pair`): 14 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:for-each](/reference/array/for-each), [fn:for-each-pair](/reference/fn/for-each-pair)

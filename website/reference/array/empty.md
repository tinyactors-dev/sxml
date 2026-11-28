---
title: array:empty
outline: [2, 3]
---

# array:empty

<span class="ref-badge ref-complete">Complete</span>

Tells whether an array has no members.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-empty)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:empty($array as array(*)) as xs:boolean
```

## When to use it

`empty($array)` tests the sequence, not the array: it is false for `[]`, which is one item. An array whose one member is `()` is not empty either.

## Examples

```xquery
array:empty([]), array:empty([ () ]), empty([])
```

sxml prints:

```text
true()
false()
false()
```

## Conformance

- **W3C QT4 test suite** (`array-empty`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:size](/reference/array/size), [map:empty](/reference/map/empty), [fn:empty](/reference/fn/empty)

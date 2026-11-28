---
title: array:for-each-pair
outline: [2, 3]
---

# array:for-each-pair

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an array obtained by evaluating the supplied function once for each pair of members at the same position in the two supplied arrays.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-for-each-pair)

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

## Conformance

- **W3C QT4 test suite** (`array-for-each-pair`): 14 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

---
title: array:sort
outline: [2, 3]
---

# array:sort

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Sorts a supplied array, based on the value of a sort key supplied as a function.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:sort(
  $array as array(*),
  $collation as xs:string? := fn:default-collation(),
  $key as (fn($member as item()*) as xs:anyAtomicType*)? := fn:data#1
) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-sort`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

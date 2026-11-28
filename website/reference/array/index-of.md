---
title: array:index-of
outline: [2, 3]
---

# array:index-of

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a sequence of positive integers giving the positions within the array `$array` of members that are equal to `$target`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-index-of)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-index-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:index-of(
  $array as array(*),
  $target as item()*,
  $collation as xs:string? := fn:default-collation()
) as xs:integer*
```

## Conformance

- **W3C QT4 test suite** (`array-index-of`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

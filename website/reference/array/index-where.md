---
title: array:index-where
outline: [2, 3]
---

# array:index-where

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the positions in an input array of members that match a supplied predicate.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-index-where)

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

## Conformance

- **W3C QT4 test suite** (`array-index-where`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

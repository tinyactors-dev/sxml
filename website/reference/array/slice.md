---
title: array:slice
outline: [2, 3]
---

# array:slice

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an array containing selected members of a supplied input array based on their position.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-slice)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-slice)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:slice(
  $array as array(*),
  $start as xs:integer? := 0,
  $end as xs:integer? := 0,
  $step as xs:integer? := 0
) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-slice`): 91 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 22 passed, 0 failed, 0 not run here

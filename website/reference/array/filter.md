---
title: array:filter
outline: [2, 3]
---

# array:filter

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an array containing those members of `$array` for which `$predicate` returns `true`. A return value of `()` is treated as `false`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-filter)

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

## Conformance

- **W3C QT4 test suite** (`array-filter`): 18 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

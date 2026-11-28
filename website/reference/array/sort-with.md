---
title: array:sort-with
outline: [2, 3]
---

# array:sort-with

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Sorts a supplied array, according to the order induced by the supplied comparator functions.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort-with)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:sort-with(
  $array as array(*),
  $comparators as (fn($member1 as item()*, $member2 as item()*) as xs:integer)+
) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-sort-with`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

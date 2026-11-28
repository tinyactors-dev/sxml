---
title: array:sort-by
outline: [2, 3]
---

# array:sort-by

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Sorts a supplied array, based on the value of a number of sort keys supplied as functions.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort-by)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-sort-by)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:sort-by($array as array(*), $keys as fn:array-sort-key-record*) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-sort-by`): 56 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
- **Declared type:** parameter $keys: the specification declares fn:array-sort-key-record*, sxml map(*)*

---
title: array:fold-right
outline: [2, 3]
---

# array:fold-right

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Evaluates the supplied function cumulatively on successive values of the supplied array.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-fold-right)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-fold-right)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:fold-right(
  $array as array(*),
  $init as item()*,
  $action as fn($member as item()*, $acc as item()*) as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`array-fold-right`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

---
title: array:build
outline: [2, 3]
---

# array:build

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an array obtained by evaluating the supplied function once for each item in the input sequence.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-build)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-build)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:build(
  $input as item()*,
  $action as (fn($item as item(), $pos as xs:integer) as item()*)? := fn:identity#1
) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-build`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

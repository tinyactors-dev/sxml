---
title: array:subarray
outline: [2, 3]
---

# array:subarray

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an array containing all members from a supplied array starting at a supplied position, up to a specified length.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-subarray)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-subarray)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:subarray(
  $array as array(*),
  $start as xs:integer,
  $length as xs:integer? := ()
) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-subarray`): 24 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

---
title: array:insert-before
outline: [2, 3]
---

# array:insert-before

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an array containing all the members of the supplied array, with one additional member at a specified position.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-insert-before)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-insert-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:insert-before(
  $array as array(*),
  $position as xs:integer,
  $member as item()*
) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`array-insert-before`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

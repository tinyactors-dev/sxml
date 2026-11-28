---
title: array:get
outline: [2, 3]
---

# array:get

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the value at the specified position in the supplied array (counting from 1).
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-get)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-get)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:get($array as array(*), $position as xs:integer) as item()*
```

```xquery
array:get(
  $array as array(*),
  $position as xs:integer,
  $default as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`array-get`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

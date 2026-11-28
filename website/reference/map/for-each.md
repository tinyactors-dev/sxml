---
title: map:for-each
outline: [2, 3]
---

# map:for-each

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Applies a supplied function to every entry in a map, returning the sequence concatenation of the results.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-for-each)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-for-each)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:for-each(
  $map as map(*),
  $action as fn($key as xs:anyAtomicType, $value as item()*, $pos as xs:integer) as item()*
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`map-for-each`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

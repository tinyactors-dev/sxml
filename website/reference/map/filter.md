---
title: map:filter
outline: [2, 3]
---

# map:filter

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Selects entries from a map, returning a new map.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-filter)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-filter)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:filter(
  $map as map(*),
  $predicate as fn($key as xs:anyAtomicType, $value as item()*, $pos as xs:integer) as xs:boolean?
) as map(*)
```

## Conformance

- **W3C QT4 test suite** (`map-filter`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

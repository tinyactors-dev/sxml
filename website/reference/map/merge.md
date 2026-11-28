---
title: map:merge
outline: [2, 3]
---

# map:merge

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a map that combines the entries from a number of existing maps.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-merge)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-merge)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:merge($maps as map(*)*, $options as map(*)? := {}) as map(*)
```

## Conformance

- **W3C QT4 test suite** (`map-merge`): 46 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

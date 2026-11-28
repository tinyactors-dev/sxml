---
title: map:find
outline: [2, 3]
---

# map:find

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Searches the supplied input sequence and any contained maps and arrays for a map entry with the supplied key, and returns the corresponding values.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-find)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-find)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:find($input as item()*, $key as xs:anyAtomicType) as array(*)
```

## Conformance

- **W3C QT4 test suite** (`map-find`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

---
title: map:put
outline: [2, 3]
---

# map:put

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a map containing all the contents of the supplied map, but with an additional entry, which replaces any existing entry for the same key.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-put)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-put)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:put($map as map(*), $key as xs:anyAtomicType, $value as item()*) as map(*)
```

## Conformance

- **W3C QT4 test suite** (`map-put`): 24 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

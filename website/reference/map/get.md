---
title: map:get
outline: [2, 3]
---

# map:get

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the value associated with a supplied key in a given map.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-get)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-get)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:get(
  $map as map(*),
  $key as xs:anyAtomicType,
  $default as item()* := ()
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`map-get`): 42 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

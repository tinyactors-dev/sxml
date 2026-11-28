---
title: map:build
outline: [2, 3]
---

# map:build

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a map that typically contains one entry for each item in a supplied input sequence.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-build)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on maps](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-map-build)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/map`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
map:build(
  $input as item()*,
  $key as (fn($item as item(), $pos as xs:integer) as xs:anyAtomicType*)? := fn:identity#1,
  $value as (fn($item as item(), $pos as xs:integer) as item()*)? := fn:identity#1,
  $options as map(*)? := {}
) as map(*)
```

## Conformance

- **W3C QT4 test suite** (`map-build`): 60 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 5 not run here

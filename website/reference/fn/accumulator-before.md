---
title: fn:accumulator-before
outline: [2, 3]
---

# fn:accumulator-before

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the pre-descent value of the selected accumulator at the context node.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-accumulator-before)

- **Specification:** [XSLT 4.0, Accumulators](https://qt4cg.org/specifications/xslt-40/Overview.html#func-accumulator-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:accumulator-before($name as (xs:string | xs:QName)) as item()*
```

## Conformance

- **W3C XSLT 4.0 test suite** (`accumulator`): 107 passed, 2 failed, 0 errors, 0 not run

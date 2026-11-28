---
title: fn:key
outline: [2, 3]
---

# fn:key

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the nodes within a document or subtree that match a supplied key value.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-key)

- **Specification:** [XSLT 4.0, Keys](https://qt4cg.org/specifications/xslt-40/Overview.html#func-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:key(
  $key-name as (xs:string | xs:QName),
  $key-value as xs:anyAtomicType*,
  $top as node() := /
) as node()*
```

## Conformance

- **W3C XSLT 4.0 test suite** (`key`): 101 passed, 2 failed, 0 errors, 1 not run
